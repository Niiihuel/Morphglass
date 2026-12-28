//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"

namespace morphglass::detail {
Color controlForegroundColor();

// A dynamic color that resolves `color` with the traits and takes its white level, at most.6 outside the
// dark appearance, with the color's alpha scaled by.45, or.35 in the dark appearance.
Color disabledColorForColor(const Color &color);

// The background a component has of its own: systemBackground, or systemGroupedBackground when `grouped`, and
// none on a glass, which shows instead.
Color surfaceColor(bool grouped = false);

// What the Mac marks the place of a drop with: its selectedContentBackgroundColor, measured on macOS 27.
Color selectedContentColor();

// What is drawn over the tint of a bar's prominent button, which is light in the dark appearance with more
// contrast.
Color prominentForegroundColor();

// The background of a badge, whose white text is always legible: with more contrast, the light appearance's.
Color badgeColor();

// The disabled color derived from the default systemBlue tint across appearances.
Color disabledColor();
} // namespace morphglass::detail
