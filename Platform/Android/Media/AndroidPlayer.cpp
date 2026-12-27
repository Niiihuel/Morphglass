//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Media/MediaPlayer/MediaPlayer.h"
#include "Platform/Android/Internal/AndroidGraphicsBridge.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Scene/VideoFrame.h"
#include <algorithm>
#include <android/hardware_buffer_jni.h>
#include <array>
#include <cmath>
#include <utility>

namespace morphglass {
namespace {
std::string textOf(JNIEnv *env, jobject object) {
    const auto text = static_cast<jstring>(object);
    const char *characters = text ? env->GetStringUTFChars(text, nullptr) : nullptr;
    if (!characters) {
        return {};
    }
    std::string result(characters);
    env->ReleaseStringUTFChars(text, characters);
    return result;
}

// Keeps an object of Java, which any thread can let go of.
std::shared_ptr<_jobject> keep(JNIEnv *env, jobject object) {
    return {env->NewGlobalRef(object), [](jobject kept) { android::currentJNIEnv()->DeleteGlobalRef(kept); }};
}

// A picture in the memory its decoder wrote, which the engine reads there. The decoder has it back once
// nothing shows it.
class HardwareBufferSource final : public lightmorph::ImageSource {
    public:
    // `shape` is what VideoPlayer.takeImage tells: the size that is seen, the stored one, the quarter turns,
    // the transfer and the data space.
    HardwareBufferSource(JNIEnv *env, jobject image, const std::array<jint, 7> &shape, jobject player)
        : image_(keep(env, image)), player_(keep(env, player)) {
        const auto type = env->GetObjectClass(image);
        const auto buffer = env->CallObjectMethod(
            image, env->GetMethodID(type, "getHardwareBuffer", "()Landroid/hardware/HardwareBuffer;")
        );
        android::clearJNIException(env);
        env->DeleteLocalRef(type);
        frame_.width = static_cast<uint32_t>(shape[0]);
        frame_.height = static_cast<uint32_t>(shape[1]);
        frame_.planes[0].width = static_cast<uint32_t>(shape[2]);
        frame_.planes[0].height = static_cast<uint32_t>(shape[3]);
        frame_.planeCount = 1;
        frame_.turns = static_cast<uint8_t>(shape[4]);
        frame_.transfer = static_cast<lightmorph::VideoTransfer>(shape[5]);
        frame_.dataSpace = shape[6];
        if (buffer) {
            auto *memory = AHardwareBuffer_fromHardwareBuffer(env, buffer);
            AHardwareBuffer_acquire(memory);
            frame_.native = memory;
            const auto bufferType = env->GetObjectClass(buffer);
            env->CallVoidMethod(buffer, env->GetMethodID(bufferType, "close", "()V"));
            env->DeleteLocalRef(bufferType);
            env->DeleteLocalRef(buffer);
        }
    }

    ~HardwareBufferSource() override {
        if (frame_.native) {
            AHardwareBuffer_release(static_cast<AHardwareBuffer *>(frame_.native));
        }
        call(image_.get(), "close");
    }

    HardwareBufferSource(const HardwareBufferSource &) = delete;
    HardwareBufferSource &operator=(const HardwareBufferSource &) = delete;

    lightmorph::Size pixelSize() const override {
        const lightmorph::Size size{static_cast<double>(frame_.width), static_cast<double>(frame_.height)};
        return frame_.turns % 2 ? lightmorph::Size{size.height, size.width} : size;
    }

    bool isOpaque() const override {
        return true;
    }

    const lightmorph::VideoFrame *videoFrame() const override {
        return frame_.native ? &frame_ : nullptr;
    }

    // The processor cannot read this memory: whoever needs it to gets the next pictures through its own.
    bool rasterize(size_t, size_t, lightmorph::Size, std::vector<uint8_t> &) const override {
        call(player_.get(), "copyPictures");
        return false;
    }

    private:
    static void call(jobject object, const char *name) {
        auto *env = android::currentJNIEnv();
        const auto type = env->GetObjectClass(object);
        env->CallVoidMethod(object, env->GetMethodID(type, name, "()V"));
        android::clearJNIException(env);
        env->DeleteLocalRef(type);
    }

    std::shared_ptr<_jobject> image_;
    std::shared_ptr<_jobject> player_;
    lightmorph::VideoFrame frame_;
};

// The one of VideoPlayer.java, which uses the device's. Its functions are called on the main thread.
class AndroidPlayer final : public MediaPlayer {
    public:
    explicit AndroidPlayer(const std::string &source) {
        auto *env = android::currentJNIEnv();
        const auto bridge = android::graphicsBridgeClass();
        if (!env || !bridge) {
            return;
        }
        const jmethodID open = env->GetStaticMethodID(
            bridge, "openVideo", "(Ljava/lang/String;J)Lio/github/niiihuel/morphglass/VideoPlayer;"
        );
        const auto address = env->NewStringUTF(source.c_str());
        const auto player =
            open ? env->CallStaticObjectMethod(bridge, open, address, reinterpret_cast<jlong>(this))
                 : nullptr;
        env->DeleteLocalRef(address);
        android::clearJNIException(env);
        if (!player) {
            return;
        }
        type_ = static_cast<jclass>(env->NewGlobalRef(env->GetObjectClass(player)));
        player_ = env->NewGlobalRef(player);
        const auto state = env->NewDoubleArray(static_cast<jsize>(State{}.size()));
        state_ = static_cast<jdoubleArray>(env->NewGlobalRef(state));
        env->DeleteLocalRef(state);
        env->DeleteLocalRef(player);
        const JNINativeMethod changed{
            "changed", "(J)V", reinterpret_cast<void *>(+[](JNIEnv *, jclass, jlong handle) {
                reinterpret_cast<AndroidPlayer *>(handle)->didChange();
            })
        };
        env->RegisterNatives(type_, &changed, 1);
    }

    ~AndroidPlayer() override {
        if (player_) {
            call("close", "()V");
            auto *env = android::currentJNIEnv();
            env->DeleteGlobalRef(player_);
            env->DeleteGlobalRef(type_);
            env->DeleteGlobalRef(state_);
        }
    }

    std::string error() const override {
        return player_ ? textFrom("error") : "There is no MorphglassHostView yet";
    }

    double duration() const override {
        return state()[0];
    }

    double currentTime() const override {
        return state()[1];
    }

    void seek(double time) override {
        call("seek", "(D)V", time);
    }

    bool isPlaying() const override {
        return state()[4] != 0;
    }

    void play() override {
        call("play", "()V");
    }

    void pause() override {
        call("pause", "()V");
    }

    double speed() const override {
        return speed_;
    }

    void setSpeed(double speed) override {
        if (speed > 0) {
            speed_ = speed;
            updateSound();
        }
    }

    double volume() const override {
        return volume_;
    }

    void setVolume(double volume) override {
        volume_ = std::clamp(volume, 0.0, 1.0);
        updateSound();
    }

    bool isMuted() const override {
        return muted_;
    }

    void setMuted(bool muted) override {
        muted_ = muted;
        updateSound();
    }

    void setRepeating(bool repeating) override {
        call("setRepeating", "(Z)V", jboolean(repeating));
        MediaPlayer::setRepeating(repeating);
    }

    std::shared_ptr<const Image> frame() const override {
        return frame_;
    }

    bool isWaiting() const override {
        return state()[5] != 0;
    }

    void update() override {
        auto *env = android::currentJNIEnv();
        if (!player_) {
            return;
        }
        if (!env->CallBooleanMethod(player_, method("hasPicture", "()Z"))) {
            takeImage(env);
            return;
        }
        const auto now = state();
        const lightmorph::Size size{now[2], now[3]};
        std::vector<uint8_t> pixels(static_cast<size_t>(size.width) * static_cast<size_t>(size.height) * 4);
        if (pixels.empty()) {
            return;
        }
        const auto buffer = env->NewDirectByteBuffer(pixels.data(), static_cast<jlong>(pixels.size()));
        const bool taken =
            env->CallBooleanMethod(player_, method("takePicture", "(Ljava/nio/ByteBuffer;)Z"), buffer);
        env->DeleteLocalRef(buffer);
        android::clearJNIException(env);
        if (taken) {
            frame_ =
                Image::fromSource(std::make_shared<detail::PixelImageSource>(size, std::move(pixels), true));
        }
    }

    std::vector<std::string> subtitles() const override {
        return names(true);
    }

    std::optional<size_t> selectedSubtitles() const override {
        const auto index = selected(true);
        return index < 0 ? std::nullopt : std::optional<size_t>(index);
    }

    void selectSubtitles(std::optional<size_t> index) override {
        if (!index || *index < subtitles().size()) {
            call("select", "(ZI)V", jboolean(true), index ? static_cast<jint>(*index) : -1);
        }
    }

    std::string subtitleText() const override {
        return player_ ? textFrom("subtitle") : "";
    }

    std::vector<std::string> audioTracks() const override {
        return names(false);
    }

    size_t selectedAudioTrack() const override {
        return static_cast<size_t>(std::max(0, selected(false)));
    }

    // Many devices only change it before the video begins.
    void selectAudioTrack(size_t index) override {
        if (index < audioTracks().size()) {
            call("select", "(ZI)V", jboolean(false), static_cast<jint>(index));
        }
    }

    private:
    void takeImage(JNIEnv *env) {
        std::array<jint, 7> shape{};
        const auto told = env->NewIntArray(static_cast<jsize>(shape.size()));
        const jlong seen = displayTime() ? std::llround(*displayTime() * 1e9) : -1;
        const auto image =
            env->CallObjectMethod(player_, method("takeImage", "(J[I)Landroid/media/Image;"), seen, told);
        android::clearJNIException(env);
        if (image) {
            env->GetIntArrayRegion(told, 0, static_cast<jsize>(shape.size()), shape.data());
            frame_ = Image::fromSource(std::make_shared<HardwareBufferSource>(env, image, shape, player_));
            env->DeleteLocalRef(image);
        }
        env->DeleteLocalRef(told);
    }

    // Its duration, time, width and height, and whether it plays and waits.
    using State = std::array<double, 6>;

    jmethodID method(const char *name, const char *signature) const {
        return android::currentJNIEnv()->GetMethodID(type_, name, signature);
    }

    template <typename... Arguments>
    void call(const char *name, const char *signature, Arguments... arguments) const {
        if (player_) {
            auto *env = android::currentJNIEnv();
            env->CallVoidMethod(player_, method(name, signature), arguments...);
            android::clearJNIException(env);
        }
    }

    State state() const {
        State result{};
        if (player_) {
            call("state", "([D)V", state_);
            android::currentJNIEnv()->GetDoubleArrayRegion(state_, 0, jsize(result.size()), result.data());
        }
        return result;
    }

    std::string textFrom(const char *name) const {
        auto *env = android::currentJNIEnv();
        const auto text = env->CallObjectMethod(player_, method(name, "()Ljava/lang/String;"));
        android::clearJNIException(env);
        auto result = textOf(env, text);
        env->DeleteLocalRef(text);
        return result;
    }

    std::vector<std::string> names(bool texts) const {
        std::vector<std::string> result;
        if (!player_) {
            return result;
        }
        auto *env = android::currentJNIEnv();
        const auto all = static_cast<jobjectArray>(
            env->CallObjectMethod(player_, method("names", "(Z)[Ljava/lang/String;"), jboolean(texts))
        );
        android::clearJNIException(env);
        for (jsize index = 0; all && index < env->GetArrayLength(all); ++index) {
            const auto name = env->GetObjectArrayElement(all, index);
            result.push_back(textOf(env, name));
            env->DeleteLocalRef(name);
        }
        env->DeleteLocalRef(all);
        return result;
    }

    int selected(bool texts) const {
        return player_ ? android::currentJNIEnv()->CallIntMethod(
                             player_, method("selected", "(Z)I"), jboolean(texts)
                         )
                       : -1;
    }

    void updateSound() {
        call("setSound", "(DDZ)V", speed_, volume_, jboolean(muted_));
    }

    jobject player_ = nullptr;
    jclass type_ = nullptr;
    jdoubleArray state_ = nullptr;
    std::shared_ptr<const Image> frame_;
    double speed_ = 1;
    double volume_ = 1;
    bool muted_ = false;
};
} // namespace

std::shared_ptr<MediaPlayer> MediaPlayer::open(std::string source) {
    return std::make_shared<AndroidPlayer>(source);
}
} // namespace morphglass
