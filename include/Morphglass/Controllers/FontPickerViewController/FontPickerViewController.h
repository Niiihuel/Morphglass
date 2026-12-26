//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Text/Font/Font.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class FontPickerViewController;
class NavigationController;

struct FontPickerConfiguration {
    // Offers the faces of each family, and not only its regular one.
    bool includeFaces = false;
    // Writes the names in the system font instead of each in its own.
    bool displayUsingSystemFont = false;
    // The families to offer; without it, all.
    std::function<bool(const std::string &familyName)> filter = {};
};

class FontPickerViewControllerDelegate {
    public:
    virtual ~FontPickerViewControllerDelegate() = default;

    // `selectedFont` is the font chosen. The picker stays until it is dismissed.
    virtual void fontPickerViewControllerDidPickFont(FontPickerViewController &) {}

    // It was dismissed without choosing a font.
    virtual void fontPickerViewControllerDidCancel(FontPickerViewController &) {}
};

// Chooses one of the platform's fonts from a list, which can be searched. Present it as a sheet or as a
// popover.
class FontPickerViewController : public ViewController {
    public:
    explicit FontPickerViewController(FontPickerConfiguration configuration = {});

    ~FontPickerViewController() override;

    const FontPickerConfiguration &configuration() const {
        return configuration_;
    }

    std::shared_ptr<FontPickerViewControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    void setDelegate(const std::shared_ptr<FontPickerViewControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    // Of the size of a label: use `withSize`.
    const std::optional<Font> &selectedFont() const {
        return selected_;
    }

    void setSelectedFont(std::optional<Font> font);

    protected:
    void viewDidLoad() override;

    void viewWillAppear(bool animated) override;

    void viewDidLayoutSubviews() override;

    void viewDidDisappear(bool animated) override;

    private:
    class List;

    void pick(Font font);

    FontPickerConfiguration configuration_;
    std::optional<Font> selected_;
    std::weak_ptr<FontPickerViewControllerDelegate> delegate_;
    std::shared_ptr<List> list_;
    std::shared_ptr<NavigationController> navigation_;
    bool picked_ = false;
};
} // namespace morphglass
