//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/DragAndDrop/DragAndDropDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/DragInteraction/DragInteraction.h"
#include "Morphglass/Interactions/DropInteraction/DropInteraction.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>

using namespace morphglass;

namespace {
constexpr double chipSide = 56;
constexpr double chipGap = 12;
constexpr size_t tileCount = 3;

// A tile that can be dragged: a symbol on a color, or a picture.
class Chip final : public View {
    public:
    static std::shared_ptr<Chip> create(std::shared_ptr<const Image> image, std::optional<Color> color) {
        std::shared_ptr<Chip> chip(new Chip());
        chip->image_ = std::move(image);
        chip->color_ = color;
        chip->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        chip->layer()->setCornerRadius(14);
        chip->setClipsToBounds(true);
        chip->setBounds({0, 0, chipSide, chipSide});
        if (color) {
            chip->setBackgroundColor(*color);
        }
        const auto picture = std::make_shared<ImageView>(chip->image_);
        picture->setTintColor(Color::white());
        picture->setContentGravity(
            color ? lightmorph::ContentGravity::Center : lightmorph::ContentGravity::ResizeAspectFill
        );
        picture->setFrame({0, 0, chipSide, chipSide});
        chip->addSubview(picture);
        return chip;
    }

    std::shared_ptr<Chip> copy() const {
        return create(image_, color_);
    }

    private:
    Chip() = default;

    std::shared_ptr<const Image> image_;
    std::optional<Color> color_;
};

class DragAndDropDemo final : public ViewController,
                              public DragInteractionDelegate,
                              public DropInteractionDelegate {
    public:
    std::vector<DragItem> itemsForBeginningDrag(DragInteraction &interaction, lightmorph::Point) override {
        std::vector<DragItem> items;
        if (interaction.view() == pile_) {
            for (const auto &chip : pileChips_) {
                items.push_back({.localObject = chip});
            }
        } else {
            items.push_back({.localObject = std::dynamic_pointer_cast<Chip>(interaction.view())});
        }
        return items;
    }

    std::optional<TargetedPreview> previewForLiftingItem(DragInteraction &, const DragItem &item) override {
        return TargetedPreview(std::any_cast<std::shared_ptr<Chip>>(item.localObject));
    }

    bool allowsMoveOperation(DragInteraction &interaction) override {
        return interaction.view() != pile_;
    }

    void sessionDidEnter(DropInteraction &interaction, const DragSession &) override {
        highlight(interaction.view(), true);
    }

    DropOperation sessionDidUpdate(DropInteraction &interaction, const DragSession &) override {
        return wellOf(interaction).operation;
    }

    void sessionDidExit(DropInteraction &interaction, const DragSession &) override {
        highlight(interaction.view(), false);
    }

    void performDrop(DropInteraction &interaction, const DragSession &session) override {
        auto &well = wellOf(interaction);
        highlight(well.view, false);
        arrived_.clear();
        for (const auto &item : session.items()) {
            if (const auto *dragged = std::any_cast<std::shared_ptr<Chip>>(&item.localObject)) {
                const bool moves = well.operation == DropOperation::Move && session.allowsMoveOperation();
                arrived_.push_back(moves ? *dragged : (*dragged)->copy());
            } else if (item.item.url.starts_with("file://")) {
                if (auto image = Image::fromFile(item.item.url.substr(7))) {
                    arrived_.push_back(Chip::create(std::move(image), std::nullopt));
                }
            } else if (!item.item.text.empty()) {
                caption_->setText(item.item.text);
            }
        }
        for (const auto &chip : arrived_) {
            for (auto &other : wells_) {
                std::erase(other.chips, chip);
            }
            std::erase(chips_, chip);
            well.chips.push_back(chip);
            if (chip->interactions().empty()) {
                makeDraggable(chip);
            }
            well.view->addSubview(chip);
            // Until what is dragged takes its place.
            if (session.isLocal()) {
                chip->setAlpha(0);
            }
        }
        next_ = 0;
        View::animateSpring(0.35, 0, 0, 0, {}, [this] { placeChips(); });
    }

    std::optional<TargetedPreview>
    previewForDroppingItem(DropInteraction &interaction, const DragItem &, const DragSession &) override {
        const auto &well = wellOf(interaction);
        if (next_ >= arrived_.size()) {
            return std::nullopt;
        }
        const size_t index = well.chips.size() - arrived_.size() + next_;
        return TargetedPreview(arrived_[next_++], {}, {.container = well.view, .center = chipCenter(index)});
    }

    void concludeDrop(DropInteraction &, const DragSession &) override {
        for (const auto &chip : arrived_) {
            chip->setAlpha(1);
        }
        arrived_.clear();
    }

    void sessionDidEnd(DropInteraction &interaction, const DragSession &) override {
        highlight(interaction.view(), false);
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemGroupedBackground());
        const auto large = ImageSymbolConfiguration::withPointSize(24);
        const std::pair<const char *, Color> tiles[tileCount] = {
            {"heart.fill", Color::systemRed()},
            {"star.fill", Color::systemOrange()},
            {"bookmark.fill", Color::systemBlue()}
        };
        for (const auto &[symbol, color] : tiles) {
            chips_.push_back(Chip::create(Image::systemNamed(symbol, large), color));
            view()->addSubview(chips_.back());
            makeDraggable(chips_.back());
        }
        pile_ = std::make_shared<View>();
        view()->addSubview(pile_);
        for (const auto &color : {Color::systemPurple(), Color::systemPink(), Color::systemTeal()}) {
            pileChips_.push_back(Chip::create(Image::systemNamed("photo", large), color));
            pile_->insertSubview(pileChips_.back(), 0);
        }
        makeDraggable(pile_);
        const auto self = std::static_pointer_cast<DragAndDropDemo>(shared_from_this());
        const std::pair<const char *, DropOperation> wells[] = {
            {"Copy", DropOperation::Copy}, {"Move", DropOperation::Move}
        };
        for (const auto &[title, operation] : wells) {
            Well well{.view = std::make_shared<View>(), .title = makeLabel(title), .operation = operation};
            well.view->setBackgroundColor(Color::secondarySystemGroupedBackground());
            well.view->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            well.view->layer()->setCornerRadius(28);
            well.view->addInteraction(std::make_shared<DropInteraction>(self));
            view()->addSubview(well.view);
            well.view->addSubview(well.title);
            wells_.push_back(std::move(well));
        }
        caption_ = makeLabel("Drag a tile into a box");
        view()->addSubview(caption_);
    }

    void viewDidLayoutSubviews() override {
        const auto safe = view()->safeAreaInsets();
        const auto size = view()->bounds().size;
        // All of it in the middle: the tiles, the wells under them and the caption.
        const double width = std::min(size.width - safe.left - safe.right - 40, 480.0);
        const double pileSide = chipSide + 16;
        const double wellHeight =
            std::clamp(size.height - safe.top - safe.bottom - pileSide - 120, 100.0, 180.0);
        const double height = pileSide + 28 + wellHeight + 40;
        top_ = safe.top + (size.height - safe.top - safe.bottom - height) / 2;
        const double tiles = double(tileCount) * (chipSide + chipGap) + pileSide;
        left_ = safe.left + (size.width - safe.left - safe.right - tiles) / 2;
        pile_->setFrame({left_ + tiles - pileSide, top_, pileSide, pileSide});
        for (size_t index = 0; index < pileChips_.size(); ++index) {
            const double offset = 8 * static_cast<double>(index);
            pileChips_[index]->setFrame({offset, 16 - offset, chipSide, chipSide});
        }
        const double wellsLeft = safe.left + (size.width - safe.left - safe.right - width) / 2;
        const double wellsTop = top_ + pileSide + 28;
        const double gap = 16;
        const double wellWidth = (width - gap) / 2;
        for (size_t index = 0; index < wells_.size(); ++index) {
            const auto &well = wells_[index];
            well.view->setFrame(
                {wellsLeft + static_cast<double>(index) * (wellWidth + gap), wellsTop, wellWidth, wellHeight}
            );
            well.title->setFrame({8, wellHeight - 36, wellWidth - 16, 24});
        }
        caption_->setFrame({wellsLeft, wellsTop + wellHeight + 16, width, 24});
        placeChips();
    }

    private:
    struct Well {
        std::shared_ptr<View> view;
        std::shared_ptr<Label> title;
        DropOperation operation;
        std::vector<std::shared_ptr<Chip>> chips;
    };

    static std::shared_ptr<Label> makeLabel(const char *text) {
        auto label = std::make_shared<Label>();
        label->setText(text);
        label->setTextAlignment(TextAlignment::Center);
        label->setTextColor(Color::secondaryLabel());
        return label;
    }

    void makeDraggable(const std::shared_ptr<View> &target) {
        target->addInteraction(
            std::make_shared<DragInteraction>(std::static_pointer_cast<DragAndDropDemo>(shared_from_this()))
        );
    }

    Well &wellOf(const DropInteraction &interaction) {
        return *std::ranges::find(wells_, interaction.view(), &Well::view);
    }

    static void highlight(const std::shared_ptr<View> &well, bool highlighted) {
        View::animate(0.2, 0, {}, [&] {
            well->setBackgroundColor(
                highlighted ? Color::tertiarySystemGroupedBackground()
                            : Color::secondarySystemGroupedBackground()
            );
        });
    }

    lightmorph::Point chipCenter(size_t index) const {
        const double width = wells_.front().view->bounds().size.width;
        const auto columns = static_cast<size_t>(std::max(1.0, (width - chipGap) / (chipSide + chipGap)));
        return {
            chipGap + chipSide / 2 + static_cast<double>(index % columns) * (chipSide + chipGap),
            chipGap + chipSide / 2 + static_cast<double>(index / columns) * (chipSide + chipGap)
        };
    }

    void placeChips() {
        for (size_t index = 0; index < chips_.size(); ++index) {
            chips_[index]->setCenter(
                {left_ + chipSide / 2 + static_cast<double>(index) * (chipSide + chipGap),
                 top_ + 16 + chipSide / 2}
            );
        }
        for (const auto &well : wells_) {
            for (size_t index = 0; index < well.chips.size(); ++index) {
                well.chips[index]->setCenter(chipCenter(index));
            }
        }
    }

    std::vector<std::shared_ptr<Chip>> chips_;
    std::vector<std::shared_ptr<Chip>> pileChips_;
    std::shared_ptr<View> pile_;
    std::vector<Well> wells_;
    std::shared_ptr<Label> caption_;
    std::vector<std::shared_ptr<Chip>> arrived_;
    size_t next_ = 0;
    double left_ = 0;
    double top_ = 0;
};
} // namespace

std::shared_ptr<ViewController> makeDragAndDropDemo() {
    return std::make_shared<DragAndDropDemo>();
}
