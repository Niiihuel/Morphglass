//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Widget/WidgetBoard.h"

namespace morphglass {
class Button;
class Label;
class ScrollView;
class SearchTextField;
} // namespace morphglass

namespace morphglass::detail::glass {
class GlassGroupView;
}

namespace morphglass::detail::widget {
class Introduction;

// One of the sheet that the person presses or drags.
struct GalleryPick {
    const Widget &widget;
    WidgetFamily family;
    // How large it is in the sheet, for one on the desktop.
    double scale;
    // Of the pointer in the window, and where it has pressed the picture.
    lightmorph::Point point;
    lightmorph::Point grab;
};

// The sheet with every widget that there is, by app, from which they are pressed or dragged to the desktop.
class Gallery final : public View {
    public:
    struct Handlers {
        std::function<void(const GalleryPick &)> chosen;
        std::function<void(const GalleryPick &, GestureState)> dragged;
        std::function<void()> done;
        // None for a gallery without its card.
        std::function<void()> introductionClosed;
        // Whether it tells that a widget can be dragged to it.
        bool hasDesktop = true;
    };

    static constexpr lightmorph::Size size{771, 512};

    static std::shared_ptr<Gallery>
    create(std::vector<Widget> widgets, std::vector<WidgetSuggestion> suggestions, Handlers handlers);

    const std::shared_ptr<SearchTextField> &searchField() const {
        return search_;
    }

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    class Row;
    class Preview;

    Gallery(std::vector<Widget> widgets, std::vector<WidgetSuggestion> suggestions, Handlers handlers);

    void install();

    // The apps whose name or whose widgets' names have what is searched.
    std::vector<std::string> applications() const;

    void closeIntroduction();

    void updateRows();

    void updatePreviews();

    void select(std::string application);

    // Returns where it ends.
    double addSuggestions(double top);

    double addApplication(const std::string &application, double top);

    void addPreview(const Widget &widget, WidgetFamily family, double scale, lightmorph::Point center);

    void addText(const std::string &text, double size, bool strong, Color color, lightmorph::Rect frame);

    std::vector<Widget> widgets_;
    std::vector<WidgetSuggestion> suggestions_;
    Handlers handlers_;
    // Empty for all of them.
    std::string selected_;
    std::shared_ptr<glass::GlassGroupView> glass_;
    std::shared_ptr<View> plate_;
    std::shared_ptr<SearchTextField> search_;
    std::shared_ptr<ScrollView> sidebar_;
    std::shared_ptr<ScrollView> content_;
    std::shared_ptr<Introduction> introduction_;
    std::shared_ptr<View> bar_;
    std::shared_ptr<View> column_;
    std::shared_ptr<View> line_;
    std::shared_ptr<Label> hint_;
    std::shared_ptr<Button> done_;
};
} // namespace morphglass::detail::widget
