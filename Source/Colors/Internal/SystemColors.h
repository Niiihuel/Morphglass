//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Scene/Color.h"
#include <array>
#include <cstdint>
#include <optional>

namespace morphglass::detail {
enum class SystemColor : uint8_t {
    SystemRed,
    SystemOrange,
    SystemYellow,
    SystemGreen,
    SystemMint,
    SystemTeal,
    SystemCyan,
    SystemBlue,
    SystemIndigo,
    SystemPurple,
    SystemPink,
    SystemBrown,
    SystemGray,
    SystemGray2,
    SystemGray3,
    SystemGray4,
    SystemGray5,
    SystemGray6,
    Label,
    SecondaryLabel,
    TertiaryLabel,
    QuaternaryLabel,
    Link,
    PlaceholderText,
    Separator,
    OpaqueSeparator,
    SystemBackground,
    SecondarySystemBackground,
    TertiarySystemBackground,
    SystemGroupedBackground,
    SecondarySystemGroupedBackground,
    TertiarySystemGroupedBackground,
    SystemFill,
    SecondarySystemFill,
    TertiarySystemFill,
    QuaternarySystemFill,
};

// Variants in the order (style Light, Dark) x (contrast Normal, High) x (level Base, Elevated):
// index = 4 * dark + 2 * highContrast + elevated.
using SystemColorVariants = std::array<lightmorph::Color, 8>;

const SystemColorVariants &systemColorVariants(SystemColor color);

// The same name stands for another color on the Mac.
struct MacColor {
    lightmorph::Color light;
    lightmorph::Color dark;
    // With more contrast.
    lightmorph::Color highLight;
    lightmorph::Color highDark;
};

std::optional<MacColor> macSystemColor(SystemColor color);
} // namespace morphglass::detail
