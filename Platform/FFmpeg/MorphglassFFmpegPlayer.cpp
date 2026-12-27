//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "MorphglassFFmpegPlayer.h"
#include "Morphglass/Images/Image.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <thread>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libswscale/swscale.h>
}

namespace morphglass {
namespace {
// The sound that is given to SDL, whatever the file has.
constexpr int soundRate = 48000;
constexpr int soundFrame = 2 * sizeof(float);
constexpr size_t framesAhead = 4;
constexpr double soundAhead = 0.3;
constexpr size_t bytesAhead = 16 << 20;
// For a file that has what is needed far from the rest.
constexpr size_t mostBytesAhead = 64 << 20;
// The clock follows the sound: little by little, or at once when it is this far.
constexpr double farFromSound = 0.08;
constexpr double soundPull = 0.05;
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

// Turns the pictures of a video into those of the interface.
struct Scaler {
    std::mutex mutex;
    std::unique_ptr<SwsContext, Freed<sws_free_context>> context{sws_alloc_context()};
};

// One picture of the video, in the colors it was stored with until it is drawn.
class FrameSource final : public lightmorph::ImageSource {
    public:
    FrameSource(Frame frame, int turns, std::shared_ptr<Scaler> scaler)
        : frame_(std::move(frame)), turns_(turns), scaler_(std::move(scaler)) {
        const auto ratio = frame_->sample_aspect_ratio;
        const double stretch = ratio.num > 0 && ratio.den > 0 ? av_q2d(ratio) : 1;
        size_ = {std::max(1.0, std::round(frame_->width * stretch)), static_cast<double>(frame_->height)};
        if (turns_ % 2) {
            std::swap(size_.width, size_.height);
        }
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
        for (size_t y = 0; y < down; ++y) {
            for (size_t x = 0; x < across; ++x) {
                const size_t column = turns_ == 1 ? y : turns_ == 2 ? across - 1 - x : down - 1 - y;
                const size_t row = turns_ == 1 ? across - 1 - x : turns_ == 2 ? down - 1 - y : x;
                std::memcpy(&pixels[(y * width + x) * 4], &straight[(row * rowPixels + column) * 4], 4);
            }
        }
        return true;
    }

    private:
    bool scale(size_t width, size_t height, size_t bytesPerRow, uint8_t *pixels) const {
        const Frame target(av_frame_alloc());
        if (!target) {
            return false;
        }
        target->format = AV_PIX_FMT_BGRA;
        target->width = static_cast<int>(width);
        target->height = static_cast<int>(height);
        target->color_range = AVCOL_RANGE_JPEG;
        target->data[0] = pixels;
        target->linesize[0] = static_cast<int>(bytesPerRow);
        const std::scoped_lock lock(scaler_->mutex);
        return scaler_->context && sws_scale_frame(scaler_->context.get(), target.get(), frame_.get()) >= 0;
    }

    Frame frame_;
    // Quarters of a turn, clockwise.
    int turns_;
    std::shared_ptr<Scaler> scaler_;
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

// shortcut: a language is said by its code when the file does not name the track, names need a table of them
std::string nameOf(const AVStream &stream, size_t number) {
    for (const char *key : {"title", "language"}) {
        if (const auto *entry = av_dict_get(stream.metadata, key, nullptr, 0); entry && *entry->value) {
            return entry->value;
        }
    }
    return "Track " + std::to_string(number);
}
} // namespace

struct FFmpegPlayer::Decoder {
    struct Picture {
        double time;
        Frame frame;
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
        thread = std::thread([this] { run(); });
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
    std::deque<Picture> pictures;
    bool isOpen = false;
    std::string failure;
    double length = 0;
    bool hasPictures = false;
    std::vector<std::string> trackNames;
    std::vector<std::string> subtitleNames;
    size_t track = 0;
    std::vector<std::multimap<double, Subtitle>> words;
    // The time in the video of the end of what the speaker has, and how fast that sound is.
    double soundEnd = 0;
    double soundSpeed = 1;
    Speaker speaker;
    std::shared_ptr<Scaler> scaler = std::make_shared<Scaler>();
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
        std::vector<std::string> names;
        std::vector<std::string> languages;
        Frame cover;
        int rotation = 0;
        video.index = av_find_best_stream(context, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (video.index >= 0) {
            const auto &stream = *context->streams[video.index];
            video.codec = openCodec(stream);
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
            if (video && (stream.disposition & AV_DISPOSITION_ATTACHED_PIC)) {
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
                names.push_back(nameOf(stream, tracks.size()));
            } else if (stream.codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
                // shortcut: subtitles that are pictures, those of discs, are left out until a view can show
                // them
                const auto *descriptor = avcodec_descriptor_get(stream.codecpar->codec_id);
                if (descriptor && (descriptor->props & AV_CODEC_PROP_TEXT_SUB)) {
                    if (auto codec = openCodec(stream)) {
                        subtitleStreams.push_back({static_cast<int>(index), std::move(codec)});
                        languages.push_back(nameOf(stream, subtitleStreams.size()));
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
            pictures.push_back({0, std::move(cover)});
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
        // Nothing says the end. What is damaged is skipped.
        avcodec_send_packet(stream.codec.get(), packet.get());
        for (;;) {
            Frame frame(av_frame_alloc());
            if (!frame || avcodec_receive_frame(stream.codec.get(), frame.get()) < 0) {
                break;
            }
            if (&stream == &video) {
                show(std::move(frame));
            } else {
                hear(frame.get());
            }
        }
        if (packet) {
            return;
        }
        stream.flushed = true;
        if (&stream == &sound) {
            hear(nullptr);
        } else if (last.frame) {
            // Beyond the last picture, it is the one that stays.
            const std::scoped_lock lock(mutex);
            if (!delivered) {
                pictures.push_back(std::move(last));
                delivered = true;
            }
        }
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
            last = {time, std::move(frame)};
            return;
        }
        last = {};
        const std::scoped_lock lock(mutex);
        pictures.push_back({time, std::move(frame)});
        delivered = true;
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
    {
        const std::scoped_lock lock(decoder_->mutex);
        auto &decoder = *decoder_;
        if (std::exchange(open_, decoder.isOpen) != decoder.isOpen) {
            changed = true;
            playing_ = playing_ && decoder.failure.empty();
        }
        auto &pictures = decoder.pictures;
        const auto show = [&] {
            frame_ = Image::fromSource(
                std::make_shared<FrameSource>(
                    std::move(pictures.front().frame), decoder.turns, decoder.scaler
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
                const double correction = std::abs(apart) > farFromSound ? apart : apart * soundPull;
                time_ += correction;
                now += correction;
            }
            while (pictures.size() > 1 && pictures[1].time <= now) {
                pictures.pop_front();
                decoder.touched = true;
            }
            if (!pictures.empty() && pictures.front().time <= now) {
                show();
                late_.reset();
            } else if (pictures.empty() && left <= 0) {
                if (decoder.drained && now >= decoder.length) {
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
    if (changed) {
        updateSound();
        didChange();
    }
}

std::vector<std::string> FFmpegPlayer::subtitles() const {
    const std::scoped_lock lock(decoder_->mutex);
    return decoder_->subtitleNames;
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
    const std::scoped_lock lock(decoder_->mutex);
    return decoder_->trackNames;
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
