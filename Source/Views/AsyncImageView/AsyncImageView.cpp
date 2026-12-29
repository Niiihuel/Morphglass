//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/AsyncImageView/AsyncImageView.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Images/Internal/ImageFile.h"
#include "Morphglass/Views/ImageView/ImageView.h"

namespace morphglass {
namespace {
constexpr double fadeDuration = 0.25;

AsyncImageView::Loader &sharedLoader() {
    static AsyncImageView::Loader loader;
    return loader;
}

std::string filePath(const std::string &url) {
    constexpr std::string_view scheme = "file://";
    return url.starts_with(scheme) ? url.substr(scheme.size()) : url;
}
} // namespace

void AsyncImageView::setLoader(Loader loader) {
    sharedLoader() = std::move(loader);
}

std::shared_ptr<AsyncImageView> AsyncImageView::create(std::string url) {
    auto view = std::make_shared<AsyncImageView>();
    view->install();
    view->setURL(std::move(url));
    return view;
}

void AsyncImageView::install() {
    setClipsToBounds(true);
    auto placeholder = std::make_shared<View>();
    placeholder->setBackgroundColor(Color::secondarySystemFill());
    setPlaceholder(placeholder);
    image_ = std::make_shared<ImageView>();
    image_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
    image_->setAlpha(0);
    addSubview(image_);
}

void AsyncImageView::setURL(std::string url) {
    if (url == url_) {
        return;
    }
    url_ = std::move(url);
    reload();
}

void AsyncImageView::reload() {
    const unsigned request = ++request_;
    file_.reset();
    if (phase_ != AsyncImagePhase::Empty) {
        phase_ = AsyncImagePhase::Empty;
        update(false);
    }
    if (url_.empty()) {
        return;
    }
    const auto &loader = sharedLoader();
    starting_ = true;
    if (!loader) {
        file_ = detail::ImageFile::read(filePath(url_));
        finishFile();
        starting_ = false;
        if (file_) {
            setNeedsAnimationUpdate();
        }
        return;
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<AsyncImageView>(shared_from_this()));
    const Completion completion = [weak, request](std::shared_ptr<const Image> image) {
        if (const auto self = weak.lock(); self && self->request_ == request) {
            self->finish(std::move(image));
        }
    };
    loader(url_, completion);
    starting_ = false;
}

void AsyncImageView::finishFile() {
    if (file_ && file_->isDone) {
        finish(std::exchange(file_, nullptr)->image);
    }
}

bool AsyncImageView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    finishFile();
    return pending || file_;
}

void AsyncImageView::finish(std::shared_ptr<const Image> image) {
    phase_ = image ? AsyncImagePhase::Success : AsyncImagePhase::Failure;
    image_->setImage(std::move(image));
    invalidateIntrinsicContentSize();
    // One that was at hand shows at once: a list that reloads would flicker otherwise.
    update(window() != nullptr && !starting_);
}

void AsyncImageView::update(bool animated) {
    const auto change = [this] {
        const bool failed = phase_ == AsyncImagePhase::Failure && failure_;
        image_->setAlpha(phase_ == AsyncImagePhase::Success ? 1 : 0);
        placeholder_->setAlpha(phase_ == AsyncImagePhase::Success || failed ? 0 : 1);
        if (failure_) {
            failure_->setAlpha(failed ? 1 : 0);
            failure_->setUserInteractionEnabled(failed);
        }
    };
    if (animated) {
        View::animate(fadeDuration, change);
    } else {
        View::performWithoutAnimation(change);
    }
    if (phaseChanged_) {
        phaseChanged_(*this);
    }
}

void AsyncImageView::setPlaceholder(std::shared_ptr<View> placeholder) {
    if (placeholder_) {
        placeholder_->removeFromSuperview();
    }
    placeholder_ = placeholder ? std::move(placeholder) : std::make_shared<View>();
    placeholder_->setAlpha(phase_ == AsyncImagePhase::Success ? 0 : 1);
    insertSubview(placeholder_, 0);
    setNeedsLayout();
}

void AsyncImageView::setFailureView(std::shared_ptr<View> view) {
    if (failure_) {
        failure_->removeFromSuperview();
    }
    failure_ = std::move(view);
    if (failure_) {
        addSubview(failure_);
    }
    update(false);
    setNeedsLayout();
}

lightmorph::Size AsyncImageView::sizeThatFits(lightmorph::Size size) const {
    return phase_ == AsyncImagePhase::Success ? image_->sizeThatFits(size) : placeholder_->sizeThatFits(size);
}

void AsyncImageView::layoutSubviews() {
    View::layoutSubviews();
    // The view lays itself out during its own animations, so it goes by where they end.
    const auto size = detail::ViewAnimationState::finalBounds(*this).size;
    for (const auto &view : subviews()) {
        view->setFrame({0, 0, size.width, size.height});
    }
}
} // namespace morphglass
