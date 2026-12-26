//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Picker/Picker.h"
#include "Morphglass/Views/TableView/TableView.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
struct FormChoices;

// A row of a form.
struct FormRow {
    // Any view, between the row's margins.
    static FormRow content(std::shared_ptr<View> view);

    // A view at the trailing edge, with a title.
    static FormRow labeled(std::string title, std::shared_ptr<View> view);

    static FormRow labeled(std::string title, std::string value);

    static FormRow toggle(std::string title, bool isOn, std::function<void(bool)> changed);

    static FormRow button(std::string title, std::function<void()> handler, bool isDestructive = false);

    // A row that leads elsewhere, such as to another screen that the handler pushes.
    static FormRow link(std::string title, std::string value, std::function<void()> handler);

    // A title and a picker of the style.
    static FormRow picker(
        std::string title,
        std::vector<PickerOption> options,
        size_t selected,
        std::function<void(size_t)> changed,
        PickerStyle style = PickerStyle::Menu
    );

    // The options are on a screen of their own, which the row pushes on the form's navigation controller.
    static FormRow navigationPicker(
        std::string title,
        std::vector<PickerOption> options,
        size_t selected,
        std::function<void(size_t)> changed
    );

    // A row for each option, with a checkmark on the selected one, below the title if there is one.
    static std::vector<FormRow> inlinePicker(
        std::vector<PickerOption> options,
        size_t selected,
        std::function<void(size_t)> changed,
        std::string title = {}
    );

    // A title that shows and hides more rows below it, which may have rows of their own.
    static FormRow disclosure(
        std::string title,
        std::vector<FormRow> rows,
        bool isExpanded = false,
        std::function<void(bool isExpanded)> changed = {}
    );

    enum class Kind { Content, Button, Link, NavigationPicker, Choice, Disclosure };

    Kind kind = Kind::Content;
    std::string title;
    std::string value;
    std::shared_ptr<View> view;
    std::function<void()> handler;
    bool isDestructive = false;
    std::shared_ptr<FormChoices> choices;
    size_t choice = 0;
    std::vector<FormRow> rows;
};

struct FormSection {
    std::string header;
    std::vector<FormRow> rows;
    std::string footer;
};

// Controls for entering data, grouped in sections.
class Form : public TableView {
    public:
    static std::shared_ptr<Form> create(std::vector<FormSection> sections);

    Form();

    ~Form() override;

    const std::vector<FormSection> &sections() const;

    void setSections(std::vector<FormSection> sections);

    private:
    class Content;

    std::shared_ptr<Content> formContent_;
};
} // namespace morphglass
