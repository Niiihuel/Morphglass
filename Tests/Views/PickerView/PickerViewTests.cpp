//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include <iostream>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

constexpr double rowHeight = 32;

struct Rows : PickerViewDataSource, PickerViewDelegate {
    std::vector<int> selected;

    int numberOfComponents(PickerView &) override {
        return 1;
    }

    int numberOfRowsInComponent(PickerView &, int) override {
        return 60;
    }

    std::string titleForRow(PickerView &, int row, int) override {
        return std::to_string(row);
    }

    void didSelectRow(PickerView &, int row, int) override {
        selected.push_back(row);
    }
};

std::shared_ptr<ScrollView> scrollViewIn(const std::shared_ptr<View> &view) {
    if (auto scrollView = std::dynamic_pointer_cast<ScrollView>(view)) {
        return scrollView;
    }
    for (const auto &subview : view->subviews()) {
        if (auto scrollView = scrollViewIn(subview)) {
            return scrollView;
        }
    }
    return nullptr;
}

struct PickerScene : ComponentScene {
    std::shared_ptr<Rows> rows = std::make_shared<Rows>();
    std::shared_ptr<PickerView> picker = std::make_shared<PickerView>();
    // The page the picker is in, which scrolls too.
    std::shared_ptr<ScrollView> page = std::make_shared<ScrollView>();
    std::shared_ptr<ScrollView> wheel;

    PickerScene() {
        page->setFrame({0, 0, 400, 800});
        page->setContentSize({400, 2000});
        root->view()->addSubview(page);
        picker->setDataSource(rows);
        picker->setDelegate(rows);
        picker->setFrame({0, 100, 400, 216});
        page->addSubview(picker);
        picker->selectRow(30, 0);
        advance();
        wheel = scrollViewIn(picker);
        require(near(row(), 30), "The wheel starts at the selected row");
    }

    double row() const {
        return wheel->contentOffset().y / rowHeight;
    }

    void scroll(double distance, InputPhase phase, bool trackpad = false) {
        const lightmorph::Point location{200, 208};
        const lightmorph::Point delta{0, -distance};
        scene->dispatchScroll(
            trackpad ? trackpadScroll(location, delta, time, phase)
                     : wheelScroll(location, delta, time, phase)
        );
        advance();
    }
};

// A step of a mouse wheel turns the wheel one row, and shows it turning.
void mouseWheel() {
    PickerScene f;
    f.scroll(48, InputPhase::Began);
    f.scroll(0, InputPhase::Ended);
    double last = 30;
    int moving = 0;
    for (int frame = 0; frame < 60; ++frame) {
        f.advance();
        require(f.row() >= last && f.row() <= 31.001, "The wheel turns one row without going back");
        moving += f.row() - last > 0.001;
        last = f.row();
    }
    require(moving >= 12, "The wheel shows its turn, " + std::to_string(moving) + " frames");
    require(near(last, 31), "The wheel ends on the next row");
    require(f.rows->selected == std::vector{31}, "The row is selected once, when the wheel stops");
    require(f.page->contentOffset().y == 0, "The page does not scroll with the picker");
}

// Quick steps add up into one turn, which never stops on the way.
void quickNotches() {
    PickerScene f;
    double last = 30;
    for (int step = 0; step < 4; ++step) {
        f.scroll(48, step ? InputPhase::Changed : InputPhase::Began);
        for (int frame = 0; frame < 3; ++frame) {
            f.advance();
            require(f.row() > last, "The wheel keeps turning between the steps");
            last = f.row();
        }
    }
    f.advance(1);
    require(near(f.row(), 34), "Four steps turn four rows");
    f.scroll(0, InputPhase::Ended);
    require(f.rows->selected == std::vector{34}, "Only the last row is selected");
    // And back.
    f.scroll(-48, InputPhase::Began);
    f.scroll(0, InputPhase::Ended);
    f.advance(1);
    require(near(f.row(), 33), "A step up turns one row back");
}

void endsOfTheList() {
    PickerScene f;
    f.picker->selectRow(59, 0);
    f.advance();
    f.scroll(48, InputPhase::Began);
    f.scroll(0, InputPhase::Ended);
    f.advance(1);
    require(near(f.row(), 59) && f.rows->selected.empty(), "The last row is the end");
}

// iOS 26.2: a slow release covers e^(-0.011 t) of the distance left, about 0.3 s in all.
void slowRelease() {
    PickerScene f;
    f.scroll(0, InputPhase::Began, true);
    for (int step = 0; step < 26; ++step) {
        f.scroll(2, InputPhase::Changed, true);
    }
    const double start = f.wheel->contentOffset().y;
    require(start > 31 * rowHeight && start < 31.5 * rowHeight, "The trackpad moves the wheel by points");
    f.scroll(0, InputPhase::Ended, true);
    const double distance = start - 31 * rowHeight;
    f.advance(0.1);
    const double left = f.wheel->contentOffset().y - 31 * rowHeight;
    require(left > 0 && left < distance * 0.45, "The wheel eases onto the nearest row at once");
    f.advance(0.3);
    require(near(f.row(), 31), "And is there after 0.3 s");
    require(f.rows->selected == std::vector{31}, "The row is selected");
}

// A fast one coasts, and stops on a row.
void fastRelease() {
    PickerScene f;
    f.scroll(0, InputPhase::Began, true);
    for (int step = 0; step < 10; ++step) {
        f.scroll(9, InputPhase::Changed, true);
    }
    f.scroll(0, InputPhase::Ended, true);
    const double released = f.row();
    f.advance(3);
    require(f.row() > released + 4, "The wheel coasts");
    require(near(f.row(), std::round(f.row())), "The coast ends on a row");
    require(f.rows->selected.size() == 1, "And selects it");
}
} // namespace

int main() {
    try {
        mouseWheel();
        quickNotches();
        endsOfTheList();
        slowRelease();
        fastRelease();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    std::cout << "PickerView tests passed\n";
}
