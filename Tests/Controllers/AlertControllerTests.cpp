//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/AlertController/AlertController.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Views/TextField/TextField.h"

namespace {
using namespace uiui;
using namespace uiui::testing;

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

const ipr::Layer *layerNamed(const ipr::Layer &layer, std::string_view name) {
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
} // namespace

int main() {
    sheet();
    fields();
    mac();
    tablet();
}
