//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Controllers/AlertController/AlertController.h"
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
    require(near(card->center().y + card->bounds().size.height / 2, 784), "The sheet rests at the bottom");
    f.tap({20, 20});
    require(cancelled == 0, "The dismissal must finish first");
    f.advance(0.6);
    require(cancelled == 1 && deleted == 0, "An outside tap cancels the sheet once");
    f.root->present(sheet, false);
    f.advance();
    f.tap({200, 750});
    f.advance(0.6);
    require(cancelled == 2 && deleted == 0, "Cancel stays below the other actions");
    f.root->present(sheet, false);
    f.advance();
    f.tap({200, 688});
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
} // namespace

int main() {
    sheet();
    fields();
}
