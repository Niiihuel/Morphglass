//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <functional>
#include <memory>
#include <string>

namespace morphglass {
class ImageView;
class Menu;

// The title of a document, as the title view of a navigation item: pressing it opens a menu, and it is
// renamed in its place.
class NavigationTitleControl final : public View {
    public:
    using RenameHandler = std::function<void(const std::string &title)>;

    // The menu may be null. With a handler, which gets each new title, it ends with "Rename".
    static std::shared_ptr<NavigationTitleControl>
    create(std::string title, std::shared_ptr<Menu> menu, RenameHandler rename = {});

    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    // Return and leaving the field keep the new title, and Escape the old one. An empty title is not kept.
    void beginRenaming();

    bool isRenaming() const {
        return renaming_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    bool handleKeyEvent(const KeyEvent &event) override;

    protected:
    void layoutSubviews() override;

    private:
    NavigationTitleControl() = default;

    void install(std::shared_ptr<Menu> menu);

    void endRenaming(bool keeps);

    void sizeDidChange();

    std::string title_;
    RenameHandler rename_;
    bool renaming_ = false;
    bool hasMenu_ = false;
    std::shared_ptr<Button> button_;
    std::shared_ptr<View> indicator_;
    std::shared_ptr<ImageView> chevron_;
    std::shared_ptr<TextField> field_;
};

// Starts the renaming of a title.
class RenameButton : public Button {
    public:
    static std::shared_ptr<RenameButton> create(const std::shared_ptr<NavigationTitleControl> &title);

    RenameButton() : Button(ButtonType::System) {}
};
} // namespace morphglass
