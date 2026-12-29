//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>

namespace morphglass {
class ImageView;

namespace detail {
struct ImageFile;
}

enum class AsyncImagePhase {
    // Loading, or without an address.
    Empty,
    Success,
    Failure
};

// Loads an image and shows a placeholder in the meantime. The library reads files, on another thread, and
// shows them once the view is in a window; an application that shows images from the network sets how they
// are fetched. Every subview is as large as it, also one that the application adds: what goes over a corner
// of the picture belongs beside this view, not in it.
class AsyncImageView : public View {
    public:
    // Null when it failed.
    using Completion = std::function<void(std::shared_ptr<const Image>)>;
    // Fetches the image at the address, and calls back on the thread of the interface.
    using Loader = std::function<void(const std::string &url, Completion completion)>;

    // How every view loads its image. An empty one goes back to reading files.
    static void setLoader(Loader loader);

    static std::shared_ptr<AsyncImageView> create(std::string url = {});

    const std::string &url() const {
        return url_;
    }

    void setURL(std::string url);

    // Loads the image again, such as after a failure.
    void reload();

    AsyncImagePhase phase() const {
        return phase_;
    }

    void setPhaseChanged(std::function<void(AsyncImageView &)> handler) {
        phaseChanged_ = std::move(handler);
    }

    const std::shared_ptr<ImageView> &imageView() const {
        return image_;
    }

    // A gray fill unless one is set.
    void setPlaceholder(std::shared_ptr<View> placeholder);

    // The placeholder also shows after a failure unless there is a view for it.
    void setFailureView(std::shared_ptr<View> view);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    bool advanceAnimations(double timestamp) override;

    private:
    void install();

    void finish(std::shared_ptr<const Image> image);

    void finishFile();

    void update(bool animated);

    std::string url_;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<View> placeholder_;
    std::shared_ptr<View> failure_;
    std::function<void(AsyncImageView &)> phaseChanged_;
    AsyncImagePhase phase_ = AsyncImagePhase::Empty;
    // The one that is being read, without a loader.
    std::shared_ptr<const detail::ImageFile> file_;
    // Tells an answer that came late from the one it waits for.
    unsigned request_ = 0;
    // While the loader is asked, which answers at once if it has the image.
    bool starting_ = false;
};
} // namespace morphglass
