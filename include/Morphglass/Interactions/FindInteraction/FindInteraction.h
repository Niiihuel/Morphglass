//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Events/KeyCommand/KeyCommand.h"
#include "Morphglass/Interactions/Interaction.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class TextView;

// Searches a content and shows what it finds.
class FindSession {
    public:
    struct Options {
        bool matchesCase = false;
        bool wholeWords = false;
    };

    virtual ~FindSession() = default;

    // An empty text finds nothing.
    virtual void search(const std::string &text, const Options &options) = 0;

    virtual size_t resultCount() const = 0;

    // The one that is highlighted.
    virtual std::optional<size_t> currentResult() const = 0;

    // Goes around at the ends.
    virtual void highlightNext(bool backwards) = 0;

    virtual bool supportsReplacement() const {
        return false;
    }

    // Replaces the highlighted result, and goes on to the next one.
    virtual void replaceCurrent([[maybe_unused]] const std::string &text) {}

    virtual void replaceAll([[maybe_unused]] const std::string &text) {}

    // The search ends, and nothing stays highlighted.
    virtual void end() = 0;
};

// Shows a bar to find text in its view, over the bottom of it, and to replace what is found.
class FindInteraction final : public Interaction {
    public:
    explicit FindInteraction(std::shared_ptr<FindSession> session);

    ~FindInteraction() override;

    static std::shared_ptr<FindInteraction> forTextView(const std::shared_ptr<TextView> &view);

    // Shows the bar, or turns replacing on or off while it shows.
    void presentFindNavigator(bool showingReplace = false);

    void dismissFindNavigator();

    bool isFindNavigatorVisible() const;

    const std::string &searchText() const {
        return text_;
    }

    void setSearchText(std::string text);

    const FindSession::Options &options() const {
        return options_;
    }

    void setOptions(FindSession::Options options);

    void findNext();

    void findPrevious();

    const std::shared_ptr<FindSession> &session() const {
        return session_;
    }

    // The content is not the one that was searched.
    void contentDidChange();

    // The content moved, or has another size.
    void contentDidLayout();

    // Find, find and replace, and going to the next result and to the previous one.
    std::vector<KeyCommand> keyCommands() const;

    void willMoveToView(const std::shared_ptr<View> &view) override;

    private:
    class Navigator;

    void search();

    void placeNavigator();

    std::shared_ptr<FindSession> session_;
    std::string text_;
    FindSession::Options options_;
    bool replacing_ = false;
    // What the bar adds to the bottom inset of a content that scrolls.
    double covered_ = 0;
    std::shared_ptr<Navigator> navigator_;
};
} // namespace morphglass
