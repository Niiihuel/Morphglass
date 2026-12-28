//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
// A file that a person chose, wherever the system keeps it.
struct PickedFile {
    using Contents = std::optional<std::vector<uint8_t>>;

    std::string name;
    // For what opens files by itself, such as MediaPlayer::open: a path, or an address of its own on Android
    // and the web. On an iPhone it is a copy, which the system deletes some time after the application ends.
    std::string address;
    // Gives all that is in it, or nothing when it cannot be read. A phone may have to bring it first, so it
    // can answer later.
    std::function<void(std::function<void(Contents)>)> load;
};

// The system's own way to choose files: the panels of a Mac and of Windows, the portal of a Linux desktop,
// Files and the photo library on phones. The person sees all that they have and the application only what
// they choose, so none of them asks for a permission.
class FilePicker final {
    public:
    enum class Content {
        Files,
        // Those of the photo library on phones, and files of pictures elsewhere.
        Images
    };

    struct Options {
        Content content = Content::Files;
        // The files that can be chosen, by their extensions without a dot; all of them when it is empty. For
        // pictures they are already known.
        std::vector<std::string> extensions;
        bool allowsMultipleSelection = false;
    };

    // The files chosen, none when the person cancels.
    using OpenCompletion = std::function<void(std::vector<PickedFile>)>;
    // Whether the file was kept.
    using SaveCompletion = std::function<void(bool)>;

    // False when the system has no picker, and then nothing completes.
    static bool open(Options options, OpenCompletion completion);

    // Asks where to keep a new file and writes it there. A browser only downloads it. False as above.
    static bool save(std::string name, std::vector<uint8_t> contents, SaveCompletion completion = {});

    // How the host asks. Empty functions disconnect it.
    static void setSystem(
        std::function<void(Options, OpenCompletion)> open,
        std::function<void(std::string, std::vector<uint8_t>, SaveCompletion)> save
    );
};
} // namespace morphglass
