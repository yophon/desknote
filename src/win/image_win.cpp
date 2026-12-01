// 便签里的图片（gopan doc/39 八）的 Windows 部分：WIC 解码、按显示大小缩放、画到 Direct2D 上；剪贴板里的位图转成 PNG。
// 解码好的位图按「路径 + 像素大小」缓存，和别的绘图资源一起空闲几秒后释放（Gfx::ReleaseAll）。
// WIC 要 COM：只在界面线程里用，第一次用时初始化。
#include "gfx_d2d.h"
#include <wincodec.h>

// 不链 uuid.lib / windowscodecs.lib：要用的 GUID 自己写
static const GUID kClsidWicFactory = { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID kFormatPBGRA = { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10 } };
static const GUID kContainerPng = { 0x1b7cfaf4, 0x713f, 0x473c, { 0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf } };

template <class T> static void Rel(T*& p) { if (p) { p->Release(); p = nullptr; } }

namespace Gfx
{
    static IWICImagingFactory* wic;

    static IWICImagingFactory* Wic()
    {
        static bool com;
        if (!com) { com = true; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }
        if (!wic) CoCreateInstance(kClsidWicFactory, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), (void**)&wic);
        Touch();
        return wic;
    }

    // ---- 原始尺寸：按路径记着（很小，不释放）；文件不在时不记，等它同步下来 ----
    struct SizeEntry { Str path; int w, h; };
    static Vec<SizeEntry> sizes;

    static IWICBitmapFrameDecode* OpenFrame(const wchar_t* path)
    {
        IWICImagingFactory* f = Wic();
        if (!f) return nullptr;
        IWICBitmapDecoder* dec = nullptr;
        if (FAILED(f->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) || !dec) return nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        dec->GetFrame(0, &frame); // 动图只取第一帧
        dec->Release();
        return frame;
    }

    bool ImageSize(const Str& path, int* w, int* h)
    {
        for (int i = 0; i < sizes.n; i++)
            if (sizes[i].path == path) { *w = sizes[i].w; *h = sizes[i].h; return true; }
        if (!path.n || !FileExists(path.c())) return false;
        IWICBitmapFrameDecode* frame = OpenFrame(path.c());
        if (!frame) return false;
        UINT fw = 0, fh = 0;
        frame->GetSize(&fw, &fh);
        frame->Release();
        if (!fw || !fh) return false;
        SizeEntry e;
        e.path = path;
        e.w = (int)fw;
        e.h = (int)fh;
        sizes.Push(e);
        *w = e.w;
        *h = e.h;
        return true;
    }

    // ---- 解码好、缩放到显示大小的位图 ----
    struct BmpEntry { Str path; int pw, ph; IWICBitmap* bmp; u64 used; };
    static Vec<BmpEntry> bmps;
    static const int MaxBitmaps = 24;

    static IWICBitmap* Decode(const Str& path, int pw, int ph)
    {
        IWICImagingFactory* f = Wic();
        IWICBitmapFrameDecode* frame = f ? OpenFrame(path.c()) : nullptr;
        if (!frame) return nullptr;
        IWICBitmapSource* src = frame;
        UINT fw = 0, fh = 0;
        frame->GetSize(&fw, &fh);
        IWICBitmapScaler* scaler = nullptr;
        if ((int)fw != pw || (int)fh != ph)
        {
            if (SUCCEEDED(f->CreateBitmapScaler(&scaler)) && scaler &&
                SUCCEEDED(scaler->Initialize(frame, (UINT)pw, (UINT)ph, WICBitmapInterpolationModeFant)))
                src = scaler;
        }
        IWICFormatConverter* conv = nullptr;
        IWICBitmap* out = nullptr;
        if (SUCCEEDED(f->CreateFormatConverter(&conv)) && conv &&
            SUCCEEDED(conv->Initialize(src, kFormatPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
            f->CreateBitmapFromSource(conv, WICBitmapCacheOnLoad, &out);
        Rel(conv);
        Rel(scaler);
        frame->Release();
        return out;
    }

    void DrawImage(Painter* p, const Str& path, RectF dst, float alpha)
    {
        float dpiX = 96, dpiY = 96;
        p->rt->GetDpi(&dpiX, &dpiY);
        int pw = Max(1, (int)(dst.W() * dpiX / 96 + 0.5f)), ph = Max(1, (int)(dst.H() * dpiY / 96 + 0.5f));
        IWICBitmap* bmp = nullptr;
        for (int i = 0; i < bmps.n; i++)
            if (bmps[i].pw == pw && bmps[i].ph == ph && bmps[i].path == path) { bmp = bmps[i].bmp; bmps[i].used = TickMs(); break; }
        if (!bmp)
        {
            bmp = Decode(path, pw, ph);
            if (!bmp) return;
            if (bmps.n >= MaxBitmaps)
            {
                int old = 0;
                for (int i = 1; i < bmps.n; i++) if (bmps[i].used < bmps[old].used) old = i;
                bmps[old].bmp->Release();
                bmps.RemoveAt(old);
            }
            BmpEntry e;
            e.path = path;
            e.pw = pw;
            e.ph = ph;
            e.bmp = bmp;
            e.used = TickMs();
            bmps.Push(e);
        }
        ID2D1Bitmap* b = nullptr;
        if (FAILED(p->rt->CreateBitmapFromWicBitmap(bmp, nullptr, &b)) || !b) return;
        p->rt->DrawBitmap(b, D2D1::RectF(dst.left, dst.top, dst.right, dst.bottom), Clamp(alpha, 0.f, 1.f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        b->Release();
    }

    bool ImagesHeld() { return wic != nullptr || bmps.n > 0; }

    void ReleaseImages()
    {
        for (int i = 0; i < bmps.n; i++) bmps[i].bmp->Release();
        bmps.Clear();
        Rel(wic);
    }

    // 剪贴板的 CF_DIB（BITMAPINFOHEADER + 调色板/位掩码 + 像素）补上文件头当 BMP 解，再编码成 PNG
    bool DibToPng(const void* dib, int len, Bytes* out)
    {
        if (len < (int)sizeof(BITMAPINFOHEADER)) return false;
        const BITMAPINFOHEADER* bi = (const BITMAPINFOHEADER*)dib;
        int colors = bi->biClrUsed ? (int)bi->biClrUsed : (bi->biBitCount <= 8 ? 1 << bi->biBitCount : 0);
        int masks = (bi->biSize == sizeof(BITMAPINFOHEADER) && bi->biCompression == BI_BITFIELDS) ? 12 : 0;
        BITMAPFILEHEADER fh = {};
        fh.bfType = 0x4D42;
        fh.bfSize = (DWORD)(sizeof(fh) + len);
        fh.bfOffBits = (DWORD)(sizeof(fh) + bi->biSize + masks + colors * 4);
        Bytes bmp;
        bmp.Append(&fh, sizeof(fh));
        bmp.Append(dib, len);

        IWICImagingFactory* f = Wic();
        if (!f) return false;
        bool ok = false;
        IWICStream* in = nullptr;
        IWICBitmapDecoder* dec = nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        IStream* mem = nullptr;
        IWICBitmapEncoder* enc = nullptr;
        IWICBitmapFrameEncode* fe = nullptr;
        if (SUCCEEDED(f->CreateStream(&in)) && SUCCEEDED(in->InitializeFromMemory((BYTE*)bmp.p, (DWORD)bmp.n)) &&
            SUCCEEDED(f->CreateDecoderFromStream(in, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &frame)) &&
            SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &mem)) && SUCCEEDED(f->CreateEncoder(kContainerPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(mem, WICBitmapEncoderNoCache)) && SUCCEEDED(enc->CreateNewFrame(&fe, nullptr)) &&
            SUCCEEDED(fe->Initialize(nullptr)) && SUCCEEDED(fe->WriteSource(frame, nullptr)) && SUCCEEDED(fe->Commit()) && SUCCEEDED(enc->Commit()))
        {
            HGLOBAL g = nullptr;
            if (SUCCEEDED(GetHGlobalFromStream(mem, &g)) && g)
            {
                STATSTG st = {};
                mem->Stat(&st, STATFLAG_NONAME);
                const void* d = GlobalLock(g);
                if (d && st.cbSize.QuadPart > 0)
                {
                    out->Append(d, (int)st.cbSize.QuadPart);
                    ok = true;
                }
                GlobalUnlock(g);
            }
        }
        Rel(fe);
        Rel(enc);
        Rel(mem);
        Rel(frame);
        Rel(dec);
        Rel(in);
        return ok;
    }
}
