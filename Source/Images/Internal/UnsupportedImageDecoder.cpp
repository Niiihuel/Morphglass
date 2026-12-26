//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Images/Internal/ImageDecoder.h"

namespace morphglass::detail {
// Encoded image loading requires a platform decoder. Native ImageSource inputs remain usable.
std::shared_ptr<const lightmorph::ImageSource> decodeImage(std::span<const uint8_t>) {
    return nullptr;
}
} // namespace morphglass::detail
