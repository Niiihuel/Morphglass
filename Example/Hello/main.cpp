//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "MorphglassSDLHost.h"

using namespace morphglass;

namespace {

class HelloViewController final : public ViewController {
    public:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemBackground());
        label_->setText("Hello");
        label_->setFont(Font::systemFont(34, FontWeight::Bold));
        label_->setTextAlignment(TextAlignment::Center);
        view()->addSubview(label_);
        auto configuration = ButtonConfiguration::glass();
        configuration.title = "Count";
        configuration.image = Image::systemNamed("plus");
        configuration.imagePadding = 6;
        button_->setConfiguration(configuration);
        button_->addAction(
            [this](const std::shared_ptr<Control> &) { label_->setText(std::to_string(++count_)); },
            ControlEvent::PrimaryActionTriggered
        );
        view()->addSubview(button_);
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        const auto size = view()->bounds().size;
        const auto button = button_->sizeThatFits(size);
        label_->setFrame({0, size.height / 2 - 60, size.width, 44});
        button_->setFrame(
            {(size.width - button.width) / 2, size.height / 2 + 10, button.width, button.height}
        );
    }

    private:
    std::shared_ptr<Label> label_ = std::make_shared<Label>();
    std::shared_ptr<Button> button_ = std::make_shared<Button>();
    int count_ = 0;
};

} // namespace

int main() {
    SDLHost::Options options;
    options.title = "Hello";
    options.size = {480, 320};
    const auto host = SDLHost::create(options, [] { return std::make_shared<HelloViewController>(); });
    if (!host) {
        return 1;
    }
    host->run();
}
