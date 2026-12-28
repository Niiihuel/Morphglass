//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/PasteControl/PasteControl.h"
#include "Morphglass/Application/Pasteboard.h"
#include "Morphglass/Text/Localization/Localization.h"

namespace morphglass {
std::shared_ptr<PasteControl> PasteControl::create(Handler handler, PasteControlDisplayMode displayMode) {
    auto control = std::make_shared<PasteControl>();
    control->displayMode_ = displayMode;
    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Filled;
    // Measured from UIKit in iOS 27.
    configuration.cornerRadius = 6;
    if (displayMode != PasteControlDisplayMode::LabelOnly) {
        configuration.image = Image::systemNamed(
            "doc.on.clipboard.fill", ImageSymbolConfiguration::withScale(ImageSymbolScale::Medium)
        );
        configuration.imagePadding = 4.5;
    }
    if (displayMode != PasteControlDisplayMode::IconOnly) {
        configuration.title = Localization::text("Paste");
    }
    control->setConfiguration(std::move(configuration));
    control->setAction([handler = std::move(handler)](const std::shared_ptr<Control> &) {
        Pasteboard::general().loadString([handler](std::string text) {
            // Nothing to paste.
            if (handler && !text.empty()) {
                handler(std::move(text));
            }
        });
    });
    return control;
}
} // namespace morphglass
