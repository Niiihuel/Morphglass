//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DatePicker/DatePickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"

using namespace morphglass;

std::shared_ptr<ViewController> makeDatePickerDemo() {
    const auto pane =
        [](std::string title, DatePickerMode mode, DatePickerStyle style, lightmorph::Size size) {
            auto picker = std::make_shared<DatePicker>();
            picker->setMode(mode);
            picker->setPreferredStyle(style);
            if (mode == DatePickerMode::CountDownTimer) {
                picker->setCountDownDuration(std::chrono::minutes(25));
            }
            return GalleryStagePane{.title = std::move(title), .content = picker, .size = size};
        };
    using Mode = DatePickerMode;
    using Style = DatePickerStyle;
    return makeGalleryStage(
        {pane("Compact", Mode::DateAndTime, Style::Compact, {240, 36}),
         pane("Wheels", Mode::DateAndTime, Style::Wheels, {360, 216}),
         pane("Calendar", Mode::Date, Style::Inline, {360, 340}),
         pane("Timer", Mode::CountDownTimer, Style::Wheels, {360, 216})}
    );
}
