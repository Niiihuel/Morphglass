//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/FilePicker/FilePickerDemo.h"
#include "Morphglass/Application/FilePicker.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"

using namespace morphglass;

namespace {
// The last picture that was chosen, and what there is to say of the files.
class ChosenFiles final : public View {
    public:
    static std::shared_ptr<ChosenFiles> create() {
        auto view = std::make_shared<ChosenFiles>();
        view->picture_ = std::make_shared<ImageView>(Image::systemNamed(
            "photo", ImageSymbolConfiguration::withPointSize(56, ImageSymbolWeight::Regular)
        ));
        view->picture_->setContentGravity(lightmorph::ContentGravity::Center);
        view->picture_->setTintColor(Color::tertiaryLabel());
        view->picture_->setClipsToBounds(true);
        view->picture_->setCornerConfiguration(CornerConfiguration::corners(12));
        view->text_ = std::make_shared<Label>();
        view->text_->setFont(Font::systemFont(15));
        view->text_->setTextColor(Color::secondaryLabel());
        view->text_->setTextAlignment(TextAlignment::Center);
        view->text_->setText("Nothing chosen yet");
        view->addSubview(view->picture_);
        view->addSubview(view->text_);
        return view;
    }

    void open(FilePicker::Options options) {
        const bool asked =
            FilePicker::open(std::move(options), [weak = self()](const std::vector<PickedFile> &files) {
                const auto view = weak.lock();
                if (!view || files.empty()) {
                    return;
                }
                std::string names;
                for (const auto &file : files) {
                    names += (names.empty() ? "" : ", ") + file.name;
                }
                view->text_->setText(names);
                files.front().load([weak, names](const PickedFile::Contents &contents) {
                    if (const auto view = weak.lock()) {
                        view->show(names, contents);
                    }
                });
            });
        if (!asked) {
            text_->setText("This system has no picker");
        }
    }

    void save() {
        const std::string note = "Written by Morphglass.\n";
        FilePicker::save("Note.txt", {note.begin(), note.end()}, [weak = self()](bool saved) {
            if (const auto view = weak.lock()) {
                view->text_->setText(saved ? "The note was saved" : "The note was not saved");
            }
        });
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        picture_->setFrame({16, 16, size.width - 32, size.height - 64});
        text_->setFrame({16, size.height - 40, size.width - 32, 24});
    }

    private:
    std::weak_ptr<ChosenFiles> self() {
        return std::static_pointer_cast<ChosenFiles>(shared_from_this());
    }

    void show(const std::string &names, const PickedFile::Contents &contents) {
        if (!contents) {
            text_->setText(names + " cannot be read");
        } else if (const auto image = Image::fromData(*contents)) {
            picture_->setImage(image);
            picture_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        } else {
            text_->setText(names + ", " + std::to_string(contents->size()) + " bytes");
        }
    }

    std::shared_ptr<ImageView> picture_;
    std::shared_ptr<Label> text_;
};
} // namespace

std::vector<GallerySection> filePickerDemoSections() {
    const auto chosen = ChosenFiles::create();
    const auto open = [&](std::string title, FilePicker::Options options) {
        return GalleryRow::action(std::move(title), [weak = std::weak_ptr(chosen), options] {
            if (const auto view = weak.lock()) {
                view->open(options);
            }
        });
    };
    return {
        {"Chosen", {GalleryRow::card(chosen, 260)}, ""},
        {"Open",
         {open("Choose a Photo", {.content = FilePicker::Content::Images}),
          open(
              "Choose Several Photos",
              {.content = FilePicker::Content::Images, .allowsMultipleSelection = true}
          ),
          open("Choose Any File", {}),
          open("Choose a Text or a PDF", {.extensions = {"txt", "pdf"}})},
         "Each system shows its own picker, so the application only knows of what the person chooses."},
        {"Save",
         {GalleryRow::action(
             "Save a Note",
             [weak = std::weak_ptr(chosen)] {
                 if (const auto view = weak.lock()) {
                     view->save();
                 }
             }
         )},
         ""}
    };
}
