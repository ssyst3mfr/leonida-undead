// The 2D overlay plugins draw with (drawRect / drawText / drawImage) and the
// notifications (showNotification).
//
// GTA VI's scripts have no drawing natives (its UI is data-bound), so ViceHook
// draws on its own: a click-through, layered, topmost window owned by the
// window the player is looking at, painted with Direct2D/DirectWrite into a
// premultiplied DIB and shown with UpdateLayeredWindow. VIctory and larp run
// borderless (never exclusive full screen), so the window shows above the game.
// It is hidden whenever the draw list is empty, so it costs nothing while no
// menu is open.
//
// Which window it covers is decided every time, not once: the foreground
// window, when it belongs to this process. (It used to pick the biggest window
// once at start and show only while that one stayed in front, so a game that
// swaps its window, or has a second big one, in full screen never showed it.)
// It works in physical pixels (per-monitor DPI), so it lines up on any monitor,
// and it logs what it picked, where it was placed and, while hidden, why.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_1.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <vector>

#include "core.h"
#include "../sdk/inc/main.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace {

enum Kind { RECT_, TEXT_, IMAGE_, POLY_, LINE_, MASK_ON_, MASK_OFF_, ADD_ };
struct Item {
    Kind kind;
    float x, y, w, h;  // text: x, y, -, size
    uint32_t rgba;     // image: opacity in the low byte
    int align;         // image: texture id
    std::wstring str;
    int font = 0;      // text: see drawTextFont
    std::vector<float> pts;  // polygon: x0, y0, x1, y1, ... (0..1); line: x1, y1, x2, y2 and w = width (0..1 of height)
    std::vector<uint8_t> mask;  // mask on: opacity grid (align = width, font = height), stretched over the window
    bool operator==(const Item& o) const {
        return kind == o.kind && x == o.x && y == o.y && w == o.w && h == o.h && rgba == o.rgba && align == o.align &&
               str == o.str && font == o.font && pts == o.pts && mask == o.mask;
    }
};

// Fonts for drawTextFont (Windows system fonts; DirectWrite falls back if one is missing).
struct FontStyle {
    const wchar_t* family;
    DWRITE_FONT_WEIGHT weight;
    DWRITE_FONT_STRETCH stretch;
};
const FontStyle kFonts[] = {
    {L"Segoe UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_NORMAL},       // 0 default
    {L"Impact", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL},            // 1 heavy display
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED},       // 2 bold condensed
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_SEMI_CONDENSED},  // 3 text condensed
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_LIGHT, DWRITE_FONT_STRETCH_NORMAL},         // 4 light
    {L"Georgia", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL},            // 5 serif
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_LIGHT, DWRITE_FONT_STRETCH_CONDENSED},  // 6 light condensed
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_CONDENSED},   // 7 semi-bold condensed
    {L"Segoe UI", DWRITE_FONT_WEIGHT_BLACK, DWRITE_FONT_STRETCH_NORMAL},             // 8 black
    {L"Ink Free", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL},           // 9 handwriting
    {L"Bahnschrift", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_CONDENSED},      // 10 regular condensed
};

// Size of the window last painted, for measureText (16:9 until the first paint).
int g_viewW = 1920, g_viewH = 1080;

// A text layout for an item, with letter spacing (tracking, in ems) when asked; null if DirectWrite says no.
IDWriteTextLayout* textLayout(IDWriteFactory* dw, const std::wstring& s, int font, float px, float tracking, float maxW) {
    const FontStyle& fs = kFonts[font >= 0 && font < int(std::size(kFonts)) ? font : 0];
    IDWriteTextFormat* fmt = nullptr;
    if (FAILED(dw->CreateTextFormat(fs.family, nullptr, fs.weight, DWRITE_FONT_STYLE_NORMAL, fs.stretch, px, L"fr-fr", &fmt)))
        return nullptr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextLayout* lay = nullptr;
    dw->CreateTextLayout(s.c_str(), UINT32(s.size()), fmt, maxW, px * 2, &lay);
    fmt->Release();
    if (lay && tracking != 0.f) {
        IDWriteTextLayout1* l1 = nullptr;
        if (SUCCEEDED(lay->QueryInterface(__uuidof(IDWriteTextLayout1), reinterpret_cast<void**>(&l1)))) {
            l1->SetCharacterSpacing(0, tracking * px, 0, DWRITE_TEXT_RANGE{0, UINT32(s.size())});
            l1->Release();
        }
    }
    return lay;
}

std::mutex g_lock;
std::vector<Item> g_building;   // script thread
std::vector<Item> g_published;  // read by the overlay thread
bool g_dirty;
HANDLE g_wake;

// Textures: paths from createTexture (any thread). Decoded to memory (premultiplied BGRA) on the overlay thread,
// or ahead of time by preloadTextures on a worker thread; drawImage turns them into a Direct2D bitmap (and lets the
// pixels go), drawImageAdd keeps the pixels and adds them straight into the picture.
struct Pixels {
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;  // box around the pixels that aren't black
};
struct Texture {
    std::wstring path;
    ID2D1Bitmap* bitmap = nullptr;
    bool failed = false;
    bool additive = false;  // used by drawImageAdd: keep the pixels
    bool drop = false;      // releaseTexture: free it on the overlay thread
    std::shared_ptr<Pixels> cpu;
};
std::mutex g_texLock;
std::vector<Texture> g_textures;

struct Toast {
    std::wstring text;
    ULONGLONG until;
};
std::mutex g_toastLock;
std::vector<Toast> g_toasts;
constexpr ULONGLONG kToastMs = 4500, kFadeMs = 400;

std::wstring wide(const char* utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring s(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8, -1, s.data(), n);
    return s;
}

// ---- Which window to cover -------------------------------------------------------------------------

enum class Why { Ok, NothingToDraw, NoForeground, OtherProcess, OwnWindow, Hidden, Minimized, Small };

bool ownClass(HWND h) {
    wchar_t cls[64] = {};
    GetClassNameW(h, cls, 64);
    return wcscmp(cls, L"ConsoleWindowClass") == 0 || wcscmp(cls, L"ViceHookOverlay") == 0;
}

// The window to draw over right now: the one in front, if it is one of this process's. While a small window of
// ours (a dialog) is in front, the last one stays. Null, with the reason, when nothing of ours is in front.
HWND pickTarget(HWND last, Why* why) {
    HWND fg = GetForegroundWindow();
    if (!fg) { *why = Why::NoForeground; return nullptr; }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid != GetCurrentProcessId()) { *why = Why::OtherProcess; return nullptr; }
    if (ownClass(fg)) { *why = Why::OwnWindow; return nullptr; }
    if (!IsWindowVisible(fg)) { *why = Why::Hidden; return nullptr; }
    if (IsIconic(fg)) { *why = Why::Minimized; return nullptr; }
    RECT cr{};
    GetClientRect(fg, &cr);
    if (cr.right < 320 || cr.bottom < 180) {
        if (last && IsWindow(last) && IsWindowVisible(last) && !IsIconic(last)) { *why = Why::Ok; return last; }
        *why = Why::Small;
        return nullptr;
    }
    *why = Why::Ok;
    return fg;
}

UINT dpiOf(HWND h) {
    using Fn = UINT(WINAPI*)(HWND);
    static Fn fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    return fn && h ? fn(h) : 0;
}

// What is in front, for the log: window, class, size, and the program it belongs to.
void describeForeground(char* out, size_t n) {
    HWND fg = GetForegroundWindow();
    if (!fg) { snprintf(out, n, "no window"); return; }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    wchar_t cls[64] = {}, exe[MAX_PATH] = {};
    GetClassNameW(fg, cls, 64);
    if (HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        DWORD len = MAX_PATH;
        if (QueryFullProcessImageNameW(ph, 0, exe, &len)) {
            wchar_t* slash = wcsrchr(exe, L'\\');
            if (slash) wmemmove(exe, slash + 1, wcslen(slash));
        }
        CloseHandle(ph);
    }
    RECT wr{};
    GetWindowRect(fg, &wr);
    snprintf(out, n, "window %p, class %ls, %ldx%ld, process %lu %ls (this game is %lu)", static_cast<void*>(fg), cls,
             wr.right - wr.left, wr.bottom - wr.top, static_cast<unsigned long>(pid), exe,
             static_cast<unsigned long>(GetCurrentProcessId()));
}

const char* whyText(Why w) {
    switch (w) {
        case Why::NoForeground: return "no window is in front";
        case Why::OtherProcess: return "another program's window is in front";
        case Why::OwnWindow: return "ViceHook's own console or overlay window is in front";
        case Why::Hidden: return "the window in front is not visible";
        case Why::Minimized: return "the window in front is minimized";
        case Why::Small: return "the window in front is too small to be the game";
        default: return "";
    }
}

// Physical pixels, so the overlay covers the window exactly on any monitor and at any scaling: coordinates the
// window reports to a DPI-unaware thread are scaled by the main monitor's setting, and on a second monitor with
// another scaling they land somewhere else. A file named overlay-legacy-dpi.txt beside ViceHook.dll turns this off.
bool setPerMonitorDpi() {
    if (GetFileAttributesW((vhDir() + L"\\overlay-legacy-dpi.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        vhLog("overlay: overlay-legacy-dpi.txt found, the overlay keeps the old DPI handling");
        return false;
    }
    using Fn = HANDLE(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext"));
    // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    return fn && fn(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4))) != nullptr;
}

HWND makeOverlay(HWND owner, HINSTANCE inst) {
    const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    HWND w = CreateWindowExW(ex, L"ViceHookOverlay", L"ViceHook", WS_POPUP, 0, 0, 1, 1, owner, nullptr, inst, nullptr);
    if (!w && owner) {
        vhLog("overlay: could not create the window over %p (error %lu), trying without an owner", static_cast<void*>(owner),
              static_cast<unsigned long>(GetLastError()));
        w = CreateWindowExW(ex, L"ViceHookOverlay", L"ViceHook", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    }
    if (!w) vhLog("overlay: could not create the window (error %lu)", static_cast<unsigned long>(GetLastError()));
    return w;
}

// One line about where the overlay went: the window it covers, its monitor, and where Windows really put it.
void logPlacement(const char* what, HWND target, HWND overlay, POINT org, int w, int h) {
    wchar_t cls[64] = {};
    GetClassNameW(target, cls, 64);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(target, MONITOR_DEFAULTTONEAREST), &mi);
    RECT ow{};
    GetWindowRect(overlay, &ow);
    const bool off = ow.left != org.x || ow.top != org.y || ow.right - ow.left != w || ow.bottom - ow.top != h;
    vhLog("overlay: %s window %p (class %ls, %dx%d at %ld,%ld, monitor %ldx%ld at %ld,%ld, dpi %u, style 0x%08lX); overlay "
          "%ldx%ld at %ld,%ld, %s%s",
          what, static_cast<void*>(target), cls, w, h, org.x, org.y, mi.rcMonitor.right - mi.rcMonitor.left,
          mi.rcMonitor.bottom - mi.rcMonitor.top, mi.rcMonitor.left, mi.rcMonitor.top, dpiOf(target),
          static_cast<unsigned long>(GetWindowLongW(target, GWL_STYLE)), ow.right - ow.left, ow.bottom - ow.top, ow.left,
          ow.top, IsWindowVisible(overlay) ? "visible" : "NOT visible", off ? ", NOT where it was asked to go" : "");
}

D2D1_COLOR_F colour(uint32_t rgba) {
    return D2D1::ColorF(((rgba >> 24) & 0xFF) / 255.f, ((rgba >> 16) & 0xFF) / 255.f, ((rgba >> 8) & 0xFF) / 255.f,
                        (rgba & 0xFF) / 255.f);
}

std::shared_ptr<Pixels> decodePixels(IWICImagingFactory* wic, const std::wstring& path) {
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    std::shared_ptr<Pixels> out;
    UINT w = 0, h = 0;
    if (wic && SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                        WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
        SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeMedianCut)) &&
        SUCCEEDED(conv->GetSize(&w, &h)) && w > 1 && h > 1 && w <= 8192 && h <= 8192) {
        auto p = std::make_shared<Pixels>();
        p->w = int(w);
        p->h = int(h);
        p->px.resize(size_t(w) * h);
        if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(p->px.data())))) {
            p->x0 = p->w;
            p->y0 = p->h;
            for (int y = 0; y < p->h; ++y)
                for (int x = 0; x < p->w; ++x)
                    if (p->px[size_t(y) * p->w + x] & 0x00FCFCFCu) {
                        p->x0 = std::min(p->x0, x), p->x1 = std::max(p->x1, x);
                        p->y0 = std::min(p->y0, y), p->y1 = std::max(p->y1, y);
                    }
            out = p;
        }
    }
    if (conv) conv->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    return out;
}

ID2D1Bitmap* texture(ID2D1RenderTarget* rt, IWICImagingFactory* wic, int id) {
    std::wstring path;
    std::shared_ptr<Pixels> cpu;
    {
        std::lock_guard<std::mutex> lock(g_texLock);
        if (id < 0 || id >= static_cast<int>(g_textures.size())) return nullptr;
        auto& t = g_textures[id];
        if (t.bitmap || t.failed) return t.bitmap;
        path = t.path;
        cpu = t.cpu;
    }
    if (!cpu) cpu = decodePixels(wic, path);
    ID2D1Bitmap* bmp = nullptr;
    if (cpu)
        rt->CreateBitmap(D2D1::SizeU(UINT32(cpu->w), UINT32(cpu->h)), cpu->px.data(), UINT32(cpu->w) * 4,
                         D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &bmp);
    if (!bmp) vhLog("overlay: could not decode texture %d", id);
    std::lock_guard<std::mutex> lock(g_texLock);
    auto& t = g_textures[id];
    t.bitmap = bmp;
    t.failed = !bmp;
    if (t.additive) t.cpu = cpu; else t.cpu.reset();  // the bitmap holds its own copy
    return bmp;
}

std::shared_ptr<Pixels> pixelsOf(IWICImagingFactory* wic, int id) {
    std::wstring path;
    {
        std::lock_guard<std::mutex> lock(g_texLock);
        if (id < 0 || id >= static_cast<int>(g_textures.size())) return nullptr;
        auto& t = g_textures[id];
        t.additive = true;
        if (t.cpu || t.failed) return t.cpu;
        path = t.path;
    }
    auto p = decodePixels(wic, path);
    if (!p) vhLog("overlay: could not decode texture %d", id);
    std::lock_guard<std::mutex> lock(g_texLock);
    g_textures[id].cpu = p;
    g_textures[id].failed = !p;
    return p;
}

// Adds a picture, stretched over (fx, fy, fw, fh) of the window with smooth (bilinear) sampling, its colour multiplied
// by the tint (rgb 0..255) and by the low byte / 128 (so 255 is about twice as bright), straight into the w x h
// premultiplied picture. Light on light: what is under it shows through, brighter. Rows are shared between threads.
void addImage(uint32_t* dst, int W, int H, const Pixels& p, float fx, float fy, float fw, float fh, uint32_t rgba) {
    const float k = float(rgba & 0xFF) / 128.f;
    const int mr = int(float((rgba >> 24) & 0xFF) * k + 0.5f), mg = int(float((rgba >> 16) & 0xFF) * k + 0.5f),
              mb = int(float((rgba >> 8) & 0xFF) * k + 0.5f);  // x/255 in 8.8 (255 = 1.0)
    if ((!mr && !mg && !mb) || p.x1 < p.x0) return;
    const float X0 = fx * float(W), Y0 = fy * float(H), DW = fw * float(W), DH = fh * float(H);
    if (DW < 1 || DH < 1) return;
    const int dx0 = std::max(0, int(std::floor(X0 + (float(p.x0) - 1.f) * DW / float(p.w)))),
              dx1 = std::min(W, int(std::ceil(X0 + (float(p.x1) + 2.f) * DW / float(p.w)))),
              dy0 = std::max(0, int(std::floor(Y0 + (float(p.y0) - 1.f) * DH / float(p.h)))),
              dy1 = std::min(H, int(std::ceil(Y0 + (float(p.y1) + 2.f) * DH / float(p.h))));
    if (dx0 >= dx1 || dy0 >= dy1) return;
    std::vector<int> ci(size_t(dx1 - dx0)), cf(size_t(dx1 - dx0));
    for (int x = dx0; x < dx1; ++x) {
        float u = (float(x) + 0.5f - X0) / DW * float(p.w) - 0.5f;
        int i = int(std::floor(u)), f = int((u - float(i)) * 256.f);
        if (i < 0) i = 0, f = 0;
        if (i > p.w - 2) i = p.w - 2, f = 256;
        ci[size_t(x - dx0)] = i;
        cf[size_t(x - dx0)] = f;
    }
    const int scale[3] = {mb, mg, mr};
    auto rows = [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y) {
            float v = (float(y) + 0.5f - Y0) / DH * float(p.h) - 0.5f;
            int j = int(std::floor(v)), g = int((v - float(j)) * 256.f);
            if (j < 0) j = 0, g = 0;
            if (j > p.h - 2) j = p.h - 2, g = 256;
            const uint32_t* r0 = &p.px[size_t(j) * p.w];
            const uint32_t* r1 = r0 + p.w;
            uint32_t* d = dst + size_t(y) * W;
            for (int x = dx0; x < dx1; ++x) {
                const int i = ci[size_t(x - dx0)], f = cf[size_t(x - dx0)];
                const uint32_t a = r0[i], b = r0[i + 1], c = r1[i], e = r1[i + 1];
                if (!((a | b | c | e) & 0x00FFFFFFu)) continue;
                uint32_t o = d[x];
                int out[3], top = 0;
                for (int ch = 0; ch < 3; ++ch) {
                    const int s = ch * 8;
                    const int t0 = int((a >> s) & 255) * (256 - f) + int((b >> s) & 255) * f;
                    const int t1 = int((c >> s) & 255) * (256 - f) + int((e >> s) & 255) * f;
                    const int val = ((t0 * (256 - g) + t1 * g) >> 16) * scale[ch] / 255;
                    out[ch] = std::min(255, int((o >> s) & 255) + val);
                    top = std::max(top, out[ch]);
                }
                const int al = std::max(int(o >> 24), top);
                d[x] = uint32_t(out[0]) | uint32_t(out[1]) << 8 | uint32_t(out[2]) << 16 | uint32_t(al) << 24;
            }
        }
    };
    const int n = std::clamp(int(std::thread::hardware_concurrency()) - 1, 1, 8);
    const int span = dy1 - dy0;
    if (n == 1 || span < 64) { rows(dy0, dy1); return; }
    std::vector<std::thread> pool;
    for (int t = 1; t < n; ++t) pool.emplace_back(rows, dy0 + span * t / n, dy0 + span * (t + 1) / n);
    rows(dy0, dy0 + span / n);
    for (auto& th : pool) th.join();
}

// Paints a draw list on a w x h target (between BeginDraw and EndDraw).
void paint(ID2D1RenderTarget* rt, IDWriteFactory* dw, IWICImagingFactory* wic, const std::vector<Item>& items, int w,
           int h, uint32_t* bits) {
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    ID2D1SolidColorBrush* brush = nullptr;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
    if (!brush) return;
    int layers = 0;
    for (auto& it : items) {
        if (it.kind == MASK_ON_) {
            // What follows, up to the mask off, is drawn through the grid's opacity, smoothly stretched.
            const int mw = it.align, mh = it.font;
            std::vector<uint32_t> px(size_t(mw) * size_t(mh));
            for (size_t i = 0; i < px.size(); ++i) px[i] = uint32_t(it.mask[i]) * 0x01010101u;  // premultiplied white
            ID2D1Bitmap* bmp = nullptr;
            const D2D1_BITMAP_PROPERTIES bp =
                D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            ID2D1BitmapBrush* mb = nullptr;
            ID2D1Layer* layer = nullptr;
            if (SUCCEEDED(rt->CreateBitmap(D2D1::SizeU(UINT32(mw), UINT32(mh)), px.data(), UINT32(mw) * 4, bp, &bmp)) &&
                SUCCEEDED(rt->CreateBitmapBrush(bmp, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP,
                                                                                 D2D1_BITMAP_INTERPOLATION_MODE_LINEAR),
                                                &mb)) &&
                SUCCEEDED(rt->CreateLayer(&layer))) {
                mb->SetTransform(D2D1::Matrix3x2F::Scale(float(w) / float(mw), float(h) / float(mh)));
                rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                    D2D1::IdentityMatrix(), 1.0f, mb, D2D1_LAYER_OPTIONS_NONE),
                              layer);
                ++layers;
            }
            if (layer) layer->Release();
            if (mb) mb->Release();
            if (bmp) bmp->Release();
            continue;
        }
        if (it.kind == MASK_OFF_) {
            if (layers > 0) rt->PopLayer(), --layers;
            continue;
        }
        if (it.kind == ADD_) {
            if (layers > 0 || !bits) continue;
            auto p = pixelsOf(wic, it.align);
            if (!p) continue;
            rt->EndDraw();  // what's drawn so far lands in the picture, the light goes on top, then drawing goes on
            GdiFlush();
            addImage(bits, w, h, *p, it.x, it.y, it.w, it.h, it.rgba);
            rt->BeginDraw();
            continue;
        }
        if (it.kind == IMAGE_) {
            ID2D1Bitmap* bmp = texture(rt, wic, it.align);
            if (!bmp) continue;
            D2D1_SIZE_F sz = bmp->GetSize();
            float x = it.x * w, y = it.y * h, bw = it.w * w;
            float bh = it.h > 0 ? it.h * h : sz.width > 0 ? bw * sz.height / sz.width : 0;
            rt->DrawBitmap(bmp, D2D1::RectF(x, y, x + bw, y + bh), (it.rgba & 0xFF) / 255.f,
                           D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            continue;
        }
        brush->SetColor(colour(it.rgba));
        if (it.kind == LINE_ && it.pts.size() == 4) {
            rt->DrawLine(D2D1::Point2F(it.pts[0] * w, it.pts[1] * h), D2D1::Point2F(it.pts[2] * w, it.pts[3] * h), brush,
                         std::max(0.5f, it.w * h));
            continue;
        }
        if (it.kind == POLY_) {
            ID2D1Factory* f = nullptr;
            rt->GetFactory(&f);
            ID2D1PathGeometry* g = nullptr;
            if (f && SUCCEEDED(f->CreatePathGeometry(&g))) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(g->Open(&sink))) {
                    sink->BeginFigure(D2D1::Point2F(it.pts[0] * w, it.pts[1] * h), D2D1_FIGURE_BEGIN_FILLED);
                    for (size_t i = 2; i + 1 < it.pts.size(); i += 2) sink->AddLine(D2D1::Point2F(it.pts[i] * w, it.pts[i + 1] * h));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    sink->Release();
                    rt->FillGeometry(g, brush);
                }
                g->Release();
            }
            if (f) f->Release();
            continue;
        }
        if (it.kind == RECT_) {
            rt->FillRectangle(D2D1::RectF(it.x * w, it.y * h, (it.x + it.w) * w, (it.y + it.h) * h), brush);
            continue;
        }
        float px = std::max(6.f, it.h * h);
        if (it.w != 0.f) {  // with letter spacing: a text layout, the last letter's trailing space taken back
            if (IDWriteTextLayout* lay = textLayout(dw, it.str, it.font, px, it.w, float(w) * 2.f)) {
                DWRITE_TEXT_METRICS m{};
                lay->GetMetrics(&m);
                const float tw = m.widthIncludingTrailingWhitespace - it.w * px;
                float x = it.x * w;
                if (it.align == 1) x -= tw * 0.5f;
                else if (it.align == 2) x -= tw;
                rt->DrawTextLayout(D2D1::Point2F(x, it.y * h), lay, brush);
                lay->Release();
            }
            continue;
        }
        IDWriteTextFormat* fmt = nullptr;
        const FontStyle& fs = kFonts[it.font >= 0 && it.font < int(std::size(kFonts)) ? it.font : 0];
        if (FAILED(dw->CreateTextFormat(fs.family, nullptr, fs.weight, DWRITE_FONT_STYLE_NORMAL, fs.stretch, px, L"fr-fr",
                                        &fmt)))
            continue;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        fmt->SetTextAlignment(it.align == 1   ? DWRITE_TEXT_ALIGNMENT_CENTER
                              : it.align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                              : DWRITE_TEXT_ALIGNMENT_LEADING);
        float x = it.x * w, y = it.y * h, span = static_cast<float>(w);
        D2D1_RECT_F box = it.align == 1   ? D2D1::RectF(x - span, y, x + span, y + px * 2)
                          : it.align == 2 ? D2D1::RectF(x - span, y, x, y + px * 2)
                                          : D2D1::RectF(x, y, x + span, y + px * 2);
        rt->DrawText(it.str.c_str(), static_cast<UINT32>(it.str.size()), fmt, box, brush);
        fmt->Release();
    }
    while (layers-- > 0) rt->PopLayer();
    brush->Release();
}

DWORD WINAPI overlayThread(void*) {
    const bool perMonitor = setPerMonitorDpi();
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ViceHookOverlay";
    RegisterClassW(&wc);

    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dw)))) {
        vhLog("overlay: Direct2D unavailable, drawing is off");
        return 0;
    }
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))))
        vhLog("overlay: no Windows Imaging Component, images are off");
    // Software: the picture ends up in a DIB in memory anyway, and a hardware target would render on the GPU and
    // read every repaint back (a 4K frame is 33 MB), competing with the layer's own GPU work for nothing.
    // 96 dpi: one unit is one pixel whatever this thread's DPI awareness (the layout below is in pixels).
    auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                                              96.f, 96.f);
    ID2D1DCRenderTarget* rt = nullptr;
    if (FAILED(d2d->CreateDCRenderTarget(&props, &rt))) {
        props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
        rt = nullptr;
    }
    if (!rt && FAILED(d2d->CreateDCRenderTarget(&props, &rt))) {
        vhLog("overlay: no Direct2D DC target, drawing is off");
        return 0;
    }
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HWND overlay = nullptr, target = nullptr;
    HDC mem = CreateCompatibleDC(nullptr);
    HBITMAP dib = nullptr;
    uint32_t* dibBits = nullptr;
    int dibW = 0, dibH = 0;
    bool shown = false;
    std::vector<Item> items;
    Why lastWhy = Why::Ok;
    HWND lastFg = nullptr, placedOn = nullptr;
    POINT placedAt{-32768, -32768};
    int placedW = 0, placedH = 0, placedLogs = 0, routineLogs = 0, oddLogs = 0, failures = 0;
    ULONGLONG raisedAt = 0;
    POINT lastOrg{-32768, -32768};
    vhLog("overlay: ready, covering the window in front (per-monitor DPI %s)", perMonitor ? "on" : "off");

    for (;;) {
        WaitForSingleObject(g_wake, 250);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        bool dirty;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            dirty = g_dirty;
            g_dirty = false;
            if (dirty) items = g_published;
        }
        {  // textures let go by releaseTexture
            std::lock_guard<std::mutex> lock(g_texLock);
            for (auto& t : g_textures)
                if (t.drop) {
                    if (t.bitmap) t.bitmap->Release();
                    t.bitmap = nullptr;
                    t.cpu.reset();
                    t.failed = t.drop = false;
                }
        }
        const ULONGLONG now = GetTickCount64();
        if (items.empty()) lastWhy = Why::Ok;  // the next time a menu can't be seen, say why again

        // Which window to cover, decided every time.
        Why why = Why::NothingToDraw;
        HWND want = items.empty() ? nullptr : pickTarget(target, &why);
        if (!want) {
            if (shown) ShowWindow(overlay, SW_HIDE);
            shown = false;
            // Say why the menu can't be seen, once per reason and window in front. Another program being in front is
            // routine (alt-tab), so that is logged a few times only; anything else a few more.
            HWND fgNow = GetForegroundWindow();
            const bool routine = why == Why::OtherProcess || why == Why::NoForeground;
            int& logged = routine ? routineLogs : oddLogs;
            if (!items.empty() && (why != lastWhy || fgNow != lastFg) && logged < (routine ? 5 : 10)) {
                lastWhy = why;
                lastFg = fgNow;
                logged++;
                char fg[320];
                describeForeground(fg, sizeof fg);
                vhLog("overlay: a menu is drawn but not shown: %s (in front: %s)", whyText(why), fg);
            }
            continue;
        }
        if (want != target || !overlay || !IsWindow(overlay)) {
            if (overlay) DestroyWindow(overlay);
            // After three failures in a row the window is made without an owner.
            overlay = makeOverlay(failures >= 3 ? nullptr : want, wc.hInstance);
            shown = false;
            if (!overlay) { target = nullptr; continue; }
            target = want;
        }

        RECT cr;
        if (!GetClientRect(target, &cr)) continue;
        POINT org{0, 0};
        ClientToScreen(target, &org);
        int w = std::min<LONG>(cr.right, 16384), h = std::min<LONG>(cr.bottom, 16384);
        if (w <= 0 || h <= 0) continue;
        // Repaint on a new list, on coming back into view, or when the window moved or resized.
        bool moved = org.x != lastOrg.x || org.y != lastOrg.y || w != dibW || h != dibH;
        lastOrg = org;
        if (!dirty && shown && !moved) {
            // Keep it above the game: a window made topmost after this one would otherwise cover it.
            if (now - raisedAt >= 500) {
                SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                raisedAt = now;
            }
            continue;
        }
        if (w != dibW || h != dibH) {
            if (dib) DeleteObject(dib);
            BITMAPINFO bi{};
            bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
            void* bits = nullptr;
            dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            dibBits = static_cast<uint32_t*>(bits);
            if (!dib) {
                vhLog("overlay: could not make a %dx%d picture (error %lu)", w, h, static_cast<unsigned long>(GetLastError()));
                dibW = dibH = 0;
                continue;
            }
            SelectObject(mem, dib);
            dibW = w;
            dibH = h;
        }
        RECT all{0, 0, w, h};
        g_viewW = w;
        g_viewH = h;
        rt->BindDC(mem, &all);
        rt->BeginDraw();
        paint(rt, dw, wic, items, w, h, dibBits);
        rt->EndDraw();

        POINT src{0, 0};
        SIZE size{w, h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(overlay, nullptr, &org, &size, mem, &src, 0, &blend, ULW_ALPHA)) {
            vhLog("overlay: UpdateLayeredWindow failed (error %lu), making the window again", static_cast<unsigned long>(GetLastError()));
            failures++;
            DestroyWindow(overlay);
            overlay = nullptr;
            target = nullptr;
            shown = false;
            continue;
        }
        failures = 0;
        if (!shown) {
            ShowWindow(overlay, SW_SHOWNOACTIVATE);
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            raisedAt = now;
            shown = true;
            lastWhy = Why::Ok;
        }
        // One line each time it lands somewhere new (another window, a move, a resize), 20 at most.
        if ((target != placedOn || org.x != placedAt.x || org.y != placedAt.y || w != placedW || h != placedH) &&
            placedLogs++ < 20)
            logPlacement("covering", target, overlay, org, w, h);
        placedOn = target;
        placedAt = org;
        placedW = w;
        placedH = h;
    }
}

}  // namespace

void overlayStart() {
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (HANDLE t = CreateThread(nullptr, 0, overlayThread, nullptr, 0, nullptr)) CloseHandle(t);
}

void overlayBeginFrame() { g_building.clear(); }

// Bottom left, newest at the bottom; each fades out at the end.
void overlayToasts() {
    std::lock_guard<std::mutex> lock(g_toastLock);
    ULONGLONG now = GetTickCount64();
    g_toasts.erase(std::remove_if(g_toasts.begin(), g_toasts.end(), [&](const Toast& t) { return now >= t.until; }),
                   g_toasts.end());
    float y = 0.86f;
    for (auto it = g_toasts.rbegin(); it != g_toasts.rend(); ++it, y -= 0.046f) {
        ULONGLONG left = it->until - now;
        float fade = left < kFadeMs ? static_cast<float>(left) / kFadeMs : 1.f;
        auto alpha = [&](uint32_t rgba) { return (rgba & 0xFFFFFF00) | static_cast<uint32_t>((rgba & 0xFF) * fade); };
        g_building.push_back({RECT_, 0.015f, y, 0.30f, 0.040f, alpha(0x0E1118E8), 0, {}});
        g_building.push_back({RECT_, 0.015f, y, 0.004f, 0.040f, alpha(0xFF3E9AFF), 0, {}});
        g_building.push_back({TEXT_, 0.026f, y + 0.009f, 0, 0.019f, alpha(0xF2F2F7FF), 0, it->text});
    }
}

void overlayEndFrame() {
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_building == g_published) return;  // nothing changed: no repaint
    g_published.swap(g_building);
    g_dirty = true;
    SetEvent(g_wake);
}

VH_API void drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if ((rgba & 0xFF) == 0) return;
    g_building.push_back({RECT_, x, y, w, h, rgba, 0, {}});
}

VH_API void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    g_building.push_back({TEXT_, x, y, 0, size, rgba, align, wide(utf8)});
}

// drawText with a font: 0 Segoe UI, 1 Impact, 2 Bahnschrift bold condensed, 3 Bahnschrift semi-condensed,
// 4 Bahnschrift light.
VH_API void drawTextFont(const char* utf8, float x, float y, float size, uint32_t rgba, int align, int font) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    Item it{TEXT_, x, y, 0, size, rgba, align, wide(utf8)};
    it.font = font;
    g_building.push_back(std::move(it));
}

// drawTextFont with letter spacing: tracking in ems (0.1 = a tenth of the text size between letters). Fonts 6 to 10:
// Bahnschrift light condensed, semi-bold condensed, Segoe UI black, Ink Free, Bahnschrift regular condensed.
VH_API void drawTextEx(const char* utf8, float x, float y, float size, uint32_t rgba, int align, int font, float tracking) {
    if (!utf8 || (rgba & 0xFF) == 0) return;
    Item it{TEXT_, x, y, tracking, size, rgba, align, wide(utf8)};
    it.font = font;
    g_building.push_back(std::move(it));
}

// Width drawTextEx would give this text, as a fraction of the window's width (the window last painted).
VH_API float measureText(const char* utf8, float size, int font, float tracking) {
    if (!utf8 || !*utf8) return 0.f;
    static IDWriteFactory* dw = nullptr;
    if (!dw && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw))))
        return 0.f;
    const int vw = g_viewW, vh = g_viewH;
    const float px = std::max(6.f, size * float(vh));
    const std::wstring s = wide(utf8);
    IDWriteTextLayout* lay = textLayout(dw, s, font, px, tracking, float(vw) * 4.f);
    if (!lay) return 0.f;
    DWRITE_TEXT_METRICS m{};
    lay->GetMetrics(&m);
    lay->Release();
    return (m.widthIncludingTrailingWhitespace - tracking * px) / float(vw);
}

// Filled polygon, n points (x, y pairs in 0..1 of the window).
VH_API void drawPoly(const float* xy, int n, uint32_t rgba) {
    if (!xy || n < 3 || n > 64 || (rgba & 0xFF) == 0) return;
    Item it{POLY_, 0, 0, 0, 0, rgba, 0, {}};
    it.pts.assign(xy, xy + 2 * n);
    g_building.push_back(std::move(it));
}

// Line from (x1, y1) to (x2, y2) in 0..1 of the window; width in 0..1 of the window's height.
VH_API void drawLine(float x1, float y1, float x2, float y2, float width, uint32_t rgba) {
    if ((rgba & 0xFF) == 0) return;
    Item it{LINE_, 0, 0, width, 0, rgba, 0, {}};
    it.pts = {x1, y1, x2, y2};
    g_building.push_back(std::move(it));
}

// Everything drawn between beginMask and endMask shows only where the grid (w x h opacities, rows from the top,
// 0 = hidden, 255 = shown) lets it through, the grid smoothly stretched over the window.
VH_API void beginMask(const uint8_t* alpha, int w, int h) {
    if (!alpha || w <= 0 || h <= 0 || w > 512 || h > 512) return;
    Item it{MASK_ON_, 0, 0, 0, 0, 0xFF, w, {}};
    it.font = h;
    it.mask.assign(alpha, alpha + size_t(w) * size_t(h));
    g_building.push_back(std::move(it));
}

VH_API void endMask() { g_building.push_back({MASK_OFF_, 0, 0, 0, 0, 0xFF, 0, {}}); }

VH_API int createTexture(const char* utf8Path) {
    if (!utf8Path) return -1;
    std::wstring p = wide(utf8Path);
    bool relative = p.size() < 2 || (p[1] != L':' && p[0] != L'\\' && p[0] != L'/');
    if (relative) p = vhDir() + L"\\" + p;
    if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) {
        vhLog("createTexture: no file %s", utf8Path);
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_texLock);
    g_textures.push_back({p});
    return static_cast<int>(g_textures.size() - 1);
}

VH_API void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    auto a = static_cast<uint32_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
    if (texture < 0 || a == 0) return;
    g_building.push_back({IMAGE_, x, y, w, h, a, texture, {}});
}

// Like drawImage, but adds the picture's light to what is under it (black adds nothing), its colour multiplied by
// tint's rgb; tint's low byte is the strength, 128 = as is, 255 = about twice.
VH_API void drawImageAdd(int texture, float x, float y, float w, float h, uint32_t tint) {
    if (texture < 0 || (tint & 0xFF) == 0 || (tint & 0xFFFFFF00u) == 0) return;
    g_building.push_back({ADD_, x, y, w, h, tint, texture, {}});
}

// Decodes textures on a worker thread now, so the first frame that draws them doesn't stall.
VH_API void preloadTextures(const int* ids, int n) {
    if (!ids || n <= 0) return;
    std::vector<int> list(ids, ids + n);
    std::thread([list] {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* wic = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
            for (int id : list) {
                std::wstring path;
                {
                    std::lock_guard<std::mutex> lock(g_texLock);
                    if (id < 0 || id >= static_cast<int>(g_textures.size())) continue;
                    auto& t = g_textures[id];
                    if (t.cpu || t.bitmap || t.failed) continue;
                    path = t.path;
                }
                auto p = decodePixels(wic, path);
                std::lock_guard<std::mutex> lock(g_texLock);
                auto& t = g_textures[id];
                if (!t.cpu && !t.bitmap) t.cpu = p;
            }
            wic->Release();
        }
        if (SUCCEEDED(co)) CoUninitialize();
    }).detach();
}

// Frees a texture's memory (it is decoded again if drawn later).
VH_API void releaseTexture(int texture) {
    std::lock_guard<std::mutex> lock(g_texLock);
    if (texture >= 0 && texture < static_cast<int>(g_textures.size())) g_textures[texture].drop = true;
}

VH_API void showNotification(const char* utf8) {
    if (!utf8 || !*utf8) return;
    std::lock_guard<std::mutex> lock(g_toastLock);
    if (g_toasts.size() >= 5) g_toasts.erase(g_toasts.begin());
    g_toasts.push_back({wide(utf8), GetTickCount64() + kToastMs});
}
