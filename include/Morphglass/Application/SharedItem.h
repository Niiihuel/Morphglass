//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <memory>
#include <string>

namespace morphglass {
class Image;

// Something that goes to another place or application: a text, an address (a file's begins with "file://") or
// an image.
struct SharedItem {
    std::string text;
    std::string url;
    std::shared_ptr<const Image> image;
};
} // namespace morphglass
