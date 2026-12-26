//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include "Path/Path.h"
#include "Scene/BlurFilter.h"
#include "Scene/PortalLayer.h"
#include "Scene/ShapeLayer.h"
#include <algorithm>
#include <array>

namespace morphglass {
namespace {
constexpr double blurRadius = 10;

// Shows another view, whose layer is drawn only once.
class Copy final : public View {
    public:
    Copy() {
        setClipsToBounds(true);
        layer()->addSublayer(portal_);
    }

    void setSource(const std::shared_ptr<View> &view) {
        portal_->setSourceLayer(view ? view->outermostLayer() : nullptr);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        portal_->setBounds({0, 0, size.width, size.height});
        portal_->setPosition({size.width / 2, size.height / 2});
    }

    private:
    std::shared_ptr<lightmorph::PortalLayer> portal_ = std::make_shared<lightmorph::PortalLayer>();
};
} // namespace

// The content among eight mirror images of it, all blurred as one.
class BackgroundExtensionView::Extension final : public View {
    public:
    Extension() {
        setUserInteractionEnabled(false);
        setClipsToBounds(true);
        blur_->setRadius(blurRadius);
        blur_->setHardEdges(true);
        layer()->setFilters({blur_});
        around_->setFillRule(lightmorph::path::FillRule::EvenOdd);
        layer()->setMask(around_);
    }

    void install() {
        for (size_t index = 0; index < copies_.size(); ++index) {
            copies_[index] = std::make_shared<Copy>();
            // The neighbours of a mirror image are not.
            copies_[index]->setTransform(
                lightmorph::Transform3D::scale(index % 3 == 1 ? 1 : -1, index / 3 == 1 ? 1 : -1)
            );
            addSubview(copies_[index]);
        }
    }

    void setSource(const std::shared_ptr<View> &view) {
        for (const auto &copy : copies_) {
            copy->setSource(view);
        }
    }

    void place(lightmorph::Rect content) {
        const auto size = bounds().size;
        // All but the content.
        auto around = lightmorph::Path::rectangle({0, 0, size.width, size.height});
        around.appendPath(lightmorph::Path::rectangle(content));
        around_->setBounds({0, 0, size.width, size.height});
        around_->setPosition({size.width / 2, size.height / 2});
        around_->setPath(around.data());
        const std::array<bool, 3> columns{
            content.origin.x > 0, true, content.origin.x + content.size.width < size.width
        };
        const std::array<bool, 3> rows{
            content.origin.y > 0, true, content.origin.y + content.size.height < size.height
        };
        for (size_t index = 0; index < copies_.size(); ++index) {
            const auto column = index % 3;
            const auto row = index / 3;
            const auto &copy = copies_[index];
            copy->setBounds({0, 0, content.size.width, content.size.height});
            copy->setCenter(
                {content.origin.x + content.size.width * (static_cast<double>(column) - 0.5),
                 content.origin.y + content.size.height * (static_cast<double>(row) - 0.5)}
            );
            copy->setHidden(!columns.at(column) || !rows.at(row));
        }
    }

    private:
    std::array<std::shared_ptr<Copy>, 9> copies_;
    std::shared_ptr<lightmorph::BlurFilter> blur_ = std::make_shared<lightmorph::BlurFilter>();
    std::shared_ptr<lightmorph::ShapeLayer> around_ = std::make_shared<lightmorph::ShapeLayer>();
};

BackgroundExtensionView::BackgroundExtensionView() = default;

BackgroundExtensionView::~BackgroundExtensionView() {
    if (followed_) {
        followed_->removeChangeObserver(this);
    }
}

std::shared_ptr<BackgroundExtensionView>
BackgroundExtensionView::create(const std::shared_ptr<View> &contentView) {
    auto view = std::make_shared<BackgroundExtensionView>();
    view->setClipsToBounds(true);
    view->extension_ = std::make_shared<Extension>();
    view->extension_->install();
    view->addSubview(view->extension_);
    view->setContentView(contentView);
    return view;
}

void BackgroundExtensionView::setContentView(const std::shared_ptr<View> &view) {
    if (view == contentView_) {
        return;
    }
    if (contentView_ && contentView_->superview().get() == this) {
        contentView_->removeFromSuperview();
    }
    contentView_ = view;
    if (view) {
        // A portal draws nothing of a layer that is drawn after it.
        insertSubview(view, 0);
    }
    followContent();
    setNeedsLayout();
}

void BackgroundExtensionView::followContent() {
    // A view changes its outermost layer when it takes a material.
    const auto layer = contentView_ ? contentView_->outermostLayer() : nullptr;
    if (layer == followed_) {
        return;
    }
    if (followed_) {
        followed_->removeChangeObserver(this);
    }
    followed_ = layer;
    if (layer) {
        layer->addChangeObserver(this, [this](lightmorph::LayerChange change) {
            if (change == lightmorph::LayerChange::Layout) {
                placeExtension();
            }
        });
    }
    extension_->setSource(contentView_);
}

void BackgroundExtensionView::setAutomaticallyPlacesContentView(bool places) {
    automaticallyPlacesContentView_ = places;
    setNeedsLayout();
}

lightmorph::Size BackgroundExtensionView::sizeThatFits(lightmorph::Size size) const {
    return contentView_ ? contentView_->sizeThatFits(size) : lightmorph::Size{};
}

void BackgroundExtensionView::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

void BackgroundExtensionView::layoutSubviews() {
    View::layoutSubviews();
    followContent();
    if (contentView_ && automaticallyPlacesContentView_) {
        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        contentView_->setFrame(
            {safe.left,
             safe.top,
             std::max(0.0, size.width - safe.left - safe.right),
             std::max(0.0, size.height - safe.top - safe.bottom)}
        );
    }
    placeExtension();
}

void BackgroundExtensionView::placeExtension() {
    if (!contentView_) {
        extension_->setHidden(true);
        return;
    }
    const auto size = bounds().size;
    const auto content = contentView_->bounds().size;
    const auto center = contentView_->center();
    const lightmorph::Rect frame{
        center.x - content.width / 2, center.y - content.height / 2, content.width, content.height
    };
    const bool fills = frame.origin.x <= 0 && frame.origin.y <= 0 &&
                       frame.origin.x + frame.size.width >= size.width &&
                       frame.origin.y + frame.size.height >= size.height;
    View::performWithoutAnimation([&] {
        // Nothing is drawn, nor blurred, while there is nothing to extend.
        extension_->setHidden(fills || content.width <= 0 || content.height <= 0);
        extension_->setFrame({0, 0, size.width, size.height});
        extension_->place(frame);
    });
}
} // namespace morphglass
