//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Application/Internal/LocalFile.h"
#include <filesystem>
#include <fstream>
#include <utility>

namespace morphglass::detail {
namespace {
std::filesystem::path pathOf(const std::string &text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

PickedFile::Contents contentsOf(const std::string &path) {
    std::ifstream file(pathOf(path), std::ios::binary | std::ios::ate);
    const auto size = file ? static_cast<std::streamoff>(file.tellg()) : -1;
    // What opens but is no file, such as a folder, tells an impossible size or none.
    std::error_code error;
    if (size < 0 || !std::filesystem::is_regular_file(pathOf(path), error)) {
        return std::nullopt;
    }
    std::vector<uint8_t> result(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(result.data()), size)) {
        return std::nullopt;
    }
    return result;
}
} // namespace

PickedFile localFile(std::string path) {
    const auto name = pathOf(path).filename().u8string();
    auto load = [path](const std::function<void(PickedFile::Contents)> &loaded) { loaded(contentsOf(path)); };
    return {std::string(name.begin(), name.end()), std::move(path), std::move(load)};
}

bool writeLocalFile(const std::string &path, const std::vector<uint8_t> &contents) {
    std::ofstream file(pathOf(path), std::ios::binary);
    file.write(
        reinterpret_cast<const char *>(contents.data()), static_cast<std::streamsize>(contents.size())
    );
    file.close();
    return static_cast<bool>(file);
}
} // namespace morphglass::detail
