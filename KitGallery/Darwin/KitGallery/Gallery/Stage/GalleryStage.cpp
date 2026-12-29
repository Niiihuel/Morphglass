//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>

using namespace morphglass;

namespace {
constexpr double margin = 20;
constexpr double gridGap = 12;
constexpr double columnGap = 24;
constexpr double segmentsHeight = 40;

class StageGrid final : public View {
    public:
    StageGrid(std::vector<std::shared_ptr<View>> items, size_t columns)
        : items_(std::move(items)), columns_(columns) {}

    void install() {
        for (const auto &item : items_) {
            addSubview(item);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const size_t rows = (items_.size() + columns_ - 1) / columns_;
        const auto size = bounds().size;
        const double width = std::max(0.0, size.width - gridGap * double(columns_ - 1)) / double(columns_);
        const double height = std::max(0.0, size.height - gridGap * double(rows - 1)) / double(rows);
        for (size_t index = 0; index < items_.size(); ++index) {
            items_[index]->setFrame(
                {double(index % columns_) * (width + gridGap),
                 double(index / columns_) * (height + gridGap),
                 width,
                 height}
            );
        }
    }

    private:
    std::vector<std::shared_ptr<View>> items_;
    size_t columns_;
};

class StageColumn final : public View {
    public:
    explicit StageColumn(std::vector<GalleryStagePane::Item> items) : items_(std::move(items)) {}

    void install() {
        for (const auto &item : items_) {
            addSubview(item.view);
        }
    }

    lightmorph::Size naturalSize() const {
        lightmorph::Size size{0, columnGap * double(items_.size() - 1)};
        for (const auto &item : items_) {
            size = {std::max(size.width, item.size.width), size.height + item.size.height};
        }
        return size;
    }

    protected:
    // On a television everything grows. Without room for all, the tallest gives way.
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto natural = naturalSize();
        const auto tallest =
            std::ranges::max_element(items_, {}, [](const auto &item) { return item.size.height; });
        double y = 0;
        for (auto item = items_.begin(); item != items_.end(); ++item) {
            const double width =
                std::min(size.width, item->size.width * std::max(1.0, size.width / natural.width));
            double height = item->size.height * std::max(1.0, size.height / natural.height);
            if (item == tallest) {
                height = std::max(0.0, height - std::max(0.0, natural.height - size.height));
            }
            item->view->setFrame({(size.width - width) / 2, y, width, height});
            y += height + columnGap * std::max(1.0, size.height / natural.height);
        }
    }

    private:
    std::vector<GalleryStagePane::Item> items_;
};

class GalleryStage final : public ViewController {
    public:
    explicit GalleryStage(std::vector<GalleryStagePane> panes) : panes_(std::move(panes)) {}

    const std::vector<GalleryStagePane> &panes() const {
        return panes_;
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemGroupedBackground());
        stages_.resize(panes_.size());
        if (panes_.size() > 1) {
            segments_ = std::make_shared<SegmentedControl>();
            std::vector<Segment> segments;
            for (const auto &pane : panes_) {
                segments.push_back({pane.title});
            }
            segments_->setSegments(std::move(segments));
            segments_->setSelectedSegmentIndex(0);
            segments_->addAction(
                [this](const auto &) { show(segments_->selectedSegmentIndex().value_or(0)); },
                ControlEvent::ValueChanged
            );
            // They may have a photograph under them.
            glass_ =
                std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
            glass_->contentView()->addSubview(segments_);
            view()->addSubview(glass_);
        }
        show(0);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto size = view()->bounds().size;
        if (size.width - view()->safeAreaInsets().left <= 2 * margin) {
            return;
        }
        const auto safe = view()->safeAreaInsets();
        double top = safe.top + margin;
        if (segments_) {
            const double room = size.width - safe.left - safe.right;
            const auto [natural, height] = galleryControlSize(*segments_, {380, segmentsHeight});
            const double width = std::min(room - 2 * margin, natural);
            glass_->setFrame({safe.left + (room - width) / 2, top, width, height});
            glass_->setContinuousCornerRadius(height / 2);
            segments_->setFrame({0, 0, width, height});
            top += height + margin;
        }
        for (size_t index = 0; index < panes_.size(); ++index) {
            if (stages_[index]) {
                place(index, top);
            }
        }
    }

    private:
    // A pane is built when it is first chosen: a page opens with one photograph, not with all.
    void show(size_t index) {
        const auto &pane = panes_[index];
        const bool first = !stages_[index];
        if (first) {
            const auto stage = stages_[index] = std::make_shared<View>();
            if (pane.photograph) {
                stage->addSubview(std::make_shared<GalleryWallpaperView>(*pane.photograph));
            }
            stage->addSubview(pane.content);
            if (pane.caption) {
                stage->addSubview(pane.caption);
            }
            stage->setAlpha(0);
            view()->insertSubview(stage, 0);
            view()->setNeedsLayout();
            view()->layoutIfNeeded();
        }
        const auto change = [this, index] {
            for (size_t each = 0; each < stages_.size(); ++each) {
                if (stages_[each]) {
                    stages_[each]->setAlpha(each == index ? 1 : 0);
                    stages_[each]->setUserInteractionEnabled(each == index);
                }
            }
        };
        if (shown_) {
            View::animate(0.3, change);
        } else {
            change();
        }
        shown_ = true;
    }

    void place(size_t index, double top) {
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        const auto &pane = panes_[index];
        stages_[index]->setFrame(view()->bounds());
        if (pane.photograph) {
            stages_[index]->subviews().front()->setFrame(view()->bounds());
        }
        if (!pane.size) {
            pane.content->setFrame(view()->bounds());
            return;
        }
        // The controls of these hold a television's text.
        const bool isLarger = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV &&
                              (std::dynamic_pointer_cast<StageGrid>(pane.content) ||
                               std::dynamic_pointer_cast<StageColumn>(pane.content));
        const lightmorph::Size paneSize = {
            pane.size->width * (isLarger ? 1.8 : 1), pane.size->height * (isLarger ? 1.4 : 1)
        };
        const double captionHeight = pane.caption ? 44 : 0;
        const double across = size.width - safe.left - safe.right;
        const double width = std::min(paneSize.width, across - 2 * margin);
        const double room = size.height - safe.bottom - margin - top;
        const double height = std::min(paneSize.height, std::max(0.0, room - captionHeight));
        const double y = top + std::max(0.0, (room - height - captionHeight) / 2);
        pane.content->setFrame({safe.left + (across - width) / 2, y, width, height});
        if (pane.caption) {
            pane.caption->setFrame(
                {safe.left + margin, y + height + captionHeight - 24, across - 2 * margin, 24}
            );
        }
    }

    std::vector<GalleryStagePane> panes_;
    std::vector<std::shared_ptr<View>> stages_;
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<SegmentedControl> segments_;
    bool shown_ = false;
};
} // namespace

lightmorph::Size galleryControlSize(const View &control, lightmorph::Size size) {
    if (control.traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV) {
        return size;
    }
    const auto natural = control.sizeThatFits({});
    return {std::max(size.width, natural.width), std::max(size.height, natural.height)};
}

GalleryStagePane GalleryStagePane::grid(
    std::string title, std::vector<std::shared_ptr<View>> items, size_t columns, lightmorph::Size item
) {
    const size_t rows = (items.size() + columns - 1) / columns;
    const auto view = std::make_shared<StageGrid>(std::move(items), columns);
    view->install();
    return {
        .title = std::move(title),
        .content = view,
        .size = lightmorph::Size{
            item.width * double(columns) + gridGap * double(columns - 1),
            item.height * double(rows) + gridGap * double(rows - 1)
        }
    };
}

GalleryStagePane GalleryStagePane::column(std::string title, std::vector<Item> items) {
    const auto view = std::make_shared<StageColumn>(std::move(items));
    view->install();
    return {.title = std::move(title), .content = view, .size = view->naturalSize()};
}

std::shared_ptr<Button>
makeStageButton(std::string title, std::function<void(const std::shared_ptr<View> &)> action) {
    auto button = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Gray;
    configuration.title = std::move(title);
    configuration.cornerRadius = ButtonConfiguration::capsule;
    button->setConfiguration(std::move(configuration));
    button->addAction(
        [action = std::move(action)](const std::shared_ptr<Control> &sender) { action(sender); },
        ControlEvent::TouchUpInside
    );
    return button;
}

std::shared_ptr<Label> makeStageCaption(std::string text) {
    auto label = std::make_shared<Label>();
    label->setText(std::move(text));
    label->setFont(Font::systemFont(15));
    label->setTextAlignment(TextAlignment::Center);
    label->setTextColor(Color::secondaryLabel());
    return label;
}

std::shared_ptr<ViewController> makeGalleryStage(std::vector<GalleryStagePane> panes) {
    return std::make_shared<GalleryStage>(std::move(panes));
}

const GalleryStagePane &firstStagePane(const std::shared_ptr<ViewController> &page) {
    return std::static_pointer_cast<GalleryStage>(page)->panes().front();
}
