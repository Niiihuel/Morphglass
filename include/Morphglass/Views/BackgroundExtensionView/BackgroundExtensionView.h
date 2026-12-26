//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>

namespace morphglass {
// A view that goes on under a sidebar, an inspector or a bar, where its content would be covered: the content
// stays within the safe area, and mirrored and blurred copies of its edges fill what is around it.
class BackgroundExtensionView final : public View {
    public:
    static std::shared_ptr<BackgroundExtensionView>
    create(const std::shared_ptr<View> &contentView = nullptr);

    BackgroundExtensionView();

    ~BackgroundExtensionView() override;

    // A subview of this one.
    std::shared_ptr<View> contentView() const {
        return contentView_;
    }

    void setContentView(const std::shared_ptr<View> &view);

    // Whether the content gets the frame of the safe area. Otherwise it is where it is put.
    bool automaticallyPlacesContentView() const {
        return automaticallyPlacesContentView_;
    }

    void setAutomaticallyPlacesContentView(bool places);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void safeAreaInsetsDidChange() override;

    private:
    class Extension;

    // The extension goes with the content, frame by frame while it animates.
    void followContent();

    void placeExtension();

    std::shared_ptr<View> contentView_;
    std::shared_ptr<Extension> extension_;
    std::shared_ptr<lightmorph::Layer> followed_;
    bool automaticallyPlacesContentView_ = true;
};
} // namespace morphglass
