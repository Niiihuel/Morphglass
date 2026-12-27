//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Source/Images/Internal/TurnedPixels.h"
#include "Scene/VideoFrame.h"
#import <AVFoundation/AVFoundation.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

// Gives what is read at each moment.
@interface MorphglassSubtitleReceiver : NSObject <AVPlayerItemLegibleOutputPushDelegate>
@property(nonatomic, copy) void (^received)(NSString *text);
@end

@implementation MorphglassSubtitleReceiver

- (void)legibleOutput:(AVPlayerItemLegibleOutput *)output
    didOutputAttributedStrings:(NSArray<NSAttributedString *> *)strings
           nativeSampleBuffers:(NSArray *)nativeSamples
                   forItemTime:(CMTime)itemTime {
    NSMutableArray<NSString *> *lines = [NSMutableArray array];
    for (NSAttributedString *string in strings) {
        [lines addObject:string.string];
    }
    self.received([lines componentsJoinedByString:@"\n"]);
}

- (void)outputSequenceWasFlushed:(AVPlayerItemOutput *)output {
    self.received(@"");
}

@end

namespace morphglass {
namespace {
// How long a picture can take after its place was reached: there is no new one if it is the same.
constexpr double patience = 0.5;
// It stops at its end, or as near to it as its last picture.
constexpr double nearEnd = 0.25;
// The furthest from now that a frame can be seen.
constexpr double longestAhead = 0.1;

// A picture in the memory its decoder wrote, which the engine reads there.
class PixelBufferSource final : public lightmorph::ImageSource {
    public:
    // Takes `buffer`, which was retained.
    PixelBufferSource(CVPixelBufferRef buffer, int turns) {
        frame_.native = buffer;
        frame_.width = static_cast<uint32_t>(CVPixelBufferGetWidth(buffer));
        frame_.height = static_cast<uint32_t>(CVPixelBufferGetHeight(buffer));
        frame_.turns = static_cast<uint8_t>(turns);
    }

    ~PixelBufferSource() override {
        CVPixelBufferRelease(buffer());
    }

    PixelBufferSource(const PixelBufferSource &) = delete;
    PixelBufferSource &operator=(const PixelBufferSource &) = delete;

    lightmorph::Size pixelSize() const override {
        const lightmorph::Size size{static_cast<double>(frame_.width), static_cast<double>(frame_.height)};
        return frame_.turns % 2 ? lightmorph::Size{size.height, size.width} : size;
    }

    bool isOpaque() const override {
        return true;
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return &frame_;
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        if (CVPixelBufferLockBaseAddress(buffer(), kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) {
            return false;
        }
        const auto size = pixelSize();
        const auto bytesPerRow = static_cast<size_t>(size.width) * 4;
        std::vector<uint8_t> turned(bytesPerRow * static_cast<size_t>(size.height));
        detail::turnPixels(
            static_cast<const uint8_t *>(CVPixelBufferGetBaseAddress(buffer())),
            CVPixelBufferGetBytesPerRow(buffer()),
            frame_.width,
            frame_.height,
            frame_.turns,
            turned.data(),
            bytesPerRow
        );
        CVPixelBufferUnlockBaseAddress(buffer(), kCVPixelBufferLock_ReadOnly);
        return detail::PixelImageSource(size, std::move(turned), true)
            .rasterize(width, height, contentSize, pixels);
    }

    private:
    CVPixelBufferRef buffer() const {
        return static_cast<CVPixelBufferRef>(frame_.native);
    }

    lightmorph::VideoFrame frame_;
};

// Its state is AVPlayer's, on the main thread. The session of the sound, on iOS, is the application's.
class AVFoundationPlayer final : public MediaPlayer, public std::enable_shared_from_this<AVFoundationPlayer> {
    public:
    ~AVFoundationPlayer() override {
        [player_ pause];
        receiver_.received = ^(NSString *) {
        };
    }

    void open(const std::string &source) {
        NSString *text = @(source.c_str());
        NSURL *address = [text containsString:@"://"] ? [NSURL URLWithString:text]
                         : text.length                ? [NSURL fileURLWithPath:text]
                                                      : nil;
        if (!address) {
            error_ = "It is not an address";
            return;
        }
        AVURLAsset *asset = [AVURLAsset URLAssetWithURL:address options:nil];
        item_ = [AVPlayerItem playerItemWithAsset:asset];
        pictures_ = [[AVPlayerItemVideoOutput alloc] initWithOutputSettings:@{
            (__bridge NSString *)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA),
            // The engine reads them where they are.
            (__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey : @{},
            (__bridge NSString *)kCVPixelBufferMetalCompatibilityKey : @YES,
            // The interface's colors: a video of high range comes folded into them.
            AVVideoColorPropertiesKey : @{
                AVVideoColorPrimariesKey : AVVideoColorPrimaries_ITU_R_709_2,
                AVVideoTransferFunctionKey : AVVideoTransferFunction_ITU_R_709_2,
                AVVideoYCbCrMatrixKey : AVVideoYCbCrMatrix_ITU_R_709_2
            }
        }];
        [item_ addOutput:pictures_];
        const auto weak = weak_from_this();
        receiver_ = [MorphglassSubtitleReceiver new];
        receiver_.received = ^(NSString *line) {
          if (const auto self = weak.lock()) {
              self->subtitle_ = line.UTF8String;
              self->didChange();
          }
        };
        AVPlayerItemLegibleOutput *texts = [[AVPlayerItemLegibleOutput alloc] init];
        texts.suppressesPlayerRendering = YES;
        [texts setDelegate:receiver_ queue:dispatch_get_main_queue()];
        [item_ addOutput:texts];
        player_ = [AVPlayer playerWithPlayerItem:item_];
        // The person chooses the subtitles in the player.
        player_.appliesMediaSelectionCriteriaAutomatically = NO;
        load(AVMediaCharacteristicAudible, &AVFoundationPlayer::languages_);
        load(AVMediaCharacteristicLegible, &AVFoundationPlayer::subtitles_);
    }

    std::string error() const override {
        return error_;
    }

    double duration() const override {
        if (!ready_) {
            return 0;
        }
        const double seconds = CMTimeGetSeconds(item_.duration);
        return std::isfinite(seconds) ? seconds : std::numeric_limits<double>::infinity();
    }

    double currentTime() const override {
        if (target_) {
            return *target_;
        }
        const double seconds = CMTimeGetSeconds(player_.currentTime);
        return std::isfinite(seconds) ? std::clamp(seconds, 0.0, std::max(duration(), 0.0)) : 0;
    }

    void seek(double time) override {
        if (const double length = duration(); length > 0 && std::isfinite(length)) {
            target_ = std::clamp(time, 0.0, length);
            if (!seeking_) {
                go();
            }
            didChange();
        }
    }

    bool isPlaying() const override {
        return playing_;
    }

    void play() override {
        if (!playing_ && error_.empty()) {
            playing_ = true;
            player_.rate = static_cast<float>(speed_);
            didChange();
        }
    }

    void pause() override {
        if (playing_) {
            playing_ = false;
            [player_ pause];
            didChange();
        }
    }

    double speed() const override {
        return speed_;
    }

    void setSpeed(double speed) override {
        if (speed > 0 && speed != speed_) {
            speed_ = speed;
            if (playing_) {
                player_.rate = static_cast<float>(speed);
            }
            didChange();
        }
    }

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        volume_ = std::clamp(volume, 0.0, 1.0);
        player_.volume = static_cast<float>(volume_);
        didChange();
    }

    bool isMuted() const override {
        return player_.muted;
    }

    void setMuted(bool muted) override {
        player_.muted = muted;
        didChange();
    }

    std::shared_ptr<const Image> frame() const override {
        return frame_;
    }

    bool isWaiting() const override {
        return error_.empty() && (!ready_ || target_ || pictureUntil_ ||
                                  (playing_ && player_.timeControlStatus ==
                                                   AVPlayerTimeControlStatusWaitingToPlayAtSpecifiedRate));
    }

    void update() override {
        if (!error_.empty()) {
            return;
        }
        const bool waited = isWaiting();
        bool changed = false;
        if (item_.status == AVPlayerItemStatusFailed) {
            error_ = (item_.error.localizedDescription ?: @"It cannot be played").UTF8String;
            playing_ = false;
            didChange();
            return;
        }
        if (!ready_ && item_.status == AVPlayerItemStatusReadyToPlay) {
            ready_ = changed = true;
            findTurns();
            expectPicture();
        }
        // It ends, or something else on the device plays.
        if (playing_ && ready_ && !target_ && player_.rate == 0) {
            if (isRepeating() && duration() > 0 && currentTime() >= duration() - nearEnd) {
                seek(0);
                player_.rate = static_cast<float>(speed_);
            } else {
                playing_ = false;
                changed = true;
            }
        }
        if (ready_) {
            const double now = CACurrentMediaTime();
            // A display link tells when its frame is seen.
            const double seen = displayTime() ? std::clamp(*displayTime(), now, now + longestAhead) : now;
            showPicture(playing_ ? [pictures_ itemTimeForHostTime:seen] : player_.currentTime);
            if (pictureUntil_ && now > *pictureUntil_) {
                pictureUntil_.reset();
            }
        }
        if (changed || waited != isWaiting()) {
            didChange();
        }
    }

    std::vector<std::string> subtitles() const override {
        return names(subtitles_);
    }

    std::optional<size_t> selectedSubtitles() const override {
        return selected(subtitles_);
    }

    void selectSubtitles(std::optional<size_t> index) override {
        if (subtitles_ && (!index || *index < choices(subtitles_).count)) {
            // From the forced ones to the others of the same language, which are the same track, no text
            // comes: it has to have none in between.
            [item_ selectMediaOption:nil inMediaSelectionGroup:subtitles_];
            if (index) {
                [item_ selectMediaOption:choices(subtitles_)[*index] inMediaSelectionGroup:subtitles_];
            }
            subtitle_.clear();
            didChange();
        }
    }

    std::string subtitleText() const override {
        return subtitle_;
    }

    std::vector<std::string> audioTracks() const override {
        return names(languages_);
    }

    size_t selectedAudioTrack() const override {
        return selected(languages_).value_or(0);
    }

    void selectAudioTrack(size_t index) override {
        if (index < choices(languages_).count) {
            [item_ selectMediaOption:choices(languages_)[index] inMediaSelectionGroup:languages_];
            didChange();
        }
    }

    private:
    using Group = AVMediaSelectionGroup *__strong;

    void load(AVMediaCharacteristic kind, Group AVFoundationPlayer::*group) {
        const auto weak = weak_from_this();
        [item_.asset
            loadMediaSelectionGroupForMediaCharacteristic:kind
                                        completionHandler:^(AVMediaSelectionGroup *loaded, NSError *) {
                                          dispatch_async(dispatch_get_main_queue(), ^{
                                            if (const auto self = weak.lock()) {
                                                self.get()->*group = loaded;
                                                self->didChange();
                                            }
                                          });
                                        }];
    }

    // The subtitles that only translate signs are not to choose: they come with their language.
    static NSArray<AVMediaSelectionOption *> *choices(AVMediaSelectionGroup *group) {
        return [AVMediaSelectionGroup
            mediaSelectionOptionsFromArray:group.options ?: @[]
               withoutMediaCharacteristics:@[ AVMediaCharacteristicContainsOnlyForcedSubtitles ]];
    }

    static std::vector<std::string> names(AVMediaSelectionGroup *group) {
        std::vector<std::string> result;
        for (AVMediaSelectionOption *option in choices(group)) {
            result.emplace_back(option.displayName.UTF8String);
        }
        return result;
    }

    std::optional<size_t> selected(AVMediaSelectionGroup *group) const {
        AVMediaSelectionOption *option =
            group ? [item_.currentMediaSelection selectedMediaOptionInMediaSelectionGroup:group] : nil;
        const auto index = option ? [choices(group) indexOfObject:option] : NSNotFound;
        return index == NSNotFound ? std::nullopt : std::optional<size_t>(index);
    }

    // Goes to the last place that was asked for: a finger asks for many before the first is reached.
    void go() {
        seeking_ = true;
        const double place = *target_;
        const auto weak = weak_from_this();
        [player_ seekToTime:CMTimeMakeWithSeconds(place, 90000)
              toleranceBefore:kCMTimeZero
               toleranceAfter:kCMTimeZero
            completionHandler:^(BOOL) {
              dispatch_async(dispatch_get_main_queue(), ^{
                const auto self = weak.lock();
                if (!self) {
                    return;
                }
                self->seeking_ = false;
                if (self->target_ && *self->target_ != place) {
                    self->go();
                    return;
                }
                self->target_.reset();
                self->expectPicture();
                self->didChange();
              });
            }];
    }

    void expectPicture() {
        if (item_.presentationSize.width > 0) {
            pictureUntil_ = CACurrentMediaTime() + patience;
        }
    }

    // A telephone keeps what it films on its side, and how to turn it.
    void findTurns() {
        for (AVPlayerItemTrack *track in item_.tracks) {
            if ([track.assetTrack.mediaType isEqualToString:AVMediaTypeVideo]) {
                const auto transform = track.assetTrack.preferredTransform;
                turns_ =
                    (static_cast<int>(std::lround(std::atan2(transform.b, transform.a) / M_PI_2)) + 4) % 4;
            }
        }
    }

    void showPicture(CMTime time) {
        if (![pictures_ hasNewPixelBufferForItemTime:time]) {
            return;
        }
        CVPixelBufferRef buffer = [pictures_ copyPixelBufferForItemTime:time itemTimeForDisplay:nullptr];
        if (!buffer) {
            return;
        }
        frame_ = Image::fromSource(std::make_shared<PixelBufferSource>(buffer, turns_));
        pictureUntil_.reset();
    }

    AVPlayer *player_ = nil;
    AVPlayerItem *item_ = nil;
    AVPlayerItemVideoOutput *pictures_ = nil;
    MorphglassSubtitleReceiver *receiver_ = nil;
    AVMediaSelectionGroup *subtitles_ = nil;
    AVMediaSelectionGroup *languages_ = nil;
    std::shared_ptr<const Image> frame_;
    std::string error_;
    std::string subtitle_;
    // The place it was asked to go to, until it is there.
    std::optional<double> target_;
    // Until when it waits for the picture of the place it reached.
    std::optional<double> pictureUntil_;
    double speed_ = 1;
    double volume_ = 1;
    int turns_ = 0;
    bool seeking_ = false;
    bool ready_ = false;
    bool playing_ = false;
};
} // namespace

std::shared_ptr<MediaPlayer> MediaPlayer::open(std::string source) {
    const auto player = std::make_shared<AVFoundationPlayer>();
    player->open(source);
    return player;
}
} // namespace morphglass
