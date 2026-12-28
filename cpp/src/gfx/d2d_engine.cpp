#include "d2d_engine.h"
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace cs2log {

namespace {

bool g_forceYaHei = false;

template <class T>
void SafeRel(T** p) {
    if (*p) { (*p)->Release(); *p = nullptr; }
}

inline uint8_t ClampByte(float v) {
    int iv = (int)std::lround(v);
    if (iv < 0) return 0;
    if (iv > 255) return 255;
    return (uint8_t)iv;
}

inline uint8_t ColByte(float c) {
    return ClampByte(c * 255.0f);
}

inline COLORREF ColorToRef(D2D1_COLOR_F c) {
    return RGB(ColByte(c.r), ColByte(c.g), ColByte(c.b));
}

// Lightweight IDWriteTextRenderer bridging IDWriteTextLayout -> IDWriteBitmapRenderTarget
class BitmapTextRenderer final : public IDWriteTextRenderer {
public:
    BitmapTextRenderer(IDWriteBitmapRenderTarget* rt, IDWriteRenderingParams* params, COLORREF color)
        : rt_(rt), params_(params), color_(color) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWritePixelSnapping) || riid == __uuidof(IDWriteTextRenderer)) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { return --ref_; }

    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* isDisabled) override {
        *isDisabled = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* transform) override {
        return rt_->GetCurrentTransform(transform);
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* pixelsPerDip) override {
        *pixelsPerDip = rt_->GetPixelsPerDip();
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawGlyphRun(
        void*, FLOAT baselineOriginX, FLOAT baselineOriginY, DWRITE_MEASURING_MODE measuringMode,
        DWRITE_GLYPH_RUN const* glyphRun, DWRITE_GLYPH_RUN_DESCRIPTION const*, IUnknown*) override {
        return rt_->DrawGlyphRun(baselineOriginX, baselineOriginY, measuringMode, glyphRun, params_, color_, nullptr);
    }

    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, DWRITE_UNDERLINE const*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, DWRITE_STRIKETHROUGH const*, IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(
        void* clientDrawingContext, FLOAT originX, FLOAT originY,
        IDWriteInlineObject* inlineObject, BOOL isSideways, BOOL isRightToLeft, IUnknown* clientDrawingEffect) override {
        if (!inlineObject) return S_OK;
        return inlineObject->Draw(clientDrawingContext, this, originX, originY, isSideways, isRightToLeft, clientDrawingEffect);
    }

private:
    ULONG ref_ = 1;
    IDWriteBitmapRenderTarget* rt_;
    IDWriteRenderingParams* params_;
    COLORREF color_;
};

} // namespace

void D2DEngine::SetForceYaHei(bool v) { g_forceYaHei = v; }

D2DEngine::D2DEngine() = default;
D2DEngine::~D2DEngine() { Shutdown(); }

void D2DEngine::DetectBestFont() {
    primaryFont_ = L"Microsoft YaHei UI";
    hasNotoSans_ = false;
    if (g_forceYaHei || !dw_) return;
    IDWriteFontCollection* coll = nullptr;
    if (SUCCEEDED(dw_->GetSystemFontCollection(&coll)) && coll) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(coll->FindFamilyName(L"Noto Sans SC", &idx, &exists)) && exists) {
            primaryFont_ = L"Noto Sans SC";
            hasNotoSans_ = true;
        }
        coll->Release();
    }
}

void D2DEngine::RebuildParams(HWND hwnd) {
    SafeRel(&paramsCT_);
    SafeRel(&paramsGray_);
    if (!dw_) return;

    DWRITE_PIXEL_GEOMETRY geom = DWRITE_PIXEL_GEOMETRY_RGB;
    if (hwnd) {
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        IDWriteRenderingParams* defP = nullptr;
        if (SUCCEEDED(dw_->CreateMonitorRenderingParams(mon, &defP)) && defP) {
            DWRITE_PIXEL_GEOMETRY mg = defP->GetPixelGeometry();
            if (mg != DWRITE_PIXEL_GEOMETRY_FLAT) geom = mg;
            defP->Release();
        }
    }

    // Balanced Natural Symmetric ClearType: crisp edges, minimal subpixel fringing
    dw_->CreateCustomRenderingParams(1.8f, 1.0f, 0.60f, geom, DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC, &paramsCT_);
    // Pure grayscale Natural Symmetric for dark-bg white text (clearTypeLevel=0 + FLAT -> zero color fringing)
    dw_->CreateCustomRenderingParams(1.8f, 1.0f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC, &paramsGray_);
}

bool D2DEngine::Init(HWND hwnd) {
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw_))) || !dw_) return false;
    if (FAILED(dw_->GetGdiInterop(&gdiInterop_)) || !gdiInterop_) return false;

    DetectBestFont();
    RebuildParams(hwnd);

    if (hwnd) {
        typedef UINT (WINAPI *FnGetDpiForWindow)(HWND);
        UINT dpi = 96;
        if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
            if (auto fn = (FnGetDpiForWindow)GetProcAddress(u32, "GetDpiForWindow")) {
                UINT d = fn(hwnd);
                if (d >= 72 && d <= 480) dpi = d;
            }
        }
        dpiScale_ = dpi / 96.0f;
    }
    return true;
}

void D2DEngine::Shutdown() {
    for (auto& kv : fmtCache_) SafeRel(&kv.second);
    fmtCache_.clear();
    widthCache_.clear();
    SafeRel(&bmpRt_);
    SafeRel(&paramsCT_);
    SafeRel(&paramsGray_);
    SafeRel(&gdiInterop_);
    SafeRel(&dw_);
    memDc_ = nullptr;
    dibBits_ = nullptr;
    bufW_ = 0; bufH_ = 0; stride_ = 0;
}

void D2DEngine::OnDpiChanged(HWND hwnd, float dpiScale) {
    if (dpiScale < 0.75f || dpiScale > 5.0f) return;
    dpiScale_ = dpiScale;
    if (bmpRt_) bmpRt_->SetPixelsPerDip(dpiScale_);
    RebuildParams(hwnd);
}

void D2DEngine::UpdateSurfaceMetrics() {
    memDc_ = nullptr;
    dibBits_ = nullptr;
    stride_ = 0;
    bottomUp_ = false;
    if (!bmpRt_) return;
    memDc_ = bmpRt_->GetMemoryDC();
    if (!memDc_) return;
    HBITMAP hBmp = (HBITMAP)GetCurrentObject(memDc_, OBJ_BITMAP);
    DIBSECTION ds{};
    if (hBmp && GetObjectW(hBmp, sizeof(ds), &ds) == sizeof(ds) && ds.dsBm.bmBits) {
        dibBits_ = reinterpret_cast<uint8_t*>(ds.dsBm.bmBits);
        bufW_ = ds.dsBm.bmWidth;
        bufH_ = std::abs(ds.dsBm.bmHeight);
        stride_ = ds.dsBm.bmWidthBytes;
        // Self-calibrate memory row order against GDI (0,0) so SDF, DirectWrite, BitBlt, and PNG always agree
        bottomUp_ = false;
        if (bufW_ > 0 && bufH_ > 0) {
            uint8_t* p0 = dibBits_;
            uint8_t saved[4] = { p0[0], p0[1], p0[2], p0[3] };
            p0[0] = 0x56; p0[1] = 0x34; p0[2] = 0x12; p0[3] = 0xFF;
            COLORREF gp = GetPixel(memDc_, 0, 0);
            p0[0] = saved[0]; p0[1] = saved[1]; p0[2] = saved[2]; p0[3] = saved[3];
            if (gp != RGB(0x12, 0x34, 0x56)) bottomUp_ = true;
        }
    }
}

bool D2DEngine::EnsureSoftwareSurface(int physW, int physH) {
    physW = std::max(1, physW);
    physH = std::max(1, physH);
    if (bmpRt_ && bufW_ == physW && bufH_ == physH && dibBits_) return true;

    if (!bmpRt_) {
        if (FAILED(gdiInterop_->CreateBitmapRenderTarget(nullptr, (UINT32)physW, (UINT32)physH, &bmpRt_)) || !bmpRt_) {
            return false;
        }
    } else {
        if (FAILED(bmpRt_->Resize((UINT32)physW, (UINT32)physH))) {
            SafeRel(&bmpRt_);
            if (FAILED(gdiInterop_->CreateBitmapRenderTarget(nullptr, (UINT32)physW, (UINT32)physH, &bmpRt_)) || !bmpRt_) {
                return false;
            }
        }
    }
    bmpRt_->SetPixelsPerDip(dpiScale_);
    UpdateSurfaceMetrics();
    return dibBits_ != nullptr && bufW_ > 0 && bufH_ > 0;
}

void D2DEngine::ApplyGdiClip() {
    if (!memDc_) return;
    if (clipStack_.empty()) {
        SelectClipRgn(memDc_, nullptr);
    } else {
        HRGN rgn = CreateRectRgn(curClip_.l, curClip_.t, curClip_.r, curClip_.b);
        SelectClipRgn(memDc_, rgn);
        DeleteObject(rgn);
    }
}

bool D2DEngine::BeginFrame(int physW, int physH, const RECT* dirtyRc) {
    bool resized = !(bmpRt_ && bufW_ == std::max(1, physW) && bufH_ == std::max(1, physH) && dibBits_);
    if (!gdiInterop_ || !EnsureSoftwareSurface(physW, physH)) return false;
    clipStack_.clear();
    if (dirtyRc && !resized) {
        int l = std::clamp((int)dirtyRc->left, 0, bufW_);
        int t = std::clamp((int)dirtyRc->top, 0, bufH_);
        int r = std::clamp((int)dirtyRc->right, l, bufW_);
        int b = std::clamp((int)dirtyRc->bottom, t, bufH_);
        curClip_ = (r > l && b > t) ? ClipRectI{ l, t, r, b } : ClipRectI{ 0, 0, bufW_, bufH_ };
    } else {
        curClip_ = { 0, 0, bufW_, bufH_ };
    }
    ApplyGdiClip();
    return true;
}

void D2DEngine::EndFrameAndBlit(HDC paintDc, const RECT* dirtyRc) {
    if (paintDc && memDc_ && bufW_ > 0 && bufH_ > 0) {
        if (dirtyRc) {
            int l = std::clamp((int)dirtyRc->left, 0, bufW_);
            int t = std::clamp((int)dirtyRc->top, 0, bufH_);
            int r = std::clamp((int)dirtyRc->right, l, bufW_);
            int b = std::clamp((int)dirtyRc->bottom, t, bufH_);
            if (r > l && b > t) {
                BitBlt(paintDc, l, t, r - l, b - t, memDc_, l, t, SRCCOPY);
                return;
            }
        }
        BitBlt(paintDc, 0, 0, bufW_, bufH_, memDc_, 0, 0, SRCCOPY);
    }
}

void D2DEngine::ReleaseSurface() {
    SafeRel(&bmpRt_);
    memDc_ = nullptr;
    dibBits_ = nullptr;
    bufW_ = 0; bufH_ = 0; stride_ = 0;
}

bool D2DEngine::SaveLastBufferToPng(const std::string& outPath) {
    if (!dibBits_ || bufW_ <= 0 || bufH_ <= 0) return false;
    return SaveBgra32ToPng(dibBits_, bufW_, bufH_, stride_, bottomUp_, outPath);
}

inline void D2DEngine::BlendPixel(uint8_t* px, uint8_t sr, uint8_t sg, uint8_t sb, float a) const {
    int ia = (int)(a * 256.0f + 0.5f);
    if (ia <= 0) return;
    if (ia >= 256) {
        px[0] = sb; px[1] = sg; px[2] = sr; px[3] = 255;
        return;
    }
    int inv = 256 - ia;
    px[0] = (uint8_t)((sb * ia + px[0] * inv + 128) >> 8);
    px[1] = (uint8_t)((sg * ia + px[1] * inv + 128) >> 8);
    px[2] = (uint8_t)((sr * ia + px[2] * inv + 128) >> 8);
    px[3] = 255;
}

void D2DEngine::Clear(D2D1_COLOR_F col) {
    if (!dibBits_) return;
    int x0 = std::clamp(curClip_.l, 0, bufW_);
    int y0 = std::clamp(curClip_.t, 0, bufH_);
    int x1 = std::clamp(curClip_.r, x0, bufW_);
    int y1 = std::clamp(curClip_.b, y0, bufH_);
    if (x0 >= x1 || y0 >= y1) return;
    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    uint32_t bgra = (uint32_t)sb | ((uint32_t)sg << 8) | ((uint32_t)sr << 16) | 0xFF000000u;
    for (int y = y0; y < y1; y++) {
        uint32_t* row = reinterpret_cast<uint32_t*>(RowPtr(y));
        std::fill_n(row + x0, x1 - x0, bgra);
    }
}

void D2DEngine::FillRect(D2D1_RECT_F r, D2D1_COLOR_F col) {
    if (!dibBits_ || col.a <= 0.002f) return;
    float s = dpiScale_;
    float x0 = r.left * s, y0 = r.top * s, x1 = r.right * s, y1 = r.bottom * s;
    int ix0 = std::max(curClip_.l, (int)std::floor(x0));
    int iy0 = std::max(curClip_.t, (int)std::floor(y0));
    int ix1 = std::min(curClip_.r, (int)std::ceil(x1));
    int iy1 = std::min(curClip_.b, (int)std::ceil(y1));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    bool alignedSolid = (col.a >= 0.998f) &&
        (std::fabs(x0 - std::round(x0)) < 0.02f) && (std::fabs(y0 - std::round(y0)) < 0.02f) &&
        (std::fabs(x1 - std::round(x1)) < 0.02f) && (std::fabs(y1 - std::round(y1)) < 0.02f);
    if (alignedSolid) {
        int ax0 = std::max(curClip_.l, (int)std::lround(x0));
        int ay0 = std::max(curClip_.t, (int)std::lround(y0));
        int ax1 = std::min(curClip_.r, (int)std::lround(x1));
        int ay1 = std::min(curClip_.b, (int)std::lround(y1));
        uint32_t bgra = (uint32_t)sb | ((uint32_t)sg << 8) | ((uint32_t)sr << 16) | 0xFF000000u;
        for (int y = ay0; y < ay1; y++) {
            uint32_t* row = reinterpret_cast<uint32_t*>(RowPtr(y));
            std::fill_n(row + ax0, ax1 - ax0, bgra);
        }
        return;
    }

    for (int y = iy0; y < iy1; y++) {
        float cy = std::min((float)(y + 1), y1) - std::max((float)y, y0);
        if (cy <= 0.0f) continue;
        uint8_t* row = RowPtr(y);
        for (int x = ix0; x < ix1; x++) {
            float cx = std::min((float)(x + 1), x1) - std::max((float)x, x0);
            if (cx <= 0.0f) continue;
            BlendPixel(row + x * 4, sr, sg, sb, col.a * cx * cy);
        }
    }
}

void D2DEngine::StrokeRect(D2D1_RECT_F r, D2D1_COLOR_F col, float w) {
    if (w <= 0.0f) return;
    FillRect(D2D1::RectF(r.left, r.top, r.right, r.top + w), col);
    FillRect(D2D1::RectF(r.left, r.bottom - w, r.right, r.bottom), col);
    FillRect(D2D1::RectF(r.left, r.top + w, r.left + w, r.bottom - w), col);
    FillRect(D2D1::RectF(r.right - w, r.top + w, r.right, r.bottom - w), col);
}

void D2DEngine::FillRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
    if (!dibBits_ || col.a <= 0.002f) return;
    float rw = r.right - r.left, rh = r.bottom - r.top;
    if (rw <= 0.0f || rh <= 0.0f) return;
    rad = std::min(rad, std::min(rw, rh) * 0.5f);
    if (rad <= 0.4f) { FillRect(r, col); return; }

    float s = dpiScale_;
    float x0 = r.left * s, y0 = r.top * s, x1 = r.right * s, y1 = r.bottom * s;
    float pr = rad * s;
    float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
    float hx = (x1 - x0) * 0.5f - pr, hy = (y1 - y0) * 0.5f - pr;

    int ix0 = std::max(curClip_.l, (int)std::floor(x0 - 1.0f));
    int iy0 = std::max(curClip_.t, (int)std::floor(y0 - 1.0f));
    int ix1 = std::min(curClip_.r, (int)std::ceil(x1 + 1.0f));
    int iy1 = std::min(curClip_.b, (int)std::ceil(y1 + 1.0f));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    uint32_t bgra = (uint32_t)sb | ((uint32_t)sg << 8) | ((uint32_t)sr << 16) | 0xFF000000u;
    bool opaque = col.a >= 0.998f;
    int innerX0 = std::clamp((int)std::ceil(x0 + pr + 1.0f), ix0, ix1);
    int innerX1 = std::clamp((int)std::floor(x1 - pr - 1.0f), ix0, ix1);
    int innerY0 = std::clamp((int)std::ceil(y0 + pr + 1.0f), iy0, iy1);
    int innerY1 = std::clamp((int)std::floor(y1 - pr - 1.0f), iy0, iy1);

    for (int y = iy0; y < iy1; y++) {
        uint8_t* row = RowPtr(y);
        float py = (float)y + 0.5f;
        float qy = std::fabs(py - cy) - hy;
        bool midBand = (y >= innerY0 && y < innerY1);
        for (int x = ix0; x < ix1; ) {
            if (midBand && opaque && x >= innerX0 && x < innerX1) {
                uint32_t* p32 = reinterpret_cast<uint32_t*>(row);
                std::fill_n(p32 + x, innerX1 - x, bgra);
                x = innerX1;
                continue;
            }
            float px = (float)x + 0.5f;
            float qx = std::fabs(px - cx) - hx;
            float dist;
            if (qx > 0.0f && qy > 0.0f) dist = std::sqrt(qx * qx + qy * qy) - pr;
            else dist = std::max(qx, qy) - pr;
            float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) BlendPixel(row + x * 4, sr, sg, sb, col.a * cov);
            x++;
        }
    }
}

void D2DEngine::StrokeRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col, float w) {
    if (!dibBits_ || col.a <= 0.002f || w <= 0.0f) return;
    float rw = r.right - r.left, rh = r.bottom - r.top;
    if (rw <= 0.0f || rh <= 0.0f) return;
    rad = std::min(rad, std::min(rw, rh) * 0.5f);
    if (rad <= 0.4f) { StrokeRect(r, col, w); return; }

    float s = dpiScale_;
    float sw = w * s;
    float inset = sw * 0.5f;
    float x0 = r.left * s + inset, y0 = r.top * s + inset;
    float x1 = r.right * s - inset, y1 = r.bottom * s - inset;
    float pr = std::max(0.5f, rad * s - inset);
    float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
    float hx = std::max(0.0f, (x1 - x0) * 0.5f - pr), hy = std::max(0.0f, (y1 - y0) * 0.5f - pr);

    int ix0 = std::max(curClip_.l, (int)std::floor(r.left * s - 1.0f));
    int iy0 = std::max(curClip_.t, (int)std::floor(r.top * s - 1.0f));
    int ix1 = std::min(curClip_.r, (int)std::ceil(r.right * s + 1.0f));
    int iy1 = std::min(curClip_.b, (int)std::ceil(r.bottom * s + 1.0f));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    int skipX0 = std::clamp((int)std::ceil(r.left * s + pr + sw + 2.0f), ix0, ix1);
    int skipX1 = std::clamp((int)std::floor(r.right * s - pr - sw - 2.0f), ix0, ix1);
    int skipY0 = std::clamp((int)std::ceil(r.top * s + pr + sw + 2.0f), iy0, iy1);
    int skipY1 = std::clamp((int)std::floor(r.bottom * s - pr - sw - 2.0f), iy0, iy1);

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    float halfW = sw * 0.5f;

    for (int y = iy0; y < iy1; y++) {
        uint8_t* row = RowPtr(y);
        float py = (float)y + 0.5f;
        float qy = std::fabs(py - cy) - hy;
        bool canSkipMid = (y >= skipY0 && y < skipY1 && skipX0 < skipX1);
        for (int x = ix0; x < ix1; ) {
            if (canSkipMid && x == skipX0) { x = skipX1; continue; }
            float px = (float)x + 0.5f;
            float qx = std::fabs(px - cx) - hx;
            float dist;
            if (qx > 0.0f && qy > 0.0f) dist = std::sqrt(qx * qx + qy * qy) - pr;
            else dist = std::max(qx, qy) - pr;
            float ringD = std::fabs(dist) - halfW;
            float cov = std::clamp(0.5f - ringD, 0.0f, 1.0f);
            if (cov > 0.002f) BlendPixel(row + x * 4, sr, sg, sb, col.a * cov);
            x++;
        }
    }
}

void D2DEngine::FillTopRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col) {
    float rw = r.right - r.left, rh = r.bottom - r.top;
    if (rw <= 0.0f || rh <= 0.0f) return;
    if (rad <= 0.4f || rh <= rad * 2.0f) { FillRect(r, col); return; }
    // Clip to exact rect and draw FillRoundRect extended downward by rad so bottom is square
    PushClip(r);
    FillRoundRect(D2D1::RectF(r.left, r.top, r.right, r.bottom + rad + 1.0f), rad, col);
    PopClip();
}

void D2DEngine::DrawLine(float x1, float y1, float x2, float y2, D2D1_COLOR_F col, float w, bool dashed) {
    if (!dibBits_ || col.a <= 0.002f || w <= 0.0f) return;
    float s = dpiScale_;
    float ax = x1 * s, ay = y1 * s, bx = x2 * s, by = y2 * s;
    float sw = w * s;
    float halfW = sw * 0.5f;

    // Fast path for solid horizontal/vertical hairline
    if (!dashed && std::fabs(ay - by) < 0.01f) {
        FillRect(D2D1::RectF(std::min(x1, x2), y1 - w * 0.5f, std::max(x1, x2), y1 + w * 0.5f), col);
        return;
    }
    if (!dashed && std::fabs(ax - bx) < 0.01f) {
        FillRect(D2D1::RectF(x1 - w * 0.5f, std::min(y1, y2), x1 + w * 0.5f, std::max(y1, y2)), col);
        return;
    }

    float vx = bx - ax, vy = by - ay;
    float len = std::sqrt(vx * vx + vy * vy);
    if (len < 0.001f) return;
    float ux = vx / len, uy = vy / len;
    float pad = halfW + 1.5f;

    int ix0 = std::max(curClip_.l, (int)std::floor(std::min(ax, bx) - pad));
    int iy0 = std::max(curClip_.t, (int)std::floor(std::min(ay, by) - pad));
    int ix1 = std::min(curClip_.r, (int)std::ceil(std::max(ax, bx) + pad));
    int iy1 = std::min(curClip_.b, (int)std::ceil(std::max(ay, by) + pad));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    float dashPeriod = 8.0f * s;
    float dashOn = 4.0f * s;

    for (int y = iy0; y < iy1; y++) {
        uint8_t* row = RowPtr(y);
        float py = (float)y + 0.5f - ay;
        for (int x = ix0; x < ix1; x++) {
            float px = (float)x + 0.5f - ax;
            float proj = px * ux + py * uy;
            if (dashed) {
                if (proj < 0.0f || proj > len) continue;
                float mod = std::fmod(proj, dashPeriod);
                if (mod > dashOn) continue;
            }
            float t = std::clamp(proj, 0.0f, len);
            float dx = px - t * ux, dy = py - t * uy;
            float dist = std::sqrt(dx * dx + dy * dy) - halfW;
            float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) BlendPixel(row + x * 4, sr, sg, sb, col.a * cov);
        }
    }
}

void D2DEngine::FillCircle(float cx, float cy, float r, D2D1_COLOR_F col) {
    if (!dibBits_ || col.a <= 0.002f || r <= 0.0f) return;
    float s = dpiScale_;
    float pcx = cx * s, pcy = cy * s, pr = r * s;
    int ix0 = std::max(curClip_.l, (int)std::floor(pcx - pr - 1.5f));
    int iy0 = std::max(curClip_.t, (int)std::floor(pcy - pr - 1.5f));
    int ix1 = std::min(curClip_.r, (int)std::ceil(pcx + pr + 1.5f));
    int iy1 = std::min(curClip_.b, (int)std::ceil(pcy + pr + 1.5f));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    for (int y = iy0; y < iy1; y++) {
        uint8_t* row = RowPtr(y);
        float dy = (float)y + 0.5f - pcy;
        for (int x = ix0; x < ix1; x++) {
            float dx = (float)x + 0.5f - pcx;
            float dist = std::sqrt(dx * dx + dy * dy) - pr;
            float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) BlendPixel(row + x * 4, sr, sg, sb, col.a * cov);
        }
    }
}

void D2DEngine::PushClip(D2D1_RECT_F r) {
    float s = dpiScale_;
    ClipRectI next{
        std::max(curClip_.l, (int)std::floor(r.left * s)),
        std::max(curClip_.t, (int)std::floor(r.top * s)),
        std::min(curClip_.r, (int)std::ceil(r.right * s)),
        std::min(curClip_.b, (int)std::ceil(r.bottom * s))
    };
    clipStack_.push_back(curClip_);
    curClip_ = next;
    ApplyGdiClip();
}

void D2DEngine::PopClip() {
    if (clipStack_.empty()) return;
    curClip_ = clipStack_.back();
    clipStack_.pop_back();
    ApplyGdiClip();
}

IDWriteTextFormat* D2DEngine::GetFormat(float px, int weight, TextAlign hAlign, VAlign vAlign, bool wrap, bool ellipsis) {
    int effW = weight;
    if (!hasNotoSans_) {
        if (effW >= 600) effW = 700;
        else effW = 400;
    } else if (effW == 400) {
        effW = 450; // Noto Sans SC 450 weight yields optimal clarity on 1080p
    }

    uint64_t key = ((uint64_t)(int)std::lround(px * 10.0f) << 32) |
                   ((uint64_t)(effW & 0xFFF) << 16) |
                   ((uint64_t)((int)hAlign & 0x3) << 8) |
                   ((uint64_t)((int)vAlign & 0x3) << 4) |
                   (wrap ? 2u : 0u) | (ellipsis ? 1u : 0u);
    auto it = fmtCache_.find(key);
    if (it != fmtCache_.end()) return it->second;

    IDWriteTextFormat* fmt = nullptr;
    if (FAILED(dw_->CreateTextFormat(primaryFont_.c_str(), nullptr, (DWRITE_FONT_WEIGHT)effW,
                                     DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"zh-CN", &fmt)) || !fmt) {
        return nullptr;
    }
    DWRITE_TEXT_ALIGNMENT da = hAlign == TextAlign::Right ? DWRITE_TEXT_ALIGNMENT_TRAILING
                             : (hAlign == TextAlign::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
    DWRITE_PARAGRAPH_ALIGNMENT pa = vAlign == VAlign::Top ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR
                                  : (vAlign == VAlign::Bottom ? DWRITE_PARAGRAPH_ALIGNMENT_FAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetTextAlignment(da);
    fmt->SetParagraphAlignment(pa);
    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap && ellipsis) {
        IDWriteInlineObject* trimSign = nullptr;
        if (SUCCEEDED(dw_->CreateEllipsisTrimmingSign(fmt, &trimSign)) && trimSign) {
            DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            fmt->SetTrimming(&tr, trimSign);
            trimSign->Release();
        }
    }
    fmtCache_[key] = fmt;
    return fmt;
}

void D2DEngine::DrawTextStr(const std::string& utf8, D2D1_RECT_F r, float px, int weight,
                            D2D1_COLOR_F col, TextAlign hAlign, VAlign vAlign, bool wrap, bool grayscale, bool ellipsis) {
    if (utf8.empty() || !bmpRt_ || !dw_) return;
    float rw = r.right - r.left, rh = r.bottom - r.top;
    if (rw <= 0.5f || rh <= 0.5f) return;

    // Quick 2D cull against current dirty/clip rect (skips shaping & DirectWrite completely outside dirty rect)
    float s = dpiScale_;
    if ((int)std::ceil(r.bottom * s) <= curClip_.t || (int)std::floor(r.top * s) >= curClip_.b ||
        (int)std::ceil(r.right * s) <= curClip_.l || (int)std::floor(r.left * s) >= curClip_.r) return;

    IDWriteTextFormat* fmt = GetFormat(px, weight, hAlign, vAlign, wrap, ellipsis);
    if (!fmt) return;

    std::wstring w = Utf8ToWide(utf8);
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw_->CreateTextLayout(w.c_str(), (UINT32)w.size(), fmt, rw, rh, &lay)) || !lay) return;

    IDWriteRenderingParams* params = (grayscale && paramsGray_) ? paramsGray_ : paramsCT_;
    int savedDc = SaveDC(memDc_);
    IntersectClipRect(memDc_,
        std::max(curClip_.l, (int)std::floor(r.left * s)),
        std::max(curClip_.t, (int)std::floor(r.top * s)),
        std::min(curClip_.r, (int)std::ceil(r.right * s)),
        std::min(curClip_.b, (int)std::ceil(r.bottom * s)));
    BitmapTextRenderer renderer(bmpRt_, params, ColorToRef(col));
    lay->Draw(nullptr, &renderer, r.left, r.top);
    RestoreDC(memDc_, savedDc);
    lay->Release();
}

float D2DEngine::MeasureTextWidth(const std::string& utf8, float px, int weight) {
    if (utf8.empty() || !dw_) return 0.0f;
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : utf8) { h ^= c; h *= 1099511628211ULL; }
    h ^= ((uint64_t)(int)std::lround(px * 10.0f) << 32) ^ (uint64_t)weight;
    auto it = widthCache_.find(h);
    if (it != widthCache_.end()) return it->second;

    IDWriteTextFormat* fmt = GetFormat(px, weight, TextAlign::Left, VAlign::Top, false, false);
    if (!fmt) return 0.0f;
    std::wstring w = Utf8ToWide(utf8);
    IDWriteTextLayout* lay = nullptr;
    float outW = 0.0f;
    if (SUCCEEDED(dw_->CreateTextLayout(w.c_str(), (UINT32)w.size(), fmt, 4096.0f, 256.0f, &lay)) && lay) {
        DWRITE_TEXT_METRICS m{};
        if (SUCCEEDED(lay->GetMetrics(&m))) outW = m.widthIncludingTrailingWhitespace;
        lay->Release();
    }
    if (widthCache_.size() > 1024) widthCache_.clear();
    widthCache_[h] = outW;
    return outW;
}

float D2DEngine::MeasureTextHeight(const std::string& utf8, float px, int weight, float maxW) {
    if (utf8.empty() || !dw_) return 0.0f;
    IDWriteTextFormat* fmt = GetFormat(px, weight, TextAlign::Left, VAlign::Top, true, false);
    if (!fmt) return 0.0f;
    std::wstring w = Utf8ToWide(utf8);
    IDWriteTextLayout* lay = nullptr;
    float outH = px * 1.35f;
    if (SUCCEEDED(dw_->CreateTextLayout(w.c_str(), (UINT32)w.size(), fmt, std::max(20.0f, maxW), 4096.0f, &lay)) && lay) {
        DWRITE_TEXT_METRICS m{};
        if (SUCCEEDED(lay->GetMetrics(&m))) outH = m.height;
        lay->Release();
    }
    return outH;
}

bool D2DEngine::SaveBgra32ToPng(const void* bits, int width, int height, int stride, bool bottomUp, const std::string& outPath) {
    if (!bits || width <= 0 || height <= 0) return false;
    IWICImagingFactory* wic = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (FAILED(hr) || !wic) return false;

    int bgrStride = width * 3;
    std::vector<BYTE> bgr((size_t)bgrStride * (size_t)height);
    const BYTE* srcBase = reinterpret_cast<const BYTE*>(bits);
    for (int y = 0; y < height; y++) {
        int srcY = bottomUp ? (height - 1 - y) : y;
        const BYTE* s = srcBase + (size_t)srcY * (size_t)stride;
        BYTE* d = bgr.data() + (size_t)y * (size_t)bgrStride;
        for (int x = 0; x < width; x++) {
            d[x * 3 + 0] = s[x * 4 + 0];
            d[x * 3 + 1] = s[x * 4 + 1];
            d[x * 3 + 2] = s[x * 4 + 2];
        }
    }

    bool ok = false;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    if (SUCCEEDED(wic->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromFilename(Utf8ToWide(outPath).c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
        SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize((UINT)width, (UINT)height))) {
        WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
        if (SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
            SUCCEEDED(frame->WritePixels((UINT)height, (UINT)bgrStride, (UINT)bgr.size(), bgr.data())) &&
            SUCCEEDED(frame->Commit()) &&
            SUCCEEDED(encoder->Commit())) {
            ok = true;
        }
    }
    SafeRel(&frame);
    SafeRel(&encoder);
    SafeRel(&stream);
    SafeRel(&wic);
    return ok;
}

} // namespace cs2log
