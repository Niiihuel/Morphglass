//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Text/Localization/Localization.h"
#include <algorithm>
#include <array>
#include <utility>

namespace morphglass {
namespace {
using namespace std::string_view_literals;

constexpr auto spanish = std::to_array<std::pair<std::string_view, std::string_view>>({
    // Actions
    {"Add", "Agregar"},
    {"Bookmarks", "Marcadores"},
    {"Camera", "Cámara"},
    {"Cancel", "Cancelar"},
    {"Clear", "Borrar"},
    {"Close", "Cerrar"},
    {"Compose", "Redactar"},
    {"Copy", "Copiar"},
    {"Cut", "Cortar"},
    {"Delete", "Eliminar"},
    {"Done", "Listo"},
    {"Edit", "Editar"},
    {"Mail", "Correo"},
    {"More", "Más"},
    {"Open in Browser", "Abrir en el navegador"},
    {"Organize", "Organizar"},
    {"Paste", "Pegar"},
    {"Redo", "Rehacer"},
    {"Refresh", "Actualizar"},
    {"Remove", "Quitar"},
    {"Rename", "Renombrar"},
    {"Reply", "Responder"},
    {"Save", "Guardar"},
    {"Open", "Abrir"},
    {"Images", "Imágenes"},
    {"Search", "Buscar"},
    {"Select", "Seleccionar"},
    {"Select All", "Seleccionar todo"},
    {"Share", "Compartir"},
    {"Share…", "Compartir…"},
    {"Stop", "Detener"},
    {"Undo", "Deshacer"},
    {"View More", "Ver más"},
    // Notifications
    {"Clear All", "Borrar todo"},
    {"Clear All Notifications", "Borrar todas las notificaciones"},
    {"Options", "Opciones"},
    {"Notification Center", "Centro de notificaciones"},
    {"Clear Notifications…", "Borrar notificaciones…"},
    {"No recent notifications", "No hay notificaciones recientes"},
    {"Show less", "Mostrar menos"},
    {"%1m ago", "hace %1 min"},
    {"%1h ago", "hace %1 h"},
    {"%1d ago", "hace %1 d"},
    // Widgets
    {"All Widgets", "Todos los widgets"},
    {"Drag a widget to place it on the desktop…", "Arrastra un widget para colocarlo en el escritorio…"},
    {"Drag a widget from this gallery to any place of the desktop, or press it to add it beside the others.",
     "Arrastra un widget de esta galería a cualquier lugar del escritorio, o púlsalo para agregarlo junto a "
     "los demás."},
    {"Drag widgets here to add them to Notification Center",
     "Arrastra widgets aquí para agregarlos al centro de notificaciones"},
    {"Edit “%1”…", "Editar “%1”…"},
    {"Edit Widgets", "Editar widgets"},
    {"Edit Widgets…", "Editar widgets…"},
    {"Extra Large", "Extragrande"},
    {"Extra Large Portrait", "Extragrande vertical"},
    {"Large", "Grande"},
    {"Medium", "Mediano"},
    {"Remove Widget", "Eliminar widget"},
    {"Search Widgets", "Buscar widgets"},
    {"Size", "Tamaño"},
    {"Small", "Pequeño"},
    {"Suggestions", "Sugerencias"},
    {"Widgets on Desktop", "Widgets en el escritorio"},
    // What a view is or does, for a reader
    {"Back", "Atrás"},
    {"Clear Text", "Borrar texto"},
    {"Collapse", "Contraer"},
    {"Collapsed", "Contraído"},
    {"Dictate", "Dictar"},
    {"Down", "Abajo"},
    {"Expand", "Expandir"},
    {"Expanded", "Expandido"},
    {"Face Recognition", "Reconocimiento facial"},
    {"Forward", "Adelante"},
    {"Help", "Ayuda"},
    {"Looking for You…", "Buscándote…"},
    {"Menu", "Menú"},
    {"Minimize", "Minimizar"},
    {"More Info", "Más información"},
    {"Next", "Siguiente"},
    {"Next Tabs", "Pestañas siguientes"},
    {"Not Recognized", "No reconocido"},
    {"Previous", "Anterior"},
    {"Previous Tabs", "Pestañas anteriores"},
    {"Recognized", "Reconocido"},
    {"Sidebar", "Barra lateral"},
    {"Up", "Arriba"},
    {"page %1 of %2", "página %1 de %2"},
    // Without content
    {"Check the spelling or try a new search.", "Revisa la ortografía o intenta otra búsqueda."},
    {"Loading…", "Cargando…"},
    {"No Results", "Sin resultados"},
    {"No Results for “%1”", "Sin resultados para “%1”"},
    {"%1 Items", "%1 elementos"},
    // Find
    {"%1 of %2", "%1 de %2"},
    {"All", "Todo"},
    {"Find", "Buscar"},
    {"Find Next", "Buscar siguiente"},
    {"Find Previous", "Buscar anterior"},
    {"Find and Replace", "Buscar y reemplazar"},
    {"Match Case", "Distinguir mayúsculas"},
    {"Not Found", "Sin resultados"},
    {"Replace", "Reemplazar"},
    {"Replace All", "Reemplazar todo"},
    {"Whole Words", "Palabras completas"},
    // Media
    {"Audio", "Audio"},
    {"Exit Full Screen", "Salir de pantalla completa"},
    {"Fast Forward", "Avanzar rápido"},
    {"Full Screen", "Pantalla completa"},
    {"LIVE", "EN VIVO"},
    {"Language", "Idioma"},
    {"Languages", "Idiomas"},
    {"Muted", "Sin sonido"},
    {"Off", "No"},
    {"On", "Sí"},
    {"Pause", "Pausar"},
    {"Picture in Picture", "Imagen dentro de imagen"},
    {"Play", "Reproducir"},
    {"Playback Speed", "Velocidad de reproducción"},
    {"Position", "Posición"},
    {"Rewind", "Rebobinar"},
    {"Skip Back %1 Seconds", "Retroceder %1 segundos"},
    {"Skip Forward %1 Seconds", "Avanzar %1 segundos"},
    {"Speed", "Velocidad"},
    {"Subtitles", "Subtítulos"},
    {"Volume", "Volumen"},
    // Colors
    {"BLUE", "AZUL"},
    {"Blue", "Azul"},
    {"Color %1", "Color %1"},
    {"Colors", "Colores"},
    {"GREEN", "VERDE"},
    {"Grid", "Cuadrícula"},
    {"Mint", "Menta"},
    {"OPACITY", "OPACIDAD"},
    {"Opacity", "Opacidad"},
    {"Orange", "Naranja"},
    {"Pink", "Rosa"},
    {"Purple", "Violeta"},
    {"RED", "ROJO"},
    {"Sliders", "Reguladores"},
    {"Spectrum", "Espectro"},
    {"sRGB Hex Color", "Color hexadecimal sRGB"},
    {"sRGB Hex Color #", "Color hexadecimal sRGB #"},
    // Text
    {"Align Left", "Alinear a la izquierda"},
    {"Align Right", "Alinear a la derecha"},
    {"Bulleted List", "Lista con viñetas"},
    {"Center", "Centrar"},
    {"Choose Font", "Elegir tipo de letra"},
    {"Dashed List", "Lista con guiones"},
    {"Default", "Predeterminado"},
    {"Default Font", "Tipo de letra predeterminado"},
    {"Font", "Tipo de letra"},
    {"Format", "Formato"},
    {"Justify", "Justificar"},
    {"Numbered List", "Lista numerada"},
    // Dates
    {"Next Month", "Mes siguiente"},
    {"Previous Month", "Mes anterior"},
    {"Time", "Hora"},
    // Keys, as they are on a keyboard
    {"Backspace", "Retroceso"},
    {"Del", "Supr"},
    {"End", "Fin"},
    {"Home", "Inicio"},
    {"Space", "Espacio"},
    // Languages
    {"Afrikaans", "Afrikáans"},
    {"Arabic", "Árabe"},
    {"Basque", "Euskera"},
    {"Bengali", "Bengalí"},
    {"Bulgarian", "Búlgaro"},
    {"Catalan", "Catalán"},
    {"Chinese", "Chino"},
    {"Croatian", "Croata"},
    {"Czech", "Checo"},
    {"Danish", "Danés"},
    {"Dutch", "Neerlandés"},
    {"English", "Inglés"},
    {"Estonian", "Estonio"},
    {"Finnish", "Finés"},
    {"French", "Francés"},
    {"Galician", "Gallego"},
    {"German", "Alemán"},
    {"Greek", "Griego"},
    {"Guarani", "Guaraní"},
    {"Hebrew", "Hebreo"},
    {"Hungarian", "Húngaro"},
    {"Icelandic", "Islandés"},
    {"Indonesian", "Indonesio"},
    {"Irish", "Irlandés"},
    {"Italian", "Italiano"},
    {"Japanese", "Japonés"},
    {"Korean", "Coreano"},
    {"Latin", "Latín"},
    {"Latvian", "Letón"},
    {"Lithuanian", "Lituano"},
    {"Malay", "Malayo"},
    {"Norwegian", "Noruego"},
    {"Persian", "Persa"},
    {"Polish", "Polaco"},
    {"Portuguese", "Portugués"},
    {"Romanian", "Rumano"},
    {"Russian", "Ruso"},
    {"Serbian", "Serbio"},
    {"Slovak", "Eslovaco"},
    {"Slovenian", "Esloveno"},
    {"Spanish", "Español"},
    {"Swahili", "Suajili"},
    {"Swedish", "Sueco"},
    {"Thai", "Tailandés"},
    {"Turkish", "Turco"},
    {"Ukrainian", "Ucraniano"},
    {"Vietnamese", "Vietnamita"},
    {"Welsh", "Galés"},
    {"Track %1", "Pista %1"},
});

struct Words {
    std::string language = "en";
    Localization::Translator translator;
};

Words &words() {
    static thread_local Words words;
    return words;
}
} // namespace

void Localization::setLanguage(std::string code) {
    words().language = std::move(code);
}

const std::string &Localization::language() {
    return words().language;
}

std::string_view Localization::baseLanguage() {
    return std::string_view(language()).substr(0, language().find_first_of("-_"));
}

void Localization::setTranslator(Translator translator) {
    words().translator = std::move(translator);
}

std::string Localization::text(std::string_view english, std::initializer_list<std::string_view> values) {
    const auto &translator = words().translator;
    auto translated = translator ? translator(english) : std::nullopt;
    if (!translated && baseLanguage() == "es") {
        const auto found =
            std::ranges::find(spanish, english, &std::pair<std::string_view, std::string_view>::first);
        if (found != spanish.end()) {
            translated = std::string(found->second);
        }
    }
    const std::string pattern = translated ? std::move(*translated) : std::string(english);
    if (!values.size()) {
        return pattern;
    }
    std::string result;
    for (size_t index = 0; index < pattern.size(); ++index) {
        const size_t place = pattern[index] == '%' && index + 1 < pattern.size()
                                 ? static_cast<size_t>(pattern[index + 1] - '1')
                                 : values.size();
        if (place < values.size()) {
            result += values.begin()[place];
            ++index;
        } else {
            result += pattern[index];
        }
    }
    return result;
}
} // namespace morphglass
