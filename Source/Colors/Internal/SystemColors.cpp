//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Colors/Internal/SystemColors.h"
#include <cstddef>

namespace morphglass::detail {
namespace {
constexpr std::array<SystemColorVariants, 36> table{
    // systemRed
    SystemColorVariants{
        lightmorph::Color{1, 56 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{1, 56 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{233 / 255.f, 21 / 255.f, 45 / 255.f, 1},
        lightmorph::Color{233 / 255.f, 21 / 255.f, 45 / 255.f, 1},
        lightmorph::Color{1, 66 / 255.f, 69 / 255.f, 1},
        lightmorph::Color{1, 66 / 255.f, 69 / 255.f, 1},
        lightmorph::Color{1, 97 / 255.f, 101 / 255.f, 1},
        lightmorph::Color{1, 97 / 255.f, 101 / 255.f, 1}
    },
    // systemOrange
    SystemColorVariants{
        lightmorph::Color{1, 141 / 255.f, 40 / 255.f, 1},
        lightmorph::Color{1, 141 / 255.f, 40 / 255.f, 1},
        lightmorph::Color{197 / 255.f, 83 / 255.f, 0, 1},
        lightmorph::Color{197 / 255.f, 83 / 255.f, 0, 1},
        lightmorph::Color{1, 146 / 255.f, 48 / 255.f, 1},
        lightmorph::Color{1, 146 / 255.f, 48 / 255.f, 1},
        lightmorph::Color{1, 160 / 255.f, 86 / 255.f, 1},
        lightmorph::Color{1, 160 / 255.f, 86 / 255.f, 1}
    },
    // systemYellow
    SystemColorVariants{
        lightmorph::Color{1, 0.8, 0, 1},
        lightmorph::Color{1, 0.8, 0, 1},
        lightmorph::Color{161 / 255.f, 106 / 255.f, 0, 1},
        lightmorph::Color{161 / 255.f, 106 / 255.f, 0, 1},
        lightmorph::Color{1, 214 / 255.f, 0, 1},
        lightmorph::Color{1, 214 / 255.f, 0, 1},
        lightmorph::Color{254 / 255.f, 223 / 255.f, 67 / 255.f, 1},
        lightmorph::Color{254 / 255.f, 223 / 255.f, 67 / 255.f, 1}
    },
    // systemGreen
    SystemColorVariants{
        lightmorph::Color{52 / 255.f, 199 / 255.f, 89 / 255.f, 1},
        lightmorph::Color{52 / 255.f, 199 / 255.f, 89 / 255.f, 1},
        lightmorph::Color{0, 137 / 255.f, 50 / 255.f, 1},
        lightmorph::Color{0, 137 / 255.f, 50 / 255.f, 1},
        lightmorph::Color{48 / 255.f, 209 / 255.f, 88 / 255.f, 1},
        lightmorph::Color{48 / 255.f, 209 / 255.f, 88 / 255.f, 1},
        lightmorph::Color{74 / 255.f, 217 / 255.f, 104 / 255.f, 1},
        lightmorph::Color{74 / 255.f, 217 / 255.f, 104 / 255.f, 1}
    },
    // systemMint
    SystemColorVariants{
        lightmorph::Color{0, 200 / 255.f, 179 / 255.f, 1},
        lightmorph::Color{0, 200 / 255.f, 179 / 255.f, 1},
        lightmorph::Color{0, 133 / 255.f, 117 / 255.f, 1},
        lightmorph::Color{0, 133 / 255.f, 117 / 255.f, 1},
        lightmorph::Color{0, 218 / 255.f, 195 / 255.f, 1},
        lightmorph::Color{0, 218 / 255.f, 195 / 255.f, 1},
        lightmorph::Color{84 / 255.f, 223 / 255.f, 203 / 255.f, 1},
        lightmorph::Color{84 / 255.f, 223 / 255.f, 203 / 255.f, 1}
    },
    // systemTeal
    SystemColorVariants{
        lightmorph::Color{0, 195 / 255.f, 208 / 255.f, 1},
        lightmorph::Color{0, 195 / 255.f, 208 / 255.f, 1},
        lightmorph::Color{0, 129 / 255.f, 152 / 255.f, 1},
        lightmorph::Color{0, 129 / 255.f, 152 / 255.f, 1},
        lightmorph::Color{0, 210 / 255.f, 224 / 255.f, 1},
        lightmorph::Color{0, 210 / 255.f, 224 / 255.f, 1},
        lightmorph::Color{59 / 255.f, 221 / 255.f, 236 / 255.f, 1},
        lightmorph::Color{59 / 255.f, 221 / 255.f, 236 / 255.f, 1}
    },
    // systemCyan
    SystemColorVariants{
        lightmorph::Color{0, 192 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{0, 192 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{0, 126 / 255.f, 174 / 255.f, 1},
        lightmorph::Color{0, 126 / 255.f, 174 / 255.f, 1},
        lightmorph::Color{60 / 255.f, 211 / 255.f, 254 / 255.f, 1},
        lightmorph::Color{60 / 255.f, 211 / 255.f, 254 / 255.f, 1},
        lightmorph::Color{109 / 255.f, 217 / 255.f, 1, 1},
        lightmorph::Color{109 / 255.f, 217 / 255.f, 1, 1}
    },
    // systemBlue
    SystemColorVariants{
        lightmorph::Color{0, 136 / 255.f, 1, 1},
        lightmorph::Color{0, 136 / 255.f, 1, 1},
        lightmorph::Color{30 / 255.f, 110 / 255.f, 244 / 255.f, 1},
        lightmorph::Color{30 / 255.f, 110 / 255.f, 244 / 255.f, 1},
        lightmorph::Color{0, 145 / 255.f, 1, 1},
        lightmorph::Color{0, 145 / 255.f, 1, 1},
        lightmorph::Color{92 / 255.f, 184 / 255.f, 1, 1},
        lightmorph::Color{92 / 255.f, 184 / 255.f, 1, 1}
    },
    // systemIndigo
    SystemColorVariants{
        lightmorph::Color{97 / 255.f, 85 / 255.f, 245 / 255.f, 1},
        lightmorph::Color{97 / 255.f, 85 / 255.f, 245 / 255.f, 1},
        lightmorph::Color{86 / 255.f, 74 / 255.f, 222 / 255.f, 1},
        lightmorph::Color{86 / 255.f, 74 / 255.f, 222 / 255.f, 1},
        lightmorph::Color{109 / 255.f, 124 / 255.f, 1, 1},
        lightmorph::Color{109 / 255.f, 124 / 255.f, 1, 1},
        lightmorph::Color{167 / 255.f, 170 / 255.f, 1, 1},
        lightmorph::Color{167 / 255.f, 170 / 255.f, 1, 1}
    },
    // systemPurple
    SystemColorVariants{
        lightmorph::Color{203 / 255.f, 48 / 255.f, 224 / 255.f, 1},
        lightmorph::Color{203 / 255.f, 48 / 255.f, 224 / 255.f, 1},
        lightmorph::Color{176 / 255.f, 47 / 255.f, 194 / 255.f, 1},
        lightmorph::Color{176 / 255.f, 47 / 255.f, 194 / 255.f, 1},
        lightmorph::Color{219 / 255.f, 52 / 255.f, 242 / 255.f, 1},
        lightmorph::Color{219 / 255.f, 52 / 255.f, 242 / 255.f, 1},
        lightmorph::Color{234 / 255.f, 141 / 255.f, 1, 1},
        lightmorph::Color{234 / 255.f, 141 / 255.f, 1, 1}
    },
    // systemPink
    SystemColorVariants{
        lightmorph::Color{1, 45 / 255.f, 85 / 255.f, 1},
        lightmorph::Color{1, 45 / 255.f, 85 / 255.f, 1},
        lightmorph::Color{231 / 255.f, 18 / 255.f, 77 / 255.f, 1},
        lightmorph::Color{231 / 255.f, 18 / 255.f, 77 / 255.f, 1},
        lightmorph::Color{1, 55 / 255.f, 95 / 255.f, 1},
        lightmorph::Color{1, 55 / 255.f, 95 / 255.f, 1},
        lightmorph::Color{1, 138 / 255.f, 196 / 255.f, 1},
        lightmorph::Color{1, 138 / 255.f, 196 / 255.f, 1}
    },
    // systemBrown
    SystemColorVariants{
        lightmorph::Color{172 / 255.f, 127 / 255.f, 94 / 255.f, 1},
        lightmorph::Color{172 / 255.f, 127 / 255.f, 94 / 255.f, 1},
        lightmorph::Color{149 / 255.f, 109 / 255.f, 81 / 255.f, 1},
        lightmorph::Color{149 / 255.f, 109 / 255.f, 81 / 255.f, 1},
        lightmorph::Color{183 / 255.f, 138 / 255.f, 0.4, 1},
        lightmorph::Color{183 / 255.f, 138 / 255.f, 0.4, 1},
        lightmorph::Color{219 / 255.f, 166 / 255.f, 121 / 255.f, 1},
        lightmorph::Color{219 / 255.f, 166 / 255.f, 121 / 255.f, 1}
    },
    // systemGray
    SystemColorVariants{
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{108 / 255.f, 108 / 255.f, 112 / 255.f, 1},
        lightmorph::Color{108 / 255.f, 108 / 255.f, 112 / 255.f, 1},
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1},
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1}
    },
    // systemGray2
    SystemColorVariants{
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1},
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1},
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{142 / 255.f, 142 / 255.f, 147 / 255.f, 1},
        lightmorph::Color{99 / 255.f, 99 / 255.f, 0.4, 1},
        lightmorph::Color{99 / 255.f, 99 / 255.f, 0.4, 1},
        lightmorph::Color{124 / 255.f, 124 / 255.f, 128 / 255.f, 1},
        lightmorph::Color{124 / 255.f, 124 / 255.f, 128 / 255.f, 1}
    },
    // systemGray3
    SystemColorVariants{
        lightmorph::Color{199 / 255.f, 199 / 255.f, 0.8, 1},
        lightmorph::Color{199 / 255.f, 199 / 255.f, 0.8, 1},
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1},
        lightmorph::Color{174 / 255.f, 174 / 255.f, 178 / 255.f, 1},
        lightmorph::Color{72 / 255.f, 72 / 255.f, 74 / 255.f, 1},
        lightmorph::Color{72 / 255.f, 72 / 255.f, 74 / 255.f, 1},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 86 / 255.f, 1},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 86 / 255.f, 1}
    },
    // systemGray4
    SystemColorVariants{
        lightmorph::Color{209 / 255.f, 209 / 255.f, 214 / 255.f, 1},
        lightmorph::Color{209 / 255.f, 209 / 255.f, 214 / 255.f, 1},
        lightmorph::Color{188 / 255.f, 188 / 255.f, 192 / 255.f, 1},
        lightmorph::Color{188 / 255.f, 188 / 255.f, 192 / 255.f, 1},
        lightmorph::Color{58 / 255.f, 58 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{58 / 255.f, 58 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{68 / 255.f, 68 / 255.f, 70 / 255.f, 1},
        lightmorph::Color{68 / 255.f, 68 / 255.f, 70 / 255.f, 1}
    },
    // systemGray5
    SystemColorVariants{
        lightmorph::Color{229 / 255.f, 229 / 255.f, 234 / 255.f, 1},
        lightmorph::Color{229 / 255.f, 229 / 255.f, 234 / 255.f, 1},
        lightmorph::Color{216 / 255.f, 216 / 255.f, 220 / 255.f, 1},
        lightmorph::Color{216 / 255.f, 216 / 255.f, 220 / 255.f, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1}
    },
    // systemGray6
    SystemColorVariants{
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1}
    },
    // label
    SystemColorVariants{
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1}
    },
    // secondaryLabel
    SystemColorVariants{
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.6},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.6},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.8},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.8},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 0.6},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 0.6},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 178 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 178 / 255.f}
    },
    // tertiaryLabel
    SystemColorVariants{
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 76 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 76 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 178 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 178 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 76 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 76 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 140 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 140 / 255.f}
    },
    // quaternaryLabel
    SystemColorVariants{
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 45 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 45 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 140 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 140 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 40 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 40 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 0.4},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 0.4}
    },
    // link
    SystemColorVariants{
        lightmorph::Color{0, 122 / 255.f, 1, 1},
        lightmorph::Color{0, 122 / 255.f, 1, 1},
        lightmorph::Color{0, 122 / 255.f, 1, 1},
        lightmorph::Color{0, 122 / 255.f, 1, 1},
        lightmorph::Color{9 / 255.f, 132 / 255.f, 1, 1},
        lightmorph::Color{9 / 255.f, 132 / 255.f, 1, 1},
        lightmorph::Color{9 / 255.f, 132 / 255.f, 1, 1},
        lightmorph::Color{9 / 255.f, 132 / 255.f, 1, 1}
    },
    // placeholderText
    SystemColorVariants{
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 76 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 76 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 178 / 255.f},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 178 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 76 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 76 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 140 / 255.f},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 245 / 255.f, 140 / 255.f}
    },
    // separator
    SystemColorVariants{
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.12},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.12},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.12},
        lightmorph::Color{60 / 255.f, 60 / 255.f, 67 / 255.f, 0.12},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 88 / 255.f, 0.5},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 88 / 255.f, 0.5},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 88 / 255.f, 0.5},
        lightmorph::Color{84 / 255.f, 84 / 255.f, 88 / 255.f, 0.5}
    },
    // opaqueSeparator
    SystemColorVariants{
        lightmorph::Color{231 / 255.f, 231 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{231 / 255.f, 231 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{231 / 255.f, 231 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{231 / 255.f, 231 / 255.f, 232 / 255.f, 1},
        lightmorph::Color{42 / 255.f, 42 / 255.f, 44 / 255.f, 1},
        lightmorph::Color{42 / 255.f, 42 / 255.f, 44 / 255.f, 1},
        lightmorph::Color{42 / 255.f, 42 / 255.f, 44 / 255.f, 1},
        lightmorph::Color{42 / 255.f, 42 / 255.f, 44 / 255.f, 1}
    },
    // systemBackground
    SystemColorVariants{
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1}
    },
    // secondarySystemBackground
    SystemColorVariants{
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1}
    },
    // tertiarySystemBackground
    SystemColorVariants{
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{58 / 255.f, 58 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1},
        lightmorph::Color{68 / 255.f, 68 / 255.f, 70 / 255.f, 1}
    },
    // systemGroupedBackground
    SystemColorVariants{
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{0, 0, 0, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1}
    },
    // secondarySystemGroupedBackground
    SystemColorVariants{
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{1, 1, 1, 1},
        lightmorph::Color{28 / 255.f, 28 / 255.f, 30 / 255.f, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{36 / 255.f, 36 / 255.f, 38 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1}
    },
    // tertiarySystemGroupedBackground
    SystemColorVariants{
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{242 / 255.f, 242 / 255.f, 247 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{235 / 255.f, 235 / 255.f, 240 / 255.f, 1},
        lightmorph::Color{44 / 255.f, 44 / 255.f, 46 / 255.f, 1},
        lightmorph::Color{58 / 255.f, 58 / 255.f, 60 / 255.f, 1},
        lightmorph::Color{54 / 255.f, 54 / 255.f, 56 / 255.f, 1},
        lightmorph::Color{68 / 255.f, 68 / 255.f, 70 / 255.f, 1}
    },
    // systemFill
    SystemColorVariants{
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.2},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.2},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.28},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.28},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.36},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.36},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.44},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.44}
    },
    // secondarySystemFill
    SystemColorVariants{
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.16},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.16},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.24},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.24},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.32},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.32},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.4},
        lightmorph::Color{120 / 255.f, 120 / 255.f, 128 / 255.f, 0.4}
    },
    // tertiarySystemFill
    SystemColorVariants{
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.12},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.12},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.2},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.2},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.24},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.24},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.32},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.32}
    },
    // quaternarySystemFill
    SystemColorVariants{
        lightmorph::Color{116 / 255.f, 116 / 255.f, 128 / 255.f, 0.08},
        lightmorph::Color{116 / 255.f, 116 / 255.f, 128 / 255.f, 0.08},
        lightmorph::Color{116 / 255.f, 116 / 255.f, 128 / 255.f, 0.16},
        lightmorph::Color{116 / 255.f, 116 / 255.f, 128 / 255.f, 0.16},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.18},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.18},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.26},
        lightmorph::Color{118 / 255.f, 118 / 255.f, 128 / 255.f, 0.26}
    },
};
} // namespace

const SystemColorVariants &systemColorVariants(SystemColor color) {
    return table[static_cast<size_t>(color)];
}

// Read from NSColor in macOS 27.
std::optional<MacColor> macSystemColor(SystemColor color) {
    const auto shades = [](float light, float dark, float highLight, float highDark) {
        return MacColor{
            lightmorph::Color{0, 0, 0, light},
            lightmorph::Color{1, 1, 1, dark},
            lightmorph::Color{0, 0, 0, highLight},
            lightmorph::Color{1, 1, 1, highDark}
        };
    };
    switch (color) {
        case SystemColor::Label:
            return shades(0.85f, 0.85f, 1, 1);
        case SystemColor::SecondaryLabel:
        case SystemColor::PlaceholderText:
            return shades(0.5f, 0.55f, 0.76f, 0.7f);
        case SystemColor::TertiaryLabel:
            return shades(0.26f, 0.25f, 0.56f, 0.5f);
        case SystemColor::QuaternaryLabel:
        case SystemColor::Separator:
            return shades(0.1f, 0.1f, 0.35f, 0.3f);
        case SystemColor::Link: {
            const lightmorph::Color light{0, 104 / 255.f, 218 / 255.f, 1};
            const lightmorph::Color dark{65 / 255.f, 156 / 255.f, 1, 1};
            return MacColor{light, dark, light, dark};
        }
        default:
            return std::nullopt;
    }
}
} // namespace morphglass::detail
