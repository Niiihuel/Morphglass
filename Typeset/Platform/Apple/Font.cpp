//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Typeset/Font.h"
#include "Typeset/Platform/Apple/CFHandle.h"
#include "Typeset/Source/Validation.h"
#include <CoreText/CoreText.h>
#include <stdexcept>
#include <vector>

namespace typeset {
namespace detail {
std::string stringFromCF(CFStringRef string) {
    if (!string) {
        return {};
    }
    const CFIndex length = CFStringGetLength(string);
    CFIndex bytes = 0;
    CFStringGetBytes(string, CFRangeMake(0, length), kCFStringEncodingUTF8, 0, false, nullptr, 0, &bytes);
    std::string result(static_cast<size_t>(bytes), '\0');
    CFStringGetBytes(
        string,
        CFRangeMake(0, length),
        kCFStringEncodingUTF8,
        0,
        false,
        reinterpret_cast<UInt8 *>(result.data()),
        bytes,
        nullptr
    );
    return result;
}
} // namespace detail

using detail::CFHandle;

struct Font::Storage {
    CFHandle<CTFontRef> font;
    FontWeight weight = FontWeight::Regular;
    bool system = false;
    std::optional<double> leading;

    explicit Storage(
        CTFontRef value, FontWeight fontWeight, bool isSystem, std::optional<double> fontLeading = {}
    )
        : font(value), weight(fontWeight), system(isSystem), leading(fontLeading) {}
};

namespace {
double validPointSize(double pointSize) {
    if (!std::isfinite(pointSize) || pointSize <= 0 || pointSize > 16384) {
        throw std::invalid_argument("A font size must be finite, positive and at most 16384 points");
    }
    return pointSize;
}

FontWeight weightOf(CTFontRef font) {
    CFHandle traits(CTFontCopyTraits(font));
    double value = 0;
    if (traits) {
        if (auto number = static_cast<CFNumberRef>(CFDictionaryGetValue(traits.get(), kCTFontWeightTrait))) {
            CFNumberGetValue(number, kCFNumberDoubleType, &value);
        }
    }
    return detail::nearestWeight(value);
}

// The system font at a weight: the UI font's descriptor with the weight trait, as UIFont's
// systemFontOfSize:weight: resolves it.
CTFontRef createSystemFont(double pointSize, FontWeight weight) {
    CFHandle base(CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, pointSize, nullptr));
    if (!base) {
        throw std::runtime_error("The platform has no system font");
    }
    if (weight == FontWeight::Regular) {
        return base.release();
    }
    const double value = detail::weightValue(weight);
    CFHandle number(CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &value));
    const void *traitKeys[] = {kCTFontWeightTrait};
    const void *traitValues[] = {number.get()};
    CFHandle traits(CFDictionaryCreate(
        kCFAllocatorDefault,
        traitKeys,
        traitValues,
        1,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks
    ));
    const void *keys[] = {kCTFontTraitsAttribute};
    const void *values[] = {traits.get()};
    CFHandle attributes(CFDictionaryCreate(
        kCFAllocatorDefault, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks
    ));
    CFHandle descriptor(CTFontCopyFontDescriptor(base.get()));
    CFHandle weighted(CTFontDescriptorCreateCopyWithAttributes(descriptor.get(), attributes.get()));
    CTFontRef font = CTFontCreateWithFontDescriptor(weighted.get(), pointSize, nullptr);
    return font ? font : base.release();
}

CFStringRef createString(std::string_view text) {
    return CFStringCreateWithBytes(
        kCFAllocatorDefault,
        reinterpret_cast<const UInt8 *>(text.data()),
        static_cast<CFIndex>(text.size()),
        kCFStringEncodingUTF8,
        false
    );
}

// The face of a family nearest to a weight.
CTFontRef createFamilyFont(CFStringRef family, FontWeight weight, double pointSize) {
    const double value = detail::weightValue(weight);
    CFHandle number(CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &value));
    const void *traitKeys[] = {kCTFontWeightTrait};
    const void *traitValues[] = {number.get()};
    CFHandle traits(CFDictionaryCreate(
        kCFAllocatorDefault,
        traitKeys,
        traitValues,
        1,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks
    ));
    const void *keys[] = {kCTFontFamilyNameAttribute, kCTFontTraitsAttribute};
    const void *values[] = {family, traits.get()};
    CFHandle attributes(CFDictionaryCreate(
        kCFAllocatorDefault, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks
    ));
    CFHandle descriptor(CTFontDescriptorCreateWithAttributes(attributes.get()));
    return CTFontCreateWithFontDescriptor(descriptor.get(), pointSize, nullptr);
}
} // namespace

Font::Font() : Font(system(17)) {}

Font::Font(std::shared_ptr<const Storage> storage) : storage_(std::move(storage)) {}

Font Font::system(double pointSize, FontWeight weight) {
    validPointSize(pointSize);
    return Font(std::make_shared<Storage>(createSystemFont(pointSize, weight), weight, true));
}

std::optional<Font> Font::named(std::string_view postScriptName, double pointSize) {
    validPointSize(pointSize);
    CFHandle name(createString(postScriptName));
    if (!name || postScriptName.empty()) {
        return std::nullopt;
    }
    CFHandle font(CTFontCreateWithName(name.get(), pointSize, nullptr));
    if (!font) {
        return std::nullopt;
    }
    // CoreText substitutes a default face for unknown names.
    CFHandle actual(CTFontCopyPostScriptName(font.get()));
    if (!actual || CFStringCompare(actual.get(), name.get(), 0) != kCFCompareEqualTo) {
        return std::nullopt;
    }
    const auto weight = weightOf(font.get());
    return Font(std::make_shared<Storage>(font.release(), weight, false));
}

std::optional<Font> Font::ofFamily(std::string_view familyName, double pointSize) {
    validPointSize(pointSize);
    CFHandle name(createString(familyName));
    if (!name || familyName.empty()) {
        return std::nullopt;
    }
    CFHandle font(createFamilyFont(name.get(), FontWeight::Regular, pointSize));
    if (!font) {
        return std::nullopt;
    }
    // CoreText substitutes a default face for unknown families.
    CFHandle actual(CTFontCopyFamilyName(font.get()));
    if (!actual ||
        CFStringCompare(actual.get(), name.get(), kCFCompareCaseInsensitive) != kCFCompareEqualTo) {
        return std::nullopt;
    }
    const auto weight = weightOf(font.get());
    return Font(std::make_shared<Storage>(font.release(), weight, false));
}

std::vector<std::string> Font::familyNames() {
    CFHandle list(CTFontManagerCopyAvailableFontFamilyNames());
    std::vector<std::string> names;
    for (CFIndex index = 0; list && index < CFArrayGetCount(list.get()); ++index) {
        auto name = detail::stringFromCF(static_cast<CFStringRef>(CFArrayGetValueAtIndex(list.get(), index)));
        // The system's private families begin with a dot.
        if (!name.empty() && name.front() != '.') {
            names.push_back(std::move(name));
        }
    }
    return detail::sortedFamilies(std::move(names));
}

std::vector<FontFace> Font::faces(std::string_view familyName) {
    CFHandle name(createString(familyName));
    if (!name || familyName.empty()) {
        return {};
    }
    const void *keys[] = {kCTFontFamilyNameAttribute};
    const void *values[] = {name.get()};
    CFHandle attributes(CFDictionaryCreate(
        kCFAllocatorDefault, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks
    ));
    CFHandle family(CTFontDescriptorCreateWithAttributes(attributes.get()));
    CFHandle descriptors(CTFontDescriptorCreateMatchingFontDescriptors(family.get(), nullptr));
    std::vector<FontFace> normal;
    std::vector<FontFace> others;
    for (CFIndex index = 0; descriptors && index < CFArrayGetCount(descriptors.get()); ++index) {
        const auto descriptor =
            static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(descriptors.get(), index));
        CFHandle font(CTFontCreateWithFontDescriptor(descriptor, 17, nullptr));
        CFHandle style(CTFontCopyName(font.get(), kCTFontStyleNameKey));
        const auto traits = CTFontGetSymbolicTraits(font.get());
        const bool otherWidth = (traits & (kCTFontTraitCondensed | kCTFontTraitExpanded)) != 0;
        (otherWidth ? others : normal)
            .push_back(
                {detail::stringFromCF(style.get()), weightOf(font.get()), (traits & kCTFontTraitItalic) != 0}
            );
    }
    normal.insert(normal.end(), others.begin(), others.end());
    return detail::sortedFaces(std::move(normal));
}

Font Font::withSize(double pointSize) const {
    validPointSize(pointSize);
    if (storage_->system) {
        auto font = system(pointSize, storage_->weight);
        return isItalic() ? font.withItalic() : font;
    }
    CTFontRef font = CTFontCreateCopyWithAttributes(storage_->font.get(), pointSize, nullptr, nullptr);
    return Font(std::make_shared<Storage>(font, storage_->weight, false));
}

Font Font::withWeight(FontWeight weight) const {
    if (weight == storage_->weight) {
        return *this;
    }
    if (storage_->system) {
        auto font = system(pointSize(), weight);
        font = isItalic() ? font.withItalic() : font;
        return storage_->leading ? font.withLeading(*storage_->leading) : font;
    }
    CFHandle family(CTFontCopyFamilyName(storage_->font.get()));
    CTFontRef font = createFamilyFont(family.get(), weight, pointSize());
    if (!font) {
        return *this;
    }
    return Font(std::make_shared<Storage>(font, weight, false, storage_->leading));
}

Font Font::withLeading(double leading) const {
    if (!std::isfinite(leading)) {
        throw std::invalid_argument("A font's leading must be finite");
    }
    CFRetain(storage_->font.get());
    return Font(std::make_shared<Storage>(storage_->font.get(), storage_->weight, storage_->system, leading));
}

Font Font::withItalic() const {
    if (isItalic()) {
        return *this;
    }
    CTFontRef font = CTFontCreateCopyWithSymbolicTraits(
        storage_->font.get(), 0, nullptr, kCTFontTraitItalic, kCTFontTraitItalic
    );
    if (!font) {
        return *this;
    }
    return Font(std::make_shared<Storage>(font, storage_->weight, storage_->system, storage_->leading));
}

double Font::pointSize() const {
    return CTFontGetSize(storage_->font.get());
}

FontWeight Font::weight() const {
    return storage_->weight;
}

bool Font::isItalic() const {
    return (CTFontGetSymbolicTraits(storage_->font.get()) & kCTFontTraitItalic) != 0;
}

std::string Font::familyName() const {
    CFHandle name(CTFontCopyFamilyName(storage_->font.get()));
    return detail::stringFromCF(name.get());
}

std::string Font::postScriptName() const {
    CFHandle name(CTFontCopyPostScriptName(storage_->font.get()));
    return detail::stringFromCF(name.get());
}

double Font::ascender() const {
    return CTFontGetAscent(storage_->font.get());
}

double Font::descender() const {
    return -CTFontGetDescent(storage_->font.get());
}

double Font::leading() const {
    return storage_->leading ? *storage_->leading : CTFontGetLeading(storage_->font.get());
}

double Font::capHeight() const {
    return CTFontGetCapHeight(storage_->font.get());
}

double Font::xHeight() const {
    return CTFontGetXHeight(storage_->font.get());
}

double Font::lineHeight() const {
    return ascender() - descender();
}

bool Font::operator==(const Font &other) const {
    return storage_ == other.storage_ || (CFEqual(storage_->font.get(), other.storage_->font.get()) &&
                                          storage_->leading == other.storage_->leading);
}

const void *Font::platformFont() const {
    return storage_->font.get();
}
} // namespace typeset
