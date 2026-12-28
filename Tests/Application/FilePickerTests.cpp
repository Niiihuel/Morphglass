//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Application/FilePicker.h"
#include "Source/Application/Internal/LocalFile.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace morphglass;

namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// Without a system nothing is asked, and nobody waits for an answer.
void needsASystem() {
    bool answered = false;
    require(!FilePicker::open({}, [&](auto) { answered = true; }), "It opens files without a system");
    require(!FilePicker::save("a", {}, [&](bool) { answered = true; }), "It saves files without a system");
    require(!answered, "It answers without a system");
}

void asksTheSystem() {
    FilePicker::Options asked;
    std::string name;
    FilePicker::setSystem(
        [&](FilePicker::Options options, const FilePicker::OpenCompletion &completion) {
            asked = std::move(options);
            completion({PickedFile{.name = "one"}, PickedFile{.name = "two"}});
        },
        [&](std::string wanted,
            const std::vector<uint8_t> &contents,
            const FilePicker::SaveCompletion &completion) {
            name = std::move(wanted);
            completion(contents.size() == 2);
        }
    );
    size_t count = 0;
    const auto counted = [&](const std::vector<PickedFile> &files) { count = files.size(); };
    require(
        FilePicker::open({.extensions = {"txt"}, .allowsMultipleSelection = true}, counted) && count == 2,
        "The chosen files do not arrive"
    );
    require(
        asked.extensions == std::vector<std::string>{"txt"} && asked.allowsMultipleSelection,
        "The system does not know what to ask for"
    );
    FilePicker::open({.content = FilePicker::Content::Images}, counted);
    require(std::ranges::count(asked.extensions, "png") == 1, "Any file is a picture");
    bool saved = false;
    require(
        FilePicker::save("note.txt", {1, 2}, [&](bool value) { saved = value; }) && saved &&
            name == "note.txt",
        "It does not save"
    );
    require(FilePicker::save("note.txt", {}), "Saving needs somebody who listens");
    FilePicker::setSystem({}, {});
    require(!FilePicker::open({}, counted), "It stays connected");
}

void readsAndWritesFiles() {
    const auto folder = std::filesystem::temp_directory_path() / "MorphglassFilePickerTests";
    std::filesystem::create_directories(folder);
    const auto path = (folder / u8"año.txt").u8string();
    const std::string address(path.begin(), path.end());
    const std::vector<uint8_t> contents{0, 10, 13, 26, 255};
    require(detail::writeLocalFile(address, contents), "It cannot write a file");
    const auto file = detail::localFile(address);
    require(file.name == "a\u00f1o.txt" && file.address == address, "The file has another name");
    PickedFile::Contents loaded;
    const auto keep = [&](PickedFile::Contents value) { loaded = std::move(value); };
    file.load(keep);
    require(loaded == contents, "It reads something else");
    require(detail::writeLocalFile(address, {}), "It cannot write an empty file");
    file.load(keep);
    require(loaded && loaded->empty(), "An empty file cannot be read");
    std::filesystem::remove_all(folder);
    file.load(keep);
    require(!loaded, "It reads a file that is gone");
    detail::localFile(std::filesystem::temp_directory_path().string()).load(keep);
    require(!loaded, "It reads a folder");
    require(!detail::writeLocalFile(address, contents), "It writes in no folder");
}
} // namespace

int main() {
    try {
        needsASystem();
        asksTheSystem();
        readsAndWritesFiles();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
