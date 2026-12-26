//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Views/BackgroundExtensionView/BackgroundExtensionView.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<View> picture = std::make_shared<View>();
    std::shared_ptr<BackgroundExtensionView> extension = BackgroundExtensionView::create(picture);

    Fixture() {
        extension->setFrame({0, 0, 400, 200});
        root->view()->addSubview(extension);
        advance();
    }

    std::shared_ptr<View> copies() const {
        return extension->subviews().back();
    }

    size_t shown() const {
        size_t count = 0;
        for (const auto &copy : copies()->subviews()) {
            count += copy->isHidden() ? 0 : 1;
        }
        return count;
    }
};

void theContentStaysInTheSafeArea() {
    Fixture f;
    require(near(f.picture->bounds().size.width, 400, 1e-6), "f.picture->bounds().size.width, 400, 1e-6");
    require(f.copies()->isHidden(), "there is nothing to fill");

    f.root->setAdditionalSafeAreaInsets({0, 100, 0, 0});
    f.advance();
    require(near(f.picture->bounds().size.width, 300, 1e-6), "f.picture->bounds().size.width, 300, 1e-6");
    require(near(f.picture->center().x, 250, 1e-6), "f.picture->center().x, 250, 1e-6");
    require(!f.copies()->isHidden() && f.shown() == 2, "the leading edge has a copy");
    // A mirror image of the edge that it touches.
    const auto copy = f.copies()->subviews()[3];
    require(near(copy->center().x, -50, 1e-6), "copy->center().x, -50, 1e-6");
    require(near(copy->transform().m11, -1, 1e-6), "copy->transform().m11, -1, 1e-6");
    require(near(copy->transform().m22, 1, 1e-6), "copy->transform().m22, 1, 1e-6");

    f.root->setAdditionalSafeAreaInsets({20, 100, 0, 0});
    f.advance();
    require(f.shown() == 4, "the corner has one too");
}

void theContentCanBePutElsewhere() {
    Fixture f;
    f.extension->setAutomaticallyPlacesContentView(false);
    f.picture->setFrame({50, 50, 300, 100});
    f.advance();
    require(f.shown() == 9, "there is room on every side");
    require(near(f.picture->center().x, 200, 1e-6), "f.picture->center().x, 200, 1e-6");

    f.extension->setContentView(nullptr);
    f.advance();
    require(!f.picture->superview() && f.extension->contentView() == nullptr, "the content has gone");
}

void theCopiesFollowTheContent() {
    Fixture f;
    // A portal draws nothing of what is drawn after it.
    require(f.extension->subviews().front() == f.picture, "The content is drawn before its copies");
    f.root->setAdditionalSafeAreaInsets({0, 100, 0, 0});
    f.advance();
    Animation::linear(1).perform([&] {
        f.root->setAdditionalSafeAreaInsets({0, 200, 0, 0});
        f.root->view()->layoutIfNeeded();
    });
    const auto copy = f.copies()->subviews()[3];
    for (int step = 0; step < 6; ++step) {
        f.advance(0.2);
        const auto content = f.picture->bounds().size.width;
        const auto left = f.picture->center().x - content / 2;
        require(
            near(copy->center().x + copy->bounds().size.width / 2, left) &&
                near(copy->bounds().size.width, content),
            "A copy leaves the edge at " + std::to_string(left)
        );
        require(step != 1 || (left > 110 && left < 190), "The content does not animate");
    }
    require(near(f.picture->center().x, 300), "It does not arrive");
}
} // namespace

int main() {
    try {
        theContentStaysInTheSafeArea();
        theContentCanBePutElsewhere();
        theCopiesFollowTheContent();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
