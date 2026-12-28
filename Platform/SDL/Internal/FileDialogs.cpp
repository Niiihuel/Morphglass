//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/SDL/Internal/FileDialogs.h"
#include "Diagnostics/Diagnostics.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Application/Internal/LocalFile.h"
#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
namespace {
constexpr const char *logCategory = "MorphglassSDLHost";

struct Connection {
    SDL_Window *window;
    std::function<void(const std::function<void()> &)> perform;
};

std::shared_ptr<Connection> &connection() {
    static std::shared_ptr<Connection> value;
    return value;
}

// What a dialog needs until it is answered, which SDL may do on another thread.
struct Request {
    Request() = default;

    ~Request() {
        SDL_DestroyProperties(properties);
    }

    Request(const Request &) = delete;
    Request &operator=(const Request &) = delete;

    SDL_PropertiesID properties = SDL_CreateProperties();
    std::weak_ptr<Connection> connection = detail::connection();
    std::function<void(std::vector<std::string>)> completion;
    std::string pattern;
    std::string filterName;
    SDL_DialogFileFilter filter{};
    std::vector<std::string> paths;
};

void SDLCALL answer(void *data, const char *const *paths, int) {
    auto *request = static_cast<Request *>(data);
    if (!paths) {
        LIGHTMORPH_REPORT_ERROR(logCategory, "SDL cannot show a file dialog: ", SDL_GetError());
    }
    for (; paths && *paths; ++paths) {
        request->paths.emplace_back(*paths);
    }
    const auto finish = [](void *data) {
        const std::unique_ptr<Request> request(static_cast<Request *>(data));
        if (const auto connection = request->connection.lock()) {
            connection->perform([&] { request->completion(std::move(request->paths)); });
        }
    };
    if (!SDL_RunOnMainThread(finish, request, false)) {
        LIGHTMORPH_REPORT_ERROR(logCategory, "SDL cannot answer a file dialog: ", SDL_GetError());
        delete request;
    }
}

void show(SDL_FileDialogType type, const char *title, std::unique_ptr<Request> request) {
    const auto properties = request->properties;
    SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, connection()->window);
    SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, Localization::text(title).c_str());
    if (!request->pattern.empty()) {
        // SDL copies neither the filter nor its texts.
        request->filter = {request->filterName.c_str(), request->pattern.c_str()};
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, &request->filter);
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 1);
    }
    SDL_ShowFileDialogWithProperties(type, answer, request.release(), properties);
}

void open(const FilePicker::Options &options, FilePicker::OpenCompletion completion) {
    auto request = std::make_unique<Request>();
    request->completion = [completion = std::move(completion)](std::vector<std::string> paths) {
        std::vector<PickedFile> files;
        for (auto &path : paths) {
            files.push_back(localFile(std::move(path)));
        }
        completion(std::move(files));
    };
    for (const auto &extension : options.extensions) {
        request->filterName += (request->filterName.empty() ? "*." : ", *.") + extension;
        request->pattern += (request->pattern.empty() ? "" : ";") + extension;
    }
    if (options.content == FilePicker::Content::Images) {
        request->filterName = Localization::text("Images");
    }
    SDL_SetBooleanProperty(
        request->properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, options.allowsMultipleSelection
    );
    show(SDL_FILEDIALOG_OPENFILE, "Open", std::move(request));
}

void save(const std::string &name, std::vector<uint8_t> contents, FilePicker::SaveCompletion completion) {
    auto request = std::make_unique<Request>();
    request->completion = [contents = std::move(contents),
                           completion = std::move(completion)](const std::vector<std::string> &paths) {
        if (paths.empty()) {
            completion(false);
            return;
        }
        const bool written = writeLocalFile(paths.front(), contents);
        if (!written) {
            LIGHTMORPH_REPORT_ERROR(logCategory, "Cannot write ", paths.front());
        }
        completion(written);
    };
    // In the folder of the person's documents, or the one the dialog starts at.
    const char *documents = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    const std::string location = (documents ? documents : "") + name;
    SDL_SetStringProperty(request->properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, location.c_str());
    show(SDL_FILEDIALOG_SAVEFILE, "Save", std::move(request));
}
} // namespace

void connectFileDialogs(SDL_Window *window, std::function<void(const std::function<void()> &)> perform) {
    connection() = std::make_shared<Connection>(window, std::move(perform));
    FilePicker::setSystem(open, save);
}

void disconnectFileDialogs() {
    connection().reset();
    FilePicker::setSystem({}, {});
}
} // namespace morphglass::detail
