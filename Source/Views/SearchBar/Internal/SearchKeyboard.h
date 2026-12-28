//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass::detail {
// The row of letters that a television has under its search field, for a remote. The field itself takes the
// text of a keyboard and of the system.
class SearchKeyboard final : public View {
    public:
    static constexpr double height = 66;

    // What it calls with a text to add, and without one to take the last character away.
    using Handler = std::function<void(const std::string &)>;

    static std::shared_ptr<SearchKeyboard> create(Handler handler);

    protected:
    void layoutSubviews() override;

    private:
    class Key;

    void press(size_t index);

    void showTitles();

    Handler handler_;
    // The one that changes the others, the space, the characters and the one that deletes.
    std::vector<std::shared_ptr<Key>> keys_;
    bool showsSymbols_ = false;
};
} // namespace morphglass::detail
