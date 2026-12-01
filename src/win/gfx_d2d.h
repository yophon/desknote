// 绘图接口的 Windows 实现要用的东西：Direct2D / DirectWrite 工厂，Painter 的定义。
// 只有 gfx_d2d.cpp 和画布（ui.cpp 里的 Canvas）引用；界面代码只认 gfx.h
#pragma once
#include "win.h"
#include "gfx.h"
#include <d2d1.h>
#include <dwrite.h>

struct Painter { ID2D1RenderTarget* rt = nullptr; };

namespace Gfx
{
    ID2D1Factory* D2D();
    IDWriteFactory* DW();
    D2D1_COLOR_F Color(u32 argb);
    // 图片（image_win.cpp）：缓存的位图、WIC 工厂随 ReleaseAll 一起释放
    bool ImagesHeld();
    void ReleaseImages();
    bool DibToPng(const void* dib, int len, Bytes* out); // 剪贴板的 CF_DIB 转 PNG
}
