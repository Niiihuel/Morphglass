//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Interactions/TextLoupeSession/TextLoupeSession.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

std::shared_ptr<View> loupeIn(const ComponentScene &scene) {
    for (const auto &view : scene.window->subviews()) {
        if (view->layer()->name() == "TextLoupe") {
            return view;
        }
    }
    return nullptr;
}

void run() {
    ComponentScene scene({400, 600});
    const auto view = std::make_shared<View>();
    require(!TextLoupeSession::begin({0, 0}, view), "There is a loupe without a window");
    view->setFrame({50, 200, 300, 200});
    scene.root->view()->addSubview(view);
    auto session = TextLoupeSession::begin({100, 50}, view);
    const auto loupe = loupeIn(scene);
    require(loupe != nullptr, "There is no loupe");
    require(near(loupe->alpha(), 0, 0.2), "It appears at once");
    scene.advance(0.6);
    require(loupe->alpha() == 1, "It does not appear");
    require(
        near(loupe->center().x, 150) && near(loupe->center().y, 250 - 14 - 25), "It is not above the point"
    );
    // The point, enlarged, is in the middle of what it shows. A portal has its source around its own middle.
    const auto viewport = std::static_pointer_cast<VisualEffectView>(loupe)->contentView()->subviews().at(0);
    const auto portal = std::dynamic_pointer_cast<ipr::PortalLayer>(viewport->layer()->sublayers().back());
    require(portal && portal->sourceLayer() == view->layer(), "It does not show the view");
    require(portal->anchorPoint() == ipr::Point{0.5, 0.5}, "The portal is not around its middle");
    require(
        near(portal->position().x + 1.45 * (100 - 150), 47) &&
            near(portal->position().y + 1.45 * (50 - 100), 22),
        "It shows another place"
    );
    session->moveTo({200, 63}, ipr::Rect{180, 50, 2, 20}, true);
    scene.advance(0.5);
    require(
        near(loupe->center().x, 231) && near(loupe->center().y, 250 - 14 - 25), "It does not follow the caret"
    );
    session->moveTo({300, 63}, ipr::Rect{180, 50, 2, 20});
    scene.advance(0.5);
    require(near(loupe->center().x, 400 - 6 - 50), "It leaves the window");
    // Too near the top to be above.
    view->setFrame({50, 0, 300, 200});
    session->moveTo({100, 20});
    scene.advance(0.5);
    require(near(loupe->center().y, 20 + 14 + 25), "It covers what it is about");
    session.reset();
    require(loupeIn(scene) != nullptr, "It goes at once");
    scene.advance(1);
    require(!loupeIn(scene), "It stays without its session");
}
} // namespace

int main() {
    try {
        run();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
