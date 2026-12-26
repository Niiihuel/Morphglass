//
//  Created by ktiays on 2026/11/14.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/UpdateLink/UpdateLink.h"
#include "Morphglass/Views/View/View.h"
#include "Scene/EncodedContent.h"
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>

namespace morphglass {

// A view whose content client code draws directly with the renderer's GPU API. The view's layer
// shows a `lightmorph::EncodedContent`: each frame Lightmorph runs the encoder registered under `encoder()` for
// the renderer's device (e.g. `lightmorph::metal::registerContentEncoder` with the native host's `device`,
// or `lightmorph::webgpu::registerContentEncoder` with `CanvasHost::device()`) in its own render pass, then
// composites the result like any layer content so opacity, clips, masks, filters, and mesh
// transforms apply to it.
//
// The encoder draws from the parameter block alone (`setParameters`): the block is the content's only
// per-frame input, and a renderer on its own thread reads the block a commit took. A new block redraws the
// view. The update handler is the view's display link: while the view is in a window and not paused, it is
// called on the UI thread once per display update of the window's scene (`WindowScene::createUpdateLink`),
// and it typically advances the client's state and sets the next block.
class EncodedContentView : public View {
    public:
    using UpdateHandler = std::function<void(EncodedContentView &view, const UpdateInfo &info)>;

    explicit EncodedContentView(std::string encoder);

    ~EncodedContentView() override;

    // The identifier of the encoder that draws the view's content.
    const std::string &encoder() const {
        return content_->encoder();
    }

    // The content the view's layer shows.
    const std::shared_ptr<lightmorph::EncodedContent> &content() const {
        return content_;
    }

    // Pixel format of the backing drawable: BGRA8Unorm (the default), RGB10A2Unorm, RG16Float
    // (luminance and alpha), or RGBA16Float. Returns false without changing state for unsupported formats.
    lightmorph::PixelFormat pixelFormat() const {
        return content_->pixelFormat();
    }

    bool setPixelFormat(lightmorph::PixelFormat format) {
        return content_->setPixelFormat(format);
    }

    // Whether every pixel is drawn opaque. Default false. RGB10A2Unorm content is always opaque.
    bool isContentOpaque() const {
        return content_->alpha() == lightmorph::EncodedContentAlpha::Opaque;
    }

    void setContentOpaque(bool opaque) {
        content_->setAlpha(
            opaque ? lightmorph::EncodedContentAlpha::Opaque : lightmorph::EncodedContentAlpha::Premultiplied
        );
    }

    // Explicit backing drawable size in pixels, or std::nullopt (the default) for the bounds at display scale.
    // An explicit size is shown at the display's scale where the content gravity places it by size; under
    // the default gravity it is stretched over the bounds. False, and nothing changes, for a side outside
    // [1, 16384].
    std::optional<lightmorph::Size> drawableSize() const {
        return content_->pixelSize();
    }

    bool setDrawableSize(std::optional<lightmorph::Size> size) {
        return content_->setPixelSize(size);
    }

    // Replaces the parameter block the next frame draws with.
    void setParameters(const void *bytes, size_t size) {
        content_->setParameters(bytes, size);
    }

    template <typename Value>
        requires std::is_trivially_copyable_v<Value>
    void setParameters(const Value &value) {
        setParameters(&value, sizeof(Value));
    }

    // Called once per display update while the view is in a window and not paused; empty by default.
    void setUpdateHandler(UpdateHandler handler);

    // Pauses or resumes the per-frame update handler. Default false.
    bool isPaused() const {
        return paused_;
    }

    void setPaused(bool paused);

    // Whether the view's display link is attached: a handler, a window and not paused.
    bool hasUpdateLink() const {
        return updateLink_ != nullptr;
    }

    protected:
    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    // Attaches the display link to the window's scene, or drops it.
    void updateUpdateLink();

    std::shared_ptr<lightmorph::EncodedContent> content_;
    UpdateHandler updateHandler_;
    std::shared_ptr<UpdateLink> updateLink_;
    std::weak_ptr<WindowScene> linkedScene_;
    bool paused_ = false;
};

} // namespace morphglass
