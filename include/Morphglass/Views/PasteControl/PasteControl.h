//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Button/Button.h"
#include <functional>
#include <memory>
#include <string>

namespace morphglass {
enum class PasteControlDisplayMode { IconAndLabel, IconOnly, LabelOnly };

// A button that hands over the pasteboard's text.
class PasteControl : public Button {
    public:
    using Handler = std::function<void(std::string text)>;

    static std::shared_ptr<PasteControl>
    create(Handler handler, PasteControlDisplayMode displayMode = PasteControlDisplayMode::IconAndLabel);

    PasteControlDisplayMode displayMode() const {
        return displayMode_;
    }

    private:
    PasteControlDisplayMode displayMode_ = PasteControlDisplayMode::IconAndLabel;
};
} // namespace morphglass
