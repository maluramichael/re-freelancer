#include "window_picture.h"

#include "core/bmp.h"

namespace fl {

void write_window_picture(HWND window, const std::string& path) {
    RECT area{};
    GetWindowRect(window, &area);
    const int width = area.right - area.left, height = area.bottom - area.top;
    const HDC screen = GetDC(nullptr);
    const HDC context = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(context, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    const HGDIOBJ old = SelectObject(context, bitmap);
    PrintWindow(window, context, 0);
    GdiFlush();
    Image picture{width, height, {}};
    const auto* pixels = static_cast<const std::uint32_t*>(bits);
    picture.pixels.assign(pixels, pixels + static_cast<size_t>(width) * static_cast<size_t>(height));
    for (std::uint32_t& pixel : picture.pixels) pixel |= 0xFF000000u;
    write_bmp(path, picture);
    SelectObject(context, old);
    DeleteObject(bitmap);
    DeleteDC(context);
    ReleaseDC(nullptr, screen);
}

}  // namespace fl
