// Text as a picture on macOS, drawn by Core Text.
#include <CoreText/CoreText.h>

#include <cmath>
#include <memory>
#include <type_traits>

#include "platform/text.h"

namespace fl {
namespace {

struct Release {
    void operator()(CFTypeRef object) const { CFRelease(object); }
};
template <typename Ref>
using Owned = std::unique_ptr<std::remove_pointer_t<Ref>, Release>;

Owned<CFStringRef> string_of(const std::string& utf8) {
    return Owned<CFStringRef>(CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(utf8.data()),
                                                      static_cast<CFIndex>(utf8.size()), kCFStringEncodingUTF8, false));
}

// The font whose lines are `height` high, as the cell height of GDI. A Mac without the face of the game takes a narrow
// one that every macOS has, otherwise the labels would run out of their places.
Owned<CTFontRef> font_of(const char* face, int height) {
    const Owned<CFStringRef> wanted = string_of(face);
    Owned<CTFontRef> font(CTFontCreateWithName(wanted.get(), height, nullptr));
    const Owned<CFStringRef> family(CTFontCopyFamilyName(font.get()));
    if (CFStringCompare(family.get(), wanted.get(), kCFCompareCaseInsensitive) != kCFCompareEqualTo)
        font.reset(CTFontCreateWithName(CFSTR("Avenir Next Condensed"), height, nullptr));
    const CGFloat cell = CTFontGetAscent(font.get()) + CTFontGetDescent(font.get());
    return Owned<CTFontRef>(CTFontCreateCopyWithAttributes(font.get(), height * height / cell, nullptr, nullptr));
}

Owned<CTLineRef> line_of(CFStringRef text, CTFontRef font) {
    const void* keys[] = {kCTFontAttributeName, kCTForegroundColorFromContextAttributeName};
    const void* values[] = {font, kCFBooleanTrue};
    const Owned<CFDictionaryRef> attributes(
        CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    const Owned<CFAttributedStringRef> string(CFAttributedStringCreate(nullptr, text, attributes.get()));
    return Owned<CTLineRef>(CTLineCreateWithAttributedString(string.get()));
}

}  // namespace

Image render_text(const std::string& utf8, int height, const char* face) {
    Image image;
    if (utf8.empty() || height <= 0) return image;
    const Owned<CFStringRef> text = string_of(utf8);
    if (!text) return image;  // not UTF-8
    const Owned<CTFontRef> font = font_of(face, height);
    const Owned<CTLineRef> line = line_of(text.get(), font.get());
    const int width = static_cast<int>(std::ceil(CTLineGetTypographicBounds(line.get(), nullptr, nullptr, nullptr)));
    if (width <= 0) return image;

    // An alpha-only picture: Core Text writes the coverage itself.
    std::vector<std::uint8_t> coverage(static_cast<size_t>(width) * static_cast<size_t>(height));
    const Owned<CGContextRef> context(CGBitmapContextCreate(coverage.data(), static_cast<size_t>(width),
                                                            static_cast<size_t>(height), 8, static_cast<size_t>(width),
                                                            nullptr, static_cast<CGBitmapInfo>(kCGImageAlphaOnly)));
    if (!context) return image;
    CGContextSetGrayFillColor(context.get(), 1, 1);
    CGContextSetTextPosition(context.get(), 0, CTFontGetDescent(font.get()));
    CTLineDraw(line.get(), context.get());

    image.width = width;
    image.height = height;
    image.pixels.reserve(coverage.size());
    for (const std::uint8_t covered : coverage)
        image.pixels.push_back(0x00FFFFFFu | static_cast<std::uint32_t>(covered) << 24);
    return image;
}

}  // namespace fl
