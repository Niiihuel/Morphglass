//
//  Created by ktiays on 2026/11/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/PickerView/PickerViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <vector>

namespace {
using namespace morphglass;

constexpr std::array weekdays{"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
constexpr std::array months{
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

enum class Sample { Time, Date, Views };

class PickerSample final : public View, public PickerViewDataSource, public PickerViewDelegate {
    public:
    explicit PickerSample(Sample sample, std::vector<int> rows) : sample_(sample), rows_(std::move(rows)) {}

    void configure() {
        const auto self = std::static_pointer_cast<PickerSample>(shared_from_this());
        picker_->setDataSource(self);
        picker_->setDelegate(self);
        addSubview(picker_);
        picker_->reloadAllComponents();
        for (size_t component = 0; component < rows_.size(); ++component) {
            picker_->selectRow(rows_[component], component);
        }
    }

    int numberOfComponents(PickerView &) override {
        return rows_.size();
    }

    int numberOfRowsInComponent(PickerView &, int component) override {
        switch (sample_) {
            case Sample::Time:
                return component == 0 ? 24 : 60;
            case Sample::Date:
                return component == 0 ? months.size() : component == 1 ? daysInMonth() : 20;
            case Sample::Views:
                return weekdays.size();
        }
        return 0;
    }

    std::optional<double> widthForComponent(PickerView &, int component) override {
        if (sample_ == Sample::Date) {
            constexpr std::array widths{90.0, 54.0, 84.0};
            return widths[component];
        }
        return std::nullopt;
    }

    std::optional<double> rowHeightForComponent(PickerView &, int) override {
        return sample_ == Sample::Views ? std::optional(40.0) : std::nullopt;
    }

    std::string titleForRow(PickerView &, int row, int component) override {
        switch (sample_) {
            case Sample::Time:
                return (row < 10 ? "0" : "") + std::to_string(row);
            case Sample::Date:
                return component == 0 ? months[row] : std::to_string(component == 1 ? row + 1 : 2020 + row);
            case Sample::Views:
                return weekdays[row];
        }
        return {};
    }

    std::shared_ptr<View>
    viewForRow(PickerView &picker, int row, int component, const std::shared_ptr<View> &reuse) override {
        if (sample_ != Sample::Views) {
            return nullptr;
        }
        auto label = std::dynamic_pointer_cast<Label>(reuse);
        if (!label) {
            label = std::make_shared<Label>();
            label->setFont(Font::systemFont(17, FontWeight::Semibold));
            label->setTextAlignment(TextAlignment::Center);
            label->setBackgroundColor(Color::secondarySystemFill());
            label->layer()->setCornerRadius(7);
            label->setClipsToBounds(true);
        }
        label->setText(titleForRow(picker, row, component));
        const auto width = label->sizeThatFits({300, 28}).width + 18;
        label->setBounds({0, 0, width, 28});
        return label;
    }

    // Without the days that the month does not have.
    void didSelectRow(PickerView &, int row, int component) override {
        rows_[component] = row;
        if (sample_ == Sample::Date && component != 1) {
            rows_[1] = std::min(rows_[1], daysInMonth() - 1);
            picker_->reloadComponent(1);
            picker_->selectRow(rows_[1], 1);
        }
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        picker_->setFrame({0, 0, bounds().size.width, bounds().size.height});
    }

    private:
    int daysInMonth() const {
        const auto month = std::chrono::year{2020 + rows_[2]} / (rows_[0] + 1);
        return static_cast<unsigned>((month / std::chrono::last).day());
    }

    Sample sample_;
    std::vector<int> rows_;
    std::shared_ptr<PickerView> picker_ = std::make_shared<PickerView>();
};
} // namespace

std::shared_ptr<ViewController> makePickerViewDemo() {
    const auto pane = [](std::string title, Sample kind, std::vector<int> rows) {
        auto sample = std::make_shared<PickerSample>(kind, std::move(rows));
        sample->configure();
        return GalleryStagePane{
            .title = std::move(title), .content = sample, .size = lightmorph::Size{320, 216}
        };
    };
    return makeGalleryStage(
        {pane("Time", Sample::Time, {12, 30}),
         pane("Date", Sample::Date, {10, 23, 6}),
         pane("Views", Sample::Views, {2})}
    );
}
