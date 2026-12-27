//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Views/TextField/TextField.h"

namespace {
using namespace morphglass;
using namespace morphglass::testing;

void sheet() {
    ComponentScene f;
    auto sheet = AlertController::create("Photo", "Options", AlertController::Style::ActionSheet);
    int cancelled = 0;
    int deleted = 0;
    sheet->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel, [&](auto &) {
        require(!f.root->presentedViewController(), "Cancel runs after dismissal");
        ++cancelled;
    }));
    sheet->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive, [&](auto &) {
        ++deleted;
    }));
    bool rejected = false;
    try {
        sheet->addTextField();
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    require(rejected, "A sheet rejects a text field");
    f.root->present(sheet, true);
    f.advance(0.6);
    const auto card = sheet->view();
    const double bottom = card->center().y + card->bounds().size.height / 2;
    require(
        near(card->center().y, f.root->view()->bounds().size.height / 2, 1), "Without a source it is an alert"
    );
    require(near(card->bounds().size.width, 320), "As wide as an alert");
    f.tap({20, 20});
    require(cancelled == 0, "The dismissal must finish first");
    f.advance(0.6);
    require(cancelled == 1 && deleted == 0, "An outside tap cancels the sheet once");
    f.root->present(sheet, false);
    f.advance();
    f.tap({200, bottom - 40});
    f.advance(0.6);
    require(cancelled == 2 && deleted == 0, "Cancel stays below the other actions");
    f.root->present(sheet, false);
    f.advance();
    f.tap({200, bottom - 40 - 56});
    f.advance(0.6);
    require(cancelled == 2 && deleted == 1, "The first action is selectable after re-presentation");
}

void fields() {
    ComponentScene f({300, 400});
    auto alert = AlertController::create("Sign In", "");
    auto name = alert->addTextField([](const auto &field) { field->setPlaceholder("Name"); });
    auto password = alert->addTextField([](const auto &field) { field->setSecureTextEntry(true); });
    int submitted = 0;
    auto signIn = AlertAction::create("Sign In", AlertAction::Style::Default, [&](auto &) {
        require(name->text() == "Eva" && password->text() == "123", "The handler sees both fields");
        ++submitted;
    });
    alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
    alert->addAction(signIn);
    alert->setPreferredAction(signIn);
    signIn->setEnabled(false);
    f.root->present(alert, false);
    f.advance();
    require(name->isEditing() && password->isSecureTextEntry(), "Focus and configuration");
    require(
        alert->view()->bounds().size.width <= 300 && name->center().y < password->center().y, "Narrow layout"
    );
    const auto first = name->convertPointToView({0, 0}, alert->view());
    const auto second = password->convertPointToView({0, 0}, alert->view());
    require(first && second && near(second->y - first->y, 48), "The fields are rows of one box");
    require(near(first->x, 30), "Their text begins where the title does");
    f.scene->textInput()->insertText("Eva");
    f.key(Key::Return);
    require(password->isEditing(), "Return advances to the next field");
    f.scene->textInput()->insertText("123");
    f.key(Key::Return);
    require(!alert->isTransitioning() && !submitted, "Disabled actions cannot submit");
    signIn->setEnabled(true);
    f.key(Key::Return);
    f.advance(0.6);
    require(submitted == 1 && !password->isEditing(), "Return submits the preferred action exactly once");
    f.root->present(alert, false);
    f.advance();
    f.tap({5, 5});
    require(f.root->presentedViewController() == alert, "An outside tap leaves an alert alone");
    f.key(Key::Escape);
    f.advance(0.6);
    require(!f.root->presentedViewController() && submitted == 1, "Escape cancels");
}

const lightmorph::Layer *layerNamed(const lightmorph::Layer &layer, std::string_view name) {
    for (const auto &sublayer : layer.sublayers()) {
        if (sublayer->name() == name) {
            return sublayer.get();
        }
        if (const auto *found = layerNamed(*sublayer, name)) {
            return found;
        }
    }
    return nullptr;
}

// Small, with its default action above the others.
void mac() {
    ComponentScene f({1000, 720});
    TraitCollection traits;
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    f.window->setTraitOverrides(traits);
    f.advance();
    auto alert = AlertController::create("New Folder", "Enter a name for this folder.");
    auto name = alert->addTextField([](const auto &field) { field->setPlaceholder("Folder name"); });
    int created = 0;
    auto create = AlertAction::create("Create", AlertAction::Style::Default, [&](auto &) { ++created; });
    alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
    alert->addAction(AlertAction::create("Other", AlertAction::Style::Default));
    alert->addAction(create);
    alert->setPreferredAction(create);
    f.root->present(alert, false);
    f.advance();
    f.advance();
    const auto card = alert->view();
    require(near(card->bounds().size.width, 260), "A Mac's alert is narrower");
    require(near(card->layer()->cornerRadius(), 26), "And less round");
    require(near(name->bounds().size.height, 24, 1), "Its field is as low as a Mac's");
    require(name->font().pointSize() == 13, "With the Mac's text");
    require(name->focusEffect().has_value() && !name->subviews().empty(), "A field has a ring");

    const auto *group = layerNamed(*card->outermostLayer(), "AlertActionGroup");
    require(group && group->sublayers().size() == 3, "Three actions");
    for (const auto &action : group->sublayers()) {
        require(near(action->position().x, 130), "Each action has its own row");
        require(action->sublayers().back()->bounds().size.height >= 16, "The row has room for its title");
    }
    // The first row is the default action's.
    const double top = card->center().y - card->bounds().size.height / 2 + group->position().y -
                       group->bounds().size.height / 2;
    f.tap({card->center().x, top + 16 + 14});
    f.advance(0.6);
    require(created == 1, "The default action is on top");

    // Every title and message with its buttons. AppKit's are 122, 96 and 138 points tall with lines of 16.
    const double line = Font::systemFont(13).lineHeight();
    const auto tall = [](const std::shared_ptr<AlertController> &alert, double height, const char *what) {
        const double actual = alert->view()->bounds().size.height;
        require(
            near(actual, height, 1),
            std::string(what) + ": " + std::to_string(actual) + ", not " + std::to_string(height)
        );
    };
    const auto shown = [&](const char *title, const char *message, std::vector<const char *> actions) {
        const auto alert = AlertController::create(title, message);
        for (const auto &action : actions) {
            alert->addAction(
                AlertAction::create(
                    action,
                    std::string_view(action) == "Cancel" ? AlertAction::Style::Cancel
                                                         : AlertAction::Style::Default
                )
            );
        }
        f.root->present(alert, true);
        f.advance();
        return alert;
    };
    const auto one = shown("Title", "A message of one line.", {"OK"});
    // It grows past its size before it stays at it.
    const auto scale = [&] { return one->view()->layer()->transform().m11; };
    require(scale() < 0.92, "It does not begin small");
    f.advance(0.16);
    require(scale() > 1.01 && scale() < 1.03, "It does not grow past its size: " + std::to_string(scale()));
    f.advance(0.12);
    require(scale() == 1 && one->view()->layer()->opacity() == 1, "It takes more than a quarter of a second");
    tall(one, 90 + 2 * line, "One line");
    const auto *title = layerNamed(*one->view()->outermostLayer(), "AlertActionGroup");
    require(title && title->sublayers().size() == 1, "One action");
    one->dismiss(true);
    f.advance(0.12);
    require(scale() < 0.97 && scale() > 0.92, "It does not shrink while it leaves");
    f.advance(0.3);
    require(!f.root->presentedViewController(), "It does not leave");

    const auto bare = shown("Title Only", "", {"OK"});
    tall(bare, 80 + line, "A title on its own");
    f.advance(0.3);
    bare->dismiss(false);
    f.advance();
    const auto two =
        shown("Delete It?", "It will be removed from every device you own.", {"Delete", "Cancel"});
    tall(two, 90 + 3 * line, "Two lines");
    const auto *row = layerNamed(*two->view()->outermostLayer(), "AlertActionGroup");
    require(row && row->sublayers().size() == 2, "Two actions");
    const auto first = row->sublayers()[0]->position();
    const auto last = row->sublayers()[1]->position();
    require(near(first.y, last.y) && near(std::abs(first.x - last.x), 118), "Two short titles share a row");
    f.advance(0.3);
    f.tap(
        {two->view()->center().x - 59, two->view()->center().y + two->view()->bounds().size.height / 2 - 30}
    );
    f.advance(0.6);
    require(!f.root->presentedViewController(), "The leading action does not cancel");
}

void tablet() {
    ComponentScene f({834, 1210});
    f.becomePad();
    const auto source = std::make_shared<View>();
    f.root->view()->addSubview(source);
    source->setFrame({400, 300, 80, 36});
    const auto sheet = AlertController::create("Photo", "Options", AlertController::Style::ActionSheet);
    sheet->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive));
    sheet->popoverPresentationController()->setSourceView(source);
    f.root->present(sheet, false);
    f.advance();
    require(near(sheet->view()->bounds().size.width, 288), "A tablet's sheet of a source is wider");
    sheet->dismiss(false);
    f.advance();

    // Its view can load before it has the scene's traits.
    TraitCollection mac;
    mac.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    const auto alert = AlertController::create("Sign In", "");
    const auto name = alert->addTextField();
    alert->setTraitOverrides(mac);
    alert->view()->layoutIfNeeded();
    alert->setTraitOverrides({});
    f.root->present(alert, false);
    f.advance();
    require(name->font().pointSize() == 17, "A field kept the text of a Mac");
}

// It grows and shrinks as it comes, unless the person asked for less motion.
void lessMotion() {
    for (const auto idiom : {UserInterfaceIdiom::Phone, UserInterfaceIdiom::Mac}) {
        for (const bool reduced : {false, true}) {
            ComponentScene f;
            auto traits = f.scene->traitCollection();
            traits.userInterfaceIdiom = idiom;
            traits.accessibilityReduceMotion = reduced;
            f.scene->setTraitCollection(traits);
            const auto alert = AlertController::create("Photo", "Options", AlertController::Style::Alert);
            alert->addAction(AlertAction::create("OK", AlertAction::Style::Default, nullptr));
            f.root->present(alert, true);
            bool scales = false;
            bool fades = false;
            for (int frame = 0; frame < 40; ++frame) {
                f.advance();
                scales = scales || std::abs(alert->view()->transform().m11 - 1) > 0.01;
                fades = fades || (alert->view()->alpha() > 0 && alert->view()->alpha() < 1);
            }
            require(scales != reduced && fades, "It does not come as the person asked");
        }
    }
}
} // namespace

int main() {
    lessMotion();
    sheet();
    fields();
    mac();
    tablet();
}
