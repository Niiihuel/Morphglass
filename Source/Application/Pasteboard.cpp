//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Application/Pasteboard.h"
#include <utility>

namespace morphglass {
Pasteboard &Pasteboard::general() {
    static Pasteboard pasteboard;
    return pasteboard;
}

void Pasteboard::setString(std::string text) {
    if (write_) {
        write_(text);
    } else {
        text_ = std::move(text);
    }
}

void Pasteboard::loadString(Completion completion) const {
    if (read_) {
        read_(std::move(completion));
    } else {
        completion(text_);
    }
}

void Pasteboard::setSystem(
    std::function<void(const std::string &)> write, std::function<void(Completion)> read
) {
    write_ = std::move(write);
    read_ = std::move(read);
}
} // namespace morphglass
