#ifdef _WIN32
#include "platform/text.h"

#include <windows.h>

namespace fl {

Image render_text(const std::string& utf8, int height, const char* face) {
    Image image;
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (length <= 0 || height <= 0) return image;
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &wide[0], length);

    const HDC context = CreateCompatibleDC(nullptr);
    const HFONT font = CreateFontA(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    const HGDIOBJ old_font = SelectObject(context, font);
    SIZE size{};
    GetTextExtentPoint32W(context, wide.c_str(), length, &size);

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = -size.cy;  // the top row first
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HBITMAP bitmap =
        size.cx > 0 && size.cy > 0 ? CreateDIBSection(context, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (bitmap) {
        const HGDIOBJ old_bitmap = SelectObject(context, bitmap);
        SetTextColor(context, RGB(255, 255, 255));
        SetBkColor(context, RGB(0, 0, 0));
        TextOutW(context, 0, 0, wide.c_str(), length);
        GdiFlush();
        image.width = size.cx;
        image.height = size.cy;
        const auto* source = static_cast<const std::uint32_t*>(bits);
        image.pixels.resize(static_cast<size_t>(size.cx) * static_cast<size_t>(size.cy));
        for (size_t i = 0; i < image.pixels.size(); ++i)
            image.pixels[i] = 0x00FFFFFFu | ((source[i] >> 8) & 255u) << 24;  // green: the coverage
        SelectObject(context, old_bitmap);
        DeleteObject(bitmap);
    }
    SelectObject(context, old_font);
    DeleteObject(font);
    DeleteDC(context);
    return image;
}

}  // namespace fl
#endif
