//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Source/Animation/Morph/LiquidMorphAnimation/LiquidMorphAnimation.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <functional>
#include <memory>
#include <optional>

namespace morphglass {
class MultiLayerAssertion;
class TraitCollection;
class View;
} // namespace morphglass

namespace morphglass::detail::contextMenu {
class LiquidMorphAnimationContext;

// The source's group and tapped item as laid out now, in the window.
struct ContextMenuSourceLayout {
    lightmorph::Rect groupRect;
    lightmorph::Rect itemRect;
};

// The glass group that a menu or a popover grows out of, in window coordinates.
struct MorphSource {
    // The whole glass group's layout frame, which the menu hides while it is shown. A dismissal
    // replaces it with the group's frame at that time (resolveLayout).
    lightmorph::Rect groupRect;
    // The group as presented when the menu was requested, with its flex scale: the menu is placed
    // against it, and the morph's group blob starts from it (resolvedSourcePreview, captured once).
    lightmorph::Rect presentedGroupRect;
    // The tapped item's bounds: the pivot the morph passes through. Its height sets the circle
    // the menu grows out of.
    lightmorph::Rect itemRect;
    // The group's corner radius; empty for a capsule.
    std::optional<double> groupCornerRadius;
    // The view that draws the group's content, and the group's origin in its coordinates. The
    // morph shows it through a portal that hides it in place.
    std::weak_ptr<View> groupContent;
    lightmorph::Point groupContentOrigin;
    std::weak_ptr<View> groupReparentingContainer;
    // The group's glass, which the menu's comes from and returns to. Regular and without a tint when empty.
    std::shared_ptr<const GlassEffect> groupGlass;
    // Hides the group's glass while the menu is shown.
    std::function<void(bool)> setGlassHidden;
    // Lays the source out and answers its current group and item frames; empty when the source has
    // left its window. Dismissal morphs back to these resolved frames.
    std::function<std::optional<ContextMenuSourceLayout>()> resolveLayout;
};

// What the group becomes.
struct MorphDestination {
    // Shown through the morph, and hidden in place, while it runs.
    std::shared_ptr<View> content;
    std::shared_ptr<View> container;
    // In the window, which the morph covers.
    lightmorph::Rect frame;
    lightmorph::Size windowSize;
    double cornerRadius = 0;
    // Whether it hangs down from its source rather than rising from it.
    bool hangsDown = true;
};

// The morph of a glass group in a bar, or of a button, into what one of its items presents, and back. With
// less motion nothing moves: one fades out where it is as the other fades in.
class SourceMorph {
    public:
    static constexpr morph::SpringParameters presentationSpring{0.8, 0.32};
    static constexpr morph::SpringParameters dismissalSpring{0.85, 0.35};

    // The owner of the source outlives the morph.
    explicit SourceMorph(MorphSource &source);

    ~SourceMorph();

    SourceMorph(const SourceMorph &) = delete;
    SourceMorph &operator=(const SourceMorph &) = delete;

    // Adds what hides the source to a view that is in the window as long as what is presented.
    void installIn(const std::shared_ptr<View> &container);

    // Hides the source while something of it is presented.
    void hideSource();

    // The morph goes on hiding it until it is over.
    void endSourceHiding();

    // Takes the source's layout as it is now; true when it changed.
    bool updateSourceLayout();

    // From where it is, when it runs already.
    void start(const MorphDestination &destination, bool expanding);

    // What is presented leaves with this, as the glass returns to the source. It stays where it is when it
    // only fades.
    void animateReturn(const std::function<void()> &animations);

    void setWindowSize(lightmorph::Size size);

    // Whether there is more to come.
    bool advance(double delta);

    // Whether the shapes have yet to settle; the material may.
    bool isMoving();

    bool isRunning() const {
        return running_;
    }

    // Whether its glass stands for the destination's, which it does not when it only fades.
    bool replacesGlass() const {
        return running_ && !fades_;
    }

    // 0 at the source, 1 at the destination; may overshoot.
    double progress() const {
        return fades_ ? presence_.value() : morph_.progress();
    }

    // Shows the glass between the destination's and the source's.
    void updateGlass(const glass::ResolvedGlass &destination, const TraitCollection &traits);

    // The presentation is over: the views of the morph go.
    void rest();

    // The dismissal is over: the source is back.
    void finish();

    std::shared_ptr<glass::GlassGroupView> glassView() const;

    const std::shared_ptr<LiquidMorphAnimationContext> &context() const {
        return context_;
    }

    private:
    void startFade(const MorphDestination &destination, bool expanding);

    void updateFade();

    void restoreSourceGlass();

    MorphSource &source_;
    std::shared_ptr<LiquidMorphAnimationContext> context_;
    morph::LiquidMorphAnimation morph_;
    // hideSourcePreview's alpha override on the group's glass interaction view: a replay that hides its
    // source in place so portals of that view ignore its own opacity.
    std::shared_ptr<View> concealer_;
    // Keeps the group's outermost layer, the replayed and hidden one, stable while the menu shows it.
    std::shared_ptr<MultiLayerAssertion> multiLayerAssertion_;
    // The morph glass's material progress from the destination's (0) to the group's (1).
    SpringState glassMaterial_;
    bool running_ = false;
    // Less motion was asked for when it began.
    bool fades_ = false;
    SpringState presence_;
    SpringState sourcePresence_;
    // The source's content while it fades, over its glass.
    std::shared_ptr<View> fadingSource_;
    std::weak_ptr<View> fadingDestination_;
    // Whether it hides its source group's glass (source_.setGlassHidden), from its presentation to
    // the end of its dismissal.
    bool hidesSourceGlass_ = false;
    // A dismissal has begun at least once; later morphs start from the group's layout frame.
    bool returned_ = false;
};
} // namespace morphglass::detail::contextMenu
