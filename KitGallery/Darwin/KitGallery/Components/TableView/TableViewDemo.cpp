//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TableView/TableViewDemo.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include <algorithm>

using namespace morphglass;

namespace {
struct DemoRow {
    std::string text;
    std::string detail;
    TableViewCellStyle style = TableViewCellStyle::Default;
    TableViewCellAccessoryType accessory = TableViewCellAccessoryType::None;
};

struct DemoSection {
    std::string header;
    std::vector<DemoRow> rows;
    std::string footer;
    bool editable = false;
};

class DemoTable : public TableViewController {
    public:
    DemoTable(std::string title, TableViewStyle style, std::vector<DemoSection> sections)
        : TableViewController(style), sections_(std::move(sections)) {
        setTitle(std::move(title));
    }

    size_t numberOfSections(TableView &) override {
        return sections_.size();
    }

    size_t numberOfRowsInSection(TableView &, size_t section) override {
        return sections_[section].rows.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        const auto &row = sections_[indexPath.section].rows[indexPath.item];
        const auto cell = table.dequeueReusableCell(std::to_string(static_cast<int>(row.style)), indexPath);
        auto content = cell->defaultContentConfiguration();
        content.text = row.text;
        content.secondaryText = row.detail;
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        cell->setAccessoryType(row.accessory);
        return cell;
    }

    std::string titleForHeaderInSection(TableView &, size_t section) override {
        return sections_[section].header;
    }

    std::string titleForFooterInSection(TableView &, size_t section) override {
        return sections_[section].footer;
    }

    bool canEditRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return sections_[indexPath.section].editable;
    }

    bool canMoveRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return sections_[indexPath.section].editable;
    }

    std::optional<IndexPath> targetIndexPathForMoveFromRowAtIndexPath(
        TableView &, const IndexPath &from, const IndexPath &to
    ) override {
        // A row stays among those that can be edited.
        return sections_[to.section].editable ? to : from;
    }

    void moveRowAtIndexPath(TableView &, const IndexPath &from, const IndexPath &to) override {
        auto &source = sections_[from.section].rows;
        auto row = source[from.item];
        source.erase(source.begin() + from.item);
        auto &target = sections_[to.section].rows;
        target.insert(target.begin() + to.item, std::move(row));
    }

    void
    commitEditingStyle(TableView &table, TableViewCellEditingStyle, const IndexPath &indexPath) override {
        auto &rows = sections_[indexPath.section].rows;
        rows.erase(rows.begin() + indexPath.item);
        table.deleteRowsAtIndexPaths({indexPath}, TableViewRowAnimation::Left);
    }

    void didSelectRowAtIndexPath(TableView &table, const IndexPath &indexPath) override {
        table.deselectRowAtIndexPath(indexPath, true);
    }

    protected:
    void viewDidLoad() override {
        TableViewController::viewDidLoad();
        for (const auto style :
             {TableViewCellStyle::Default,
              TableViewCellStyle::Value1,
              TableViewCellStyle::Value2,
              TableViewCellStyle::Subtitle}) {
            tableView()->registerCell(std::to_string(static_cast<int>(style)), [style] {
                return std::make_shared<TableViewCell>(style);
            });
        }
        if (std::ranges::any_of(sections_, &DemoSection::editable)) {
            navigationItem()->setRightBarButtonItem(editButtonItem());
        }
    }

    std::vector<DemoSection> sections_;
};

// People by their initial, with the index along the edge.
class ContactsTable final : public DemoTable {
    public:
    ContactsTable() : DemoTable("Contacts", TableViewStyle::Plain, contacts()) {}

    std::vector<std::string> sectionIndexTitles(TableView &) override {
        std::vector<std::string> titles;
        for (const auto &section : sections_) {
            titles.push_back(section.header);
        }
        return titles;
    }

    private:
    static std::vector<DemoSection> contacts() {
        std::vector<DemoSection> sections;
        for (const char *name :
             {"Ada Lovelace",      "Alan Turing",       "Barbara Liskov",  "Claude Shannon",
              "Dennis Ritchie",    "Donald Knuth",      "Edsger Dijkstra", "Frances Allen",
              "Grace Hopper",      "Hedy Lamarr",       "Ivan Sutherland", "John Backus",
              "Joan Clarke",       "Katherine Johnson", "Ken Thompson",    "Lynn Conway",
              "Margaret Hamilton", "Niklaus Wirth",     "Ole-Johan Dahl",  "Peter Naur",
              "Radia Perlman",     "Shafi Goldwasser",  "Tony Hoare",      "Vint Cerf",
              "Whitfield Diffie"}) {
            const std::string initial(1, name[0]);
            if (sections.empty() || sections.back().header != initial) {
                sections.push_back({initial, {}, "", false});
            }
            sections.back().rows.push_back({name, ""});
        }
        return sections;
    }
};

std::vector<DemoSection> mailboxes() {
    using Accessory = TableViewCellAccessoryType;
    return {
        {"Mailboxes",
         {{"Inbox", "12", TableViewCellStyle::Value1, Accessory::DisclosureIndicator},
          {"Drafts", "2", TableViewCellStyle::Value1, Accessory::DisclosureIndicator},
          {"Sent", "", TableViewCellStyle::Value1, Accessory::DisclosureIndicator},
          {"Archive", "", TableViewCellStyle::Value1, Accessory::DisclosureIndicator}},
         "Swipe a row to delete it, or tap Edit to delete and rearrange them.",
         true},
        {"Networks",
         {{"Studio", "Connected", TableViewCellStyle::Subtitle, Accessory::DetailDisclosureButton},
          {"Library", "Saved", TableViewCellStyle::Subtitle, Accessory::DetailButton}},
         ""},
        {"Details",
         {{"mobile", "+1 (555) 010-0199", TableViewCellStyle::Value2},
          {"home", "12 Harbor Street", TableViewCellStyle::Value2}},
         ""},
        {"Sort By", {{"Date", "", TableViewCellStyle::Default, Accessory::Checkmark}, {"Sender"}}, ""},
    };
}

// Lists the styles; a row opens the table.
class TableStyles final : public DemoTable {
    public:
    TableStyles()
        : DemoTable(
              "Table View",
              TableViewStyle::InsetGrouped,
              {{"Styles",
                {row("Plain", "Contacts with an index"),
                 row("Grouped", "Edited, moved and swiped"),
                 row("Inset Grouped", "The same rows in cards")},
                ""}}
          ) {}

    void didSelectRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        const auto navigation = navigationController();
        if (!navigation) {
            return;
        }
        std::shared_ptr<ViewController> shown;
        if (indexPath.item == 0) {
            shown = std::make_shared<ContactsTable>();
        } else {
            const bool inset = indexPath.item == 2;
            shown = std::make_shared<DemoTable>(
                inset ? "Inset Grouped" : "Grouped",
                inset ? TableViewStyle::InsetGrouped : TableViewStyle::Grouped,
                mailboxes()
            );
        }
        navigation->pushViewController(shown, true);
    }

    private:
    static DemoRow row(std::string text, std::string detail) {
        return {
            std::move(text),
            std::move(detail),
            TableViewCellStyle::Subtitle,
            TableViewCellAccessoryType::DisclosureIndicator
        };
    }
};
} // namespace

std::shared_ptr<ViewController> makeTableViewDemoController() {
    return std::make_shared<TableStyles>();
}
