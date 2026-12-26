//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/SharedItem.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Control;
class Label;
class ImageView;
class ScrollView;

// Something to do with what is shared.
struct Activity {
    enum class Category {
        // An app or a person to send it to, in the row at the top.
        Share,
        Action
    };

    using Items = std::vector<SharedItem>;

    // The ones that every platform has.
    static const std::string copyIdentifier;
    static const std::string openIdentifier;
    static const std::string mailIdentifier;

    std::string identifier;
    std::string title;
    std::shared_ptr<const Image> image;
    std::function<void(const Items &)> perform;
    Category category = Category::Action;
    // Fills the icon of an app. Without it the icon is of glass or, for an app, its image fills it.
    std::optional<Color> color;
    // Nothing always can.
    std::function<bool(const Items &)> canPerform;
};

// Offers what can be done with some items: the app's own activities, and copying, opening and mailing them.
// Present it as a popover from a view, which is a sheet where the width is compact. shortcut: the system's
// own share sheets, the browser's and Android's, are not opened, use them when their hosts can.
class ActivityViewController : public ViewController {
    public:
    // The activity that was performed, or nothing when it was dismissed.
    using CompletionHandler = std::function<void(const std::optional<std::string> &activity)>;

    // The first item titles the sheet.
    explicit ActivityViewController(std::vector<SharedItem> items, std::vector<Activity> activities = {});

    ~ActivityViewController() override;

    // Before the view loads.
    void setExcludedActivities(std::vector<std::string> identifiers) {
        excluded_ = std::move(identifiers);
    }

    void setCompletionHandler(CompletionHandler handler) {
        completion_ = std::move(handler);
    }

    // Presents it over the controller that has the view: a popover from it, or a sheet of half the height.
    static void presentFromView(const std::shared_ptr<ActivityViewController> &controller, View &source);

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidDisappear(bool animated) override;

    void prepareSheet(SheetPresentationController &sheet) override;

    private:
    std::vector<Activity> available(Activity::Category category) const;

    std::shared_ptr<Control> makeCell(const Activity &activity);

    void showAll();

    void finish(const Activity &activity);

    // Places everything and gives the height it takes.
    double layoutContent(double width);

    // Makes up for that of the sheet it is in.
    double contentScale();

    // Asks for the height of the content.
    void updatePreferredSize();

    std::vector<SharedItem> items_;
    std::vector<Activity> activities_;
    std::vector<std::string> excluded_;
    CompletionHandler completion_;
    bool completed_ = false;
    bool showsAll_ = false;
    bool inSheet_ = false;
    double contentHeight_ = 0;
    std::shared_ptr<ScrollView> scroll_;
    std::shared_ptr<ScrollView> apps_;
    std::shared_ptr<View> preview_;
    std::shared_ptr<ImageView> previewImage_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    // Below the header and below the apps.
    std::array<std::shared_ptr<View>, 2> lines_;
    std::vector<std::shared_ptr<Control>> appCells_;
    std::vector<std::shared_ptr<Control>> actionCells_;
    std::shared_ptr<Control> more_;
};
} // namespace morphglass
