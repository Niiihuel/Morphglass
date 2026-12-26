//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"

namespace morphglass {
class PageControl;
class PageViewController;

// Provides the pages beside one. They are asked for as pages settle, so make a page when it is asked for.
class PageViewControllerDataSource {
    public:
    virtual ~PageViewControllerDataSource() = default;

    // Null at the first page, as after the last.
    virtual std::shared_ptr<ViewController>
    viewControllerBefore(PageViewController &pages, const std::shared_ptr<ViewController> &controller) = 0;

    virtual std::shared_ptr<ViewController>
    viewControllerAfter(PageViewController &pages, const std::shared_ptr<ViewController> &controller) = 0;

    // A count shows a page control below horizontal pages. Zero, the default, shows none.
    virtual size_t presentationCount(PageViewController &pages) {
        return 0;
    }

    virtual size_t presentationIndex(PageViewController &pages) {
        return 0;
    }
};

class PageViewControllerDelegate {
    public:
    virtual ~PageViewControllerDelegate() = default;

    // A drag begins to show a page.
    virtual void
    willTransitionTo(PageViewController &pages, const std::shared_ptr<ViewController> &controller) {}

    // A drag that showed a page settled, on it when `completed` or back on the previous one.
    virtual void didFinishTransitionFrom(
        PageViewController &pages, const std::shared_ptr<ViewController> &previous, bool completed
    ) {}
};

enum class PageViewControllerNavigationDirection { Forward, Reverse };

// Shows one controller at a time and swipes between it and its neighbors, which scroll beside it.
// UIPageViewController's page curl is not modeled.
class PageViewController : public ViewController, public ScrollViewDelegate {
    public:
    explicit PageViewController(Axis navigationOrientation = Axis::Horizontal, double interPageSpacing = 0);

    ~PageViewController() override;

    Axis navigationOrientation() const {
        return orientation_;
    }

    const std::shared_ptr<ViewController> &visibleViewController() const {
        return current_;
    }

    // Shows a page, scrolling in the direction when animated. A second call during the animation ends the
    // first at once. `completion` receives whether the page arrived by animation without being interrupted,
    // or at once.
    void setViewController(
        const std::shared_ptr<ViewController> &controller,
        PageViewControllerNavigationDirection direction = PageViewControllerNavigationDirection::Forward,
        bool animated = false,
        Completion completion = {}
    );

    void setDataSource(const std::shared_ptr<PageViewControllerDataSource> &source);

    std::shared_ptr<PageViewControllerDataSource> dataSource() const {
        return dataSource_.lock();
    }

    void setDelegate(const std::shared_ptr<PageViewControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<PageViewControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    // Asks for the neighbors, the count and the index again.
    void reloadData();

    // MARK: ScrollViewDelegate

    void scrollViewDidScroll(ScrollView &scrollView) override;

    void scrollViewWillBeginDragging(ScrollView &scrollView) override;

    void scrollViewDidEndDragging(ScrollView &scrollView, bool willDecelerate) override;

    void scrollViewDidEndDecelerating(ScrollView &scrollView) override;

    void scrollViewDidEndScrollingAnimation(ScrollView &scrollView) override;

    protected:
    void loadView() override;

    void viewDidLoad() override;

    void viewWillLayoutSubviews() override;

    std::vector<std::shared_ptr<ViewController>> childrenForAppearanceForwarding() const override;

    private:
    class PageScrollView;

    // The distance between pages, and the scroll position along the axis.
    double step() const;

    double position() const;

    void setPosition(double position);

    void addPage(const std::shared_ptr<ViewController> &controller);

    void removePage(const std::shared_ptr<ViewController> &controller);

    // Places the pages and keeps the current one `offset` away from its resting place.
    void layoutPages(double offset);

    // Replaces the neighbors with those the data source gives.
    void loadNeighbors();

    // Tells the page that scrolls in, and the current one, that they appear and disappear.
    void setIncoming(const std::shared_ptr<ViewController> &controller);

    // Makes the page nearest the scroll position the current one.
    void settle(bool interrupted = false);

    void updatePageControl();

    Axis orientation_;
    double spacing_;
    std::shared_ptr<PageScrollView> scrollView_;
    std::shared_ptr<PageControl> pageControl_;
    std::shared_ptr<ViewController> before_;
    std::shared_ptr<ViewController> current_;
    std::shared_ptr<ViewController> after_;
    std::shared_ptr<ViewController> incoming_;
    std::weak_ptr<PageViewControllerDataSource> dataSource_;
    std::weak_ptr<PageViewControllerDelegate> delegate_;
    // The completion of an animated setViewController.
    Completion completion_;
    bool animating_ = false;
    bool dragged_ = false;
    bool placing_ = false;
};
} // namespace morphglass
