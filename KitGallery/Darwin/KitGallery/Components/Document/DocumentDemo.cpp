//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Document/DocumentDemo.h"
#include "Morphglass/Controllers/ActivityViewController/ActivityViewController.h"
#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Events/UndoManager/UndoManager.h"
#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/Link/Link.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/NavigationTitleControl/NavigationTitleControl.h"
#include "Morphglass/Views/TextView/TextView.h"

using namespace morphglass;

namespace {
constexpr std::string_view story =
    "The first ascent of Aconcagua was made in 1897 by Matthias Zurbriggen. It is the highest mountain of "
    "the "
    "Americas, and the highest one outside Asia.\n\n"
    "The mountain stands in the province of Mendoza. The normal route goes up its northwest ridge and needs "
    "no "
    "climbing, but the altitude makes the mountain hard: the air of the summit has a third of the oxygen "
    "there is at "
    "the level of the sea.\n\n"
    "Press the title to rename this note, or find a word of it such as \"mountain\".";

class DocumentDemo final : public ViewController {
    public:
    void install() {
        const auto weak = std::weak_ptr(std::static_pointer_cast<DocumentDemo>(shared_from_this()));
        const auto perform = [weak](auto action) {
            return [weak, action](auto &&...) {
                if (const auto self = weak.lock()) {
                    action(*self);
                }
            };
        };
        const auto command = [&](std::string title, const char *symbol, KeyCommand keys, auto action) {
            auto element =
                morphglass::Action::create(std::move(title), Image::systemNamed(symbol), {}, perform(action));
            element->setKeyCommand(std::move(keys));
            return element;
        };
        title_ = NavigationTitleControl::create(
            "Aconcagua",
            Menu::create({morphglass::Action::create(
                "Share", Image::systemNamed("square.and.arrow.up"), {}, perform([](DocumentDemo &self) {
                    self.share();
                })
            )}),
            [weak](const std::string &title) {
                if (const auto self = weak.lock()) {
                    self->setTitle(title);
                }
            }
        );
        navigationItem()->setTitleView(title_);
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
        undo_ = std::make_shared<BarButtonItem>("Undo", perform([](DocumentDemo &self) {
                                                    self.history()->undo();
                                                }));
        undo_->setImage(Image::systemNamed("arrow.uturn.backward"));
        redo_ = std::make_shared<BarButtonItem>("Redo", perform([](DocumentDemo &self) {
                                                    self.history()->redo();
                                                }));
        redo_->setImage(Image::systemNamed("arrow.uturn.forward"));
        more_ = std::make_shared<BarButtonItem>("", nullptr);
        more_->setImage(Image::systemNamed("ellipsis"));
        more_->setMenu(
            Menu::create({
                command(
                    "Find", "magnifyingglass", {.input = "f"}, [](DocumentDemo &self) { self.find(false); }
                ),
                command(
                    "Find and Replace",
                    "text.alignleft",
                    {.input = "f", .modifiers = KeyCommand::Primary | Option},
                    [](DocumentDemo &self) { self.find(true); }
                ),
                command(
                    "Rename",
                    "pencil",
                    {.input = "r"},
                    [](DocumentDemo &self) { self.title_->beginRenaming(); }
                ),
                command("Share", "square.and.arrow.up", {.input = "s"}, [](DocumentDemo &self) {
                    self.share();
                }),
            })
        );
        // In a narrow window an ellipsis stands for the first two.
        navigationItem()->setTrailingItemGroups(
            {std::make_shared<BarButtonItemGroup>(std::vector{undo_, redo_}),
             std::make_shared<BarButtonItemGroup>(std::vector{more_})}
        );
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemBackground());
        text_ = std::make_shared<TextView>();
        text_->setFont(Font::systemFont(17));
        text_->setText(story);
        text_->setTextContainerInset({16, 16, 16, 16});
        text_->setFindInteractionEnabled(true);
        view()->addSubview(text_);
        help_ = HelpLink::create("https://en.wikipedia.org/wiki/Aconcagua");
        view()->addSubview(help_);
        history()->setChangeHandler(
            [weak = std::weak_ptr(std::static_pointer_cast<DocumentDemo>(shared_from_this()))] {
                if (const auto self = weak.lock()) {
                    self->showHistory();
                }
            }
        );
        showHistory();
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto size = view()->bounds().size;
        const auto area = view()->safeAreaInsets();
        text_->setFrame(
            {area.left, area.top, size.width - area.left - area.right, size.height - area.top - area.bottom}
        );
        const auto help = help_->sizeThatFits(size);
        help_->setFrame(
            {size.width - area.right - help.width - 16,
             size.height - area.bottom - help.height - 128,
             help.width,
             help.height}
        );
    }

    private:
    std::shared_ptr<UndoManager> history() const {
        return text_->undoManager();
    }

    void showHistory() {
        undo_->setEnabled(history()->canUndo());
        redo_->setEnabled(history()->canRedo());
    }

    void find(bool replacing) {
        text_->findInteraction()->presentFindNavigator(replacing);
    }

    void share() {
        ActivityViewController::presentFromView(
            std::make_shared<ActivityViewController>(
                std::vector<SharedItem>{
                    {.text = title_->title(), .url = "https://en.wikipedia.org/wiki/Aconcagua"}
                },
                std::vector<Activity>{
                    {.identifier = "notes",
                     .title = "Notes",
                     .image = Image::systemNamed("square.and.pencil"),
                     .category = Activity::Category::Share,
                     .color = Color::systemYellow()},
                    {.identifier = "messages",
                     .title = "Messages",
                     .image = Image::systemNamed("bubble.left"),
                     .category = Activity::Category::Share,
                     .color = Color::systemGreen()},
                    {.identifier = "books",
                     .title = "Books",
                     .image = Image::systemNamed("book"),
                     .category = Activity::Category::Share,
                     .color = Color::systemOrange()},
                    {.identifier = "print", .title = "Print", .image = Image::systemNamed("printer")},
                    {.identifier = "save", .title = "Save to Files", .image = Image::systemNamed("folder")}
                }
            ),
            *title_
        );
    }

    std::shared_ptr<NavigationTitleControl> title_;
    std::shared_ptr<BarButtonItem> undo_;
    std::shared_ptr<BarButtonItem> redo_;
    std::shared_ptr<BarButtonItem> more_;
    std::shared_ptr<TextView> text_;
    std::shared_ptr<HelpLink> help_;
};
} // namespace

std::shared_ptr<ViewController> makeDocumentDemo() {
    auto demo = std::make_shared<DocumentDemo>();
    demo->install();
    return demo;
}
