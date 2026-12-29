//
//  Created by ktiays on 2026/11/11.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

// One alert, which `-alert <name>` presents, and the Alert page if it has a button for it.
struct AlertDemoSample {
    struct Action {
        std::string title;
        morphglass::AlertAction::Style style = morphglass::AlertAction::Style::Default;
        bool enabled = true;
        bool preferred = false;
    };

    bool isOnPage = false;
    std::string name;
    std::string title;
    std::string message;
    std::vector<Action> actions;
    morphglass::AlertController::Style style = morphglass::AlertController::Style::Alert;
    std::string fieldPlaceholder = {};
};

const std::vector<AlertDemoSample> &alertDemoSamples();

// The sample's alert; choosing an action reports its title to `chose` once the alert is dismissed.
std::shared_ptr<morphglass::AlertController>
makeDemoAlert(const AlertDemoSample &sample, std::function<void(const std::string &)> chose);

// Presents the sample's alert from `presenter`'s root controller unless another presentation or a transition
// is in progress there. Returns whether it presented.
bool presentDemoAlert(
    const std::shared_ptr<morphglass::ViewController> &presenter,
    const AlertDemoSample &sample,
    std::function<void(const std::string &)> chose
);

// The standalone preview the desktop gallery shows: a button for each sample over a controller that presents
// the alerts, and the title of the last chosen action.
std::shared_ptr<morphglass::View> makeAlertDemo();
