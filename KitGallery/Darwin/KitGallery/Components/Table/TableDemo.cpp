//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Table/TableDemo.h"
#include "Morphglass/Controllers/InspectorController/InspectorController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/Table/Table.h"
#include <algorithm>

using namespace morphglass;

namespace {
struct Peak {
    std::string name;
    std::string province;
    int height;
    int year;
};

// The details of the selected row.
class PeakDetails final : public ViewController {
    public:
    void show(const Peak &peak) {
        form()->setSections({
            {"Peak",
             {FormRow::labeled("Name", peak.name),
              FormRow::labeled("Province", peak.province),
              FormRow::labeled("Height", std::to_string(peak.height) + " m"),
              FormRow::labeled("First Ascent", std::to_string(peak.year))},
             ""},
        });
    }

    protected:
    void loadView() override {
        setView(Form::create({{"Peak", {FormRow::labeled("Nothing selected", "")}, ""}}));
    }

    private:
    std::shared_ptr<Form> form() {
        return std::static_pointer_cast<Form>(view());
    }
};

class PeakTable final : public ViewController {
    public:
    std::function<void(const Peak &)> selected;

    protected:
    void loadView() override {
        const auto column = [this](std::string title, std::function<std::string(const Peak &)> value) {
            return TableColumn{
                .title = std::move(title),
                .value = [this, value = std::move(value)](size_t row) { return value(peaks_[row]); },
                .isSortable = true
            };
        };
        std::vector<TableColumn> columns{
            column("Name", [](const Peak &peak) { return peak.name; }),
            column("Province", [](const Peak &peak) { return peak.province; }),
            column("Height", [](const Peak &peak) { return std::to_string(peak.height) + " m"; }),
            column("First Ascent", [](const Peak &peak) { return std::to_string(peak.year); })
        };
        columns[2].width = 90;
        columns[2].alignment = TextAlignment::Right;
        columns[3].width = 110;
        columns[3].alignment = TextAlignment::Right;
        table_ = Table::create(std::move(columns), peaks_.size());
        table_->setSort(TableSort{2, false});
        table_->setSortHandler([this](const TableSort &sort) {
            std::ranges::stable_sort(peaks_, [&](const Peak &a, const Peak &b) {
                const auto &first = sort.isAscending ? a : b;
                const auto &second = sort.isAscending ? b : a;
                switch (sort.column) {
                    case 0:
                        return first.name < second.name;
                    case 1:
                        return first.province < second.province;
                    case 2:
                        return first.height < second.height;
                    default:
                        return first.year < second.year;
                }
            });
        });
        table_->setSelectionHandler([this] {
            if (const auto rows = table_->selectedRows(); !rows.empty() && selected) {
                selected(peaks_[rows.front()]);
            }
        });
        setView(table_);
    }

    private:
    std::vector<Peak> peaks_{
        {"Aconcagua", "Mendoza", 6961, 1897},
        {"Ojos del Salado", "Catamarca", 6893, 1937},
        {"Pissis", "Catamarca", 6793, 1937},
        {"Llullaillaco", "Salta", 6739, 1952},
        {"Mercedario", "San Juan", 6720, 1934},
        {"Tupungato", "Mendoza", 6570, 1897},
        {"Lanín", "Neuquén", 3776, 1897},
        {"Tronador", "Río Negro", 3491, 1934},
        {"Fitz Roy", "Santa Cruz", 3405, 1952},
        {"Torre", "Santa Cruz", 3128, 1974}
    };
    std::shared_ptr<Table> table_;
};
} // namespace

std::shared_ptr<ViewController> makeTableDemo() {
    auto table = std::make_shared<PeakTable>();
    auto details = std::make_shared<PeakDetails>();
    auto inspector = std::make_shared<InspectorController>(table, details);
    table->selected = [weak = std::weak_ptr(inspector), details](const Peak &peak) {
        if (const auto controller = weak.lock()) {
            details->show(peak);
            controller->setInspectorPresented(true);
        }
    };
    inspector->navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    auto toggle = std::make_shared<BarButtonItem>("", [weak = std::weak_ptr(inspector)](auto &&...) {
        if (const auto controller = weak.lock()) {
            controller->setInspectorPresented(!controller->isInspectorPresented());
        }
    });
    toggle->setImage(Image::systemNamed("info.circle"));
    inspector->navigationItem()->setRightBarButtonItem(toggle);
    return inspector;
}
