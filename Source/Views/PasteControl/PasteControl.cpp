//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Views/PasteControl/PasteControl.h"
#include "UiUi/Application/Pasteboard.h"

namespace uiui {
std::shared_ptr<PasteControl> PasteControl::create(Handler handler, PasteControlDisplayMode displayMode) {
    auto control = std::make_shared<PasteControl>();
    control->displayMode_ = displayMode;
    ButtonConfiguration configuration;
    configuration.style = ButtonConfiguration::Style::Filled;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    if (displayMode != PasteControlDisplayMode::LabelOnly) {
        configuration.image = Image::systemNamed("doc.on.clipboard");
        configuration.imagePadding = 6;
    }
    if (displayMode != PasteControlDisplayMode::IconOnly) {
        configuration.title = "Paste";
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
} // namespace uiui
