// Fabrique les images de l'interface (fond du menu, logo, textures, chiffres du HUD, icones des bonus) :
//   uibake.exe <dossier de sortie>
// Tout est calcule ici : bruit, formes, polices de Windows (Bahnschrift, Segoe Script). Rien ne vient d'un jeu.
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_1.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace {

ID2D1Factory* g_d2d;
IDWriteFactory* g_dw;
IWICImagingFactory* g_wic;
std::wstring g_out;
std::mt19937 g_rng(1337);

float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(g_rng); }
float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
float smooth(float a, float b, float v) {
    const float t = clamp01((v - a) / (b - a));
    return t * t * (3 - 2 * t);
}
float mix(float a, float b, float t) { return a + (b - a) * t; }

// ---- bruit ----
int g_perm[512];
void initNoise() {
    std::vector<int> p(256);
    for (int i = 0; i < 256; ++i) p[i] = i;
    std::shuffle(p.begin(), p.end(), g_rng);
    for (int i = 0; i < 512; ++i) g_perm[i] = p[i & 255];
}
float grad(int h, float x, float y) {
    switch (h & 7) {
    case 0: return x + y;
    case 1: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x;
    case 5: return -x;
    case 6: return y;
    default: return -y;
    }
}
float perlin(float x, float y) {
    const int xi = int(std::floor(x)) & 255, yi = int(std::floor(y)) & 255;
    const float xf = x - std::floor(x), yf = y - std::floor(y);
    const float u = xf * xf * xf * (xf * (xf * 6 - 15) + 10), v = yf * yf * yf * (yf * (yf * 6 - 15) + 10);
    const int aa = g_perm[g_perm[xi] + yi], ab = g_perm[g_perm[xi] + yi + 1], ba = g_perm[g_perm[xi + 1] + yi],
              bb = g_perm[g_perm[xi + 1] + yi + 1];
    const float x1 = mix(grad(aa, xf, yf), grad(ba, xf - 1, yf), u), x2 = mix(grad(ab, xf, yf - 1), grad(bb, xf - 1, yf - 1), u);
    return mix(x1, x2, v) * 0.7071f;  // ~ -1..1
}
float fbm(float x, float y, int oct = 5, float lac = 2.f, float gain = 0.5f) {
    float s = 0, a = 0.5f, f = 1;
    for (int i = 0; i < oct; ++i) s += a * perlin(x * f, y * f), f *= lac, a *= gain;
    return s;  // ~ -1..1
}
float hash(int x, int y) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float(h & 0xFFFFFF) / float(0xFFFFFF);
}

// ---- images (RVBA premultiplie, flottants) ----
struct Img {
    int w = 0, h = 0;
    std::vector<float> p;
    Img() = default;
    Img(int W, int H) : w(W), h(H), p(size_t(W) * H * 4, 0.f) {}
    float* at(int x, int y) { return &p[(size_t(y) * w + x) * 4]; }
    const float* at(int x, int y) const { return &p[(size_t(y) * w + x) * 4]; }
};
struct Mask {
    int w = 0, h = 0;
    std::vector<float> a;
    Mask() = default;
    Mask(int W, int H) : w(W), h(H), a(size_t(W) * H, 0.f) {}
    float& operator()(int x, int y) { return a[size_t(y) * w + x]; }
    float get(int x, int y) const { return (x < 0 || y < 0 || x >= w || y >= h) ? 0.f : a[size_t(y) * w + x]; }
    float sample(float x, float y) const {  // bilineaire
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const float fx = x - x0, fy = y - y0;
        return mix(mix(get(x0, y0), get(x0 + 1, y0), fx), mix(get(x0, y0 + 1), get(x0 + 1, y0 + 1), fx), fy);
    }
};
struct Col {
    float r, g, b;
};
Col hex(uint32_t c) { return {float((c >> 16) & 255) / 255.f, float((c >> 8) & 255) / 255.f, float(c & 255) / 255.f}; }
Col lerp(Col a, Col b, float t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)}; }

// Pose une couleur a travers un masque (alpha = masque * opacite), par-dessus.
void paint(Img& im, const Mask& m, Col c, float op = 1.f, int ox = 0, int oy = 0) {
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const int X = x + ox, Y = y + oy;
            if (X < 0 || Y < 0 || X >= im.w || Y >= im.h) continue;
            const float a = clamp01(m.a[size_t(y) * m.w + x] * op);
            if (a <= 0) continue;
            float* d = im.at(X, Y);
            d[0] = c.r * a + d[0] * (1 - a);
            d[1] = c.g * a + d[1] * (1 - a);
            d[2] = c.b * a + d[2] * (1 - a);
            d[3] = a + d[3] * (1 - a);
        }
}
// Pareil, la couleur donnee par pixel.
void paintFn(Img& im, const Mask& m, const std::function<Col(int, int)>& c, float op = 1.f) {
    for (int y = 0; y < m.h && y < im.h; ++y)
        for (int x = 0; x < m.w && x < im.w; ++x) {
            const float a = clamp01(m.a[size_t(y) * m.w + x] * op);
            if (a <= 0) continue;
            const Col k = c(x, y);
            float* d = im.at(x, y);
            d[0] = k.r * a + d[0] * (1 - a);
            d[1] = k.g * a + d[1] * (1 - a);
            d[2] = k.b * a + d[2] * (1 - a);
            d[3] = a + d[3] * (1 - a);
        }
}
// Lumiere ajoutee (sans toucher a l'alpha d'une image opaque ; sinon l'alpha monte aussi).
void addLight(Img& im, const Mask& m, Col c, float k, bool alphaToo) {
    for (int y = 0; y < m.h && y < im.h; ++y)
        for (int x = 0; x < m.w && x < im.w; ++x) {
            const float a = m.a[size_t(y) * m.w + x] * k;
            if (a <= 0) continue;
            float* d = im.at(x, y);
            d[0] += c.r * a, d[1] += c.g * a, d[2] += c.b * a;
            if (alphaToo) d[3] = std::min(1.f, d[3] + a * std::max(c.r, std::max(c.g, c.b)));
        }
}

void blurLine(float* v, int n, int stride, int r, std::vector<float>& tmp) {
    if (r < 1) return;
    tmp.resize(size_t(n));
    for (int i = 0; i < n; ++i) tmp[size_t(i)] = v[size_t(i) * stride];
    float s = 0;
    for (int i = -r; i <= r; ++i) s += tmp[size_t(std::clamp(i, 0, n - 1))];
    const float inv = 1.f / float(2 * r + 1);
    for (int i = 0; i < n; ++i) {
        v[size_t(i) * stride] = s * inv;
        s += tmp[size_t(std::clamp(i + r + 1, 0, n - 1))] - tmp[size_t(std::clamp(i - r, 0, n - 1))];
    }
}
void blur(Mask& m, float radius) {  // ~gaussien (3 boites)
    const int r = std::max(1, int(radius / 1.73f));
    std::vector<float> tmp;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < m.h; ++y) blurLine(&m.a[size_t(y) * m.w], m.w, 1, r, tmp);
        for (int x = 0; x < m.w; ++x) blurLine(&m.a[size_t(x)], m.h, m.w, r, tmp);
    }
}
void blurDir(Mask& m, int rx, int ry) {
    std::vector<float> tmp;
    for (int pass = 0; pass < 3; ++pass) {
        if (rx > 0)
            for (int y = 0; y < m.h; ++y) blurLine(&m.a[size_t(y) * m.w], m.w, 1, rx, tmp);
        if (ry > 0)
            for (int x = 0; x < m.w; ++x) blurLine(&m.a[size_t(x)], m.h, m.w, ry, tmp);
    }
}

// ---- dessin vectoriel par Direct2D, rendu en masque ----
struct Raster {
    IWICBitmap* bmp = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* white = nullptr;
    int w, h;
    Raster(int W, int H) : w(W), h(H) {
        g_wic->CreateBitmap(UINT(W), UINT(H), GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp);
        g_d2d->CreateWicBitmapRenderTarget(bmp, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                                                     D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &rt);
        rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    }
    ~Raster() {
        if (white) white->Release();
        if (rt) rt->Release();
        if (bmp) bmp->Release();
    }
    Mask done() {
        rt->EndDraw();
        Mask m(w, h);
        WICRect r{0, 0, w, h};
        std::vector<uint8_t> px(size_t(w) * h * 4);
        bmp->CopyPixels(&r, UINT(w * 4), UINT(px.size()), px.data());
        for (size_t i = 0; i < m.a.size(); ++i) m.a[i] = float(px[i * 4 + 3]) / 255.f;
        return m;
    }
};
using Pts = std::vector<D2D1_POINT_2F>;
ID2D1PathGeometry* poly(const Pts& p) {
    ID2D1PathGeometry* g = nullptr;
    g_d2d->CreatePathGeometry(&g);
    ID2D1GeometrySink* s = nullptr;
    g->Open(&s);
    s->SetFillMode(D2D1_FILL_MODE_WINDING);
    s->BeginFigure(p[0], D2D1_FIGURE_BEGIN_FILLED);
    s->AddLines(p.data() + 1, UINT(p.size() - 1));
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->Close();
    s->Release();
    return g;
}
void fillPoly(Raster& r, const Pts& p, float op = 1.f) {
    ID2D1PathGeometry* g = poly(p);
    r.white->SetOpacity(op);
    r.rt->FillGeometry(g, r.white);
    r.white->SetOpacity(1);
    g->Release();
}
// Trait epais le long d'une ligne brisee, largeur de w0 a w1.
void taper(Raster& r, const Pts& c, float w0, float w1, float op = 1.f) {
    if (c.size() < 2) return;
    Pts left, right;
    for (size_t i = 0; i < c.size(); ++i) {
        const D2D1_POINT_2F a = c[i == 0 ? 0 : i - 1], b = c[i + 1 < c.size() ? i + 1 : i];
        float dx = b.x - a.x, dy = b.y - a.y;
        const float l = std::max(1e-4f, std::sqrt(dx * dx + dy * dy));
        dx /= l, dy /= l;
        const float wd = mix(w0, w1, float(i) / float(c.size() - 1)) * 0.5f;
        left.push_back({c[i].x - dy * wd, c[i].y + dx * wd});
        right.push_back({c[i].x + dy * wd, c[i].y - dx * wd});
    }
    Pts all(left);
    all.insert(all.end(), right.rbegin(), right.rend());
    fillPoly(r, all, op);
}

IDWriteTextLayout* layout(const std::wstring& s, const wchar_t* fam, DWRITE_FONT_WEIGHT wt, DWRITE_FONT_STRETCH st, float px,
                          float tracking, DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL) {
    IDWriteTextFormat* f = nullptr;
    g_dw->CreateTextFormat(fam, nullptr, wt, style, st, px, L"en-us", &f);
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextLayout* l = nullptr;
    g_dw->CreateTextLayout(s.c_str(), UINT32(s.size()), f, 100000.f, px * 2, &l);
    f->Release();
    if (tracking != 0) {
        IDWriteTextLayout1* l1 = nullptr;
        if (SUCCEEDED(l->QueryInterface(__uuidof(IDWriteTextLayout1), reinterpret_cast<void**>(&l1)))) {
            l1->SetCharacterSpacing(0, tracking * px, 0, {0, UINT32(s.size())});
            l1->Release();
        }
    }
    return l;
}
struct TextBox {
    float w, top, bottom;  // encre : largeur, haut et bas reels
};
// Ecrit un texte dans le masque, (x, y) = coin haut-gauche de la boite de texte. Renvoie sa taille.
TextBox text(Raster& r, const std::wstring& s, float x, float y, const wchar_t* fam, DWRITE_FONT_WEIGHT wt,
             DWRITE_FONT_STRETCH st, float px, float tracking = 0, float op = 1.f, DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL) {
    IDWriteTextLayout* l = layout(s, fam, wt, st, px, tracking, style);
    DWRITE_TEXT_METRICS m{};
    l->GetMetrics(&m);
    DWRITE_OVERHANG_METRICS o{};
    l->GetOverhangMetrics(&o);
    r.white->SetOpacity(op);
    r.rt->DrawTextLayout(D2D1::Point2F(x, y), l, r.white);
    r.white->SetOpacity(1);
    l->Release();
    return {m.widthIncludingTrailingWhitespace - tracking * px, -o.top, m.layoutHeight + o.bottom};
}
TextBox measure(const std::wstring& s, const wchar_t* fam, DWRITE_FONT_WEIGHT wt, DWRITE_FONT_STRETCH st, float px, float tracking = 0) {
    IDWriteTextLayout* l = layout(s, fam, wt, st, px, tracking);
    DWRITE_TEXT_METRICS m{};
    l->GetMetrics(&m);
    DWRITE_OVERHANG_METRICS o{};
    l->GetOverhangMetrics(&o);
    l->Release();
    return {m.widthIncludingTrailingWhitespace - tracking * px, -o.top, 2 * px + o.bottom};
}

// Contour d'un texte (tubes de neon) : trace des lettres, epaisseur `stroke`.
void textOutline(Raster& r, const std::wstring& s, float x, float baseline, const wchar_t* fam, DWRITE_FONT_WEIGHT wt,
                 DWRITE_FONT_STRETCH st, float px, float stroke, float tracking = 0) {
    IDWriteFontCollection* col = nullptr;
    g_dw->GetSystemFontCollection(&col);
    UINT32 idx = 0;
    BOOL ok = FALSE;
    col->FindFamilyName(fam, &idx, &ok);
    IDWriteFontFamily* family = nullptr;
    col->GetFontFamily(ok ? idx : 0, &family);
    IDWriteFont* font = nullptr;
    family->GetFirstMatchingFont(wt, st, DWRITE_FONT_STYLE_NORMAL, &font);
    IDWriteFontFace* face = nullptr;
    font->CreateFontFace(&face);
    DWRITE_FONT_METRICS fm{};
    face->GetMetrics(&fm);
    std::vector<UINT32> cps(s.begin(), s.end());
    std::vector<UINT16> gl(cps.size());
    face->GetGlyphIndices(cps.data(), UINT32(cps.size()), gl.data());
    std::vector<DWRITE_GLYPH_METRICS> gm(gl.size());
    face->GetDesignGlyphMetrics(gl.data(), UINT32(gl.size()), gm.data(), FALSE);
    std::vector<float> adv(gl.size());
    for (size_t i = 0; i < gl.size(); ++i) adv[i] = float(gm[i].advanceWidth) * px / float(fm.designUnitsPerEm) + tracking * px;
    ID2D1PathGeometry* g = nullptr;
    g_d2d->CreatePathGeometry(&g);
    ID2D1GeometrySink* sink = nullptr;
    g->Open(&sink);
    face->GetGlyphRunOutline(px, gl.data(), adv.data(), nullptr, UINT32(gl.size()), FALSE, FALSE, sink);
    sink->Close();
    sink->Release();
    r.rt->SetTransform(D2D1::Matrix3x2F::Translation(x, baseline));
    ID2D1StrokeStyle* ss = nullptr;
    g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                         D2D1_LINE_JOIN_ROUND), nullptr, 0, &ss);
    r.rt->DrawGeometry(g, r.white, stroke, ss);
    r.rt->SetTransform(D2D1::Matrix3x2F::Identity());
    ss->Release();
    g->Release();
    face->Release();
    font->Release();
    family->Release();
    col->Release();
}

// Lettres pleines, posees exactement comme textOutline.
void textFill(Raster& r, const std::wstring& s, float x, float baseline, const wchar_t* fam, float px) {
    IDWriteTextLayout* l = layout(s, fam, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, 0);
    DWRITE_LINE_METRICS lm{};
    UINT32 n = 0;
    l->GetLineMetrics(&lm, 1, &n);
    r.rt->DrawTextLayout(D2D1::Point2F(x, baseline - lm.baseline), l, r.white);
    l->Release();
}

// ---- enregistrement ----
void save(const Img& im, const wchar_t* name) {
    std::vector<uint8_t> px(size_t(im.w) * im.h * 4);
    for (int y = 0; y < im.h; ++y)
        for (int x = 0; x < im.w; ++x) {
            const float* s = im.at(x, y);
            const float a = clamp01(s[3]);
            uint8_t* d = &px[(size_t(y) * im.w + x) * 4];
            // tramage leger : pas de bandes dans les degrades
            const float dither = (hash(x, y) - 0.5f) / 255.f;
            const float k = a > 1e-5f ? 1.f / a : 0.f;
            d[0] = uint8_t(clamp01(s[2] * k + dither) * 255.f + 0.5f);
            d[1] = uint8_t(clamp01(s[1] * k + dither) * 255.f + 0.5f);
            d[2] = uint8_t(clamp01(s[0] * k + dither) * 255.f + 0.5f);
            d[3] = uint8_t(clamp01(a + (a > 0 && a < 1 ? dither : 0)) * 255.f + 0.5f);
        }
    const std::wstring path = g_out + L"\\" + name;
    IWICStream* st = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* fr = nullptr;
    WICPixelFormatGUID f = GUID_WICPixelFormat32bppBGRA;
    const bool ok = SUCCEEDED(g_wic->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
                    SUCCEEDED(g_wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                    SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) && SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) &&
                    SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(UINT(im.w), UINT(im.h))) &&
                    SUCCEEDED(fr->SetPixelFormat(&f)) &&
                    SUCCEEDED(fr->WritePixels(UINT(im.h), UINT(im.w * 4), UINT(px.size()), px.data())) && SUCCEEDED(fr->Commit()) &&
                    SUCCEEDED(enc->Commit());
    printf("%s %ls (%dx%d)\n", ok ? "ok" : "ECHEC", name, im.w, im.h);
    if (fr) fr->Release();
    if (enc) enc->Release();
    if (st) st->Release();
}

// =====================================================================================================================
// Formes
// =====================================================================================================================

// =====================================================================================================================
// Fond du menu : lune de sang dans une fumee epaisse, rayons, poussiere, grain. Du bruit tordu sur lui-meme (fumee
// realiste), eclaire depuis la lune.
// =====================================================================================================================
constexpr int W = 1920, H = 1080;
constexpr float kMoonX = 948, kMoonY = 390, kMoonR = 135;

float warped(float x, float y, float* qOut = nullptr) {
    const float qx = fbm(x, y, 5), qy = fbm(x + 5.2f, y + 1.3f, 5);
    const float rx = fbm(x + 4.f * qx + 1.7f, y + 4.f * qy + 9.2f, 5), ry = fbm(x + 4.f * qx + 8.3f, y + 4.f * qy + 2.8f, 5);
    if (qOut) *qOut = std::sqrt(qx * qx + qy * qy);
    return fbm(x + 3.5f * rx, y + 3.5f * ry, 6);
}

void bakeBackground() {
    Img im(W, H);
    // champ de fumee calcule a demi-resolution puis lisse (plus doux et plus rapide)
    const int sw = W / 2, sh = H / 2;
    std::vector<float> dens(size_t(sw) * sh), tint(size_t(sw) * sh);
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x) {
            const float u = float(x) / sh, v = float(y) / sh;
            float q = 0;
            const float f = warped(u * 1.35f + 0.3f, v * 1.35f + 0.7f, &q);
            dens[size_t(y) * sw + x] = f;
            tint[size_t(y) * sw + x] = q;
        }
    auto sample = [&](const std::vector<float>& a, float x, float y) {
        x = std::clamp(x * 0.5f, 0.f, float(sw - 1)), y = std::clamp(y * 0.5f, 0.f, float(sh - 1));
        const int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, sw - 1), y1 = std::min(y0 + 1, sh - 1);
        const float fx = x - x0, fy = y - y0;
        return mix(mix(a[size_t(y0) * sw + x0], a[size_t(y0) * sw + x1], fx), mix(a[size_t(y1) * sw + x0], a[size_t(y1) * sw + x1], fx), fy);
    };
    const Col black = hex(0x030203), maroon = hex(0x1C0507), blood = hex(0x6E0B10), hot = hex(0xD0301E), ember = hex(0xFF8A3A);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float dx = x - kMoonX, dy = y - kMoonY;
            const float d = std::sqrt(dx * dx + dy * dy);
            const float moonLight = std::exp(-d / 420.f);       // lumiere de la lune sur la fumee
            const float nearLight = std::exp(-d / 170.f);
            // fond : du noir vers un bordeaux, plus clair pres de la lune
            Col c = lerp(black, maroon, clamp01(0.35f + 0.65f * moonLight));
            c = lerp(c, hex(0x3A0A0C), nearLight * 0.8f);
            // fumee : densite et teinte
            const float f = sample(dens, float(x), float(y));
            const float q = sample(tint, float(x), float(y));
            // la fumee monte du bas et entoure la lune
            const float zone = clamp01(0.25f + 0.75f * smooth(250.f, 1080.f, float(y)) + 0.6f * moonLight);
            const float smoke = smooth(-0.15f, 0.55f, f) * zone;
            // eclairage : le cote tourne vers la lune est plus clair (gradient de la densite vers la lune)
            const float f2 = sample(dens, x - dx / std::max(d, 1.f) * 6.f, y - dy / std::max(d, 1.f) * 6.f);
            const float lit = clamp01((f - f2) * 9.f + 0.35f);
            Col sc = lerp(maroon, blood, clamp01(q * 1.3f));
            sc = lerp(sc, hot, moonLight * lit * 0.85f);
            sc = lerp(sc, ember, std::pow(moonLight, 2.2f) * lit * smooth(0.25f, 0.6f, f) * 0.6f);
            c = lerp(c, sc, smoke * 0.9f);
            float* p = im.at(x, y);
            p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = 1;
        }
    // lune
    for (int y = int(kMoonY - kMoonR - 3); y <= int(kMoonY + kMoonR + 3); ++y)
        for (int x = int(kMoonX - kMoonR - 3); x <= int(kMoonX + kMoonR + 3); ++x) {
            const float dx = x - kMoonX, dy = y - kMoonY, d = std::sqrt(dx * dx + dy * dy);
            const float a = clamp01(kMoonR + 0.5f - d);
            if (a <= 0) continue;
            const float maria = fbm(x / 95.f + 3, y / 95.f + 1, 5);
            const float crater = fbm(x / 22.f, y / 22.f, 4) * 0.35f + fbm(x / 7.f + 40, y / 7.f, 3) * 0.12f;
            const float limb = std::sqrt(std::max(0.f, 1.f - (d / kMoonR) * (d / kMoonR)));
            Col c = lerp(hex(0xFFD2B0), hex(0x6A1810), clamp01(0.32f + maria * 1.5f + crater * 1.3f));
            const float light = 0.35f + 0.8f * std::pow(limb, 0.7f);
            c.r *= light, c.g *= light, c.b *= light;
            c = lerp(c, hex(0xC8281E), clamp01((dy / kMoonR) * 0.5f + 0.35f) * 0.55f);  // rouge en bas
            float* p = im.at(x, y);
            p[0] = mix(p[0], c.r, a), p[1] = mix(p[1], c.g, a), p[2] = mix(p[2], c.b, a);
        }
    // halo de la lune et rayons
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float dx = x - kMoonX, dy = y - kMoonY, d = std::sqrt(dx * dx + dy * dy);
            if (d < kMoonR - 1) continue;
            const float halo = std::exp(-(d - kMoonR) / 38.f) * 0.55f + std::exp(-(d - kMoonR) / 160.f) * 0.22f;
            const float ang = std::atan2(dy, dx);
            const float rays = std::pow(clamp01(fbm(ang * 6.f, 3.3f, 3) * 0.5f + 0.5f), 3.f) * std::exp(-(d - kMoonR) / 520.f) * 0.35f;
            const Col h = hex(0xE0402A);
            float* p = im.at(x, y);
            p[0] += h.r * (halo + rays), p[1] += h.g * (halo + rays) * 0.75f, p[2] += h.b * (halo + rays) * 0.6f;
        }
    // voiles de fumee devant la lune
    for (int y = int(kMoonY - 260); y < int(kMoonY + 260); ++y)
        for (int x = int(kMoonX - 420); x < int(kMoonX + 420); ++x) {
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            const float n = warped(x / 300.f + 12.f, y / 120.f + 3.f);
            const float a = smooth(0.0f, 0.42f, n) * 0.9f * smooth(kMoonY - 120.f, kMoonY + 160.f, float(y));
            if (a <= 0) continue;
            const float dx = x - kMoonX, dy = y - kMoonY, d = std::sqrt(dx * dx + dy * dy);
            const Col c = lerp(hex(0x14040A), hex(0x7A1A14), std::exp(-d / 200.f) * 0.8f);
            float* p = im.at(x, y);
            p[0] = mix(p[0], c.r, a), p[1] = mix(p[1], c.g, a), p[2] = mix(p[2], c.b, a);
        }
    // braises figees, poussiere, rayures de pellicule
    g_rng.seed(4242);
    {
        Raster r(W, H);
        for (int i = 0; i < 160; ++i) {
            const float x = frand(0, W), y = frand(H * 0.35f, H), s = frand(0.6f, 2.6f);
            Pts c;
            for (int k = 0; k < 8; ++k) {
                const float a = float(k) / 8.f * 6.2831f;
                c.push_back({x + std::cos(a) * s, y + std::sin(a) * s * frand(0.8f, 1.6f)});
            }
            fillPoly(r, c, frand(0.3f, 1.f));
        }
        Mask m = r.done();
        Mask g = m;
        blur(g, 4);
        addLight(im, g, hex(0xFF5A20), 0.9f, false);
        addLight(im, m, hex(0xFFB070), 0.8f, false);
    }
    {
        Raster r(W, H);
        for (int i = 0; i < 7; ++i) {
            const float x = frand(0, W);
            taper(r, {{x, 0}, {x + frand(-4, 4), H * 0.5f}, {x + frand(-6, 6), float(H)}}, frand(0.6f, 1.4f), frand(0.5f, 1.2f), frand(0.15f, 0.4f));
        }
        Mask m = r.done();
        addLight(im, m, hex(0x8A6A5A), 0.12f, false);
    }
    // etalonnage : noirs ecrases, vignette, grain
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            float* p = im.at(x, y);
            const float dx = (x - W * 0.5f) / (W * 0.62f), dy = (y - H * 0.4f) / (H * 0.7f);
            const float vig = 1.f - 0.7f * smooth(0.3f, 1.3f, std::sqrt(dx * dx + dy * dy));
            const float grain = (hash(x * 3 + 11, y * 7 + 5) - 0.5f) * 0.05f;
            for (int c = 0; c < 3; ++c) {
                float v = p[c] * vig;
                v = v / (v + 0.75f) * 1.75f;
                v = std::pow(clamp01(v), 1.18f);
                p[c] = clamp01(v + grain * (0.4f + v));
            }
        }
    save(im, L"bg_lobby.png");
}

// Lettrage du logo et des grands titres : lettres en relief, rongees, salies ; sang qui coule du haut des lettres.
Img wordArt(const std::wstring& word, float px, Col fill, bool blood, float tracking, uint32_t seed, int fixedW = 0) {
    g_rng.seed(seed);
    const TextBox tb = measure(word, L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, px, tracking);
    const int pad = int(px * 0.22f);
    const float k = px / 160.f;
    const int w = fixedW > 0 ? fixedW : int(tb.w) + pad * 2, h = int(px * 1.3f) + pad;
    Raster r(w, h);
    text(r, word, fixedW > 0 ? (float(w) - tb.w) * 0.5f : float(pad), float(pad) * 0.2f, L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, px, tracking);
    Mask m = r.done();
    // haut et bas de l'encre par colonne
    std::vector<int> top(size_t(w), -1), bot(size_t(w), -1);
    for (int x = 0; x < w; ++x)
        for (int y = 0; y < h; ++y)
            if (m(x, y) > 0.5f) {
                if (top[size_t(x)] < 0) top[size_t(x)] = y;
                bot[size_t(x)] = y;
            }
    // bords rongés
    Mask d(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float nx = fbm(x / (12.f * k), y / (12.f * k), 4) * 2.6f * k, ny = fbm(x / (12.f * k) + 30, y / (12.f * k), 4) * 2.6f * k;
            float a = m.sample(x + nx, y + ny);
            a *= smooth(-0.46f, -0.36f, fbm(x / (34.f * k) + 9, y / (34.f * k) + 4, 5));  // eclats
            d(x, y) = a;
        }
    // relief : carte de hauteur lissee, lumiere en haut a gauche
    Mask hgt = d;
    blur(hgt, 5.f * k);
    // sang : une couche sur le haut des lettres, bord ondule, coulures qui descendent
    Mask coat(w, h);
    if (blood) {
        Raster rd(w, h);
        for (int x = 0; x < w; x += std::max(1, int(4 * k))) {
            if (top[size_t(x)] < 0 || frand(0, 1) > 0.16f) continue;
            const float y0 = float(top[size_t(x)]) + px * 0.12f;
            const float maxLen = float(bot[size_t(x)] - top[size_t(x)]) + px * 0.25f;
            const float len = std::min(maxLen, px * (frand(0, 1) < 0.3f ? frand(0.45f, 0.95f) : frand(0.1f, 0.35f)));
            const float wd = frand(5.f, 11.f) * k;
            taper(rd, {{float(x), y0 - 4 * k}, {float(x) + frand(-1, 1) * k, y0 + len * 0.6f}, {float(x) + frand(-1.5f, 1.5f) * k, y0 + len}}, wd, wd * 0.8f);
            Pts drop;
            for (int i = 0; i < 16; ++i) {
                const float a = float(i) / 16.f * 6.2831f;
                drop.push_back({float(x) + std::cos(a) * wd * 0.62f, y0 + len + std::sin(a) * wd * (a > 3.14f ? 0.55f : 0.95f)});
            }
            fillPoly(rd, drop);
        }
        Mask runs = rd.done();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                if (top[size_t(x)] < 0 && runs(x, y) <= 0) continue;
                const float edge = (top[size_t(x)] >= 0 ? float(top[size_t(x)]) : 0.f) + px * (0.1f + 0.06f * fbm(x / (18.f * k), 3.f, 3)) +
                                   px * 0.05f * fbm(x / (60.f * k), 8.f, 3);
                const float band = smooth(edge + 2 * k, edge - 2 * k, float(y));
                // le sang reste sur les lettres, sauf les gouttes qui depassent un peu
                const float onLetter = std::max(d(x, y), runs(x, y) * (y > (bot[size_t(x)] >= 0 ? bot[size_t(x)] : 0) ? 1.f : 0.f));
                coat(x, y) = clamp01(std::max(band * d(x, y), runs(x, y) * (d(x, y) > 0.3f ? 1.f : 0.85f)) * (onLetter > 0 ? 1.f : 0.f));
            }
    }
    Mask full = d;
    for (size_t i = 0; i < full.a.size(); ++i) full.a[i] = std::max(full.a[i], coat.a[i]);
    Img im(w, h);
    // ombre portee et lueur
    Mask sh = full;
    blur(sh, 9 * k);
    Mask shOff(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) shOff(x, y) = sh.get(x - int(3 * k), y - int(6 * k));
    paint(im, shOff, hex(0x000000), 0.9f);
    Mask gl = full;
    blur(gl, 30 * k);
    paint(im, gl, hex(0xA0101A), 0.5f);
    // lettres
    Mask hc = coat;
    blur(hc, 2.5f * k);
    paintFn(im, full, [&](int x, int y) {
        const float gx = hgt.get(x + 1, y) - hgt.get(x - 1, y), gy = hgt.get(x, y + 1) - hgt.get(x, y - 1);
        const float shade = clamp01(0.5f - (gx * 0.7f + gy * 1.0f) * 6.f / k);
        const float t = clamp01(float(y) / (px * 1.05f));
        Col c = lerp(fill, lerp(fill, hex(0x4A3C32), 0.6f), smooth(0.3f, 1.f, t));
        const float grime = fbm(x / (20.f * k), y / (20.f * k), 5) * 0.5f + 0.5f;
        c = lerp(c, hex(0x24180F), smooth(0.58f, 0.9f, grime) * 0.6f);
        const float crack = std::fabs(fbm(x / (70.f * k) + 3, y / (70.f * k) + 11, 5));
        c = lerp(c, hex(0x1A100C), smooth(0.014f, 0.0f, crack) * 0.45f);
        const float bl = coat(x, y);
        if (bl > 0) {
            // sang mouille : brillant sur les bords tournes vers la lumiere
            const float bx = hc.get(x + 1, y) - hc.get(x - 1, y), by = hc.get(x, y + 1) - hc.get(x, y - 1);
            const float spec = clamp01(-(bx * 0.6f + by * 1.f) * 4.f);
            Col b = lerp(hex(0x5A0207), hex(0xB4121C), fbm(x / (16.f * k), y / (40.f * k), 3) * 0.5f + 0.5f);
            b = lerp(b, hex(0xFF8A7A), spec * 0.8f);
            c = lerp(c, b, bl);
        }
        const float lum = 0.55f + 0.9f * shade;
        return Col{std::min(1.f, c.r * lum), std::min(1.f, c.g * lum), std::min(1.f, c.b * lum)};
    });
    for (float& v : im.p) v = std::min(v, 1.f);
    if (fixedW > 0) return im;  // chiffres : tous sur la meme toile
    // recadrage au contenu
    int x0 = w, x1 = 0, y0 = h, y1 = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (im.at(x, y)[3] > 0.02f) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    Img out(x1 - x0 + 1, y1 - y0 + 1);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            for (int c = 0; c < 4; ++c) out.at(x, y)[c] = im.at(x + x0, y + y0)[c];
    return out;
}

void bakeLogo() {
    Img undead = wordArt(L"UNDEAD", 300, hex(0xEAE0CE), true, 0.01f, 7);
    const float lpx = 74;
    const TextBox lb = measure(L"LEONIDA", L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_CONDENSED, lpx, 0.62f);
    const int w = undead.w, top = 120, h = undead.h + top;
    Img im(w, h);
    for (int y = 0; y < undead.h; ++y)
        for (int x = 0; x < undead.w; ++x) {
            float* d = im.at(x, y + top);
            const float* s = undead.at(x, y);
            for (int c = 0; c < 4; ++c) d[c] = s[c];
        }
    // LEONIDA, centre sur UNDEAD, avec deux traits
    Raster r(w, h);
    const float lx = (w - lb.w) * 0.5f;
    text(r, L"LEONIDA", lx, 40, L"Bahnschrift", DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STRETCH_CONDENSED, lpx, 0.62f);
    const float ly = 40 + lpx * 0.62f;
    fillPoly(r, {{90, ly - 2}, {lx - 40, ly - 2}, {lx - 40, ly + 2}, {90, ly + 2}});
    fillPoly(r, {{lx + lb.w + 40, ly - 2}, {w - 90.f, ly - 2}, {w - 90.f, ly + 2}, {lx + lb.w + 40, ly + 2}});
    Mask m = r.done();
    Mask gl = m;
    blur(gl, 14);
    paint(im, gl, hex(0xB0141C), 0.6f);
    paintFn(im, m, [&](int x, int y) {
        const float n = fbm(x / 30.f, y / 30.f, 4);
        return lerp(hex(0xE0262E), hex(0x8E1016), smooth(0.f, 0.5f, n));
    });
    for (float& v : im.p) v = std::min(v, 1.f);
    save(im, L"logo.png");
}

void bakeGameOver() {
    struct W2 {
        const wchar_t* word;
        const wchar_t* file;
    } words[] = {{L"GAME OVER", L"gameover_en.png"}, {L"PARTIE TERMINÉE", L"gameover_fr.png"}};
    for (auto& w : words) save(wordArt(w.word, 230, hex(0xEAE0CE), true, 0.02f, 21), w.file);
}

// Chiffres du HUD (manche) : rouge sang ronge, et orange pour les manches speciales.
void bakeDigits() {
    for (int c = 0; c < 2; ++c)
        for (int d = 0; d <= 9; ++d) {
            Img im = wordArt(std::wstring(1, wchar_t(L'0' + d)), 220, c == 0 ? hex(0xC8141E) : hex(0xE8781E), c == 0, 0, 100 + d, 200);
            wchar_t name[32];
            swprintf(name, 32, L"%s_%d.png", c == 0 ? L"digit" : L"digit_o", d);
            save(im, name);
        }
}

// Degats affiches a cote de l'ennemi touche : chiffre epais, contour noir, blanc (corps) ou jaune (tete).
// Toile 136 x 176, chiffre centre ; sa largeur est ecrite a la console (table kDmgW de zombie.cpp).
void bakeDamage() {
    const wchar_t* fam = L"Impact";
    const float px = 150;
    const int w = 136, h = 176;
    for (int c = 0; c < 2; ++c)
        for (int d = 0; d <= 9; ++d) {
            const std::wstring s(1, wchar_t(L'0' + d));
            // l'encre du chiffre, pour le centrer
            Raster probe(w * 2, h * 2);
            textOutline(probe, s, 60, 200, fam, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, 1.f);
            const Mask ink = probe.done();
            int x0 = ink.w, x1 = 0, y0 = ink.h, y1 = 0;
            for (int y = 0; y < ink.h; ++y)
                for (int x = 0; x < ink.w; ++x)
                    if (ink.get(x, y) > 0.3f) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
            const float ox = 60 + (w - (x1 + x0 + 1)) * 0.5f, base = 200 + (h - (y1 + y0 + 1)) * 0.5f;
            Raster edge(w, h), fill(w, h);
            textOutline(edge, s, ox, base, fam, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, 22.f);
            textFill(edge, s, ox, base, fam, px);
            textFill(fill, s, ox, base, fam, px);
            Mask me = edge.done(), mf = fill.done(), shade = me;
            blur(shade, 5);
            Img im(w, h);
            paint(im, shade, hex(0x000000), 0.55f, 2, 4);
            paint(im, me, hex(0x0B0B10));
            const Col top = c ? hex(0xFFF27A) : hex(0xFFFFFF), bot = c ? hex(0xFFB400) : hex(0xC9D6E6);
            paintFn(im, mf, [&](int, int y) { return lerp(top, bot, smooth(0.35f, 0.8f, float(y) / h)); });
            wchar_t name[32];
            swprintf(name, 32, L"%s_%d.png", c ? L"dmg_c" : L"dmg", d);
            save(im, name);
            if (!c) wprintf(L"dmg %d : encre %d x %d\n", d, x1 - x0 + 1, y1 - y0 + 1);
        }
}

// Coup de pinceau (selection du menu, fonds de l'argent et des messages).
void bakeBrush(const wchar_t* file, Col a, Col b, float alpha, uint32_t seed, bool both = false) {
    g_rng.seed(seed);
    const int w = 1024, h = 160;
    Img im(w, h);
    Mask m(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float u = float(x) / w, v = float(y) / h;
            // bords irreguliers, poils du pinceau
            const float top = 0.16f + 0.08f * fbm(u * 6, 1.3f, 4) + 0.05f * fbm(u * 40, 4.f, 2);
            const float bot = 0.84f + 0.08f * fbm(u * 6, 7.3f, 4) + 0.05f * fbm(u * 40, 9.f, 2);
            float a = smooth(top - 0.02f, top + 0.03f, v) * smooth(bot + 0.02f, bot - 0.03f, v);
            const float bristle = 0.55f + 0.45f * (fbm(u * 3, v * 60, 3) * 0.5f + 0.5f);
            a *= bristle;
            // debut net a gauche, fin effilochee a droite
            const float start = both ? smooth(0.0f, 0.22f + 0.12f * fbm(v * 14, 8, 3), u) : smooth(0.0f, 0.03f + 0.02f * fbm(v * 8, 3, 3), u);
            const float end = smooth(1.0f, 0.78f + 0.12f * fbm(v * 14, 5, 3), u);
            const float streak = smooth(0.25f, 0.6f, fbm(u * 2 + 4, v * 45, 3) * 0.5f + 0.5f + (both ? 0.4f : (1 - u) * 0.6f));
            m(x, y) = clamp01(a * start * end * (0.6f + 0.4f * streak)) * alpha;
        }
    paintFn(im, m, [&](int x, int y) {
        const float n = fbm(x / 60.f, y / 8.f, 4) * 0.5f + 0.5f;
        return lerp(a, b, n);
    });
    save(im, file);
}

// Petite lueur ronde (braises, eclats).
void bakeGlow() {
    const int s = 64;
    Img im(s, s);
    Mask m(s, s);
    for (int y = 0; y < s; ++y)
        for (int x = 0; x < s; ++x) {
            const float dx = (x - s / 2 + 0.5f) / (s / 2), dy = (y - s / 2 + 0.5f) / (s / 2);
            const float d = std::sqrt(dx * dx + dy * dy);
            m(x, y) = std::exp(-d * d * 9.f) + 0.25f * std::exp(-d * 3.5f) * (1 - d);
        }
    paintFn(im, m, [&](int x, int y) {
        const float dx = (x - s / 2) / float(s / 2), dy = (y - s / 2) / float(s / 2);
        return lerp(hex(0xFFE6B0), hex(0xFF5A1E), clamp01(std::sqrt(dx * dx + dy * dy) * 2.2f));
    });
    save(im, L"ember.png");
}

// Lueur verte des bonus au sol : presque vide au milieu, sinon elle verdit l'or.
void bakeHalo() {
    const int s = 256;
    Img im(s, s);
    Mask m(s, s);
    for (int y = 0; y < s; ++y)
        for (int x = 0; x < s; ++x) {
            const float dx = (x - s / 2 + 0.5f) / (s / 2), dy = (y - s / 2 + 0.5f) / (s / 2);
            const float d = std::sqrt(dx * dx + dy * dy);
            m(x, y) = clamp01(0.40f * std::exp(-d * d * 4.5f) * (0.18f + 0.82f * smooth(0.12f, 0.5f, d)) * smooth(1.f, 0.55f, d) * 1.7f);
        }
    paintFn(im, m, [&](int x, int y) {
        const float dx = (x - s / 2) / float(s / 2), dy = (y - s / 2) / float(s / 2);
        return lerp(hex(0xC8FF9A), hex(0x2BE03A), clamp01(std::sqrt(dx * dx + dy * dy) * 1.6f));
    });
    save(im, L"halo.png");
}

// Degrades doux (sans bandes) : etires par le mod.
void bakeGradients() {
    {
        Img im(512, 4);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 512; ++x) {
                const float a = 1.f - smooth(0, 1, float(x) / 511.f);
                float* p = im.at(x, y);
                p[3] = a;
            }
        save(im, L"grad_h.png");  // noir opaque a gauche -> transparent a droite
    }
    {
        Img im(4, 512);
        for (int y = 0; y < 512; ++y)
            for (int x = 0; x < 4; ++x) {
                float* p = im.at(x, y);
                p[3] = 1.f - smooth(0, 1, float(y) / 511.f);
            }
        save(im, L"grad_v.png");  // opaque en haut -> transparent en bas
    }
    {
        Img im(4, 512);
        for (int y = 0; y < 512; ++y)
            for (int x = 0; x < 4; ++x) im.at(x, y)[3] = smooth(0, 1, float(y) / 511.f);
        save(im, L"grad_up.png");  // transparent en haut -> opaque en bas
    }
    {
        // vignette : bords sombres, centre transparent
        const int w = 480, h = 270;
        Img im(w, h);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const float dx = (x - w / 2.f) / (w / 2.f), dy = (y - h / 2.f) / (h / 2.f);
                const float d = std::sqrt(dx * dx * 0.85f + dy * dy);
                im.at(x, y)[3] = smooth(0.55f, 1.45f, d) * 0.95f;
            }
        save(im, L"vignette.png");
    }
}

// Sang sur les bords de l'ecran (vie basse, hors de la zone) : bords organiques, eclaboussures.
void bakeBloodEdge() {
    const int w = 960, h = 540;
    Img im(w, h);
    Mask m(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float dx = (x - w / 2.f) / (w / 2.f), dy = (y - h / 2.f) / (h / 2.f);
            const float d = std::pow(std::pow(std::fabs(dx), 3.f) + std::pow(std::fabs(dy), 3.f), 1.f / 3.f);
            const float n = fbm(x / 70.f, y / 70.f, 6) * 0.28f + fbm(x / 14.f, y / 14.f, 3) * 0.06f;
            m(x, y) = smooth(0.62f, 1.0f, d + n);
        }
    // gouttes
    g_rng.seed(77);
    Raster r(w, h);
    for (int i = 0; i < 70; ++i) {
        const float a = frand(0, 6.2831f);
        const float rr = frand(0.86f, 1.02f);
        const float cx = w / 2.f + std::cos(a) * rr * w / 2.f, cy = h / 2.f + std::sin(a) * rr * h / 2.f;
        const float s = frand(0, 1) < 0.8f ? frand(1.f, 2.6f) : frand(3.f, 5.5f);
        Pts c;
        for (int k = 0; k < 12; ++k) {
            const float b = float(k) / 12.f * 6.2831f;
            c.push_back({cx + std::cos(b) * s, cy + std::sin(b) * s});
        }
        fillPoly(r, c, frand(0.5f, 1.f));
    }
    Mask dots = r.done();
    for (size_t i = 0; i < m.a.size(); ++i) m.a[i] = std::max(m.a[i], dots.a[i]);
    paintFn(im, m, [&](int x, int y) {
        const float n = fbm(x / 40.f, y / 40.f, 4) * 0.5f + 0.5f;
        return lerp(hex(0x4A0206), hex(0xA0101A), n);
    });
    save(im, L"blood_edge.png");
}

// Carte de la zone : papier sombre, courbes de niveau, quadrillage, cible rouge.
void bakeMapCard() {
    const int w = 900, h = 520;
    Img im(w, h);
    Mask base(w, h);
    for (float& v : base.a) v = 1;
    paintFn(im, base, [&](int x, int y) {
        const float n = fbm(x / 200.f, y / 200.f, 5) * 0.5f + 0.5f;
        Col c = lerp(hex(0x1A1412), hex(0x261C17), n);
        const float stain = smooth(0.2f, 0.5f, fbm(x / 120.f + 5, y / 120.f, 5));
        return lerp(c, hex(0x120C0A), stain * 0.6f);
    });
    // courbes de niveau
    Mask iso(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float e = fbm(x / 260.f + 1.7f, y / 260.f + 9.1f, 5) * 9.f;
            const float f = std::fabs(e - std::round(e));
            iso(x, y) = smooth(0.09f, 0.03f, f) * (std::fmod(std::round(e), 4.f) == 0 ? 1.f : 0.55f);
        }
    paint(im, iso, hex(0xC9B89A), 0.22f);
    // quadrillage
    Raster g(w, h);
    for (int x = 0; x < w; x += 60) fillPoly(g, {{float(x), 0}, {float(x) + 1, 0}, {float(x) + 1, float(h)}, {float(x), float(h)}});
    for (int y = 0; y < h; y += 60) fillPoly(g, {{0, float(y)}, {float(w), float(y)}, {float(w), float(y) + 1}, {0, float(y) + 1}});
    Mask gm = g.done();
    paint(im, gm, hex(0xC9B89A), 0.08f);
    // eau (marais) en bas a gauche
    Mask water(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) water(x, y) = smooth(0.1f, 0.18f, fbm(x / 180.f + 40, y / 180.f, 5) - (float(x) / w) * 0.25f + 0.05f);
    paint(im, water, hex(0x10201E), 0.5f);
    // cible
    Raster t(w, h);
    const float cx = w * 0.58f, cy = h * 0.47f, R = 120;
    ID2D1EllipseGeometry* e = nullptr;
    g_d2d->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx, cy), R, R), &e);
    ID2D1StrokeStyle* dash = nullptr;
    float dashes[] = {4, 3};
    g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                         D2D1_LINE_JOIN_MITER, 10, D2D1_DASH_STYLE_CUSTOM), dashes, 2, &dash);
    t.rt->DrawGeometry(e, t.white, 3.5f, dash);
    e->Release();
    dash->Release();
    taper(t, {{cx - 22, cy}, {cx + 22, cy}}, 3, 3);
    taper(t, {{cx, cy - 22}, {cx, cy + 22}}, 3, 3);
    Mask tm = t.done();
    Mask tg = tm;
    blur(tg, 8);
    paint(im, tg, hex(0xD02028), 0.5f);
    paint(im, tm, hex(0xE0303A), 1.f);
    // hachures dans le cercle
    Mask hatch(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
            if (d > R - 4) continue;
            hatch(x, y) = std::fmod(float(x + y), 14.f) < 2.f ? 0.35f : 0.f;
        }
    paint(im, hatch, hex(0xD02028), 0.55f);
    // cadre fin + marques
    Raster f(w, h);
    const float b = 14;
    auto frameLine = [&](float x0, float y0, float x1, float y1) { fillPoly(f, {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); };
    frameLine(b, b, w - b, b + 1.5f);
    frameLine(b, h - b - 1.5f, w - b, h - b);
    frameLine(b, b, b + 1.5f, h - b);
    frameLine(w - b - 1.5f, b, w - b, h - b);
    for (int i = 1; i < 15; ++i) {
        frameLine(b + i * (w - 2 * b) / 15.f, h - b - 8, b + i * (w - 2 * b) / 15.f + 1.5f, h - b);
        if (i < 9) frameLine(b, b + i * (h - 2 * b) / 9.f, b + 8, b + i * (h - 2 * b) / 9.f + 1.5f);
    }
    Mask fm = f.done();
    paint(im, fm, hex(0xD8CCB4), 0.55f);
    // ombre interieure sur les bords
    Mask inner(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float d = std::min(std::min(float(x), float(w - x)), std::min(float(y), float(h - y)));
            inner(x, y) = smooth(70, 0, d) * 0.7f;
        }
    paint(im, inner, hex(0x000000), 1.f);
    save(im, L"map_card.png");
}

// Fond de panneau : noir transparent avec un peu de matiere.
void bakePanel() {
    const int w = 512, h = 256;
    Img im(w, h);
    Mask m(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) m(x, y) = 0.72f + 0.12f * fbm(x / 60.f, y / 60.f, 5) + (hash(x, y) - 0.5f) * 0.05f;
    paintFn(im, m, [&](int x, int y) {
        const float n = fbm(x / 90.f + 3, y / 90.f, 4) * 0.5f + 0.5f;
        return lerp(hex(0x0A0708), hex(0x1A1012), n);
    });
    save(im, L"panel.png");
}

// Icones des bonus (128 x 128), os sur fond rouge sombre.
void bakeIcons() {
    const int s = 160;
    auto finish = [&](Mask& shape, const wchar_t* name, Col col) {
        Img im(s, s);
        Mask gl = shape;
        blur(gl, 9);
        paint(im, gl, hex(0xB0141C), 0.8f);
        Mask sh = shape;
        blur(sh, 3);
        paint(im, sh, hex(0x000000), 0.8f);
        paintFn(im, shape, [&](int x, int y) {
            const float n = fbm(x / 14.f, y / 14.f, 4) * 0.5f + 0.5f;
            return lerp(col, lerp(col, hex(0x3A2A22), 0.6f), smooth(0.45f, 0.85f, n));
        });
        for (float& v : im.p) v = std::min(v, 1.f);
        save(im, name);
    };
    // crane (mort instantanee)
    {
        Raster r(s, s);
        Pts skull;
        for (int i = 0; i <= 24; ++i) {
            const float a = 3.14159f + float(i) / 24.f * 3.14159f;
            skull.push_back({80 + std::cos(a) * 46, 74 + std::sin(a) * 50});
        }
        skull.insert(skull.end(), {{126, 74}, {120, 100}, {108, 108}, {106, 126}, {54, 126}, {52, 108}, {40, 100}, {34, 74}});
        fillPoly(r, skull);
        Mask m = r.done();
        Raster holes(s, s);
        auto ell = [&](float x, float y, float rx, float ry) {
            Pts p;
            for (int i = 0; i < 20; ++i) {
                const float a = float(i) / 20.f * 6.2831f;
                p.push_back({x + std::cos(a) * rx, y + std::sin(a) * ry});
            }
            fillPoly(holes, p);
        };
        ell(62, 82, 14, 15);
        ell(98, 82, 14, 15);
        fillPoly(holes, {{80, 94}, {72, 110}, {88, 110}});
        for (int i = 0; i < 4; ++i) fillPoly(holes, {{62.f + i * 10, 116}, {65.f + i * 10, 116}, {65.f + i * 10, 127}, {62.f + i * 10, 127}});
        Mask hm = holes.done();
        for (size_t i = 0; i < m.a.size(); ++i) m.a[i] = std::max(0.f, m.a[i] - hm.a[i]);
        finish(m, L"icon_instakill.png", hex(0xEAE0CE));
    }
    // x2
    {
        Raster r(s, s);
        text(r, L"2X", 22, 6, L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, 120, 0.02f);
        Mask m = r.done();
        finish(m, L"icon_double.png", hex(0xF2C230));
    }
    // munitions : trois balles
    {
        Raster r(s, s);
        for (int i = 0; i < 3; ++i) {
            const float x = 46.f + i * 34;
            fillPoly(r, {{x - 11, 132}, {x + 11, 132}, {x + 11, 72}, {x + 6, 52}, {x, 38}, {x - 6, 52}, {x - 11, 72}});
            fillPoly(r, {{x - 13, 136}, {x + 13, 136}, {x + 13, 142}, {x - 13, 142}});
        }
        Mask m = r.done();
        Raster cut(s, s);
        for (int i = 0; i < 3; ++i) fillPoly(cut, {{34.f + i * 34, 74}, {58.f + i * 34, 74}, {58.f + i * 34, 78}, {34.f + i * 34, 78}});
        Mask cm = cut.done();
        for (size_t i = 0; i < m.a.size(); ++i) m.a[i] = std::max(0.f, m.a[i] - cm.a[i]);
        finish(m, L"icon_ammo.png", hex(0xEAE0CE));
    }
    // nuke : trefle
    {
        Raster r(s, s);
        for (int k = 0; k < 3; ++k) {
            const float a0 = -1.5708f + k * 2.0944f - 0.52f, a1 = a0 + 1.047f;
            Pts p;
            for (int i = 0; i <= 12; ++i) {
                const float a = mix(a0, a1, float(i) / 12.f);
                p.push_back({80 + std::cos(a) * 64, 80 + std::sin(a) * 64});
            }
            for (int i = 12; i >= 0; --i) {
                const float a = mix(a0, a1, float(i) / 12.f);
                p.push_back({80 + std::cos(a) * 20, 80 + std::sin(a) * 20});
            }
            fillPoly(r, p);
        }
        Pts c;
        for (int i = 0; i < 20; ++i) {
            const float a = float(i) / 20.f * 6.2831f;
            c.push_back({80 + std::cos(a) * 12, 80 + std::sin(a) * 12});
        }
        fillPoly(r, c);
        Mask m = r.done();
        finish(m, L"icon_nuke.png", hex(0xF2C230));
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    g_out = argc > 1 ? argv[1] : L".";
    CreateDirectoryW(g_out.c_str(), nullptr);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&g_dw));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic));
    initNoise();
    const std::wstring only = argc > 2 ? argv[2] : L"";
    auto want = [&](const wchar_t* k) { return only.empty() || only == k; };
    if (want(L"bg")) bakeBackground();
    if (want(L"logo")) bakeLogo();
    if (want(L"gameover")) bakeGameOver();
    if (want(L"digits")) bakeDigits();
    if (want(L"damage")) bakeDamage();
    if (want(L"brush")) {
        bakeBrush(L"brush_sel.png", hex(0x8E0C12), hex(0xD2232B), 1.f, 3);
        bakeBrush(L"brush_dark.png", hex(0x000000), hex(0x120808), 0.82f, 9);
        bakeBrush(L"brush_band.png", hex(0x000000), hex(0x140808), 0.85f, 15, true);
    }
    if (want(L"ember")) bakeGlow();
    if (want(L"halo")) bakeHalo();
    if (want(L"grad")) bakeGradients();
    if (want(L"blood")) bakeBloodEdge();
    if (want(L"map")) bakeMapCard();
    if (want(L"panel")) bakePanel();
    if (want(L"icons")) bakeIcons();
    return 0;
}
