//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <atomic>
#include <filesystem>
#include <memory>

namespace morphglass::detail {
// A picture that another thread reads from a file and decodes. It is not read once nobody holds this.
struct ImageFile {
    // Those read last stay as they came from the disk, compressed, up to this much among all.
    static constexpr size_t mostKeptBytes = 8 * 1024 * 1024;

    // Done at once for a file that does not exist, and for one read lately that has not changed since. The
    // web has no other thread: there it always is.
    static std::shared_ptr<const ImageFile> read(std::filesystem::path path);

    std::atomic<bool> isDone = false;
    // Once it is done. Null when it failed.
    std::shared_ptr<const Image> image;
};
} // namespace morphglass::detail
