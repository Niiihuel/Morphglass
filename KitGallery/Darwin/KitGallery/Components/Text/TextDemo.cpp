//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Text/TextDemo.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/TextView/TextView.h"
#include <algorithm>
#include <array>
#include <cctype>

namespace {
using namespace morphglass;

TextAttributes attributes(Font font, Color color) {
    TextAttributes result;
    result.font = std::move(font);
    result.foregroundColor = std::move(color);
    return result;
}

// Six labels showing what the text stack does: font fallback and shaping, styled runs, bidirectional
// paragraphs, wrapping, truncation and baselines. Every sample follows Dynamic Type.
class TextDemo final : public View {
    public:
    void configure() {
        setBackgroundColor(Color::systemGroupedBackground());
        const std::array<std::string, 6> headings = {
            "MULTILINGUAL & EMOJI",
            "STYLED RUNS",
            "BIDIRECTIONAL TEXT",
            "WORD WRAPPING",
            "TAIL TRUNCATION",
            "TYPOGRAPHIC BASELINE"
        };
        const auto body = Font::preferredFont(FontTextStyle::Body);
        const auto emphasis = attributes(body.withWeight(FontWeight::Bold), Color::systemBlue());
        const auto large = attributes(Font::preferredFont(FontTextStyle::Title1), Color::label());
        AttributedString styled("One layout. ");
        styled.append("Bold blue.\n", emphasis);
        styled.append("Mixed sizes.", large);
        AttributedString baseline("Ag ", large);
        baseline.append("世界 ");
        baseline.append("baseline", emphasis);
        for (size_t index = 0; index < samples_.size(); ++index) {
            auto &sample = samples_[index];
            sample.card = std::make_shared<View>();
            sample.card->setBackgroundColor(Color::secondarySystemGroupedBackground());
            sample.card->layer()->setCornerRadius(12);
            sample.card->setClipsToBounds(true);
            sample.heading = std::make_shared<Label>();
            sample.heading->setFont(
                Font::preferredFont(FontTextStyle::Caption2).withWeight(FontWeight::Bold)
            );
            sample.heading->setTextColor(Color::secondaryLabel());
            sample.heading->setLineBreakMode(LineBreakMode::Clipping);
            sample.heading->setText(headings[index]);
            sample.body = std::make_shared<Label>();
            sample.body->setFont(body);
            sample.body->setNumberOfLines(index == 4 ? 1 : 0);
            for (const auto &label : {sample.heading, sample.body}) {
                label->setAdjustsFontForContentSizeCategory(true);
                sample.card->addSubview(label);
            }
            addSubview(sample.card);
        }
        samples_[0].body->setText("Hello 世界 · 日本語\n👩‍💻 🌍 👨‍👩‍👧‍👦");
        samples_[1].body->setAttributedText(styled);
        samples_[2].body->setText("مرحبا بالعالم\nשלום עולם · 123");
        samples_[3].body->setText("Native text layout wraps these words as you resize the gallery window.");
        samples_[4].body->setText("A single long line ends with a native ellipsis when space runs out.");
        samples_[5].body->setAttributedText(baseline);
        baseline_ = std::make_shared<View>();
        baseline_->setBackgroundColor(Color::systemBlue().withAlphaComponent(0.45f));
        baseline_->setUserInteractionEnabled(false);
        samples_.back().card->addSubview(baseline_);
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const double gap = 12;
        const double width = std::max(1.0, (size.width - gap * 3) / 2);
        const double height = std::max(1.0, (size.height - gap * 4) / 3);
        const double textWidth = std::max(1.0, width - 28);
        for (size_t index = 0; index < samples_.size(); ++index) {
            auto &sample = samples_[index];
            sample.card->setFrame(
                {gap + (index % 2) * (width + gap), gap + (index / 2) * (height + gap), width, height}
            );
            const double headingHeight = sample.heading->sizeThatFits({textWidth, 0}).height;
            sample.heading->setFrame({14, 12, textWidth, headingHeight});
            // The body sits at the top of the space below the heading.
            const double top = 12 + headingHeight + 8;
            const double available = std::max(1.0, height - top - 12);
            const double bodyHeight = std::min(available, sample.body->sizeThatFits({textWidth, 0}).height);
            sample.body->setFrame({14, top, textWidth, bodyHeight});
        }
        const auto &last = samples_.back();
        baseline_->setFrame(
            {14,
             12 + last.heading->bounds().size.height + 8 + last.body->firstBaselineOffsetFromTop(),
             textWidth,
             0.5}
        );
    }

    private:
    struct Sample {
        std::shared_ptr<View> card;
        std::shared_ptr<Label> heading;
        std::shared_ptr<Label> body;
    };

    std::array<Sample, 6> samples_;
    std::shared_ptr<View> baseline_;
};
} // namespace

std::shared_ptr<View> makeTextDemo() {
    auto view = std::make_shared<TextDemo>();
    view->configure();
    return view;
}

std::shared_ptr<View> makeTextViewDemo() {
    const auto view = std::make_shared<TextView>();
    view->setTextContainerInset({16, 14, 16, 14});
    view->topEdgeEffect().setHidden(true);
    view->setText(
        "Weekend plans\n\nMeet at the station at 9:30. Take the trail past the river, then stop for lunch at "
        "the old mill.\n\nBring a camera, a water bottle and a spare jacket.\n\nLast bus home at 18:45."
    );
    return view;
}

namespace {
class LibrarySearch final : public View, public SearchBarDelegate {
    public:
    void configure() {
        bar_->setDelegate(std::static_pointer_cast<LibrarySearch>(shared_from_this()));
        bar_->setPlaceholder("Search the library");
        bar_->setSearchBarStyle(SearchBarStyle::Minimal);
        bar_->setScopeButtonTitles({"All", "Places", "Albums"});
        bar_->setShowsScopeBar(true);
        bar_->setShowsBookmarkButton(true);
        bar_->setShowsCancelButton(true);
        addSubview(bar_);
        for (auto &row : rows_) {
            row = std::make_shared<Label>();
            row->setFont(Font::preferredFont(FontTextStyle::Body));
            addSubview(row);
        }
        update();
    }

    void searchBarTextDidChange(SearchBar &, const std::string &) override {
        update();
    }

    void searchBarSelectedScopeButtonIndexDidChange(SearchBar &, size_t) override {
        update();
    }

    void searchBarCancelButtonClicked(SearchBar &bar) override {
        bar.setText({});
        bar.setSelectedScopeButtonIndex(0, true);
        bar.searchTextField()->resignFirstResponder();
        update();
    }

    void searchBarSearchButtonClicked(SearchBar &bar) override {
        bar.searchTextField()->resignFirstResponder();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, barHeight(size.width) + rowHeight() * rows_.size()};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto width = bounds().size.width;
        const double top = barHeight(width);
        bar_->setFrame({-8, 0, width + 16, top});
        for (size_t i = 0; i < rows_.size(); ++i) {
            rows_[i]->setFrame({4, top + rowHeight() * i, std::max(0., width - 8), rowHeight() - 1});
        }
    }

    private:
    bool isTelevision() const {
        return traitCollection().userInterfaceIdiom == UserInterfaceIdiom::TV;
    }

    double barHeight(double width) const {
        return isTelevision() ? bar_->sizeThatFits({width + 16, 0}).height : 111;
    }

    double rowHeight() const {
        return isTelevision() ? 48 : 37;
    }

    void update() {
        const std::array<std::string, 5> entries{
            "Buenos Aires", "Lisbon", "Mendoza", "Family photos", "Summer in Lisbon"
        };
        const size_t scope = bar_->selectedScopeButtonIndex();
        const auto query = bar_->text();
        size_t count = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (scope && scope != (i < 3 ? 1 : 2)) {
                continue;
            }
            const auto &entry = entries[i];
            if (std::search(
                    entry.begin(),
                    entry.end(),
                    query.begin(),
                    query.end(),
                    [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }
                ) != entry.end()) {
                rows_[count++]->setText(entry);
            }
        }
        rows_[0]->setTextColor(count ? Color::label() : Color::secondaryLabel());
        if (!count) {
            rows_[count++]->setText("No results");
        }
        for (size_t i = 0; i < rows_.size(); ++i) {
            rows_[i]->setHidden(i >= count);
        }
    }

    std::shared_ptr<SearchBar> bar_ = std::make_shared<SearchBar>();
    std::array<std::shared_ptr<Label>, 5> rows_;
};
} // namespace

std::shared_ptr<View> makeSearchBarDemo() {
    auto view = std::make_shared<LibrarySearch>();
    view->configure();
    return view;
}
