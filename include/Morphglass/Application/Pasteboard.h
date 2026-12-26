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

    // Gives the text in UTF-8, empty when there is none. The browser asks the user first and answers later;
    // the other platforms answer before this returns.
    void loadString(Completion completion) const;

    // How the host writes to and reads from the system. Empty functions disconnect it.
    void setSystem(std::function<void(const std::string &)> write, std::function<void(Completion)> read);

    private:
    Pasteboard() = default;

    std::string text_;
    std::function<void(const std::string &)> write_;
    std::function<void(Completion)> read_;
};
} // namespace morphglass
