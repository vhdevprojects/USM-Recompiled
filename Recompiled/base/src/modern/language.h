#pragma once

#include <cstddef>
#include <cstdint>

// Texts in the five languages of the game.
//
// A new text needs one line, in the order English, French, German, Spanish, Italian:
//
//     #include "language.h"
//     canvas.text(..., tr<"NEW RANK", "NOUVEAU RANG", "NEUER RANG", "RANGO NUEVO", "NUOVO GRADO">(), ...);
//
// and in tables, where the language is looked up when the text is drawn:
//
//     constexpr language::phrase NAME = words<"BRIDGE", "PONT", "BRÜCKE", "PUENTE", "PONTE">;
//     NAME.get()
//
// The sources are UTF-8, the result is a const char * in Windows-1252 that stays valid forever. ui_canvas, rich_text
// and the game itself use it as it is, for menu_canvas it is wrapped: menu_shared::to_wide(tr<...>()).
// The compiler refuses characters that Windows-1252 does not have and translations with other % or ~ marks than the
// English text. Do not store the result of tr() or get() for longer than one picture, the language can change.
struct FileUSM;

namespace language {

enum id : uint32_t { english, french, german, spanish, italian };
inline constexpr uint32_t COUNT = 5;

// Setting "Language" of the ini: auto, en, fr, de, es, it. False = only completely there after a restart.
bool choose_setting(const char *code);

// The language the texts of the game have now.
inline uint32_t current()
{
    const auto value = *reinterpret_cast<const volatile uint32_t *>(0x0096B430);
    return value < COUNT ? value : 0;
}

// A text of the source as Windows-1252.
template <size_t N>
struct literal {
    char text[N]{};

    consteval literal(const char (&source)[N])
    {
        size_t out = 0;
        for (size_t i = 0; i < N && source[i] != '\0';) {
            const auto byte = [&source](size_t at) { return static_cast<uint32_t>(static_cast<unsigned char>(source[at])); };
            uint32_t code = byte(i++);
            if (code >= 0xE0) {
                code = (code & 0x0F) << 12 | (byte(i) & 0x3F) << 6 | (byte(i + 1) & 0x3F);
                i += 2;
            } else if (code >= 0x80) {
                code = (code & 0x1F) << 6 | (byte(i++) & 0x3F);
            }

            text[out++] = static_cast<char>(to_1252(code));
        }
    }

private:
    static consteval uint32_t to_1252(uint32_t code)
    {
        switch (code) {
        case 0x2026: return 0x85;  // ...
        case 0x2019: return 0x92;
        case 0x201E: return 0x84;
        case 0x201C: return 0x93;
        case 0x201D: return 0x94;
        case 0x2013: return 0x96;
        case 0x2022: return 0x95;
        case 0x0152: return 0x8C;
        case 0x0153: return 0x9C;
        default: break;
        }

        if (code >= 0x100 || (code >= 0x80 && code < 0xA0)) {
            throw "character is not in Windows-1252";
        }
        return code;
    }
};

// Same % marks in the same order, same number of ~ marks
consteval bool same_marks(const char *a, const char *b)
{
    const auto next = [](const char *&p) {
        while (*p != '\0' && *p != '%') {
            ++p;
        }
        if (*p == '\0') {
            return '\0';
        }
        ++p;
        while ((*p >= '0' && *p <= '9') || *p == '.' || *p == '+' || *p == '-' || *p == ' ') {
            ++p;
        }
        return *p != '\0' ? *p++ : '\0';
    };
    const auto count = [](const char *p) {
        int result = 0;
        for (; *p != '\0'; ++p) {
            result += *p == '~' ? 1 : 0;
        }
        return result;
    };

    if (count(a) != count(b)) {
        return false;
    }
    for (;;) {
        const char x = next(a);
        if (x != next(b)) {
            return false;
        }
        if (x == '\0') {
            return true;
        }
    }
}

struct phrase {
    const char *text[COUNT];

    const char *get() const
    {
        return text[current()];
    }

    // For logs and as a name that does not change
    const char *in_english() const
    {
        return text[english];
    }
};

template <literal English, literal French, literal German, literal Spanish, literal Italian>
struct holder {
    static_assert(same_marks(English.text, French.text) && same_marks(English.text, German.text) &&
                      same_marks(English.text, Spanish.text) && same_marks(English.text, Italian.text),
                  "a translation has other % or ~ marks than the English text");
    static constexpr phrase value{{English.text, French.text, German.text, Spanish.text, Italian.text}};
};

// Names that are the same everywhere
template <literal Text>
struct holder_of_one {
    static constexpr phrase value{{Text.text, Text.text, Text.text, Text.text, Text.text}};
};

// A text that was taken from the game before the language was changed, in the current language. Texts that are not
// known stay as they are.
const char *renew(const char *text);

}  // namespace language

template <language::literal English, language::literal French, language::literal German, language::literal Spanish,
          language::literal Italian>
inline constexpr language::phrase words = language::holder<English, French, German, Spanish, Italian>::value;

template <language::literal Text>
inline constexpr language::phrase same_words = language::holder_of_one<Text>::value;

template <language::literal English, language::literal French, language::literal German, language::literal Spanish,
          language::literal Italian>
const char *tr()
{
    return language::holder<English, French, German, Spanish, Italian>::value.get();
}

// Names of the characters as the text packs of the game have them
namespace names {

inline constexpr auto SPIDER_MAN = same_words<"SPIDER-MAN">;
inline constexpr auto PETER_PARKER = same_words<"PETER PARKER">;
inline constexpr auto VENOM = words<"VENOM", "VENOM", "VENOM", "VENENO", "VENOM">;
inline constexpr auto CARNAGE = words<"CARNAGE", "CARNAGE", "CARNAGE", "MATANZA", "CARNAGE">;
inline constexpr auto BEETLE = words<"BEETLE", "LE SCARABÉE", "BEETLE", "ESCARABAJO", "BEETLE">;
inline constexpr auto WOLVERINE = words<"WOLVERINE", "WOLVERINE", "WOLVERINE", "LOBEZNO", "WOLVERINE">;
inline constexpr auto RHINO = words<"RHINO", "RHINO", "RHINO", "RINO", "RHINO">;
inline constexpr auto SILVER_SABLE =
    words<"SILVER SABLE", "SILVER SABLE", "SILVER SABLE", "MARTA PLATEADA", "SILVER SABLE">;
inline constexpr auto GREEN_GOBLIN =
    words<"GREEN GOBLIN", "LE BOUFFON VERT", "GRÜNER KOBOLD", "DUENDE VERDE", "GOBLIN">;
inline constexpr auto SHOCKER = words<"SHOCKER", "LE SHOCKER", "SHOCKER", "SHOCKER", "SHOCKER">;
inline constexpr auto ELECTRO = same_words<"ELECTRO">;
inline constexpr auto MYSTIQUE = words<"MYSTIQUE", "MYSTIQUE", "MYSTIQUE", "MÍSTICA", "MYSTICA">;
inline constexpr auto JOHNNY_STORM = same_words<"JOHNNY STORM">;

}  // namespace names

// Keys and buttons that are written as a word. rich_text.cpp draws them as keys when they stand in quotation marks.
namespace buttons {

inline constexpr auto CROSS = words<"CROSS", "CROIX", "KREUZ", "EQUIS", "CROCE">;
inline constexpr auto CIRCLE = words<"CIRCLE", "ROND", "KREIS", "CÍRCULO", "CERCHIO">;
inline constexpr auto SQUARE = words<"SQUARE", "CARRÉ", "QUADRAT", "CUADRADO", "QUADRATO">;
inline constexpr auto TRIANGLE = words<"TRIANGLE", "TRIANGLE", "DREIECK", "TRIÁNGULO", "TRIANGOLO">;
inline constexpr auto UP = words<"UP", "HAUT", "OBEN", "ARRIBA", "SU">;
inline constexpr auto DOWN = words<"DOWN", "BAS", "UNTEN", "ABAJO", "GIÙ">;
inline constexpr auto LEFT = words<"LEFT", "GAUCHE", "LINKS", "IZQUIERDA", "SINISTRA">;
inline constexpr auto RIGHT = words<"RIGHT", "DROITE", "RECHTS", "DERECHA", "DESTRA">;
inline constexpr auto UP_DOWN = words<"UP & DOWN", "HAUT ET BAS", "OBEN & UNTEN", "ARRIBA Y ABAJO", "SU E GIÙ">;
inline constexpr auto LEFT_RIGHT =
    words<"LEFT & RIGHT", "GAUCHE ET DROITE", "LINKS & RECHTS", "IZQUIERDA Y DERECHA", "SINISTRA E DESTRA">;
inline constexpr auto D_PAD = words<"D-PAD", "CROIX DIRECTIONNELLE", "STEUERKREUZ", "CRUCETA", "CROCE DIREZIONALE">;
inline constexpr auto TOUCHPAD = words<"TOUCHPAD", "PAVÉ TACTILE", "TOUCHPAD", "PANEL TÁCTIL", "TOUCHPAD">;
inline constexpr auto ENTER = words<"ENTER", "ENTRÉE", "EINGABE", "INTRO", "INVIO">;
inline constexpr auto SPACE = words<"SPACE", "ESPACE", "LEERTASTE", "ESPACIO", "SPAZIO">;
inline constexpr auto ESC = words<"ESC", "ÉCHAP", "ESC", "ESC", "ESC">;

inline constexpr const language::phrase *ALL[] = {&CROSS, &CIRCLE, &SQUARE,     &TRIANGLE, &UP,       &DOWN,  &LEFT, &RIGHT,
                                                  &UP_DOWN, &LEFT_RIGHT, &D_PAD, &TOUCHPAD, &ENTER, &SPACE, &ESC};

}  // namespace buttons

extern void language_patch();
