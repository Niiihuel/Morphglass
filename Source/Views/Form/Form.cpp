//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Form/Form.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/DisclosureGroup/DisclosureGroup.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include "Morphglass/Views/Switch/Switch.h"

namespace morphglass {
// The rows of a picker share what is selected.
struct FormChoices {
    std::vector<PickerOption> options;
    size_t selected = 0;
    std::function<void(size_t)> changed;
};

FormRow FormRow::content(std::shared_ptr<View> view) {
    FormRow row;
    row.view = std::move(view);
    return row;
}

FormRow FormRow::labeled(std::string title, std::shared_ptr<View> view) {
    return content(LabeledContent::create(std::move(title), std::move(view)));
}

FormRow FormRow::labeled(std::string title, std::string value) {
    return content(LabeledContent::create(std::move(title), std::move(value)));
}

FormRow FormRow::toggle(std::string title, bool isOn, std::function<void(bool)> changed) {
    auto control = std::make_shared<Switch>();
    control->setOn(isOn);
    control->addAction(
        [changed = std::move(changed)](const std::shared_ptr<Control> &sender) {
            if (changed) {
                changed(std::static_pointer_cast<Switch>(sender)->isOn());
            }
        },
        ControlEvent::ValueChanged
    );
    return labeled(std::move(title), std::shared_ptr<View>(control));
}

FormRow FormRow::button(std::string title, std::function<void()> handler, bool isDestructive) {
    FormRow row;
    row.kind = Kind::Button;
    row.title = std::move(title);
    row.handler = std::move(handler);
    row.isDestructive = isDestructive;
    return row;
}

FormRow FormRow::link(std::string title, std::string value, std::function<void()> handler) {
    FormRow row;
    row.kind = Kind::Link;
    row.title = std::move(title);
    row.value = std::move(value);
    row.handler = std::move(handler);
    return row;
}

FormRow FormRow::picker(
    std::string title,
    std::vector<PickerOption> options,
    size_t selected,
    std::function<void(size_t)> changed,
    PickerStyle style
) {
    auto picker = Picker::create(std::move(options), style);
    picker->setSelectedIndex(selected);
    if (style == PickerStyle::Menu) {
        picker->setTintColor(Color::secondaryLabel());
    }
    picker->addAction(
        [changed = std::move(changed)](const std::shared_ptr<Control> &sender) {
            const auto index = std::static_pointer_cast<Picker>(sender)->selectedIndex();
            if (changed && index) {
                changed(*index);
            }
        },
        ControlEvent::ValueChanged
    );
    // Segments and wheels take the row.
    const bool alone = title.empty() || style == PickerStyle::Segmented || style == PickerStyle::Wheel;
    return alone ? content(picker) : labeled(std::move(title), std::shared_ptr<View>(picker));
}

std::vector<FormRow> FormRow::inlinePicker(
    std::vector<PickerOption> options, size_t selected, std::function<void(size_t)> changed, std::string title
) {
    const auto choices =
        std::make_shared<FormChoices>(FormChoices{std::move(options), selected, std::move(changed)});
    std::vector<FormRow> rows;
    if (!title.empty()) {
        auto label = std::make_shared<Label>();
        label->setText(std::move(title));
        label->setNumberOfLines(0);
        rows.push_back(content(std::move(label)));
    }
    for (size_t index = 0; index < choices->options.size(); ++index) {
        FormRow row;
        row.kind = Kind::Choice;
        row.choices = choices;
        row.choice = index;
        rows.push_back(std::move(row));
    }
    return rows;
}

FormRow FormRow::disclosure(
    std::string title, std::vector<FormRow> rows, bool isExpanded, std::function<void(bool)> changed
) {
    // The group is the row that opens and closes, and the table has what is inside.
    const auto group = DisclosureGroup::create(std::move(title), std::make_shared<View>());
    group->setExpanded(isExpanded);
    FormRow row = content(group);
    row.kind = Kind::Disclosure;
    row.rows = std::move(rows);
    if (changed) {
        row.handler = [weak = std::weak_ptr(group), changed = std::move(changed)] {
            if (const auto group = weak.lock()) {
                changed(group->isExpanded());
            }
        };
    }
    return row;
}

FormRow FormRow::navigationPicker(
    std::string title, std::vector<PickerOption> options, size_t selected, std::function<void(size_t)> changed
) {
    FormRow row;
    row.kind = Kind::NavigationPicker;
    row.title = std::move(title);
    row.choices =
        std::make_shared<FormChoices>(FormChoices{std::move(options), selected, std::move(changed)});
    return row;
}

namespace {
const std::string cellIdentifier = "FormRow";
// What a row inside another one moves in.
constexpr double indentation = 20;

// The rows that a row shows below it.
size_t shownInside(const FormRow &row) {
    if (row.kind != FormRow::Kind::Disclosure ||
        !static_cast<const DisclosureGroup &>(*row.view).isExpanded()) {
        return 0;
    }
    size_t count = row.rows.size();
    for (const auto &inside : row.rows) {
        count += shownInside(inside);
    }
    return count;
}

struct ShownRow {
    const FormRow *row = nullptr;
    size_t level = 0;
};

ShownRow shownRow(const std::vector<FormRow> &rows, size_t index, size_t level = 0) {
    for (const auto &row : rows) {
        if (index == 0) {
            return {&row, level};
        }
        const size_t inside = shownInside(row);
        if (index <= inside) {
            return shownRow(row.rows, index - 1, level + 1);
        }
        index -= inside + 1;
    }
    throw std::out_of_range("The form has no such row");
}

// Only a touch on what it shows does something.
bool hasOnlyContent(const FormRow &row) {
    return row.kind == FormRow::Kind::Content || row.kind == FormRow::Kind::Disclosure;
}

// Above and below a row's content, measured from SwiftUI in iOS 27. A control that goes beside a label takes
// no more than a row of text does.
double verticalMargin(const View &view) {
    if (const auto *picker = dynamic_cast<const Picker *>(&view);
        picker && picker->pickerStyle() == PickerStyle::Segmented) {
        return 14.5;
    }
    if (dynamic_cast<const DisclosureGroup *>(&view)) {
        // It has 4 points of its own.
        return 11;
    }
    constexpr double tallestInRow = 32;
    const auto *labeled = dynamic_cast<const LabeledContent *>(&view);
    const auto *control = labeled ? dynamic_cast<const Control *>(labeled->contentView().get()) : nullptr;
    return control && control->sizeThatFits({}).height <= tallestInRow ? 10 : 15;
}

// The options of a picker on a screen of their own.
class ChoicesController final : public ViewController {
    public:
    ChoicesController(const std::string &title, std::vector<FormSection> sections)
        : sections_(std::move(sections)) {
        setTitle(title);
    }

    protected:
    void loadView() override {
        setView(Form::create(std::move(sections_)));
    }

    private:
    std::vector<FormSection> sections_;
};
} // namespace

class Form::Content final : public TableViewDataSource, public TableViewDelegate {
    public:
    std::vector<FormSection> sections;

    size_t numberOfSections(TableView &) override {
        return sections.size();
    }

    size_t numberOfRowsInSection(TableView &, size_t section) override {
        size_t count = sections[section].rows.size();
        for (const auto &row : sections[section].rows) {
            count += shownInside(row);
        }
        return count;
    }

    std::string titleForHeaderInSection(TableView &, size_t section) override {
        return sections[section].header;
    }

    std::string titleForFooterInSection(TableView &, size_t section) override {
        return sections[section].footer;
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        const auto cell = tableView.dequeueReusableCell(cellIdentifier, indexPath);
        const auto shown = shownRow(sections[indexPath.section].rows, indexPath.item);
        cell->setIndentationWidth(indentation);
        cell->setIndentationLevel(shown.level);
        configure(*cell, *shown.row, tableView.traitCollection());
        if (shown.row->kind == FormRow::Kind::Disclosure) {
            follow(tableView, *shown.row);
        }
        return cell;
    }

    bool shouldHighlightRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return !hasOnlyContent(rowAt(indexPath));
    }

    std::optional<IndexPath> willSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return hasOnlyContent(rowAt(indexPath)) ? std::nullopt : std::optional(indexPath);
    }

    void didSelectRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        // Its handler may replace the sections.
        const auto row = rowAt(indexPath);
        tableView.deselectRowAtIndexPath(indexPath, true);
        switch (row.kind) {
            case FormRow::Kind::Content:
            case FormRow::Kind::Disclosure:
                break;
            case FormRow::Kind::Button:
            case FormRow::Kind::Link:
                if (row.handler) {
                    row.handler();
                }
                break;
            case FormRow::Kind::Choice:
                choose(tableView, row);
                break;
            case FormRow::Kind::NavigationPicker:
                showChoices(tableView, row);
                break;
        }
    }

    // The rows that show what the choices have selected.
    void updateChoices(TableView &tableView, const std::shared_ptr<FormChoices> &choices) {
        for (const auto &indexPath : tableView.indexPathsForVisibleRows()) {
            const auto &row = rowAt(indexPath);
            if (row.choices == choices) {
                if (const auto cell = tableView.cellForRowAtIndexPath(indexPath)) {
                    configure(*cell, row, tableView.traitCollection());
                }
            }
        }
    }

    private:
    const FormRow &rowAt(const IndexPath &indexPath) const {
        return *shownRow(sections[indexPath.section].rows, indexPath.item).row;
    }

    // Shows or hides the rows of a group as it opens and closes.
    void follow(TableView &tableView, const FormRow &row) {
        const auto form = std::weak_ptr(std::static_pointer_cast<Form>(tableView.shared_from_this()));
        auto &group = static_cast<DisclosureGroup &>(*row.view);
        group.setExpansionHandler([form, &group, changed = row.handler](bool expanded) {
            if (const auto self = form.lock()) {
                self->formContent_->didToggle(*self, group, expanded);
            }
            if (changed) {
                changed();
            }
        });
    }

    void didToggle(TableView &tableView, const DisclosureGroup &group, bool expanded) {
        for (size_t section = 0; section < sections.size(); ++section) {
            const size_t count = numberOfRowsInSection(tableView, section);
            for (size_t index = 0; index < count; ++index) {
                const auto &row = rowAt({section, index});
                if (row.view.get() != &group) {
                    continue;
                }
                std::vector<IndexPath> inside;
                size_t amount = row.rows.size();
                for (const auto &each : row.rows) {
                    amount += shownInside(each);
                }
                for (size_t offset = 1; offset <= amount; ++offset) {
                    inside.push_back({section, index + offset});
                }
                if (expanded) {
                    tableView.insertRowsAtIndexPaths(inside);
                } else {
                    tableView.deleteRowsAtIndexPaths(inside);
                }
                return;
            }
        }
    }

    static void configure(TableViewCell &cell, const FormRow &row, const TraitCollection &traits) {
        cell.setAccessoryType(TableViewCellAccessoryType::None);
        if (hasOnlyContent(row)) {
            cell.setSelectionStyle(TableViewCellSelectionStyle::None);
            auto hosting = std::make_shared<HostingConfiguration>(row.view);
            hosting->verticalMargin = verticalMargin(*row.view);
            cell.setContentConfiguration(std::move(hosting));
            return;
        }
        cell.setSelectionStyle(TableViewCellSelectionStyle::Default);
        auto content = row.kind == FormRow::Kind::Link || row.kind == FormRow::Kind::NavigationPicker
                           ? ListContentConfiguration::valueCell()
                           : ListContentConfiguration::cell();
        content.text = row.title;
        switch (row.kind) {
            case FormRow::Kind::Button:
                content.textProperties.color = row.isDestructive ? Color::systemRed() : Color::tintColor();
                break;
            case FormRow::Kind::Link:
                if (!row.value.empty()) {
                    content.secondaryText = row.value;
                }
                cell.setAccessoryType(TableViewCellAccessoryType::DisclosureIndicator);
                break;
            case FormRow::Kind::NavigationPicker:
                if (row.choices->selected < row.choices->options.size()) {
                    content.secondaryText = row.choices->options[row.choices->selected].title;
                }
                cell.setAccessoryType(TableViewCellAccessoryType::DisclosureIndicator);
                break;
            default: {
                const auto &option = row.choices->options[row.choice];
                content.text = option.title;
                content.image = option.image;
                if (row.choice == row.choices->selected) {
                    cell.setAccessoryType(TableViewCellAccessoryType::Checkmark);
                }
                break;
            }
        }
        if (detail::isTelevision(traits)) {
            content.textProperties.font = Font::preferredFont(FontTextStyle::Body, traits);
            content.secondaryTextProperties.font = content.textProperties.font;
        }
        cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(std::move(content)));
    }

    void choose(TableView &tableView, const FormRow &row) {
        if (row.choices->selected == row.choice) {
            return;
        }
        row.choices->selected = row.choice;
        updateChoices(tableView, row.choices);
        if (const auto changed = row.choices->changed) {
            changed(row.choice);
        }
    }

    void showChoices(TableView &tableView, const FormRow &row) {
        const auto controller = tableView.viewControllerForAncestor();
        const auto navigation = controller ? controller->navigationController() : nullptr;
        if (!navigation) {
            return;
        }
        const auto form = std::weak_ptr(std::static_pointer_cast<Form>(tableView.shared_from_this()));
        auto rows = FormRow::inlinePicker(
            row.choices->options,
            row.choices->selected,
            [form, choices = row.choices, weak = std::weak_ptr(navigation)](size_t index) {
                choices->selected = index;
                if (const auto self = form.lock()) {
                    self->formContent_->updateChoices(*self, choices);
                }
                if (choices->changed) {
                    choices->changed(index);
                }
                if (const auto navigation = weak.lock()) {
                    navigation->popViewController(true);
                }
            }
        );
        navigation->pushViewController(
            std::make_shared<ChoicesController>(
                row.title, std::vector<FormSection>{{std::string{}, std::move(rows), std::string{}}}
            ),
            true
        );
    }
};

std::shared_ptr<Form> Form::create(std::vector<FormSection> sections) {
    auto form = std::make_shared<Form>();
    form->registerCell(cellIdentifier, [] { return std::make_shared<TableViewCell>(); });
    form->formContent_ = std::make_shared<Content>();
    form->formContent_->sections = std::move(sections);
    form->setDataSource(form->formContent_);
    form->setDelegate(form->formContent_);
    return form;
}

Form::Form() : TableView(TableViewStyle::InsetGrouped) {
    hasListMetrics_ = true;
}

Form::~Form() = default;

const std::vector<FormSection> &Form::sections() const {
    return formContent_->sections;
}

void Form::setSections(std::vector<FormSection> sections) {
    formContent_->sections = std::move(sections);
    reloadData();
}
} // namespace morphglass
