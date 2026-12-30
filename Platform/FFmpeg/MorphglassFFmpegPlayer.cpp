//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "MorphglassFFmpegPlayer.h"
#include "Scene/VideoFrame.h"
#include "Morphglass/Images/Image.h"
#include "Platform/FFmpeg/LanguageNames.h"
#include "Source/Images/Internal/TurnedPixels.h"
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
#include "Vulkan/VideoDecoding.h"
#endif
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_drm.h>
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
#include <libavutil/hwcontext_vulkan.h>
#endif
#include <libavutil/mastering_display_metadata.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

namespace morphglass {
namespace {
// The sound that is given to SDL, whatever the file has.
constexpr int soundRate = 48000;
constexpr int soundFrame = 2 * sizeof(float);
constexpr size_t framesAhead = 4;
// The pictures of a decoder in the graphics card that are not waiting: the one that is seen, those that are
// still being drawn and the last one before a place in the video.
constexpr int framesInUse = 6;
constexpr double soundAhead = 0.3;
constexpr size_t bytesAhead = 16 << 20;
// For a file that has what is needed far from the rest.
constexpr size_t mostBytesAhead = 64 << 20;
// The clock goes to the sound at once when it is this far.
constexpr double farFromSound = 0.08;
// Nearer, what the speaker has left is told in steps: the average of many is how far it is. The clock follows
// it so slowly that no picture stays more or less than the others, and not at all when nobody would notice.
constexpr double soundAverage = 0.05;
constexpr double nearSound = 0.012;
constexpr double soundPull = 0.02;
// Pictures and the display beat at almost the same time: one that is due this much later is shown already,
// and none is skipped until the next one has been due for as long. Otherwise a tremble of the clock would
// show some twice and others never.
constexpr double mostSlack = 0.004;
// How late a frame can be before the player stops to wait for it.
constexpr double patience = 0.3;
constexpr double lastSubtitle = 5;

template <auto Free> struct Freed {
    void operator()(auto *value) const {
        Free(&value);
    }
};

using Format = std::unique_ptr<AVFormatContext, Freed<avformat_close_input>>;
using Codec = std::unique_ptr<AVCodecContext, Freed<avcodec_free_context>>;
using Frame = std::unique_ptr<AVFrame, Freed<av_frame_free>>;
using Packet = std::unique_ptr<AVPacket, Freed<av_packet_free>>;
using Graph = std::unique_ptr<AVFilterGraph, Freed<avfilter_graph_free>>;
using Speaker = std::unique_ptr<SDL_AudioStream, decltype([](SDL_AudioStream *stream) {
                                    SDL_DestroyAudioStream(stream);
                                })>;

std::string message(int error) {
    char text[AV_ERROR_MAX_STRING_SIZE]{};
    return av_strerror(error, text, sizeof text) == 0 ? text : "Unknown error";
}

// What decodes a video. The graphics card does it in one of these ways: with the system's own interface and
// with Vulkan its pictures stay there to be drawn, and with Direct3D they come back to memory.
enum class Way : uint8_t { Processor, VAAPI, Vulkan, Direct3D };

#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
using VulkanDevice = lightmorph::vulkan::VideoDecodingDevice;
#else
struct VulkanDevice;
#endif

struct Card {
    Way way = Way::Processor;
    std::string path;
    std::shared_ptr<const VulkanDevice> vulkan;

    bool operator==(const Card &) const = default;
};

// What the pictures of a video share.
struct Pictures {
    // Turns them into those of the interface where the graphics card cannot.
    std::mutex mutex;
    std::unique_ptr<SwsContext, Freed<sws_free_context>> context{sws_alloc_context()};
    // The ways that cannot decode this video, or whose pictures the renderer did not take.
    std::atomic<unsigned> refused = 0;

    void refuse(Way way) {
        refused |= 1u << static_cast<unsigned>(way);
    }

    bool takes(Way way) const {
        return !(refused & (1u << static_cast<unsigned>(way)));
    }
};

AVPixelFormat pixelsOf(Way way) {
    switch (way) {
        case Way::VAAPI:
            return AV_PIX_FMT_VAAPI;
        case Way::Vulkan:
            return AV_PIX_FMT_VULKAN;
        case Way::Direct3D:
            return AV_PIX_FMT_D3D11;
        case Way::Processor:
            break;
    }
    return AV_PIX_FMT_NONE;
}

// The device of FFmpeg that decodes in a card; null when it cannot.
AVBufferRef *makeDevice(const Card &card) {
    AVBufferRef *result = nullptr;
    if (card.way == Way::VAAPI) {
        av_hwdevice_ctx_create(&result, AV_HWDEVICE_TYPE_VAAPI, card.path.c_str(), nullptr, 0);
    } else if (card.way == Way::Direct3D) {
        av_hwdevice_ctx_create(&result, AV_HWDEVICE_TYPE_D3D11VA, nullptr, nullptr, 0);
    }
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
    if (card.way == Way::Vulkan && (result = av_hwdevice_ctx_alloc(AV_HWDEVICE_TYPE_VULKAN))) {
        const auto &from = *card.vulkan;
        auto &context = *reinterpret_cast<AVHWDeviceContext *>(result->data);
        auto &device = *static_cast<AVVulkanDeviceContext *>(context.hwctx);
        device.get_proc_addr = vkGetInstanceProcAddr;
        device.inst = from.instance;
        device.phys_dev = from.physicalDevice;
        device.act_dev = from.device;
        device.device_features = from.features;
        device.enabled_dev_extensions = from.extensions.data();
        device.nb_enabled_dev_extensions = static_cast<int>(from.extensions.size());
        // It draws nothing: it only has to know that its pictures are read from there.
        device.qf[0] = {static_cast<int>(from.drawingFamily), 1, VK_QUEUE_GRAPHICS_BIT, {}};
        device.qf[1] = {
            static_cast<int>(from.computing.family),
            static_cast<int>(from.computing.count),
            static_cast<VkQueueFlagBits>(VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT),
            {}
        };
        device.qf[2] = {
            static_cast<int>(from.decoding.family),
            static_cast<int>(from.decoding.count),
            VK_QUEUE_VIDEO_DECODE_BIT_KHR,
            {}
        };
        device.nb_qf = 3;
#if FF_API_VULKAN_FIXED_QUEUES
        // FFmpeg 7 and 8 ask for the same in another way too.
        device.queue_family_index = device.qf[0].idx;
        device.nb_graphics_queues = 1;
        device.queue_family_comp_index = device.queue_family_tx_index = device.qf[1].idx;
        device.nb_comp_queues = device.nb_tx_queues = device.qf[1].num;
        device.queue_family_decode_index = device.qf[2].idx;
        device.nb_decode_queues = device.qf[2].num;
        device.queue_family_encode_index = -1;
#endif
        context.user_opaque = new std::shared_ptr(card.vulkan);
        context.free = [](AVHWDeviceContext *context) {
            delete static_cast<std::shared_ptr<const VulkanDevice> *>(context->user_opaque);
        };
        if (av_hwdevice_ctx_init(result) < 0) {
            av_buffer_unref(&result);
        }
    }
#endif
    return result;
}

// The decoder of a codec that can work in the graphics card, which is not always the first one.
const AVCodec *decoderOf(AVCodecID codec, Way way) {
    void *next = nullptr;
    while (const auto *decoder = av_codec_iterate(&next)) {
        if (decoder->id != codec || !av_codec_is_decoder(decoder)) {
            continue;
        }
        const AVCodecHWConfig *config = nullptr;
        for (int index = 0; (config = avcodec_get_hw_config(decoder, index)); ++index) {
            if (config->pix_fmt == pixelsOf(way) &&
                (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX)) {
                return decoder;
            }
        }
    }
    return nullptr;
}

#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
// One that Vulkan decoded, where the renderer reads it.
class VulkanPicture final : public lightmorph::vulkan::DecodedPicture {
    public:
    explicit VulkanPicture(const AVFrame &frame)
        : frames_(reinterpret_cast<AVHWFramesContext *>(frame.hw_frames_ctx->data)),
          picture_(reinterpret_cast<AVVkFrame *>(frame.data[0])) {}

    // Whether all of its planes are in one image.
    bool isWhole() const {
        return !picture_->img[1];
    }

    VkDevice device() const override {
        return static_cast<const AVVulkanDeviceContext *>(frames_->device_ctx->hwctx)->act_dev;
    }

    void access(const std::function<void(State &)> &use) const override {
        const auto &context = *static_cast<const AVVulkanFramesContext *>(frames_->hwctx);
        context.lock_frame(frames_, picture_);
        State state{picture_->img[0], picture_->layout[0], picture_->sem[0], picture_->sem_value[0]};
        use(state);
        picture_->layout[0] = state.layout;
        picture_->sem_value[0] = state.value;
        context.unlock_frame(frames_, picture_);
    }

    private:
    AVHWFramesContext *frames_;
    AVVkFrame *picture_;
};
#endif

std::optional<lightmorph::VideoColorStandard> colorsOf(const AVFrame &frame) {
    switch (frame.colorspace) {
        case AVCOL_SPC_BT709:
            return lightmorph::VideoColorStandard::BT709;
        case AVCOL_SPC_BT470BG:
        case AVCOL_SPC_SMPTE170M:
        case AVCOL_SPC_SMPTE240M:
        case AVCOL_SPC_FCC:
            return lightmorph::VideoColorStandard::BT601;
        case AVCOL_SPC_BT2020_NCL:
        case AVCOL_SPC_BT2020_CL:
            return lightmorph::VideoColorStandard::BT2020;
        case AVCOL_SPC_UNSPECIFIED:
        case AVCOL_SPC_RESERVED:
            // What is not said is what videos of that size are made with.
            return frame.width >= 1280 || frame.height > 576 ? lightmorph::VideoColorStandard::BT709
                                                             : lightmorph::VideoColorStandard::BT601;
        default:
            return std::nullopt;
    }
}

// The planes of a picture as they are, in memory or in the graphics card; nothing when they are not of those
// that it can turn into colors.
std::optional<lightmorph::VideoFrame> planesOf(const AVFrame &frame, const AVFrame *decoded, int turns) {
    const auto stored = decoded && decoded->hw_frames_ctx
                            ? reinterpret_cast<const AVHWFramesContext *>(decoded->hw_frames_ctx->data)
                            : nullptr;
    const auto pixels = stored ? stored->sw_format : static_cast<AVPixelFormat>(frame.format);
    const auto *format = av_pix_fmt_desc_get(pixels);
    const auto standard = colorsOf(frame);
    constexpr uint64_t others = AV_PIX_FMT_FLAG_BE | AV_PIX_FMT_FLAG_PAL | AV_PIX_FMT_FLAG_BITSTREAM |
                                AV_PIX_FMT_FLAG_HWACCEL | AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_ALPHA |
                                AV_PIX_FMT_FLAG_FLOAT | AV_PIX_FMT_FLAG_BAYER | AV_PIX_FMT_FLAG_XYZ;
    if (!standard || !format || format->nb_components != 3 || (format->flags & others)) {
        return std::nullopt;
    }
    const auto &luma = format->comp[0];
    const int bytes = (luma.depth + luma.shift + 7) / 8;
    const int count = av_pix_fmt_count_planes(pixels);
    if (bytes > 2 || luma.step != bytes || count < 2 || count > 3 || format->comp[1].plane != 1 ||
        format->comp[1].offset != 0 || format->comp[1].step != (count == 2 ? 2 * bytes : bytes) ||
        format->comp[2].plane != count - 1) {
        return std::nullopt;
    }
    lightmorph::VideoFrame result;
    result.width = static_cast<uint32_t>(frame.width);
    result.height = static_cast<uint32_t>(frame.height);
    result.turns = static_cast<uint8_t>(turns);
    result.planeCount = static_cast<size_t>(count);
    result.colorRows = lightmorph::videoColorRows(
        *standard, frame.color_range == AVCOL_RANGE_JPEG, luma.depth, luma.shift > 0
    );
    if (frame.color_trc == AVCOL_TRC_SMPTE2084 || frame.color_trc == AVCOL_TRC_ARIB_STD_B67) {
        const bool isPQ = frame.color_trc == AVCOL_TRC_SMPTE2084;
        result.transfer = isPQ ? lightmorph::VideoTransfer::PQ : lightmorph::VideoTransfer::HLG;
        const auto *data = av_frame_get_side_data(&frame, AV_FRAME_DATA_MASTERING_DISPLAY_METADATA);
        const auto *master =
            data ? reinterpret_cast<const AVMasteringDisplayMetadata *>(data->data) : nullptr;
        if (isPQ && master && master->has_luminance && master->max_luminance.den > 0) {
            result.peak = static_cast<float>(av_q2d(master->max_luminance));
        }
    }
    result.colorAtLeft = frame.chroma_location != AVCHROMA_LOC_CENTER &&
                         frame.chroma_location != AVCHROMA_LOC_TOP &&
                         frame.chroma_location != AVCHROMA_LOC_BOTTOM;
    const int width = stored ? stored->width : frame.width;
    const int height = stored ? stored->height : frame.height;
    for (int index = 0; index < count; ++index) {
        auto &plane = result.planes[static_cast<size_t>(index)];
        plane.width = static_cast<uint32_t>(index ? AV_CEIL_RSHIFT(width, format->log2_chroma_w) : width);
        plane.height = static_cast<uint32_t>(index ? AV_CEIL_RSHIFT(height, format->log2_chroma_h) : height);
        plane.components = index && count == 2 ? 2 : 1;
        plane.bytesPerComponent = static_cast<uint8_t>(bytes);
        if (!stored) {
            if (frame.linesize[index] <= 0) {
                return std::nullopt;
            }
            plane.pixels = frame.data[index];
            plane.bytesPerRow = static_cast<size_t>(frame.linesize[index]);
        }
    }
    if (frame.format == AV_PIX_FMT_DRM_PRIME) {
        const auto &buffers = *reinterpret_cast<const AVDRMFrameDescriptor *>(frame.data[0]);
        int found = 0;
        for (int layer = 0; layer < buffers.nb_layers; ++layer) {
            for (int index = 0; index < buffers.layers[layer].nb_planes; ++index, ++found) {
                if (found >= count) {
                    return std::nullopt;
                }
                const auto &from = buffers.layers[layer].planes[index];
                const auto &object = buffers.objects[from.object_index];
                auto &plane = result.planes[static_cast<size_t>(found)];
                plane.buffer = object.fd;
                plane.modifier = object.format_modifier;
                plane.offset = static_cast<uint64_t>(from.offset);
                plane.bytesPerRow = static_cast<size_t>(from.pitch);
            }
        }
        if (found != count) {
            return std::nullopt;
        }
    }
    return result;
}

// One picture of the video, as it was stored until it is drawn.
class FrameSource final : public lightmorph::ImageSource {
    public:
    // `decoded` is the one in the graphics card that `frame` tells where to find.
    FrameSource(Frame frame, Frame decoded, int turns, std::shared_ptr<Pictures> pictures)
        : frame_(std::move(frame)), decoded_(std::move(decoded)), turns_(turns),
          pictures_(std::move(pictures)), planes_(planesOf(*frame_, decoded_.get(), turns)) {
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
        if (planes_ && frame_->format == AV_PIX_FMT_VULKAN) {
            planes_->native = &picture_.emplace(*frame_);
            if (!picture_->isWhole()) {
                planes_.reset();
            }
        }
#endif
        const auto ratio = frame_->sample_aspect_ratio;
        const double stretch = ratio.num > 0 && ratio.den > 0 ? av_q2d(ratio) : 1;
        size_ = {std::max(1.0, std::round(frame_->width * stretch)), static_cast<double>(frame_->height)};
        if (turns_ % 2) {
            std::swap(size_.width, size_.height);
        }
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return planes_ ? &*planes_ : nullptr;
    }

    lightmorph::Size pixelSize() const override {
        return size_;
    }

    bool isOpaque() const override {
        return true;
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        const auto across = std::min(width, static_cast<size_t>(std::lround(contentSize.width)));
        const auto down = std::min(height, static_cast<size_t>(std::lround(contentSize.height)));
        if (across == 0 || down == 0 || width > INT32_MAX / 4) {
            return false;
        }
        pixels.resize(width * height * 4);
        if (turns_ == 0) {
            return scale(across, down, width * 4, pixels.data());
        }
        const bool sideways = turns_ % 2;
        const size_t rowPixels = sideways ? down : across;
        std::vector<uint8_t> straight(across * down * 4);
        if (!scale(rowPixels, sideways ? across : down, rowPixels * 4, straight.data())) {
            return false;
        }
        detail::turnPixels(
            straight.data(),
            rowPixels * 4,
            rowPixels,
            sideways ? across : down,
            turns_,
            pixels.data(),
            width * 4
        );
        return true;
    }

    private:
    bool scale(size_t width, size_t height, size_t bytesPerRow, uint8_t *pixels) const {
        const Frame target(av_frame_alloc());
        const Frame copy(decoded_ ? av_frame_alloc() : nullptr);
        if (!target || (decoded_ && (!copy || av_hwframe_transfer_data(copy.get(), decoded_.get(), 0) < 0 ||
                                     av_frame_copy_props(copy.get(), decoded_.get()) < 0))) {
            return false;
        }
        if (decoded_) {
            pictures_->refuse(decoded_->format == AV_PIX_FMT_VAAPI ? Way::VAAPI : Way::Vulkan);
        }
        target->format = AV_PIX_FMT_BGRA;
        target->width = static_cast<int>(width);
        target->height = static_cast<int>(height);
        target->color_range = AVCOL_RANGE_JPEG;
        target->data[0] = pixels;
        target->linesize[0] = static_cast<int>(bytesPerRow);
        const std::scoped_lock lock(pictures_->mutex);
        return pictures_->context &&
               sws_scale_frame(pictures_->context.get(), target.get(), copy ? copy.get() : frame_.get()) >= 0;
    }

    Frame frame_;
    Frame decoded_;
    // Quarters of a turn, clockwise.
    int turns_;
    std::shared_ptr<Pictures> pictures_;
    std::optional<lightmorph::VideoFrame> planes_;
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
    std::optional<VulkanPicture> picture_;
#endif
    lightmorph::Size size_;
};

// The words of a subtitle in the format every text decoder of FFmpeg gives: eight fields and the text, which
// has its style between braces.
std::string wordsOf(const char *event) {
    for (int field = 0; field < 8 && event; ++field) {
        event = std::strchr(event, ',');
        event = event ? event + 1 : nullptr;
    }
    std::string words;
    bool style = false;
    for (; event && *event; ++event) {
        if (*event == '{' || *event == '}') {
            style = *event == '{';
        } else if (style) {
            continue;
        } else if (*event == '\\' && (event[1] == 'N' || event[1] == 'n' || event[1] == 'h')) {
            words += *++event == 'h' ? ' ' : '\n';
        } else {
            words += *event;
        }
    }
    return words;
}

// What a file says of a track.
struct TrackName {
    std::string title;
    std::string language;
};

TrackName nameOf(const AVStream &stream) {
    const auto told = [&](const char *key) {
        const auto *entry = av_dict_get(stream.metadata, key, nullptr, 0);
        return std::string(entry ? entry->value : "");
    };
    return {told("title"), told("language")};
}

// Their names for a person. It is not for the decoder's thread, as the application's words may come from it.
std::vector<std::string> shown(const std::vector<TrackName> &names) {
    std::vector<std::string> result;
    for (const auto &[title, language] : names) {
        result.push_back(title.empty() ? detail::languageName(language) : title);
        if (result.back().empty()) {
            result.back() = Localization::text("Track %1", {std::to_string(result.size())});
        }
    }
    return result;
}
} // namespace

struct FFmpegPlayer::Decoder {
    struct Picture {
        double time;
        Frame frame;
        // The one in the graphics card that `frame` tells where to find.
        Frame decoded;
    };

    struct Request {
        double time;
        std::optional<size_t> track;
        double speed;
        uint64_t number;
    };

    struct Subtitle {
        double end;
        std::string words;

        bool operator==(const Subtitle &) const = default;
    };

    struct Stream {
        int index = -1;
        Codec codec;
        std::deque<Packet> packets;
        bool flushed = false;

        explicit operator bool() const {
            return codec != nullptr;
        }
    };

    struct Subtitles {
        int index;
        Codec codec;
    };

    explicit Decoder(std::string address) : source(std::move(address)) {
        SDL_InitSubSystem(SDL_INIT_AUDIO);
        thread = std::thread([this] {
            run();
            // SDL cannot tell when a thread that it did not start ends.
            SDL_CleanupTLS();
        });
    }

    ~Decoder() {
        {
            const std::scoped_lock lock(mutex);
            stopping = true;
        }
        wake.notify_all();
        thread.join();
        speaker.reset();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }

    // MARK: Of both threads, with the mutex

    mutable std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> stopping = false;
    bool touched = false;
    bool sounds = false;
    std::optional<Request> request;
    // The last request it began to serve, and whether something of it can be shown.
    uint64_t served = 0;
    bool delivered = false;
    // Everything until the end is in `pictures` or was given to the speaker.
    bool drained = false;
    // Nobody will see what ends before.
    double skipped = 0;
    std::deque<Picture> pictures;
    bool isOpen = false;
    std::string failure;
    double length = 0;
    bool hasPictures = false;
    std::vector<TrackName> trackNames;
    std::vector<TrackName> subtitleNames;
    size_t track = 0;
    std::vector<std::multimap<double, Subtitle>> words;
    // The time in the video of the end of what the speaker has, and how fast that sound is.
    double soundEnd = 0;
    double soundSpeed = 1;
    Speaker speaker;
    std::shared_ptr<Pictures> shared = std::make_shared<Pictures>();
    // How the video is decoded.
    std::atomic<Way> way = Way::Processor;
    int turns = 0;

    double soundLeft() const {
        return speaker ? std::max(0, SDL_GetAudioStreamQueued(speaker.get())) / double(soundRate * soundFrame)
                       : 0;
    }

    // MARK: Of its own

    std::string source;
    std::thread thread;
    Format format;
    double begins = 0;
    Stream video;
    Stream sound;
    std::vector<int> tracks;
    std::vector<Subtitles> subtitleStreams;
    bool ended = false;
    double target = 0;
    double speed = 1;
    Picture last;
    Graph graph;
    AVFilterContext *input = nullptr;
    AVFilterContext *output = nullptr;
    // Where the sound of the graph begins, how many samples it gave, and where the next one of the file goes.
    double soundBegins = 0;
    int64_t soundCount = 0;
    double soundNext = 0;
    double expected = 0;

    // What `video` is decoded with, whether it turned out that it cannot, and whether it already did.
    Card card;
    bool unable = false;
    bool proven = false;

    // Of both threads: what can decode the video now.
    Card bestCard() const {
        if (auto path = lightmorph::videoDecodingDevice(); !path.empty() && shared->takes(Way::VAAPI)) {
            return {Way::VAAPI, std::move(path), nullptr};
        }
#if defined(MORPHGLASS_DECODES_WITH_VULKAN)
        if (auto device = lightmorph::vulkan::videoDecodingVulkanDevice();
            device && shared->takes(Way::Vulkan)) {
            return {Way::Vulkan, {}, std::move(device)};
        }
#endif
#if defined(_WIN32)
        if (shared->takes(Way::Direct3D)) {
            return {Way::Direct3D, {}, nullptr};
        }
#endif
        return {};
    }

    // Null when it cannot.
    Codec openCodec(const AVStream &stream, const Card &card) {
        const auto *decoder = decoderOf(stream.codecpar->codec_id, card.way);
        Codec codec(decoder ? avcodec_alloc_context3(decoder) : nullptr);
        AVBufferRef *hardware = codec ? makeDevice(card) : nullptr;
        if (!hardware) {
            return nullptr;
        }
        if (avcodec_parameters_to_context(codec.get(), stream.codecpar) < 0) {
            av_buffer_unref(&hardware);
            return nullptr;
        }
        codec->pkt_timebase = stream.time_base;
        codec->hw_device_ctx = hardware;
        codec->extra_hw_frames = static_cast<int>(framesAhead) + framesInUse;
        codec->opaque = this;
        codec->get_format = [](AVCodecContext *context, const AVPixelFormat *formats) {
            auto &self = *static_cast<Decoder *>(context->opaque);
            while (*formats != AV_PIX_FMT_NONE && *formats != pixelsOf(self.card.way)) {
                ++formats;
            }
            // It decodes nothing then, and another way takes its place.
            self.unable = *formats == AV_PIX_FMT_NONE;
            return *formats;
        };
        return avcodec_open2(codec.get(), decoder, nullptr) >= 0 ? std::move(codec) : nullptr;
    }

    // With the decoder of the graphics card, if it has one for this video.
    void openVideo() {
        const auto &stream = *format->streams[video.index];
        if (std::exchange(unable, false)) {
            shared->refuse(card.way);
        }
        for (card = bestCard(); card.way != Way::Processor; card = bestCard()) {
            video.codec = openCodec(stream, card);
            if (video.codec) {
                break;
            }
            shared->refuse(card.way);
        }
        if (card.way == Way::Processor) {
            video.codec = openCodec(stream);
        }
        way = card.way;
        proven = false;
    }

    Codec openCodec(const AVStream &stream) const {
        const auto *decoder = avcodec_find_decoder(stream.codecpar->codec_id);
        Codec codec(decoder ? avcodec_alloc_context3(decoder) : nullptr);
        if (!codec || avcodec_parameters_to_context(codec.get(), stream.codecpar) < 0) {
            return nullptr;
        }
        codec->pkt_timebase = stream.time_base;
        codec->thread_count = 0;
        return avcodec_open2(codec.get(), decoder, nullptr) >= 0 ? std::move(codec) : nullptr;
    }

    double timeOf(int64_t stamp, const AVStream &stream) const {
        return static_cast<double>(stamp) * av_q2d(stream.time_base) - begins;
    }

    std::string open() {
        AVFormatContext *context = avformat_alloc_context();
        if (!context) {
            return message(AVERROR(ENOMEM));
        }
        context->interrupt_callback = {
            [](void *self) { return static_cast<Decoder *>(self)->stopping ? 1 : 0; }, this
        };
        // It frees the context when it fails.
        if (const int result = avformat_open_input(&context, source.c_str(), nullptr, nullptr); result < 0) {
            return message(result);
        }
        format.reset(context);
        if (const int result = avformat_find_stream_info(context, nullptr); result < 0) {
            return message(result);
        }
        begins = context->start_time == AV_NOPTS_VALUE ? 0 : double(context->start_time) / AV_TIME_BASE;
        std::vector<TrackName> names;
        std::vector<TrackName> languages;
        Frame cover;
        int rotation = 0;
        video.index = av_find_best_stream(context, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (video.index >= 0) {
            const auto &stream = *context->streams[video.index];
            const bool isCover = stream.disposition & AV_DISPOSITION_ATTACHED_PIC;
            if (isCover) {
                video.codec = openCodec(stream);
            } else {
                openVideo();
            }
            const auto &parameters = *stream.codecpar;
            if (const auto *matrix = av_packet_side_data_get(
                    parameters.coded_side_data, parameters.nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX
                );
                matrix && matrix->size >= 9 * sizeof(int32_t)) {
                const double angle =
                    -av_display_rotation_get(reinterpret_cast<const int32_t *>(matrix->data));
                rotation = std::isfinite(angle) ? (static_cast<int>(std::lround(angle / 90)) % 4 + 4) % 4 : 0;
            }
            // The cover of a song: one picture for all of it.
            if (video && isCover) {
                cover.reset(av_frame_alloc());
                if (avcodec_send_packet(video.codec.get(), &stream.attached_pic) < 0 ||
                    avcodec_send_packet(video.codec.get(), nullptr) < 0 ||
                    avcodec_receive_frame(video.codec.get(), cover.get()) < 0) {
                    cover.reset();
                }
                video.codec.reset();
            }
        }
        const int best = av_find_best_stream(context, AVMEDIA_TYPE_AUDIO, -1, video.index, nullptr, 0);
        size_t chosen = 0;
        for (unsigned index = 0; index < context->nb_streams; ++index) {
            const auto &stream = *context->streams[index];
            if (stream.codecpar->codec_type == AVMEDIA_TYPE_AUDIO &&
                avcodec_find_decoder(stream.codecpar->codec_id)) {
                chosen = static_cast<int>(index) == best ? tracks.size() : chosen;
                tracks.push_back(static_cast<int>(index));
                names.push_back(nameOf(stream));
            } else if (stream.codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
                // shortcut: subtitles that are pictures, those of discs, are left out until a view can show
                // them
                const auto *descriptor = avcodec_descriptor_get(stream.codecpar->codec_id);
                if (descriptor && (descriptor->props & AV_CODEC_PROP_TEXT_SUB)) {
                    if (auto codec = openCodec(stream)) {
                        subtitleStreams.push_back({static_cast<int>(index), std::move(codec)});
                        languages.push_back(nameOf(stream));
                    }
                }
            }
        }
        if (!tracks.empty()) {
            sound.index = tracks[chosen];
            sound.codec = openCodec(*context->streams[sound.index]);
        }
        if (!video && !sound) {
            return "It has nothing that can be played";
        }
        Speaker device;
        if (sound) {
            const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, soundRate};
            device.reset(
                SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr)
            );
            if (!device && !video) {
                return SDL_GetError();
            }
        }
        const std::scoped_lock lock(mutex);
        speaker = std::move(device);
        turns = rotation;
        length = context->duration == AV_NOPTS_VALUE ? std::numeric_limits<double>::infinity()
                                                     : double(context->duration) / AV_TIME_BASE;
        hasPictures = static_cast<bool>(video);
        trackNames = std::move(names);
        subtitleNames = std::move(languages);
        track = chosen;
        words.resize(subtitleNames.size());
        if (cover) {
            pictures.push_back({0, std::move(cover), nullptr});
        }
        return {};
    }

    void run() {
        auto problem = open();
        {
            const std::scoped_lock lock(mutex);
            isOpen = true;
            failure = std::move(problem);
            if (!failure.empty()) {
                return;
            }
        }
        while (!stopping) {
            std::unique_lock lock(mutex);
            // What was asked for is shown before going elsewhere, so that a finger on the timeline sees
            // something.
            if (request && (delivered || drained || served == 0)) {
                const auto next = *std::exchange(request, std::nullopt);
                begin(next, lock);
                continue;
            }
            const bool wantsPictures =
                video && !video.flushed && (pictures.size() < framesAhead || !delivered);
            const bool wantsSound = sound && !sound.flushed && speaker && soundLeft() < soundAhead;
            lock.unlock();
            if (wantsPictures && (ended || !video.packets.empty())) {
                decode(video);
            } else if (wantsSound && (ended || !sound.packets.empty())) {
                decode(sound);
            } else if (
                const size_t bytes = bytesWaiting();
                !ended && (bytes < bytesAhead || ((wantsPictures || wantsSound) && bytes < mostBytesAhead))
            ) {
                read();
            } else {
                lock.lock();
                drained = ended && (!video || video.flushed) && (!sound || !speaker || sound.flushed);
                // A file can say that it is longer than what it has: what begins late can count from zero.
                if (drained && video && expected > 0) {
                    length = std::min(length, speaker && sound ? std::max(expected, soundEnd) : expected);
                }
                const auto ready = [this] { return stopping || touched || request; };
                if (sounds && !drained) {
                    wake.wait_for(lock, std::chrono::milliseconds(20), ready);
                } else {
                    wake.wait(lock, ready);
                }
                touched = false;
            }
        }
    }

    size_t bytesWaiting() const {
        size_t bytes = 0;
        for (const auto *stream : {&video, &sound}) {
            for (const auto &packet : stream->packets) {
                bytes += static_cast<size_t>(packet->size);
            }
        }
        return bytes;
    }

    void begin(const Request &next, std::unique_lock<std::mutex> &lock) {
        const bool first = served == 0;
        served = next.number;
        delivered = drained = false;
        skipped = 0;
        if (hasPictures) {
            pictures.clear();
        }
        if (speaker) {
            SDL_ClearAudioStream(speaker.get());
        }
        if (next.track && *next.track < tracks.size()) {
            track = *next.track;
        }
        const bool changesTrack = sound && tracks[track] != sound.index;
        soundEnd = target = next.time;
        soundSpeed = speed = next.speed;
        lock.unlock();

        if (!first || next.time > 0) {
            const auto stamp = static_cast<int64_t>((next.time + begins) * AV_TIME_BASE);
            avformat_seek_file(format.get(), -1, INT64_MIN, stamp, stamp, 0);
        }
        if (changesTrack) {
            sound.index = tracks[track];
            sound.codec = openCodec(*format->streams[sound.index]);
        }
        if (video && card != bestCard()) {
            openVideo();
        }
        for (auto *stream : {&video, &sound}) {
            stream->packets.clear();
            stream->flushed = false;
            if (*stream) {
                avcodec_flush_buffers(stream->codec.get());
            }
        }
        graph.reset();
        last = {};
        ended = false;
    }

    void read() {
        Packet packet(av_packet_alloc());
        const int result = packet ? av_read_frame(format.get(), packet.get()) : AVERROR(ENOMEM);
        if (result == AVERROR(EAGAIN)) {
            return;
        }
        if (result < 0) {
            ended = true;
            return;
        }
        for (auto *stream : {&video, &sound}) {
            if (*stream && stream->index == packet->stream_index) {
                if (stream == &video && (packet->flags & AV_PKT_FLAG_KEY) && isUnseen(*packet)) {
                    video.packets.clear();
                }
                stream->packets.push_back(std::move(packet));
                return;
            }
        }
        for (size_t index = 0; index < subtitleStreams.size(); ++index) {
            if (subtitleStreams[index].index == packet->stream_index) {
                readSubtitle(index, *packet);
            }
        }
    }

    // Whether nobody takes the pictures, as in a window that is hidden, while the sound went on beyond this
    // one: it can begin with it when it is seen again, and what comes before would only fill the memory.
    bool isUnseen(const AVPacket &packet) {
        const std::scoped_lock lock(mutex);
        return sound && speaker && delivered && pictures.size() >= framesAhead &&
               packet.pts != AV_NOPTS_VALUE &&
               timeOf(packet.pts, *format->streams[video.index]) < soundEnd - soundLeft() * soundSpeed;
    }

    void readSubtitle(size_t index, const AVPacket &packet) {
        AVSubtitle subtitle{};
        int complete = 0;
        if (packet.pts == AV_NOPTS_VALUE ||
            avcodec_decode_subtitle2(subtitleStreams[index].codec.get(), &subtitle, &complete, &packet) < 0 ||
            !complete) {
            return;
        }
        const auto &stream = *format->streams[packet.stream_index];
        const double start = timeOf(packet.pts, stream);
        const double lasts =
            packet.duration > 0 ? double(packet.duration) * av_q2d(stream.time_base) : lastSubtitle;
        std::string text;
        for (unsigned rect = 0; rect < subtitle.num_rects; ++rect) {
            const auto line = wordsOf(subtitle.rects[rect]->ass);
            text += text.empty() || line.empty() ? line : "\n" + line;
        }
        avsubtitle_free(&subtitle);
        const std::scoped_lock lock(mutex);
        const Subtitle event{start + lasts, std::move(text)};
        // It is read again after going back.
        const auto [first, end] = words[index].equal_range(start);
        if (std::none_of(first, end, [&](const auto &known) { return known.second == event; })) {
            words[index].emplace(start, event);
        }
    }

    void decode(Stream &stream) {
        Packet packet;
        if (!stream.packets.empty()) {
            packet = std::move(stream.packets.front());
            stream.packets.pop_front();
        }
        // A video goes to another decoder where a picture is whole: from then on nothing before it is needed.
        if (&stream == &video && packet && (packet->flags & AV_PKT_FLAG_KEY) && card != bestCard()) {
            send(video, nullptr);
            openVideo();
        }
        // Nothing says the end.
        send(stream, packet.get());
        while (&stream == &video && packet && unable) {
            openVideo();
            send(video, packet.get());
        }
        if (packet) {
            return;
        }
        stream.flushed = true;
        if (&stream == &sound) {
            hear(nullptr);
        } else if (auto picture = located(std::exchange(last, {})); picture.frame) {
            // Beyond the last picture, it is the one that stays.
            const std::scoped_lock lock(mutex);
            if (!delivered) {
                pictures.push_back(std::move(picture));
                delivered = true;
            }
        }
    }

    // What is damaged is skipped.
    void send(Stream &stream, const AVPacket *packet) {
        note(stream, avcodec_send_packet(stream.codec.get(), packet));
        for (;;) {
            Frame frame(av_frame_alloc());
            if (!frame) {
                return;
            }
            if (const int result = avcodec_receive_frame(stream.codec.get(), frame.get()); result < 0) {
                note(stream, result);
                return;
            }
            if (&stream == &video) {
                proven = true;
                show(std::move(frame));
            } else {
                hear(frame.get());
            }
        }
    }

    // A graphics card can also fail once it began, without memory for the pictures or when it is reset. Some
    // decoders say then that the video is damaged: before the first picture it can be either.
    void note(const Stream &stream, int result) {
        if (&stream == &video && card.way != Way::Processor && result < 0 && result != AVERROR(EAGAIN) &&
            result != AVERROR_EOF && (result != AVERROR_INVALIDDATA || !proven)) {
            unable = true;
        }
    }

    // Where the graphics card has a picture that its decoder finished; null when it does not say.
    static Frame placeOf(const AVFrame &decoded) {
        Frame place(av_frame_alloc());
        if (place) {
            place->format = AV_PIX_FMT_DRM_PRIME;
            if (av_hwframe_map(place.get(), &decoded, AV_HWFRAME_MAP_READ) < 0 ||
                av_frame_copy_props(place.get(), &decoded) < 0) {
                place.reset();
            }
        }
        return place;
    }

    // The picture as it is shown: one in the graphics card with its place, or in memory if it does not say
    // it.
    Picture located(Picture picture) {
        if (!picture.frame || !picture.frame->hw_frames_ctx) {
            return picture;
        }
        picture.decoded = std::move(picture.frame);
        if (picture.decoded->format == AV_PIX_FMT_VULKAN) {
            picture.frame.reset(av_frame_clone(picture.decoded.get()));
        } else if (picture.decoded->format == AV_PIX_FMT_VAAPI) {
            picture.frame = placeOf(*picture.decoded);
            if (!picture.frame) {
                shared->refuse(Way::VAAPI);
            }
        }
        if (!picture.frame) {
            picture.frame.reset(av_frame_alloc());
            if (!picture.frame ||
                av_hwframe_transfer_data(picture.frame.get(), picture.decoded.get(), 0) < 0 ||
                av_frame_copy_props(picture.frame.get(), picture.decoded.get()) < 0) {
                picture.frame.reset();
            }
            picture.decoded.reset();
        }
        return picture;
    }

    void show(Frame frame) {
        const auto &stream = *format->streams[video.index];
        const double time = frame->best_effort_timestamp == AV_NOPTS_VALUE
                                ? expected
                                : timeOf(frame->best_effort_timestamp, stream);
        const double rate = av_q2d(stream.avg_frame_rate);
        const double lasts = frame->duration > 0 ? double(frame->duration) * av_q2d(stream.time_base)
                             : rate > 0          ? 1 / rate
                                                 : 0.04;
        expected = time + lasts;
        // It is decoded from the picture before that is whole.
        if (expected <= target + 0.0005) {
            last = {time, std::move(frame), nullptr};
            return;
        }
        last = {};
        {
            const std::scoped_lock lock(mutex);
            if (delivered && expected <= skipped) {
                return;
            }
        }
        auto picture = located({time, std::move(frame), nullptr});
        const std::scoped_lock lock(mutex);
        if (picture.frame) {
            pictures.push_back(std::move(picture));
            delivered = true;
        }
    }

    // Changes how fast it is without changing its tone, and leaves it as the speaker takes it.
    bool makeGraph(const AVFrame &frame) {
        graph.reset(avfilter_graph_alloc());
        char layout[128]{};
        av_channel_layout_describe(&frame.ch_layout, layout, sizeof layout);
        const auto settings = "sample_rate=" + std::to_string(frame.sample_rate) +
                              ":sample_fmt=" + std::to_string(frame.format) + ":channel_layout=" + layout +
                              ":time_base=1/" + std::to_string(frame.sample_rate);
        std::string chain;
        double left = speed;
        for (; left < 0.5; left *= 2) {
            chain += "atempo=0.5,";
        }
        chain += "atempo=" + std::to_string(left) +
                 ",aformat=sample_fmts=flt:channel_layouts=stereo:sample_rates=" + std::to_string(soundRate);
        AVFilterInOut *inputs = avfilter_inout_alloc();
        AVFilterInOut *outputs = avfilter_inout_alloc();
        const bool made =
            graph && inputs && outputs &&
            avfilter_graph_create_filter(
                &input, avfilter_get_by_name("abuffer"), "in", settings.c_str(), nullptr, graph.get()
            ) >= 0 &&
            avfilter_graph_create_filter(
                &output, avfilter_get_by_name("abuffersink"), "out", nullptr, nullptr, graph.get()
            ) >= 0 &&
            [&] {
                *outputs = {av_strdup("in"), input, 0, nullptr};
                *inputs = {av_strdup("out"), output, 0, nullptr};
                return avfilter_graph_parse_ptr(graph.get(), chain.c_str(), &inputs, &outputs, nullptr) >=
                           0 &&
                       avfilter_graph_config(graph.get(), nullptr) >= 0;
            }();
        avfilter_inout_free(&inputs);
        avfilter_inout_free(&outputs);
        if (!made) {
            graph.reset();
        }
        return made;
    }

    // Null at the end.
    void hear(AVFrame *frame) {
        if (frame) {
            const auto &stream = *format->streams[sound.index];
            const double lasts = double(frame->nb_samples) / std::max(1, frame->sample_rate);
            const double time = frame->best_effort_timestamp == AV_NOPTS_VALUE
                                    ? soundNext
                                    : timeOf(frame->best_effort_timestamp, stream);
            if (time + lasts <= target) {
                return;
            }
            // What is missing in the file is not heard either.
            if (!graph || std::abs(time - soundNext) > 0.1) {
                if (!makeGraph(*frame)) {
                    return;
                }
                soundBegins = time;
                soundCount = 0;
            }
            soundNext = time + lasts;
            frame->pts = AV_NOPTS_VALUE;
        }
        if (!graph || av_buffersrc_add_frame(input, frame) < 0) {
            return;
        }
        for (;;) {
            const Frame heard(av_frame_alloc());
            if (!heard || av_buffersink_get_frame(output, heard.get()) < 0) {
                return;
            }
            soundCount += heard->nb_samples;
            const std::scoped_lock lock(mutex);
            SDL_PutAudioStreamData(speaker.get(), heard->data[0], heard->nb_samples * soundFrame);
            soundEnd = soundBegins + double(soundCount) / soundRate * speed;
            if (!hasPictures) {
                delivered = true;
            }
        }
    }
};

FFmpegPlayer::FFmpegPlayer(std::string source) : decoder_(std::make_unique<Decoder>(std::move(source))) {
    ask(0);
}

FFmpegPlayer::~FFmpegPlayer() = default;

std::shared_ptr<FFmpegPlayer> FFmpegPlayer::open(std::string source) {
    return std::shared_ptr<FFmpegPlayer>(new FFmpegPlayer(std::move(source)));
}

std::shared_ptr<MediaPlayer> MediaPlayer::open(std::string source) {
    return FFmpegPlayer::open(std::move(source));
}

std::string FFmpegPlayer::error() const {
    const std::scoped_lock lock(decoder_->mutex);
    return decoder_->failure;
}

double FFmpegPlayer::duration() const {
    const std::scoped_lock lock(decoder_->mutex);
    return decoder_->length;
}

double FFmpegPlayer::currentTime() const {
    if (!playing_ || waiting_) {
        return time_;
    }
    const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - since_;
    return std::min(time_ + passed.count() * speed_, std::max(duration(), time_));
}

void FFmpegPlayer::hold() {
    time_ = currentTime();
    since_ = std::chrono::steady_clock::now();
}

// Goes there, with the speed and the language of now.
void FFmpegPlayer::ask(double time, std::optional<size_t> track) {
    time_ = time;
    waiting_ = true;
    {
        const std::scoped_lock lock(decoder_->mutex);
        // A language that was asked for and not begun yet is not forgotten.
        if (!track && decoder_->request) {
            track = decoder_->request->track;
        }
        decoder_->request = {time, track, speed_, ++asked_};
    }
    decoder_->wake.notify_all();
    updateSound();
}

void FFmpegPlayer::seek(double time) {
    if (const double length = duration(); std::isfinite(length)) {
        ask(std::clamp(time, 0.0, length));
        didChange();
    }
}

bool FFmpegPlayer::isPlaying() const {
    return playing_;
}

void FFmpegPlayer::play() {
    if (!playing_ && error().empty()) {
        hold();
        playing_ = true;
        updateSound();
        didChange();
    }
}

void FFmpegPlayer::pause() {
    if (playing_) {
        hold();
        playing_ = false;
        updateSound();
        didChange();
    }
}

double FFmpegPlayer::speed() const {
    return speed_;
}

void FFmpegPlayer::setSpeed(double speed) {
    if (speed > 0 && speed != speed_) {
        const double time = currentTime();
        speed_ = speed;
        // What the speaker has is as fast as before.
        ask(time);
        didChange();
    }
}

double FFmpegPlayer::volume() const {
    return volume_;
}

void FFmpegPlayer::setVolume(double volume) {
    volume_ = std::clamp(volume, 0.0, 1.0);
    updateSound();
    didChange();
}

bool FFmpegPlayer::isMuted() const {
    return muted_;
}

void FFmpegPlayer::setMuted(bool muted) {
    muted_ = muted;
    updateSound();
    didChange();
}

void FFmpegPlayer::updateSound() {
    const std::scoped_lock lock(decoder_->mutex);
    const bool sounds = playing_ && !waiting_;
    if (auto *speaker = decoder_->speaker.get()) {
        SDL_SetAudioStreamGain(speaker, muted_ ? 0 : static_cast<float>(volume_));
        if (sounds != decoder_->sounds) {
            sounds ? SDL_ResumeAudioStreamDevice(speaker) : SDL_PauseAudioStreamDevice(speaker);
        }
    }
    decoder_->sounds = sounds;
    decoder_->touched = true;
    decoder_->wake.notify_all();
}

std::shared_ptr<const Image> FFmpegPlayer::frame() const {
    return frame_;
}

bool FFmpegPlayer::isWaiting() const {
    return waiting_ && error().empty();
}

void FFmpegPlayer::update() {
    bool changed = false;
    bool goesThere = false;
    bool repeats = false;
    const auto moment = std::chrono::steady_clock::now();
    const std::chrono::duration<double> unseen = moment - std::max(since_, std::exchange(updated_, moment));
    const bool wasHidden = unseen.count() > patience;
    {
        const std::scoped_lock lock(decoder_->mutex);
        auto &decoder = *decoder_;
        // It may have been opened before the window that shows it, when no graphics card was known yet.
        if (decoder.isOpen && !std::exchange(seenInWindow_, true)) {
            goesThere = decoder.hasPictures && decoder.way != decoder.bestCard().way;
        }
        if (std::exchange(open_, decoder.isOpen) != decoder.isOpen) {
            changed = true;
            playing_ = playing_ && decoder.failure.empty();
        }
        auto &pictures = decoder.pictures;
        const auto show = [&] {
            frame_ = Image::fromSource(
                std::make_shared<FrameSource>(
                    std::move(pictures.front().frame),
                    std::move(pictures.front().decoded),
                    decoder.turns,
                    decoder.shared
                )
            );
            pictures.pop_front();
            decoder.touched = true;
        };
        if (waiting_) {
            // While a finger goes on along the timeline, each place it asked for that was reached is seen.
            if (decoder.served != seen_ && !pictures.empty()) {
                seen_ = decoder.served;
                show();
            }
            if (decoder.served == asked_ && (decoder.delivered || decoder.drained)) {
                waiting_ = false;
                since_ = std::chrono::steady_clock::now();
                changed = true;
            }
        }
        if (!waiting_ && playing_) {
            const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - since_;
            double now = time_ + passed.count() * speed_;
            const double left = decoder.soundLeft();
            if (left > 0) {
                const double apart = decoder.soundEnd - left * decoder.soundSpeed - now;
                double correction = apart;
                if (std::abs(apart) <= farFromSound) {
                    apart_ += (apart - apart_) * soundAverage;
                    correction = std::abs(apart_) > nearSound ? apart_ * soundPull : 0;
                    apart_ -= correction;
                } else {
                    apart_ = 0;
                }
                time_ += correction;
                now += correction;
            }
            if (wasHidden && left > 0) {
                // The sound went on: the pictures reach it without being seen one after the other.
                pictures.clear();
                decoder.skipped = now;
                decoder.touched = true;
            } else if (wasHidden) {
                goesThere = true;
            }
            const double lasts = pictures.size() > 1 ? pictures[1].time - pictures[0].time : 0;
            const double slack = std::clamp(lasts / 4, 0.0, mostSlack * speed_);
            while (pictures.size() > 1 && pictures[1].time <= now - slack) {
                pictures.pop_front();
                decoder.touched = true;
            }
            if (!pictures.empty() && pictures.front().time <= now + slack) {
                show();
                late_.reset();
            } else if (pictures.empty() && left <= 0) {
                // Something that has no length would do nothing else.
                if (decoder.drained && now >= decoder.length && isRepeating() && decoder.length > 0) {
                    repeats = true;
                } else if (decoder.drained && now >= decoder.length) {
                    playing_ = false;
                    time_ = decoder.length;
                    changed = true;
                } else if (!decoder.drained) {
                    // Nothing to see nor to hear: it waits for more where it is.
                    late_ = late_.value_or(now);
                    if (now - *late_ > patience * speed_) {
                        time_ = *late_;
                        waiting_ = changed = true;
                        late_.reset();
                    }
                }
            } else {
                late_.reset();
            }
        }
        if (decoder.touched) {
            decoder.wake.notify_all();
        }
    }
    if (goesThere) {
        ask(currentTime());
    }
    if (repeats) {
        // shortcut: its sound has a gap of some hundredths of a second there. Read the beginning before the
        // end is heard when music that has none needs it.
        ask(0);
        didChange();
    }
    if (changed) {
        updateSound();
        didChange();
    }
}

std::vector<std::string> FFmpegPlayer::subtitles() const {
    std::unique_lock lock(decoder_->mutex);
    const auto names = decoder_->subtitleNames;
    lock.unlock();
    return shown(names);
}

std::optional<size_t> FFmpegPlayer::selectedSubtitles() const {
    return subtitles_;
}

void FFmpegPlayer::selectSubtitles(std::optional<size_t> index) {
    subtitles_ = index;
    didChange();
}

std::string FFmpegPlayer::subtitleText() const {
    const double now = currentTime();
    const std::scoped_lock lock(decoder_->mutex);
    std::string text;
    if (subtitles_ && *subtitles_ < decoder_->words.size()) {
        const auto &words = decoder_->words[*subtitles_];
        for (auto event = words.begin(); event != words.end() && event->first <= now; ++event) {
            if (now < event->second.end && !event->second.words.empty()) {
                text += text.empty() ? event->second.words : "\n" + event->second.words;
            }
        }
    }
    return text;
}

std::vector<std::string> FFmpegPlayer::audioTracks() const {
    std::unique_lock lock(decoder_->mutex);
    const auto names = decoder_->trackNames;
    lock.unlock();
    return shown(names);
}

size_t FFmpegPlayer::selectedAudioTrack() const {
    const std::scoped_lock lock(decoder_->mutex);
    return decoder_->request ? decoder_->request->track.value_or(decoder_->track) : decoder_->track;
}

void FFmpegPlayer::selectAudioTrack(size_t index) {
    if (index < audioTracks().size() && index != selectedAudioTrack()) {
        ask(currentTime(), index);
        didChange();
    }
}
} // namespace morphglass
