// Text as a picture on Linux: fontconfig finds the font, FreeType draws it.
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <memory>
#include <string_view>
#include <type_traits>
#include <vector>

#include "platform/text.h"

namespace fl {
namespace {

struct FreeFace {
    void operator()(FT_Face face) const { FT_Done_Face(face); }
};
using Face = std::unique_ptr<std::remove_pointer_t<FT_Face>, FreeFace>;

FT_Library library() {
    static FT_Library shared = [] {
        FT_Library made = nullptr;
        return FT_Init_FreeType(&made) == 0 ? made : nullptr;
    }();
    return shared;
}

// The font of the system that comes closest to the wanted name, nullptr if there is none at all.
Face open_face(const std::string& name, bool bold) {
    if (!library()) return nullptr;
    FcPattern* wanted = FcPatternCreate();
    FcPatternAddString(wanted, FC_FAMILY, reinterpret_cast<const FcChar8*>(name.c_str()));
    FcPatternAddInteger(wanted, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
    FcPatternAddBool(wanted, FC_SCALABLE, FcTrue);
    FcConfigSubstitute(nullptr, wanted, FcMatchPattern);
    FcDefaultSubstitute(wanted);
    FcResult result = FcResultNoMatch;
    FcPattern* found = FcFontMatch(nullptr, wanted, &result);
    FT_Face face = nullptr;
    FcChar8* file = nullptr;
    int index = 0;
    if (found && FcPatternGetString(found, FC_FILE, 0, &file) == FcResultMatch) {
        FcPatternGetInteger(found, FC_INDEX, 0, &index);
        if (FT_New_Face(library(), reinterpret_cast<const char*>(file), index, &face) != 0) face = nullptr;
    }
    if (found) FcPatternDestroy(found);
    FcPatternDestroy(wanted);
    return Face(face);
}

// Calls put(x, y, coverage) for every covered pixel of the text, whose pen starts at 0 on the baseline (y downwards).
// Returns the width.
template <class Put>
int each_pixel(FT_Face face, const std::vector<char32_t>& text, Put put) {
    int pen = 0;
    for (const char32_t c : text) {
        if (FT_Load_Char(face, c, FT_LOAD_RENDER) != 0) continue;
        const FT_GlyphSlot glyph = face->glyph;
        const FT_Bitmap& bitmap = glyph->bitmap;
        for (int y = 0; y < static_cast<int>(bitmap.rows); ++y)
            for (int x = 0; x < static_cast<int>(bitmap.width); ++x)
                if (const std::uint8_t covered = bitmap.buffer[y * bitmap.pitch + x])
                    put(pen + glyph->bitmap_left + x, y - glyph->bitmap_top, covered);
        pen += static_cast<int>(glyph->advance.x >> 6);
    }
    return pen;
}

std::vector<char32_t> code_points(std::string_view utf8) {
    std::vector<char32_t> out;
    for (std::size_t i = 0; i < utf8.size();) {
        const auto first = static_cast<unsigned char>(utf8[i++]);
        const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
        char32_t c = more ? first & (0x3Fu >> more) : first;
        for (int k = 0; k < more && i < utf8.size(); ++k) c = c << 6 | (static_cast<unsigned char>(utf8[i++]) & 0x3Fu);
        out.push_back(c);
    }
    return out;
}

}  // namespace

Image render_text(const std::string& utf8, int height, const char* face) {
    Image image;
    if (utf8.empty() || height <= 0) return image;
    const Face font = open_face(face, false);
    if (!font) return image;
    // `height` is the height of a line, as the cell height of GDI.
    const int cell = font->ascender - font->descender;
    FT_Set_Pixel_Sizes(font.get(), 0, static_cast<FT_UInt>(cell > 0 ? height * font->units_per_EM / cell : height));
    const std::vector<char32_t> text = code_points(utf8);
    const int width = each_pixel(font.get(), text, [](int, int, std::uint8_t) {});
    if (width <= 0) return image;
    image.width = width;
    image.height = height;
    image.pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0x00FFFFFFu);
    const int baseline = static_cast<int>(font->size->metrics.ascender >> 6);
    each_pixel(font.get(), text, [&](int x, int y, std::uint8_t covered) {
        y += baseline;
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        image.pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
            0x00FFFFFFu | static_cast<std::uint32_t>(covered) << 24;
    });
    return image;
}

}  // namespace fl
