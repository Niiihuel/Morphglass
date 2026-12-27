//
//  Created by ktiays on 2026/12/5.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ContextMenu/ContextMenuDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/ContextMenuConfiguration/ContextMenuConfiguration.h"
#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"

using namespace morphglass;

namespace {
constexpr auto section = MenuOptions::DisplayInline;

std::shared_ptr<Action> makeAction(const char *title, const char *symbol, Action::Handler handler = {}) {
    return Action::create(title, Image::systemNamed(symbol), {}, std::move(handler));
}

std::shared_ptr<Action> makeDelete() {
    auto action = makeAction("Delete", "trash");
    action->setAttributes(MenuElementAttributes::Destructive);
    return action;
}

std::shared_ptr<ImageView> makeSymbol(const char *name, double pointSize, Color color) {
    auto view = std::make_shared<ImageView>(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(pointSize))
    );
    view->setContentGravity(lightmorph::ContentGravity::Center);
    view->setTintColor(std::move(color));
    return view;
}

// Something with a menu of its own, and with what was chosen in it.
class Subject : public View, public ContextMenuInteractionDelegate {
    public:
    std::shared_ptr<ContextMenuConfiguration>
    configurationForMenuAtLocation(ContextMenuInteraction &, lightmorph::Point) override {
        const auto weak = std::weak_ptr(std::static_pointer_cast<Subject>(shared_from_this()));
        return ContextMenuConfiguration::create("subject", preview(), [weak](const auto &) {
            const auto self = weak.lock();
            return self ? self->menu(weak) : nullptr;
        });
    }

    virtual void install() {
        addInteraction(
            std::make_shared<ContextMenuInteraction>(std::static_pointer_cast<Subject>(shared_from_this()))
        );
    }

    protected:
    virtual std::shared_ptr<Menu> menu(std::weak_ptr<Subject> self) = 0;

    virtual ContextMenuConfiguration::PreviewProvider preview() {
        return {};
    }

    // The choice of the last menu, whose changes show in the subject.
    void choose(std::string choice) {
        chosen_ = std::move(choice);
        View::animate(0.25, [this] { showChoice(); });
    }

    virtual void showChoice() {}

    std::shared_ptr<Action> choice(std::weak_ptr<Subject> self, const char *title, const char *symbol) {
        auto action = makeAction(title, symbol, [self, title](Action &) {
            if (const auto subject = self.lock()) {
                subject->choose(subject->chosen_ == title ? "" : title);
            }
        });
        action->setState(chosen_ == title ? MenuElementState::On : MenuElementState::Off);
        return action;
    }

    std::string chosen_;
};

class Photograph final : public Subject {
    public:
    void install() override {
        Subject::install();
        picture_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
        addSubview(picture_);
        heart_ = makeSymbol("heart.fill", 22, Color::white());
        heart_->setAlpha(0);
        addSubview(heart_);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer()->setCornerRadius(28);
        setClipsToBounds(true);
    }

    protected:
    std::shared_ptr<Menu> menu(std::weak_ptr<Subject> self) override {
        return Menu::create(
            {choice(self, "Favorite", "heart"),
             makeAction("Copy", "doc.on.doc"),
             makeAction("Share", "square.and.arrow.up"),
             Menu::create({}, nullptr, {}, section, {makeDelete()})}
        );
    }

    ContextMenuConfiguration::PreviewProvider preview() override {
        return []() -> std::shared_ptr<View> {
            auto large = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Mountains);
            large->setBounds({0, 0, 330, 230});
            return large;
        };
    }

    void showChoice() override {
        heart_->setAlpha(chosen_.empty() ? 0 : 1);
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        picture_->setFrame(bounds());
        heart_->setFrame({12, bounds().size.height - 48, 36, 36});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> picture_;
    std::shared_ptr<ImageView> heart_;
};

class Message final : public Subject {
    public:
    void install() override {
        Subject::install();
        setBackgroundColor(Color::systemBlue());
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer()->setCornerRadius(24);
        text_ = std::make_shared<Label>();
        text_->setText("See you at the harbor?");
        text_->setFont(Font::systemFont(19));
        text_->setTextColor(Color::white());
        text_->setTextAlignment(TextAlignment::Center);
        addSubview(text_);
        reaction_ = makeSymbol("heart.fill", 15, Color::systemPink());
        reaction_->setBackgroundColor(Color::tertiarySystemBackground());
        reaction_->layer()->setCornerRadius(16);
        reaction_->setAlpha(0);
        addSubview(reaction_);
    }

    protected:
    std::shared_ptr<Menu> menu(std::weak_ptr<Subject> self) override {
        return Menu::create(
            {Menu::create(
                 {},
                 nullptr,
                 {},
                 section | MenuOptions::DisplayAsPalette | MenuOptions::SingleSelection,
                 {choice(self, "Heart", "heart.fill"),
                  choice(self, "Star", "star.fill"),
                  choice(self, "Bookmark", "bookmark.fill"),
                  choice(self, "Flag", "flag.fill")}
             ),
             makeAction("Reply", "arrowshape.turn.up.left"),
             makeAction("Copy", "doc.on.doc"),
             makeAction("Pin", "pin")}
        );
    }

    void showChoice() override {
        if (!chosen_.empty()) {
            std::string symbol = chosen_ + ".fill";
            symbol[0] = char(symbol[0] - 'A' + 'a');
            reaction_->setImage(Image::systemNamed(symbol, ImageSymbolConfiguration::withPointSize(15)));
        }
        reaction_->setAlpha(chosen_.empty() ? 0 : 1);
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        text_->setFrame(bounds());
        reaction_->setFrame({bounds().size.width - 20, -14, 32, 32});
    }

    private:
    std::shared_ptr<Label> text_;
    std::shared_ptr<ImageView> reaction_;
};

class Folder final : public Subject {
    public:
    void install() override {
        Subject::install();
        chosen_ = "Name";
        icon_ = makeSymbol("folder.fill", 84, Color::systemBlue());
        addSubview(icon_);
        name_ = std::make_shared<Label>();
        name_->setText("Harbor");
        name_->setFont(Font::systemFont(17, FontWeight::Medium));
        name_->setTextAlignment(TextAlignment::Center);
        addSubview(name_);
    }

    protected:
    std::shared_ptr<Menu> menu(std::weak_ptr<Subject> self) override {
        return Menu::create(
            {makeAction("Open", "folder"),
             Menu::create(
                 "Sort By",
                 Image::systemNamed("arrow.up.arrow.down"),
                 {},
                 MenuOptions::SingleSelection,
                 {choice(self, "Name", "textformat"),
                  choice(self, "Date", "calendar"),
                  choice(self, "Tag", "tag")}
             ),
             Menu::create(
                 "Move To",
                 Image::systemNamed("folder.badge.plus"),
                 {},
                 MenuOptions::None,
                 {makeAction("Favorites", "star"), makeAction("Archive", "archivebox")}
             ),
             Menu::create({}, nullptr, {}, section, {makeDelete()})}
        );
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        icon_->setFrame({0, 0, size.width, size.height - 32});
        name_->setFrame({0, size.height - 28, size.width, 24});
    }

    private:
    std::shared_ptr<ImageView> icon_;
    std::shared_ptr<Label> name_;
};

template <typename Kind> GalleryStagePane makePane(const char *title, lightmorph::Size size) {
    const auto subject = std::make_shared<Kind>();
    subject->install();
    return {
        .title = title,
        .content = subject,
        .size = size,
        .caption = makeStageCaption("Press and hold, or right-click")
    };
}
} // namespace

std::shared_ptr<ViewController> makeContextMenuDemo() {
    return makeGalleryStage(
        {makePane<Photograph>("Photo", {300, 200}),
         makePane<Message>("Message", {250, 52}),
         makePane<Folder>("Folder", {150, 136})}
    );
}
