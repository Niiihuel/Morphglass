//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/BackgroundConfiguration/BackgroundConfiguration.h"
#include "Morphglass/Views/CollectionView/CellConfigurationState.h"
#include "Morphglass/Views/CollectionView/CollectionReusableView.h"
#include "Morphglass/Views/ContentConfiguration/ContentConfiguration.h"
#include "Morphglass/Views/View/CornerMask.h"
#include <functional>
#include <optional>

namespace morphglass {
namespace detail::list {
class SwipeActionController;
}

// A collection view item cell. Add content to contentView(), or describe it with a
// content configuration, whose view then becomes the content view. The background view sits below
// the selected background view, which sits below the content view; the selected background view
// shows while the cell is selected or highlighted. A background configuration replaces both.
// Configurations follow the cell's state on every configuration update. Cells size themselves with
// their content view's sizeThatFits.
class CollectionViewCell : public CollectionReusableView {
    public:
    using ConfigurationUpdateHandler =
        std::function<void(CollectionViewCell &, const CellConfigurationState &)>;

    CollectionViewCell();

    ~CollectionViewCell() override;

    // Created on first access and sized to the cell's bounds.
    std::shared_ptr<View> contentView();

    // The content view if it exists, without creating it.
    const std::shared_ptr<View> &contentViewIfLoaded() const {
        return contentView_;
    }

    const std::shared_ptr<View> &backgroundView() const {
        return backgroundView_;
    }

    void setBackgroundView(std::shared_ptr<View> view);

    const std::shared_ptr<View> &selectedBackgroundView() const {
        return selectedBackgroundView_;
    }

    void setSelectedBackgroundView(std::shared_ptr<View> view);

    bool isSelected() const {
        return selected_;
    }

    virtual void setSelected(bool selected);

    bool isHighlighted() const {
        return highlighted_;
    }

    virtual void setHighlighted(bool highlighted);

    // The traits and states the next configuration update receives.
    virtual CellConfigurationState configurationState() const;

    // While it is in a collection view, which chooses among those that can be selected.
    bool canBecomeFocused() const override;

    void focusDidChange(bool focused) override;

    // Inside the cell, which its neighbors touch.
    std::optional<FocusEffect> focusEffect() const override;

    // Requests a configuration update. Inside an animation scope the update runs immediately, so
    // its changes animate; otherwise it runs before the cell's next layout.
    void setNeedsUpdateConfiguration();

    // Runs any pending configuration update now.
    void updateConfigurationIfNeeded();

    // Called with the current state for each configuration update; the handler runs afterwards.
    virtual void updateConfiguration(const CellConfigurationState &state);

    const ConfigurationUpdateHandler &configurationUpdateHandler() const {
        return configurationUpdateHandler_;
    }

    void setConfigurationUpdateHandler(ConfigurationUpdateHandler handler);

    // MARK: Configurations

    const std::shared_ptr<const ContentConfiguration> &contentConfiguration() const {
        return contentConfiguration_;
    }

    // Shows the configuration in the content view, replacing the content view when it cannot.
    void setContentConfiguration(std::shared_ptr<const ContentConfiguration> configuration);

    bool automaticallyUpdatesContentConfiguration() const {
        return automaticallyUpdatesContentConfiguration_;
    }

    void setAutomaticallyUpdatesContentConfiguration(bool updates) {
        automaticallyUpdatesContentConfiguration_ = updates;
    }

    const std::optional<BackgroundConfiguration> &backgroundConfiguration() const {
        return backgroundConfiguration_;
    }

    // Draws the configuration in place of the background views.
    void setBackgroundConfiguration(std::optional<BackgroundConfiguration> configuration);

    bool automaticallyUpdatesBackgroundConfiguration() const {
        return automaticallyUpdatesBackgroundConfiguration_;
    }

    void setAutomaticallyUpdatesBackgroundConfiguration(bool updates) {
        automaticallyUpdatesBackgroundConfiguration_ = updates;
    }

    // The content view's fitting size.
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    void prepareForReuse() override;

    bool accessibilityActivate() override;

    protected:
    // One that can be chosen. Of the others, what is within them.
    bool isAccessibilityElementByDefault() const override;

    AccessibilityTraits defaultAccessibilityTraits() const override;

    std::vector<AccessibilityCustomAction> defaultAccessibilityCustomActions() const override;

    void layoutSubviews() override;

    void applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) override;

    // The background drawn while no background configuration is set; none by default. List cells
    // override this to return their list's defaultBackgroundConfiguration().
    virtual std::optional<BackgroundConfiguration> automaticBackgroundConfiguration() const;

    // Draws the set or automatic background configuration for the state.
    void updateSystemBackground(const CellConfigurationState &state);

    // The corners of the cell a list rounds, from its layout attributes.
    CornerMask listMaskedCorners() const {
        return listMaskedCorners_;
    }

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    // The collection view and its item, if it can be chosen. Also from a section that scrolls by itself.
    std::optional<std::pair<std::shared_ptr<CollectionView>, IndexPath>> selectableItem() const;

    std::optional<std::pair<std::shared_ptr<CollectionView>, IndexPath>> item() const;

    friend class CollectionView;
    friend class CollectionViewLayout;
    friend class detail::list::SwipeActionController;

    void setSwiped(bool swiped);

    // Whether it is on its way back to its place: it no longer looks swiped.
    void setSwipeReturns(bool returns);

    lightmorph::Point centerForLayoutInsets() const override;

    // The cell is highlighted or selected and its fill differs from the fill of its normal state, or its
    // selected background view shows.
    bool backgroundFillIsCustomized() const;

    // A 0.3 second spring without bounce when animated.
    void updateSelected(bool selected, bool animated);

    void updateHighlighted(bool highlighted, bool animated);

    void setEditing(bool editing);

    void setDragState(CellDragState drag, CellDropState drop);

    void updateBackgroundView();

    void performConfigurationUpdate();

    void installContentView(std::shared_ptr<View> view);

    std::shared_ptr<View> contentView_;
    std::shared_ptr<const ContentConfiguration> contentConfiguration_;
    std::optional<BackgroundConfiguration> backgroundConfiguration_;
    bool automaticallyUpdatesContentConfiguration_ = true;
    bool automaticallyUpdatesBackgroundConfiguration_ = true;
    CornerMask listMaskedCorners_ = CornerMask::All;
    std::optional<double> listCornerRadius_;
    std::shared_ptr<View> backgroundView_;
    std::shared_ptr<View> selectedBackgroundView_;
    // The fill the background configuration last drew, and the one it drew in the normal state.
    std::optional<Color> appliedFill_;
    std::optional<Color> normalFill_;
    ConfigurationUpdateHandler configurationUpdateHandler_;
    bool swiped_ = false;
    bool swipeReturns_ = false;
    CellDragState dragState_ = CellDragState::None;
    CellDropState dropState_ = CellDropState::None;
    bool selected_ = false;
    bool highlighted_ = false;
    bool editing_ = false;
    bool needsConfigurationUpdate_ = true;
};

} // namespace morphglass
