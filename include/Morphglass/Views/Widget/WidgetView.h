//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Widget/Widget.h"

namespace morphglass {
class ShapeView;
class Timer;

namespace detail::glass {
class GlassGroupView;
}

// A widget by itself, with the size of its family. It changes at the dates of its timeline, and asks for
// another when it ends.
class WidgetView final : public View {
    public:
    static std::shared_ptr<WidgetView>
    create(Widget widget, WidgetFamily family, bool isPreview = false, std::string identifier = {});

    ~WidgetView() override;

    const Widget &widget() const {
        return widget_;
    }

    WidgetFamily family() const {
        return context_.family;
    }

    void setFamily(WidgetFamily family);

    WidgetRenderingMode renderingMode() const {
        return context_.renderingMode;
    }

    void setRenderingMode(WidgetRenderingMode mode);

    // Asks for the timeline again, because what it shows has changed.
    void reload();

    // What the entry of now shows, or null until there is one.
    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    WidgetView(Widget widget, WidgetFamily family, bool isPreview, std::string identifier);

    void install();

    void updateContext();

    void receive(WidgetTimeline timeline);

    // Shows the entry of a date, and waits for the next.
    void update(WidgetEntry::Date now, bool rebuilds);

    void show(const std::shared_ptr<View> &content);

    void updateLight();

    void updateWhite();

    void whiten(const std::shared_ptr<View> &view);

    bool hasGlass() const {
        return widget_.hasGlass && !widget_.makeBackground;
    }

    bool isDimmed() const {
        return context_.renderingMode != WidgetRenderingMode::FullColor;
    }

    Widget widget_;
    WidgetContext context_;
    WidgetTimeline timeline_;
    // Of the last call for a timeline: what an earlier one brings is late.
    size_t request_ = 0;
    std::optional<size_t> shown_;
    std::shared_ptr<Timer> timer_;
    std::shared_ptr<View> plate_;
    std::shared_ptr<View> background_;
    // What is in place of the background when it steps back.
    std::shared_ptr<detail::glass::GlassGroupView> dimGlass_;
    std::shared_ptr<ShapeView> dimEdge_;
    std::shared_ptr<View> content_;
    // Those in one white.
    std::vector<std::weak_ptr<View>> whitened_;
    std::shared_ptr<detail::glass::GlassGroupView> light_;
};
} // namespace morphglass
