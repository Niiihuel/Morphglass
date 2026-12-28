//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/ColorPickerViewController/Internal/ColorViews.h"
#include "Morphglass/Gestures/GestureRecognizer.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>

namespace morphglass::detail::colorPicker {
namespace {
const lightmorph::Color white{1, 1, 1, 1};

int byteOf(float component) {
    return static_cast<int>(std::lround(std::clamp(component, 0.f, 1.f) * 255));
}

bool sameColor(const lightmorph::Color &a, const lightmorph::Color &b) {
    return byteOf(a.red) == byteOf(b.red) && byteOf(a.green) == byteOf(b.green) &&
           byteOf(a.blue) == byteOf(b.blue);
}

lightmorph::Color fromHex(uint32_t value) {
    return {((value >> 16) & 255) / 255.f, ((value >> 8) & 255) / 255.f, (value & 255) / 255.f, 1};
}

lightmorph::Color opaque(lightmorph::Color color) {
    color.alpha = 1;
    return color;
}

// A white edge around a color: the circle on a spectrum or a track, and the chosen cell of the grid.
class RingView final : public View {
    public:
    static std::shared_ptr<RingView> create(double cornerRadius) {
        auto ring = std::make_shared<RingView>();
        ring->setUserInteractionEnabled(false);
        const auto &edge = ring->layer();
        edge->setBackgroundColor(white);
        edge->setCornerRadius(cornerRadius);
        edge->setShadowColor(lightmorph::Color{0, 0, 0, 1});
        edge->setShadowOpacity(0.2f);
        edge->setShadowRadius(3);
        edge->setShadowOffset({0, 1});
        ring->fill_ = std::make_shared<View>();
        ring->fill_->layer()->setCornerRadius(std::max(0.0, cornerRadius - width));
        ring->addSubview(ring->fill_);
        return ring;
    }

    static std::shared_ptr<RingView> circle(double diameter) {
        auto ring = create(diameter / 2);
        ring->setBounds({0, 0, diameter, diameter});
        return ring;
    }

    void setFill(const lightmorph::Color &color) {
        fill_->layer()->setBackgroundColor(opaque(color));
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        fill_->setFrame(
            {width, width, std::max(0.0, size.width - width * 2), std::max(0.0, size.height - width * 2)}
        );
    }

    private:
    static constexpr double width = 3;
    std::shared_ptr<View> fill_;
};

// Of the grid, the spectrum and the color that is shown.
constexpr double areaRadius = 18;

std::shared_ptr<TextField> makeField() {
    auto field = std::make_shared<TextField>();
    field->setBorderStyle(TextFieldBorderStyle::None);
    // A sheet does not raise it in the dark.
    field->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color::systemGray6() : Color::white();
    }));
    field->setCornerConfiguration(CornerConfiguration::capsule());
    field->setFont(Font::systemFont(17, FontWeight::Medium));
    field->setTextAlignment(TextAlignment::Center);
    return field;
}
} // namespace

HSL hslOf(const lightmorph::Color &color) {
    const double red = std::clamp<double>(color.red, 0, 1);
    const double green = std::clamp<double>(color.green, 0, 1);
    const double blue = std::clamp<double>(color.blue, 0, 1);
    const double high = std::max({red, green, blue});
    const double low = std::min({red, green, blue});
    const double range = high - low;
    HSL result{0, 0, (high + low) / 2};
    if (range < 1e-6) {
        return result;
    }
    result.saturation = range / (1 - std::abs(2 * result.lightness - 1));
    if (high == red) {
        result.hue = std::fmod((green - blue) / range + 6, 6) / 6;
    } else if (high == green) {
        result.hue = ((blue - red) / range + 2) / 6;
    } else {
        result.hue = ((red - green) / range + 4) / 6;
    }
    return result;
}

lightmorph::Color colorOf(const HSL &value, float alpha) {
    const double chroma = (1 - std::abs(2 * value.lightness - 1)) * value.saturation;
    const auto component = [&](double shift) {
        const double turn = std::fmod(value.hue * 6 + shift, 6);
        const double level = std::clamp(std::abs(turn - 3) - 1, 0.0, 1.0);
        return static_cast<float>(value.lightness + chroma * (level - 0.5));
    };
    return {component(0), component(4), component(2), alpha};
}

std::string hexOf(const lightmorph::Color &color) {
    std::string text;
    for (const float component : {color.red, color.green, color.blue}) {
        constexpr std::string_view digits = "0123456789ABCDEF";
        const int value = byteOf(component);
        text += digits[value / 16];
        text += digits[value % 16];
    }
    return text;
}

std::optional<lightmorph::Color> colorFromHex(std::string text) {
    std::erase_if(text, [](char character) { return character == '#' || character == ' '; });
    if (text.size() == 3) {
        text = {text[0], text[0], text[1], text[1], text[2], text[2]};
    }
    uint32_t value = 0;
    const auto end = text.data() + text.size();
    if (text.size() != 6 || std::from_chars(text.data(), end, value, 16).ptr != end) {
        return std::nullopt;
    }
    return fromHex(value);
}

// MARK: - Fills

GradientView::GradientView() : gradient_(std::make_shared<lightmorph::GradientLayer>()) {
    setUserInteractionEnabled(false);
    gradient_->setNoiseScale(0);
    layer()->addSublayer(gradient_);
}

void GradientView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    gradient_->setBounds({0, 0, size.width, size.height});
    gradient_->setPosition({size.width / 2, size.height / 2});
}

CheckerboardView::CheckerboardView() : squares_(std::make_shared<lightmorph::ShapeLayer>()) {
    setUserInteractionEnabled(false);
    squares_->setFillColor({0.85f, 0.85f, 0.85f, 1});
    layer()->addSublayer(squares_);
}

void CheckerboardView::layoutSubviews() {
    View::layoutSubviews();
    constexpr double side = 12;
    const auto size = bounds().size;
    lightmorph::Path path;
    for (double y = 0; y < size.height; y += side) {
        const bool shifted = std::fmod(y / side, 2) >= 1;
        for (double x = shifted ? side : 0; x < size.width; x += side * 2) {
            path.appendPath(
                lightmorph::Path::rectangle(
                    {x, y, std::min(side, size.width - x), std::min(side, size.height - y)}
                )
            );
        }
    }
    squares_->setPath(path.data());
    squares_->setBounds({0, 0, size.width, size.height});
    squares_->setPosition({size.width / 2, size.height / 2});
}

// MARK: - Areas

bool SlidingControl::gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) {
    return gestureRecognizer.view().get() == this && Control::gestureRecognizerShouldBegin(gestureRecognizer);
}

bool SlidingControl::beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    if (!Control::beginTracking(touch, event)) {
        return false;
    }
    follow(touch, true);
    return true;
}

bool SlidingControl::continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    follow(touch, true);
    return Control::continueTracking(touch, event);
}

void SlidingControl::endTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    Control::endTracking(touch, event);
    follow(touch, false);
}

void SlidingControl::cancelTracking(const Event *event) {
    Control::cancelTracking(event);
    continuous_ = false;
    sendActionsForEvents(ControlEvent::ValueChanged, event);
}

void SlidingControl::follow(const std::shared_ptr<Touch> &touch, bool continuous) {
    const auto location =
        touch ? touch->locationInView(std::static_pointer_cast<View>(shared_from_this())) : std::nullopt;
    if (location) {
        choose(*location);
    }
    continuous_ = continuous;
    sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
}

void ColorArea::choose(lightmorph::Point point) {
    const auto size = bounds().size;
    if (size.width <= 0 || size.height <= 0) {
        return;
    }
    setColor(colorAt(
        {std::clamp(point.x, 0.0, std::nextafter(size.width, 0.0)),
         std::clamp(point.y, 0.0, std::nextafter(size.height, 0.0))}
    ));
}

namespace {
constexpr size_t gridColumns = 12;
constexpr size_t gridRows = 10;
// The grays, then each hue from its darkest shade to its lightest tint.
constexpr std::array<uint32_t, gridColumns * gridRows> gridColors{
    0xFEFFFE, 0xEBEBEB, 0xD6D6D6, 0xC2C2C2, 0xADADAD, 0x999999, 0x858585, 0x707070, 0x5C5C5C, 0x474747,
    0x333333, 0x000000, 0x00374A, 0x011D57, 0x11053B, 0x2E063D, 0x3C071B, 0x5C0701, 0x5A1C00, 0x583300,
    0x563D00, 0x666100, 0x4F5504, 0x263E0F, 0x004D65, 0x012F7B, 0x1A0A52, 0x450D59, 0x551029, 0x831100,
    0x7B2900, 0x7A4A00, 0x785800, 0x8D8602, 0x6F760A, 0x38571A, 0x016E8F, 0x0042A9, 0x2C0977, 0x61187C,
    0x791A3D, 0xB51A00, 0xAD3E00, 0xA96800, 0xA67B01, 0xC4BC00, 0x9BA50E, 0x4E7A27, 0x008CB4, 0x0056D6,
    0x371A94, 0x7A219E, 0x99244F, 0xE22400, 0xDA5100, 0xD38301, 0xD19D01, 0xF5EC00, 0xC3D117, 0x669D34,
    0x00A1D8, 0x0061FD, 0x4D22B2, 0x982ABC, 0xB92D5D, 0xFF4015, 0xFF6A00, 0xFFAB01, 0xFCC700, 0xFEFB41,
    0xD9EC37, 0x76BB40, 0x01C7FC, 0x3A87FD, 0x5E30EB, 0xBE38F3, 0xE63B7A, 0xFE6250, 0xFE8648, 0xFEB43F,
    0xFECB3E, 0xFFF76B, 0xE4EF65, 0x96D35F, 0x52D6FC, 0x74A7FF, 0x864FFD, 0xD357FE, 0xEE719E, 0xFF8C82,
    0xFEA57D, 0xFEC777, 0xFED977, 0xFFF994, 0xEAF28F, 0xB1DD8B, 0x93E3FC, 0xA7C6FF, 0xB18CFE, 0xE292FE,
    0xF4A4C0, 0xFFB5AF, 0xFFC5AB, 0xFED9A8, 0xFDE4A8, 0xFFFBB9, 0xF1F7B7, 0xCDE8B5, 0xCBF0FF, 0xD2E2FE,
    0xD8C9FE, 0xEFCAFE, 0xF9D3E0, 0xFFDAD8, 0xFFE2D6, 0xFEECD4, 0xFEF1D5, 0xFDFBDD, 0xF6FADB, 0xDEEED4,
};

class ColorGrid final : public ColorArea {
    public:
    void install() {
        cells_ = std::make_shared<View>();
        cells_->setUserInteractionEnabled(false);
        cells_->layer()->setCornerRadius(areaRadius);
        cells_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        cells_->setClipsToBounds(true);
        for (const uint32_t value : gridColors) {
            auto cell = std::make_shared<lightmorph::Layer>();
            cell->setBackgroundColor(fromHex(value));
            cells_->layer()->addSublayer(cell);
            layers_.push_back(std::move(cell));
        }
        addSubview(cells_);
        ring_ = RingView::create(4);
        addSubview(ring_);
        setColor(white);
    }

    void setColor(const lightmorph::Color &color) override {
        color_ = color;
        chosen_.reset();
        for (size_t index = 0; index < gridColors.size() && !chosen_; ++index) {
            if (sameColor(fromHex(gridColors[index]), color)) {
                chosen_ = index;
            }
        }
        ring_->setHidden(!chosen_);
        ring_->setFill(color);
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, size.width / gridColumns * gridRows};
    }

    protected:
    lightmorph::Color colorAt(lightmorph::Point point) const override {
        const auto size = bounds().size;
        const size_t column = static_cast<size_t>(point.x / size.width * gridColumns);
        const size_t row = static_cast<size_t>(point.y / size.height * gridRows);
        return fromHex(gridColors[row * gridColumns + column]);
    }

    void layoutSubviews() override {
        ColorArea::layoutSubviews();
        const auto size = bounds().size;
        cells_->setFrame({0, 0, size.width, size.height});
        // Every edge on a pixel, so that no line shows between cells.
        const double scale = std::max(1.0, traitCollection().displayScale);
        const auto edge = [&](double length, size_t index, size_t count) {
            return std::round(length * index / count * scale) / scale;
        };
        const auto cell = [&](size_t index) {
            const size_t column = index % gridColumns;
            const size_t row = index / gridColumns;
            const double left = edge(size.width, column, gridColumns);
            const double top = edge(size.height, row, gridRows);
            return lightmorph::Rect{
                left,
                top,
                edge(size.width, column + 1, gridColumns) - left,
                edge(size.height, row + 1, gridRows) - top
            };
        };
        for (size_t index = 0; index < layers_.size(); ++index) {
            const auto frame = cell(index);
            layers_[index]->setBounds({0, 0, frame.size.width, frame.size.height});
            layers_[index]->setPosition(
                {frame.origin.x + frame.size.width / 2, frame.origin.y + frame.size.height / 2}
            );
        }
        if (chosen_) {
            const auto frame = cell(*chosen_);
            ring_->setFrame(
                {frame.origin.x - 1.5, frame.origin.y - 1.5, frame.size.width + 3, frame.size.height + 3}
            );
        }
    }

    private:
    std::shared_ptr<View> cells_;
    std::vector<std::shared_ptr<lightmorph::Layer>> layers_;
    std::shared_ptr<RingView> ring_;
    std::optional<size_t> chosen_;
};

// The hues across, from white at the top to black at the bottom.
class ColorSpectrum final : public ColorArea {
    public:
    void install() {
        area_ = std::make_shared<View>();
        area_->setUserInteractionEnabled(false);
        area_->layer()->setCornerRadius(areaRadius);
        area_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        area_->setClipsToBounds(true);
        addSubview(area_);
        hues_ = std::make_shared<GradientView>();
        std::vector<lightmorph::Color> hues;
        for (int step = 0; step <= 6; ++step) {
            hues.push_back(colorOf({step / 6.0, 1, 0.5}));
        }
        hues_->gradient()->setColors(std::move(hues));
        hues_->gradient()->setStartPoint({0, 0.5});
        hues_->gradient()->setEndPoint({1, 0.5});
        area_->addSubview(hues_);
        shades_ = std::make_shared<GradientView>();
        shades_->gradient()->setColors({{1, 1, 1, 1}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 1}});
        shades_->gradient()->setLocations(std::vector<double>{0, 0.5, 0.5, 1});
        area_->addSubview(shades_);
        thumb_ = RingView::circle(28);
        addSubview(thumb_);
        setColor(white);
    }

    void setColor(const lightmorph::Color &color) override {
        const auto value = hslOf(color);
        color_ = color;
        // A gray, white or black keeps the hue it was on, and a chosen color stays under the touch.
        if (value.saturation > 0.001 && !isTracking()) {
            position_.x = value.hue;
        }
        if (!isTracking()) {
            position_.y = 1 - value.lightness;
        }
        thumb_->setFill(color);
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, size.width / gridColumns * gridRows};
    }

    protected:
    lightmorph::Color colorAt(lightmorph::Point point) const override {
        const auto size = bounds().size;
        position_ = {point.x / size.width, point.y / size.height};
        return colorOf({position_.x, 1, 1 - position_.y});
    }

    void layoutSubviews() override {
        ColorArea::layoutSubviews();
        const auto size = bounds().size;
        const lightmorph::Rect frame{0, 0, size.width, size.height};
        area_->setFrame(frame);
        hues_->setFrame(frame);
        shades_->setFrame(frame);
        thumb_->setCenter({position_.x * size.width, position_.y * size.height});
    }

    private:
    std::shared_ptr<View> area_;
    std::shared_ptr<GradientView> hues_;
    std::shared_ptr<GradientView> shades_;
    std::shared_ptr<RingView> thumb_;
    // Where the color is, in units of the size.
    mutable lightmorph::Point position_{0, 0};
};
} // namespace

std::shared_ptr<ColorArea> makeColorGrid() {
    auto grid = std::make_shared<ColorGrid>();
    grid->install();
    return grid;
}

std::shared_ptr<ColorArea> makeColorSpectrum() {
    auto spectrum = std::make_shared<ColorSpectrum>();
    spectrum->install();
    return spectrum;
}

// MARK: - Slider

namespace {
constexpr double sliderHeight = 36;
constexpr double trackHeight = 34;
constexpr double fieldWidth = 76;
constexpr double fieldGap = 16;
} // namespace

std::shared_ptr<ColorSlider> ColorSlider::create(double scale, std::string suffix, bool checkerboard) {
    auto slider = std::make_shared<ColorSlider>();
    slider->scale_ = scale;
    slider->suffix_ = std::move(suffix);
    slider->track_ = checkerboard ? std::static_pointer_cast<View>(std::make_shared<CheckerboardView>())
                                  : std::make_shared<View>();
    slider->track_->setUserInteractionEnabled(false);
    slider->track_->layer()->setCornerRadius(trackHeight / 2);
    slider->track_->setClipsToBounds(true);
    slider->addSubview(slider->track_);
    slider->gradient_ = std::make_shared<GradientView>();
    slider->gradient_->gradient()->setStartPoint({0, 0.5});
    slider->gradient_->gradient()->setEndPoint({1, 0.5});
    slider->track_->addSubview(slider->gradient_);
    // The track is seen through it.
    const auto thumb = ShapeView::create(Shape::circle(), std::nullopt);
    thumb->setStroke(Color::white());
    thumb->setStrokeStyle({.lineWidth = 3, .isInside = true});
    thumb->setUserInteractionEnabled(false);
    thumb->setBounds({0, 0, trackHeight, trackHeight});
    thumb->layer()->setShadowColor(lightmorph::Color{0, 0, 0, 1});
    thumb->layer()->setShadowOpacity(0.1f);
    thumb->layer()->setShadowRadius(4);
    thumb->layer()->setShadowOffset({0, 0});
    slider->thumb_ = thumb;
    slider->addSubview(slider->thumb_);
    slider->field_ = makeField();
    slider->field_->addAction(
        [weak = std::weak_ptr(slider)](const std::shared_ptr<Control> &) {
            if (const auto self = weak.lock()) {
                self->commitField();
            }
        },
        ControlEvent::EditingDidEnd
    );
    slider->field_->addAction(
        [](const std::shared_ptr<Control> &sender) { sender->resignFirstResponder(); },
        ControlEvent::EditingDidEndOnExit
    );
    slider->addSubview(slider->field_);
    return slider;
}

void ColorSlider::setValue(double value) {
    value_ = std::clamp(value, 0.0, 1.0);
    if (!field_->isEditing()) {
        field_->setText(std::to_string(std::lround(value_ * scale_)) + suffix_);
    }
    setNeedsLayout();
}

void ColorSlider::setColors(std::vector<lightmorph::Color> colors) {
    gradient_->gradient()->setColors(std::move(colors));
}

void ColorSlider::commitField() {
    const auto text = field_->text();
    // It shows whole numbers, and Android's standard library reads no others here.
    int value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec == std::errc()) {
        changeValue(value);
    }
    setValue(value_);
}

void ColorSlider::changeValue(double value) {
    value_ = std::clamp(value / scale_, 0.0, 1.0);
    sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
}

std::string ColorSlider::defaultAccessibilityValue() const {
    return std::to_string(std::lround(value_ * scale_)) + suffix_;
}

void ColorSlider::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double width = std::max(0.0, size.width - fieldWidth - fieldGap);
    track_->setFrame({0, (sliderHeight - trackHeight) / 2, width, trackHeight});
    gradient_->setFrame({0, 0, width, trackHeight});
    thumb_->setCenter({trackHeight / 2 + value_ * (width - trackHeight), sliderHeight / 2});
    field_->setFrame({size.width - fieldWidth, 0, fieldWidth, sliderHeight});
}

void ColorSlider::choose(lightmorph::Point point) {
    if (const double travel = track_->bounds().size.width - trackHeight; travel > 0) {
        setValue((point.x - trackHeight / 2) / travel);
    }
}

// MARK: - Sliders

std::shared_ptr<SlidersView> SlidersView::create() {
    auto view = std::make_shared<SlidersView>();
    const auto title = [&](const std::string &text) {
        auto label = std::make_shared<Label>();
        label->setText(text);
        label->setFont(Font::systemFont(13, FontWeight::Semibold));
        label->setTextColor(Color::secondaryLabel());
        view->addSubview(label);
        return label;
    };
    const auto changed = [weak = std::weak_ptr(view)] {
        if (const auto self = weak.lock()) {
            self->setColor(self->color_);
            self->sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
        }
    };
    size_t index = 0;
    for (const auto *english : {"RED", "GREEN", "BLUE"}) {
        const auto name = Localization::text(english);
        view->titles_.push_back(title(name));
        auto slider = ColorSlider::create(255, "", false);
        slider->setAccessibilityLabel(name);
        slider->addAction(
            [weak = std::weak_ptr(view), changed, index](const std::shared_ptr<Control> &sender) {
                if (const auto self = weak.lock()) {
                    auto &color = self->color_;
                    (index == 0   ? color.red
                     : index == 1 ? color.green
                                  : color.blue) =
                        static_cast<float>(static_cast<const ColorSlider &>(*sender).value());
                    self->continuous_ = static_cast<const ColorSlider &>(*sender).isContinuous();
                    changed();
                }
            },
            ControlEvent::ValueChanged
        );
        view->addSubview(slider);
        view->sliders_.push_back(std::move(slider));
        ++index;
    }
    view->hexTitle_ = title(Localization::text("sRGB Hex Color #"));
    view->hexTitle_->setFont(Font::systemFont(15));
    view->hexTitle_->setTextColor(Color::tintColor());
    view->hexTitle_->setTextAlignment(TextAlignment::Right);
    view->hex_ = makeField();
    view->hex_->setAccessibilityLabel(Localization::text("sRGB Hex Color"));
    view->hex_->addAction(
        [weak = std::weak_ptr(view), changed](const std::shared_ptr<Control> &) {
            if (const auto self = weak.lock()) {
                if (const auto color = colorFromHex(self->hex_->text())) {
                    const float alpha = self->color_.alpha;
                    self->color_ = *color;
                    self->color_.alpha = alpha;
                    changed();
                } else {
                    self->setColor(self->color_);
                }
            }
        },
        ControlEvent::EditingDidEnd
    );
    view->hex_->addAction(
        [](const std::shared_ptr<Control> &sender) { sender->resignFirstResponder(); },
        ControlEvent::EditingDidEndOnExit
    );
    view->addSubview(view->hex_);
    return view;
}

void SlidersView::setColor(const lightmorph::Color &color) {
    color_ = color;
    const std::array<float, 3> components{color.red, color.green, color.blue};
    for (size_t index = 0; index < sliders_.size(); ++index) {
        auto low = opaque(color);
        auto high = low;
        (index == 0 ? low.red : index == 1 ? low.green : low.blue) = 0;
        (index == 0 ? high.red : index == 1 ? high.green : high.blue) = 1;
        sliders_[index]->setValue(components[index]);
        sliders_[index]->setColors({low, high});
    }
    if (!hex_->isEditing()) {
        hex_->setText(hexOf(color));
    }
}

void SlidersView::layoutSubviews() {
    Control::layoutSubviews();
    const double width = bounds().size.width;
    double y = 0;
    for (size_t index = 0; index < sliders_.size(); ++index) {
        titles_[index]->setFrame({0, y, width, 18});
        sliders_[index]->setFrame({0, y + 22, width, sliderHeight});
        y += 22 + sliderHeight + 10;
    }
    constexpr double hexWidth = 92;
    hex_->setFrame({width - hexWidth, y, hexWidth, sliderHeight});
    hexTitle_->setFrame({0, y, width - hexWidth - 10, sliderHeight});
}

// MARK: - Swatches

namespace {
constexpr double circleSide = 30;
constexpr double circleStep = 48;
constexpr size_t circleColumns = 6;

// shortcut: kept while the app runs, store them when the kit has preferences.
std::vector<lightmorph::Color> &keptColors() {
    static std::vector<lightmorph::Color> colors{
        {0, 0, 0, 1}, fromHex(0x0061FE), fromHex(0x34C759), fromHex(0xFFCC00), fromHex(0xFF3B30)
    };
    return colors;
}

std::shared_ptr<View> translucentFill(double cornerRadius) {
    auto view = std::make_shared<CheckerboardView>();
    view->layer()->setCornerRadius(cornerRadius);
    view->setClipsToBounds(true);
    return view;
}

class Swatch final : public Control {
    public:
    void install(const lightmorph::Color &color) {
        back_ = translucentFill(circleSide / 2);
        addSubview(back_);
        fill_ = std::make_shared<View>();
        fill_->setUserInteractionEnabled(false);
        fill_->layer()->setCornerRadius(circleSide / 2);
        fill_->layer()->setBackgroundColor(color);
        addSubview(fill_);
    }

    protected:
    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        back_->setFrame({0, 0, size.width, size.height});
        fill_->setFrame({0, 0, size.width, size.height});
    }

    void stateDidChange() override {
        Control::stateDidChange();
        setAlpha(isHighlighted() ? 0.5 : 1);
    }

    private:
    std::shared_ptr<View> back_;
    std::shared_ptr<View> fill_;
};
} // namespace

std::shared_ptr<SwatchView> SwatchView::create() {
    auto view = std::make_shared<SwatchView>();
    view->shown_ = translucentFill(areaRadius);
    view->shown_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    view->fill_ = std::make_shared<View>();
    view->fill_->setUserInteractionEnabled(false);
    view->shown_->addSubview(view->fill_);
    view->addSubview(view->shown_);
    view->add_ = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration add;
    add.style = ButtonConfiguration::Style::Gray;
    // The same gray in the dark, as the squares behind the colors.
    add.backgroundColor = Color(0.85, 0.85, 0.85);
    add.foregroundColor = Color(0.29, 0.29, 0.29);
    add.image = Image::systemNamed(
        "plus", ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Bold, ImageSymbolScale::Medium)
    );
    add.contentInsets = {0, 0, 0, 0};
    add.cornerRadius = circleSide / 2;
    view->add_->setConfiguration(add);
    view->add_->addAction(
        [weak = std::weak_ptr(view)](const std::shared_ptr<Control> &) {
            if (const auto self = weak.lock()) {
                keptColors().push_back(self->color_);
                self->rebuild();
            }
        },
        ControlEvent::TouchUpInside
    );
    view->addSubview(view->add_);
    view->rebuild();
    return view;
}

void SwatchView::rebuild() {
    for (const auto &circle : circles_) {
        circle->removeFromSuperview();
    }
    circles_.clear();
    // Two rows, whose last place is the button's; the newest colors stay.
    constexpr size_t limit = circleColumns * 2 - 1;
    auto &colors = keptColors();
    if (colors.size() > limit) {
        colors.erase(colors.begin(), colors.end() - limit);
    }
    for (const auto &color : colors) {
        auto circle = std::make_shared<Swatch>();
        circle->install(color);
        circle->setAccessibilityLabel(Localization::text("Color %1", {hexOf(color)}));
        circle->addAction(
            [weak = std::weak_ptr(std::static_pointer_cast<SwatchView>(shared_from_this())),
             color](const std::shared_ptr<Control> &) {
                if (const auto self = weak.lock()) {
                    self->setColor(color);
                    self->sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
                }
            },
            ControlEvent::TouchUpInside
        );
        addSubview(circle);
        circles_.push_back(std::move(circle));
    }
    setNeedsLayout();
}

void SwatchView::setColor(const lightmorph::Color &color) {
    color_ = color;
    fill_->layer()->setBackgroundColor(color);
}

void SwatchView::layoutSubviews() {
    Control::layoutSubviews();
    const auto size = bounds().size;
    const double side = size.height;
    shown_->setFrame({0, 0, side, side});
    fill_->setFrame({0, 0, side, side});
    const double left = side + 19;
    const double step = std::min(circleStep, (size.width - left - circleSide) / (circleColumns - 1));
    const auto place = [&](size_t index) {
        return lightmorph::Rect{
            left + step * static_cast<double>(index % circleColumns),
            index < circleColumns ? 0 : size.height - circleSide,
            circleSide,
            circleSide
        };
    };
    for (size_t index = 0; index < circles_.size(); ++index) {
        circles_[index]->setFrame(place(index));
    }
    add_->setFrame(place(circles_.size()));
}
} // namespace morphglass::detail::colorPicker
