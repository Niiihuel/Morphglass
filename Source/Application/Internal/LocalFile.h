//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Application/FilePicker.h"

namespace morphglass::detail {
// The file at a path in UTF-8, for the systems that give one.
PickedFile localFile(std::string path);

bool writeLocalFile(const std::string &path, const std::vector<uint8_t> &contents);
} // namespace morphglass::detail
