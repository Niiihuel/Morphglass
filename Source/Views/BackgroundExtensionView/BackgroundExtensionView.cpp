//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include "Scene/BlurFilter.h"
#include "Scene/PortalLayer.h"
#include <algorithm>
#include <array>

namespace uiui {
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
    std::shared_ptr<ipr::PortalLayer> portal_ = std::make_shared<ipr::PortalLayer>();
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
    }

    void install() {
        for (size_t index = 0; index < copies_.size(); ++index) {
            copies_[index] = std::make_shared<Copy>();
            // The neighbours of a mirror image are not.
            copies_[index]->setTransform(
                ipr::Transform3D::scale(index % 3 == 1 ? 1 : -1, index / 3 == 1 ? 1 : -1)
            );
            addSubview(copies_[index]);
        }
    }

    void setSource(const std::shared_ptr<View> &view) {
        for (const auto &copy : copies_) {
            copy->setSource(view);
        }
    }

    void place(ipr::Rect content) {
        const auto size = bounds().size;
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
    std::shared_ptr<ipr::BlurFilter> blur_ = std::make_shared<ipr::BlurFilter>();
};

BackgroundExtensionView::BackgroundExtensionView() = default;

BackgroundExtensionView::~BackgroundExtensionView() = default;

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
        addSubview(view);
    }
    extension_->setSource(view);
    setNeedsLayout();
}

void BackgroundExtensionView::setAutomaticallyPlacesContentView(bool places) {
    automaticallyPlacesContentView_ = places;
    setNeedsLayout();
}

ipr::Size BackgroundExtensionView::sizeThatFits(ipr::Size size) const {
    return contentView_ ? contentView_->sizeThatFits(size) : ipr::Size{};
}

void BackgroundExtensionView::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

void BackgroundExtensionView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    extension_->setFrame({0, 0, size.width, size.height});
    if (!contentView_) {
        return;
    }
    if (automaticallyPlacesContentView_) {
        const auto safe = safeAreaInsets();
        contentView_->setFrame(
            {safe.left,
             safe.top,
             std::max(0.0, size.width - safe.left - safe.right),
             std::max(0.0, size.height - safe.top - safe.bottom)}
        );
    }
    const auto content = contentView_->bounds().size;
    const auto center = contentView_->center();
    const ipr::Rect frame{
        center.x - content.width / 2, center.y - content.height / 2, content.width, content.height
    };
    const bool fills = frame.origin.x <= 0 && frame.origin.y <= 0 &&
                       frame.origin.x + frame.size.width >= size.width &&
                       frame.origin.y + frame.size.height >= size.height;
    // Nothing is drawn, nor blurred, while there is nothing to extend.
    extension_->setHidden(fills || content.width <= 0 || content.height <= 0);
    extension_->place(frame);
}
} // namespace uiui
