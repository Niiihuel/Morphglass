//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Application/Application.h"
#include "Source/Application/Internal/DefaultWritingDirection.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace morphglass {
namespace {
std::optional<UserInterfaceLayoutDirection> applicationLayoutDirection;

UserInterfaceLayoutDirection pureUserInterfaceLayoutDirection() {
    if (!applicationLayoutDirection) {
        applicationLayoutDirection = detail::defaultWritingDirectionIsRightToLeft()
                                         ? UserInterfaceLayoutDirection::RightToLeft
                                         : UserInterfaceLayoutDirection::LeftToRight;
    }
    return *applicationLayoutDirection;
}

TraitCollection &baseFallbackTraits() {
    static TraitCollection traits;
    return traits;
}

FeedbackPerformerProvider &applicationFeedbackPerformerProvider() {
    static FeedbackPerformerProvider provider;
    return provider;
}
} // namespace

void Application::addScene(std::shared_ptr<WindowScene> scene) {
    if (!scene) {
        throw std::invalid_argument("Cannot add a null scene");
    }
    if (scene->application_.lock().get() == this) {
        return;
    }
    if (!scene->application_.expired()) {
        throw std::invalid_argument("Scene already belongs to an application");
    }
    scene->application_ = std::static_pointer_cast<Application>(shared_from_this());
    scenes_.push_back(std::move(scene));
}

void Application::removeScene(const std::shared_ptr<WindowScene> &scene) {
    if (!scene || scene->application_.lock().get() != this) {
        return;
    }
    scene->application_.reset();
    std::erase(scenes_, scene);
    scene->cancelAllPointers();
}

void Application::sendEvent(const TouchesFrame &frame, const std::shared_ptr<WindowScene> &scene) {
    if (!scene || scene->application_.lock().get() != this) {
        throw std::invalid_argument("Event requires a connected scene");
    }
    const auto lifetime = shared_from_this();
    scene->sendEvent(frame);
}

UserInterfaceLayoutDirection Application::userInterfaceLayoutDirection() {
    return pureUserInterfaceLayoutDirection();
}

void Application::setUserInterfaceLayoutDirection(UserInterfaceLayoutDirection direction) {
    applicationLayoutDirection = direction;
}

const TraitCollection &Application::baseFallbackTraitCollection() {
    return baseFallbackTraits();
}

void Application::setBaseFallbackTraitCollection(TraitCollection traits) {
    if (!std::isfinite(traits.displayScale) || traits.displayScale < 0) {
        throw std::invalid_argument("A display scale must be finite and nonnegative");
    }
    baseFallbackTraits() = traits;
}

namespace {
std::function<bool(const std::string &)> &urlOpener() {
    static std::function<bool(const std::string &)> opener;
    return opener;
}
} // namespace

bool Application::openURL(const std::string &url) {
    return !url.empty() && urlOpener() && urlOpener()(url);
}

void Application::setURLOpener(std::function<bool(const std::string &)> opener) {
    urlOpener() = std::move(opener);
}

const FeedbackPerformerProvider &Application::feedbackPerformerProvider() {
    return applicationFeedbackPerformerProvider();
}

void Application::setFeedbackPerformerProvider(FeedbackPerformerProvider provider) {
    applicationFeedbackPerformerProvider() = std::move(provider);
}
} // namespace morphglass
