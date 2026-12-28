//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Application/FilePicker.h"
#include <utility>

namespace morphglass {
namespace {
struct System {
    std::function<void(FilePicker::Options, FilePicker::OpenCompletion)> open;
    std::function<void(std::string, std::vector<uint8_t>, FilePicker::SaveCompletion)> save;
};

System &pickers() {
    static System value;
    return value;
}
} // namespace

bool FilePicker::open(Options options, OpenCompletion completion) {
    const auto open = pickers().open;
    if (!open || !completion) {
        return false;
    }
    if (options.content == Content::Images) {
        options.extensions = {"png", "jpg", "jpeg", "webp", "gif", "bmp", "heic", "avif", "tiff"};
    }
    open(std::move(options), std::move(completion));
    return true;
}

bool FilePicker::save(std::string name, std::vector<uint8_t> contents, SaveCompletion completion) {
    const auto save = pickers().save;
    if (!save) {
        return false;
    }
    save(std::move(name), std::move(contents), completion ? std::move(completion) : [](bool) {});
    return true;
}

void FilePicker::setSystem(
    std::function<void(Options, OpenCompletion)> open,
    std::function<void(std::string, std::vector<uint8_t>, SaveCompletion)> save
) {
    pickers() = {std::move(open), std::move(save)};
}
} // namespace morphglass
