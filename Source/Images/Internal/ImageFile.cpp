//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/ImageFile.h"
#include <algorithm>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>
#include <vector>

namespace morphglass::detail {
namespace {
struct Waiting {
    std::weak_ptr<ImageFile> file;
    std::filesystem::path path;
    std::filesystem::file_time_type changed;
};

struct Kept {
    std::filesystem::path path;
    std::filesystem::file_time_type changed;
    std::shared_ptr<const Image> image;
    size_t bytes;
};

struct ImageFiles {
    std::mutex mutex;
    std::condition_variable hasWaiting;
    std::vector<Waiting> waiting;
    // The one asked for last is first.
    std::list<Kept> kept;
    size_t keptBytes = 0;
    bool hasThread = false;

    void keep(const Waiting &file, const std::shared_ptr<const Image> &image) {
        std::error_code error;
        const auto length = std::filesystem::file_size(file.path, error);
        if (!image || error) {
            return;
        }
        // Small ones stay decoded (`EncodedImageSource`), which takes this much at most.
        const size_t bytes = std::max<size_t>(256 * 1024, size_t(length) * 2);
        std::erase_if(kept, [&](const Kept &entry) {
            const bool same = entry.path == file.path;
            keptBytes -= same ? entry.bytes : 0;
            return same;
        });
        kept.push_front({file.path, file.changed, image, bytes});
        keptBytes += bytes;
        while (keptBytes > ImageFile::mostKeptBytes) {
            keptBytes -= kept.back().bytes;
            kept.pop_back();
        }
    }
};

ImageFiles &imageFiles() {
    // Never destroyed: the thread outlives what is static.
    static auto &files = *new ImageFiles;
    return files;
}

void readWaiting() {
    auto &files = imageFiles();
    std::unique_lock lock(files.mutex);
    while (true) {
        files.hasWaiting.wait(lock, [&] { return !files.waiting.empty(); });
        // The last one first: a fast scroll has left the others behind.
        const Waiting next = std::move(files.waiting.back());
        files.waiting.pop_back();
        if (next.file.expired()) {
            continue;
        }
        lock.unlock();
        auto image = Image::fromFile(next.path);
        lock.lock();
        files.keep(next, image);
        if (const auto file = next.file.lock()) {
            file->image = std::move(image);
            file->isDone = true;
        }
    }
}
} // namespace

std::shared_ptr<const ImageFile> ImageFile::read(std::filesystem::path path) {
    auto file = std::make_shared<ImageFile>();
    std::error_code error;
    const auto changed = std::filesystem::last_write_time(path, error);
    if (error) {
        file->isDone = true;
        return file;
    }
    auto &files = imageFiles();
    std::lock_guard lock(files.mutex);
    const auto kept = std::ranges::find(files.kept, path, &Kept::path);
    if (kept != files.kept.end() && kept->changed == changed) {
        files.kept.splice(files.kept.begin(), files.kept, kept);
        file->image = kept->image;
        file->isDone = true;
        return file;
    }
#if defined(__EMSCRIPTEN__)
    file->image = Image::fromFile(path);
    files.keep({file, path, changed}, file->image);
    file->isDone = true;
#else
    files.waiting.push_back({file, std::move(path), changed});
    if (!files.hasThread) {
        // It never ends: Android wants a thread that has called Java to say so before it does.
        std::thread(readWaiting).detach();
        files.hasThread = true;
    }
    files.hasWaiting.notify_one();
#endif
    return file;
}
} // namespace morphglass::detail
