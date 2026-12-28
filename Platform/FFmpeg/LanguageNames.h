//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace morphglass::detail {
// The name of a language in the application's, from what a file calls it: "spa", "es" or "es-419". The code
// itself when it is another one, and nothing when the file does not know.
inline std::string languageName(std::string_view code) {
    struct Language {
        // Those of ISO 639-2, of which some languages have two, and that of ISO 639-1.
        std::string_view codes[3];
        std::string_view name;
    };

    static constexpr auto languages = std::to_array<Language>({
        {{"afr", "", "af"}, "Afrikaans"},    {{"ara", "", "ar"}, "Arabic"},
        {{"ben", "", "bn"}, "Bengali"},      {{"bul", "", "bg"}, "Bulgarian"},
        {{"cat", "", "ca"}, "Catalan"},      {{"ces", "cze", "cs"}, "Czech"},
        {{"cym", "wel", "cy"}, "Welsh"},     {{"dan", "", "da"}, "Danish"},
        {{"deu", "ger", "de"}, "German"},    {{"ell", "gre", "el"}, "Greek"},
        {{"eng", "", "en"}, "English"},      {{"est", "", "et"}, "Estonian"},
        {{"eus", "baq", "eu"}, "Basque"},    {{"fas", "per", "fa"}, "Persian"},
        {{"fil", "", "tl"}, "Filipino"},     {{"fin", "", "fi"}, "Finnish"},
        {{"fra", "fre", "fr"}, "French"},    {{"gle", "", "ga"}, "Irish"},
        {{"glg", "", "gl"}, "Galician"},     {{"grn", "", "gn"}, "Guarani"},
        {{"heb", "", "he"}, "Hebrew"},       {{"hin", "", "hi"}, "Hindi"},
        {{"hrv", "", "hr"}, "Croatian"},     {{"hun", "", "hu"}, "Hungarian"},
        {{"ind", "", "id"}, "Indonesian"},   {{"isl", "ice", "is"}, "Icelandic"},
        {{"ita", "", "it"}, "Italian"},      {{"jpn", "", "ja"}, "Japanese"},
        {{"kor", "", "ko"}, "Korean"},       {{"lat", "", "la"}, "Latin"},
        {{"lav", "", "lv"}, "Latvian"},      {{"lit", "", "lt"}, "Lithuanian"},
        {{"msa", "may", "ms"}, "Malay"},     {{"nld", "dut", "nl"}, "Dutch"},
        {{"nor", "nob", "no"}, "Norwegian"}, {{"pol", "", "pl"}, "Polish"},
        {{"por", "", "pt"}, "Portuguese"},   {{"que", "", "qu"}, "Quechua"},
        {{"ron", "rum", "ro"}, "Romanian"},  {{"rus", "", "ru"}, "Russian"},
        {{"slk", "slo", "sk"}, "Slovak"},    {{"slv", "", "sl"}, "Slovenian"},
        {{"spa", "", "es"}, "Spanish"},      {{"srp", "", "sr"}, "Serbian"},
        {{"swa", "", "sw"}, "Swahili"},      {{"swe", "", "sv"}, "Swedish"},
        {{"tam", "", "ta"}, "Tamil"},        {{"tel", "", "te"}, "Telugu"},
        {{"tha", "", "th"}, "Thai"},         {{"tur", "", "tr"}, "Turkish"},
        {{"ukr", "", "uk"}, "Ukrainian"},    {{"urd", "", "ur"}, "Urdu"},
        {{"vie", "", "vi"}, "Vietnamese"},   {{"zho", "chi", "zh"}, "Chinese"},
    });
    if (code.empty() || code == "und") {
        return {};
    }
    const auto base = code.substr(0, code.find_first_of("-_"));
    const auto found = std::ranges::find_if(languages, [&](const Language &language) {
        return std::ranges::count(language.codes, base) > 0;
    });
    return found == languages.end() ? std::string(code) : Localization::text(found->name);
}
} // namespace morphglass::detail
