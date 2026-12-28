//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <string>

namespace morphglass {
// The system's clipboard, for text. The platform host connects it; without a host it keeps the text within
// the process.
class Pasteboard final {
    public:
    using Completion = std::function<void(std::string)>;

    static Pasteboard &general();

    void setString(std::string text);

    // Whether there is text to paste, which no system asks the user about. True where the system does not
    // say.
    bool hasString() const;

    // Gives the text in UTF-8, empty when there is none. A browser and an iPhone may ask the user first and
    // answer later; the other platforms answer before this returns.
    void loadString(Completion completion) const;

    // How the host writes to and reads from the system. Empty functions disconnect it.
    void setSystem(
        std::function<void(const std::string &)> write,
        std::function<void(Completion)> read,
        std::function<bool()> has = {}
    );

    private:
    Pasteboard() = default;

    std::string text_;
    std::function<void(const std::string &)> write_;
    std::function<void(Completion)> read_;
    std::function<bool()> has_;
};
} // namespace morphglass
