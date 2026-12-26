//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Application/Application.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ControlGroup/ControlGroup.h"
#include "Morphglass/Views/Link/Link.h"
#include "Morphglass/Views/PasteControl/PasteControl.h"

int main() {
    using namespace morphglass;
    using namespace morphglass::testing;
    ComponentScene f;
    std::string tapped;
    std::vector<std::shared_ptr<Button>> buttons;
    for (const char *title : {"One", "Second", "Three"}) {
        buttons.push_back(std::make_shared<Button>(ButtonType::System));
        buttons.back()->setTitle(title);
        buttons.back()->setAction([&tapped, title](const auto &) { tapped = title; });
    }
    const auto group = ControlGroup::create(buttons);
    group->setFrame({20, 100, 300, 44});
    f.root->view()->addSubview(group);
    f.advance();
    for (const auto &button : buttons) {
        require(near(button->bounds().size.width, 100), "The buttons share the group in equal parts");
        f.tap(f.centerOf(button));
        require(tapped == button->currentTitle(), "Each one keeps its action");
    }
    group->setSemanticContentAttribute(SemanticContentAttribute::ForceRightToLeft);
    f.advance();
    require(buttons[0]->center().x > buttons[2]->center().x, "Right to left, the first is last");

    const auto natural = buttons[1]->titleLabel()->bounds().size.width;
    auto configuration = ButtonConfiguration{};
    configuration.title = "A title that is too long for a third of the group";
    buttons[1]->setConfiguration(configuration);
    f.advance(1);
    require(natural > 0 && buttons[1]->titleLabel()->bounds().size.width <= 100 - 24, "A long title is cut");
    group->setSpacing(1);
    f.advance();
    require(near(buttons[0]->bounds().size.width, (300 + 1) / 3.0 - 1), "The gaps come out of the buttons");

    std::string opened;
    const auto link = Link::create("Website", "https://example.com");
    link->setFrame({20, 200, 200, 30});
    f.root->view()->addSubview(link);
    f.advance();
    f.tap(f.centerOf(link));
    require(!Application::openURL("https://example.com"), "Without a host nothing opens");
    Application::setURLOpener([&](const std::string &url) {
        opened = url;
        return true;
    });
    f.tap(f.centerOf(link));
    require(opened == "https://example.com", "A link opens its address");
    Application::setURLOpener({});

    std::string pasted;
    const auto paste = PasteControl::create([&](std::string text) { pasted += text; });
    paste->setFrame({20, 300, 120, 36});
    f.root->view()->addSubview(paste);
    f.advance();
    f.tap(f.centerOf(paste));
    require(pasted.empty(), "An empty pasteboard hands over nothing");
    Pasteboard::general().setString("copied");
    f.tap(f.centerOf(paste));
    require(pasted == "copied", "The control hands over the pasteboard's text");
}
