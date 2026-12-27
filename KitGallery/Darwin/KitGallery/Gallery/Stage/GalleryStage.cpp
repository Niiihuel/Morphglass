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
            glass_->setContinuousCornerRadius(segmentsHeight / 2);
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
            const double width = std::min(room - 2 * margin, 380.0);
            glass_->setFrame({safe.left + (room - width) / 2, top, width, segmentsHeight});
            segments_->setFrame({0, 0, width, segmentsHeight});
            top += segmentsHeight + margin;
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
        const double captionHeight = pane.caption ? 44 : 0;
        const double across = size.width - safe.left - safe.right;
        const double width = std::min(pane.size->width, across - 2 * margin);
        const double room = size.height - safe.bottom - margin - top;
        const double y = top + std::max(0.0, (room - pane.size->height - captionHeight) / 2);
        pane.content->setFrame({safe.left + (across - width) / 2, y, width, pane.size->height});
        if (pane.caption) {
            pane.caption->setFrame(
                {safe.left + margin, y + pane.size->height + captionHeight - 24, across - 2 * margin, 24}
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
