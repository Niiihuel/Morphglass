//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Resources/Internal/ResourceLocation.h"
#include <windows.h>
#include <string>

namespace morphglass::detail {
std::optional<std::filesystem::path> mainResourceDirectory() {
    return std::nullopt;
}

std::optional<std::filesystem::path> executableDirectory() {
    // The longest that a path can be.
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path.empty() ? std::nullopt : std::optional(std::filesystem::path(path).parent_path());
}

std::span<const uint8_t> platformEmbeddedResource(std::string_view) {
    return {};
}
} // namespace morphglass::detail
