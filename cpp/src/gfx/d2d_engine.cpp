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

void D2DEngine::ClearLayoutCache() {
    for (auto& kv : layoutCache_) SafeRel(&kv.second.layout);
    layoutCache_.clear();
}

void D2DEngine::Shutdown() {
    ClearLayoutCache();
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
    ClearLayoutCache();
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
    ClearLayoutCache();
    layoutCache_.rehash(0);
    std::vector<uint8_t>().swap(clipSaveBuf_);
    widthCache_.clear();
    widthCache_.rehash(0);
    SafeRel(&bmpRt_);
    memDc_ = nullptr;
    dibBits_ = nullptr;
    bufW_ = 0; bufH_ = 0; stride_ = 0;
}

bool D2DEngine::CaptureFramebuffer(std::vector<uint8_t>& outBuf, int& outW, int& outH, int& outStride) const {
    if (!dibBits_ || bufW_ <= 0 || bufH_ <= 0 || stride_ <= 0) return false;
    outW = bufW_;
    outH = bufH_;
    outStride = stride_;
    size_t bytes = (size_t)stride_ * (size_t)bufH_;
    outBuf.resize(bytes);
    std::memcpy(outBuf.data(), dibBits_, bytes);
    return true;
}

bool D2DEngine::CaptureRect(D2D1_RECT_F dipRect, std::vector<uint8_t>& outBuf, int& outW, int& outH, int& outStride) const {
    if (!dibBits_ || bufW_ <= 0 || bufH_ <= 0) return false;
    float s = dpiScale_;
    int x0 = std::clamp((int)std::floor(dipRect.left * s), 0, bufW_);
    int y0 = std::clamp((int)std::floor(dipRect.top * s), 0, bufH_);
    int x1 = std::clamp((int)std::ceil(dipRect.right * s), x0, bufW_);
    int y1 = std::clamp((int)std::ceil(dipRect.bottom * s), y0, bufH_);
    if (!CaptureRectPhys(x0, y0, x1, y1, outBuf, outW, outH)) return false;
    outStride = outW * 4;
    return true;
}

bool D2DEngine::CaptureRectPhys(int x0, int y0, int x1, int y1, std::vector<uint8_t>& outBuf, int& outW, int& outH) const {
    if (!dibBits_ || bufW_ <= 0 || bufH_ <= 0) return false;
    x0 = std::clamp(x0, 0, bufW_);
    y0 = std::clamp(y0, 0, bufH_);
    x1 = std::clamp(x1, x0, bufW_);
    y1 = std::clamp(y1, y0, bufH_);
    int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return false;
    outW = w;
    outH = h;
    size_t rowBytes = (size_t)w * 4;
    outBuf.resize(rowBytes * (size_t)h);
    for (int y = 0; y < h; y++) {
        const uint8_t* srcRow = RowPtr(y0 + y) + (size_t)x0 * 4;
        std::memcpy(outBuf.data() + (size_t)y * rowBytes, srcRow, rowBytes);
    }
    return true;
}

void D2DEngine::RestoreRectPhys(int x0, int y0, int w, int h, const std::vector<uint8_t>& buf) {
    if (!dibBits_ || w <= 0 || h <= 0) return;
    if (x0 < 0 || y0 < 0 || x0 + w > bufW_ || y0 + h > bufH_) return;
    size_t rowBytes = (size_t)w * 4;
    if (buf.size() < rowBytes * (size_t)h) return;
    for (int y = 0; y < h; y++) {
        uint8_t* dstRow = RowPtr(y0 + y) + (size_t)x0 * 4;
        std::memcpy(dstRow, buf.data() + (size_t)y * rowBytes, rowBytes);
    }
}

void D2DEngine::CompositeCircularReveal(const std::vector<uint8_t>& oldBuf, const std::vector<uint8_t>& newBuf,
                                        int w, int h, int stride, float cxDip, float cyDip, float radiusDip) {
    if (!dibBits_ || w != bufW_ || h != bufH_ || stride != stride_) return;
    const size_t need = (size_t)stride * (size_t)h;
    if (oldBuf.size() < need || newBuf.size() < need) return;

    const float s = dpiScale_;
    const float cx = cxDip * s;
    const float cy = cyDip * s;
    const float r = std::max(0.0f, radiusDip * s);
    // Soft 3px smoothstep feather on the expanding wave edge for silkier visual flow
    const float feather = 1.5f * s;
    const float rIn = std::max(0.0f, r - feather);
    const float rOut = r + feather;
    const float invSpan = 1.0f / std::max(1.0f, 2.0f * feather);
    const float rIn2 = rIn * rIn;
    const float rOut2 = rOut * rOut;
    const size_t rowBytes = (size_t)w * 4;

    for (int y = 0; y < h; y++) {
        int memRow = bottomUp_ ? (h - 1 - y) : y;
        size_t off = (size_t)memRow * (size_t)stride;
        uint8_t* dst = dibBits_ + off;
        const uint8_t* srcOld = oldBuf.data() + off;
        const uint8_t* srcNew = newBuf.data() + off;

        float dy = ((float)y + 0.5f) - cy;
        float dy2 = dy * dy;
        if (dy2 >= rOut2) {
            std::memcpy(dst, srcOld, rowBytes);
            continue;
        }
        float outDx = std::sqrt(rOut2 - dy2);
        int ox0 = std::clamp((int)std::floor(cx - outDx), 0, w);
        int ox1 = std::clamp((int)std::ceil(cx + outDx), ox0, w);
        int ix0 = ox0, ix1 = ox0;
        if (dy2 < rIn2) {
            float inDx = std::sqrt(rIn2 - dy2);
            ix0 = std::clamp((int)std::ceil(cx - inDx), ox0, ox1);
            ix1 = std::clamp((int)std::floor(cx + inDx), ix0, ox1);
        }

        if (ox0 > 0) std::memcpy(dst, srcOld, (size_t)ox0 * 4);
        if (ix1 > ix0) std::memcpy(dst + (size_t)ix0 * 4, srcNew + (size_t)ix0 * 4, (size_t)(ix1 - ix0) * 4);
        if (ox1 < w) std::memcpy(dst + (size_t)ox1 * 4, srcOld + (size_t)ox1 * 4, (size_t)(w - ox1) * 4);

        auto blendEdge = [&](int xStart, int xEnd) {
            for (int x = xStart; x < xEnd; x++) {
                float dx = ((float)x + 0.5f) - cx;
                float u = std::clamp((rOut - std::sqrt(dx * dx + dy2)) * invSpan, 0.0f, 1.0f);
                float a = u * u * (3.0f - 2.0f * u); // smoothstep
                int ia = (int)(a * 256.0f + 0.5f);
                int inv = 256 - ia;
                uint8_t* p = dst + (size_t)x * 4;
                const uint8_t* o = srcOld + (size_t)x * 4;
                const uint8_t* n = srcNew + (size_t)x * 4;
                p[0] = (uint8_t)((n[0] * ia + o[0] * inv + 128) >> 8);
                p[1] = (uint8_t)((n[1] * ia + o[1] * inv + 128) >> 8);
                p[2] = (uint8_t)((n[2] * ia + o[2] * inv + 128) >> 8);
                p[3] = 255;
            }
        };
        if (ix0 > ox0) blendEdge(ox0, ix0);
        if (ox1 > ix1) blendEdge(ix1, ox1);
    }
}

void D2DEngine::CompositeHorizontalPush(const std::vector<uint8_t>& oldBuf, const std::vector<uint8_t>& newBuf,
                                        int w, int h, int stride, float topDip, float progress, int dir) {
    if (!dibBits_ || oldBuf.empty() || newBuf.empty() || w <= 0 || h <= 0) return;
    if ((size_t)stride * (size_t)h > oldBuf.size() || (size_t)stride * (size_t)h > newBuf.size()) return;

    const int topPhys = std::clamp((int)std::ceil(topDip * dpiScale_), 0, bufH_);
    const int rows = std::min(h, bufH_ - topPhys);
    const int cols = std::min(w, bufW_);
    if (rows <= 0 || cols <= 0) return;

    const float p = std::clamp(progress, 0.0f, 1.0f);
    const int shift = std::clamp((int)std::lround(p * (float)cols), 0, cols);
    const int shadowW = std::max(8, (int)std::lround(12.0f * dpiScale_));
    const float edgeStrength = (1.0f - p) * 0.14f;

    for (int y = 0; y < rows; y++) {
        uint8_t* dst = RowPtr(topPhys + y);
        const uint8_t* sOld = oldBuf.data() + (size_t)y * (size_t)stride;
        const uint8_t* sNew = newBuf.data() + (size_t)y * (size_t)stride;

        if (dir >= 0) {
            // Pushing left: old exits [0..seam), new pushes in from right [seam..cols)
            int seam = cols - shift;
            if (seam > 0) std::memcpy(dst, sOld + (size_t)shift * 4, (size_t)seam * 4);
            if (shift > 0) std::memcpy(dst + (size_t)seam * 4, sNew, (size_t)shift * 4);
            if (seam > 0 && seam < cols && edgeStrength > 0.005f) {
                int sh0 = std::max(0, seam - shadowW);
                for (int x = sh0; x < seam; x++) {
                    float t = (float)(x - sh0 + 1) / (float)(seam - sh0 + 1);
                    int mul = (int)((1.0f - edgeStrength * t * t) * 256.0f);
                    uint8_t* px = dst + (size_t)x * 4;
                    px[0] = (uint8_t)((px[0] * mul) >> 8);
                    px[1] = (uint8_t)((px[1] * mul) >> 8);
                    px[2] = (uint8_t)((px[2] * mul) >> 8);
                }
            }
        } else {
            // Pushing right: new pushes in from left [0..seam), old exits [seam..cols)
            int seam = shift;
            if (seam > 0) std::memcpy(dst, sNew + (size_t)(cols - seam) * 4, (size_t)seam * 4);
            if (cols - seam > 0) std::memcpy(dst + (size_t)seam * 4, sOld, (size_t)(cols - seam) * 4);
            if (seam > 0 && seam < cols && edgeStrength > 0.005f) {
                int sh1 = std::min(cols, seam + shadowW);
                for (int x = seam; x < sh1; x++) {
                    float t = (float)(sh1 - x) / (float)(sh1 - seam + 1);
                    int mul = (int)((1.0f - edgeStrength * t * t) * 256.0f);
                    uint8_t* px = dst + (size_t)x * 4;
                    px[0] = (uint8_t)((px[0] * mul) >> 8);
                    px[1] = (uint8_t)((px[1] * mul) >> 8);
                    px[2] = (uint8_t)((px[2] * mul) >> 8);
                }
            }
        }
    }
}

void D2DEngine::ScrollViewportPixels(int topPhys, int botPhys, int leftPhys, int rightPhys, int deltaPhysY) {
    if (!dibBits_ || deltaPhysY == 0) return;
    topPhys = std::clamp(topPhys, 0, bufH_);
    botPhys = std::clamp(botPhys, topPhys, bufH_);
    leftPhys = std::clamp(leftPhys, 0, bufW_);
    rightPhys = std::clamp(rightPhys, leftPhys, bufW_);
    int vh = botPhys - topPhys;
    int vw = rightPhys - leftPhys;
    if (vh <= 0 || vw <= 0 || std::abs(deltaPhysY) >= vh) return;

    const size_t rowBytes = (size_t)vw * 4;
    if (deltaPhysY > 0) {
        // Content moves UP: dst y receives src y + deltaPhysY
        for (int y = topPhys; y < botPhys - deltaPhysY; y++) {
            std::memmove(RowPtr(y) + (size_t)leftPhys * 4,
                         RowPtr(y + deltaPhysY) + (size_t)leftPhys * 4, rowBytes);
        }
    } else {
        // Content moves DOWN: iterate bottom-to-top to avoid overwrite
        int d = -deltaPhysY;
        for (int y = botPhys - 1; y >= topPhys + d; y--) {
            std::memmove(RowPtr(y) + (size_t)leftPhys * 4,
                         RowPtr(y - d) + (size_t)leftPhys * 4, rowBytes);
        }
    }
}

void D2DEngine::BlitAlphaRoundedSurface(const std::vector<uint8_t>& srcBuf, int srcW, int srcH, int srcStride,
                                        D2D1_RECT_F dstClipDip, float dstRadDip,
                                        float srcOriginXDip, float srcOriginYDip, float alpha) {
    if (!dibBits_ || srcBuf.empty() || srcW <= 0 || srcH <= 0 || alpha <= 0.004f) return;
    if ((size_t)srcStride * (size_t)srcH > srcBuf.size()) return;
    float rw = dstClipDip.right - dstClipDip.left;
    float rh = dstClipDip.bottom - dstClipDip.top;
    if (rw <= 1.0f || rh <= 1.0f) return;

    const float s = dpiScale_;
    const float x0 = dstClipDip.left * s, y0 = dstClipDip.top * s;
    const float x1 = dstClipDip.right * s, y1 = dstClipDip.bottom * s;
    const float pr = std::min(dstRadDip * s, std::min(x1 - x0, y1 - y0) * 0.5f);
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
    const float hx = std::max(0.0f, (x1 - x0) * 0.5f - pr);
    const float hy = std::max(0.0f, (y1 - y0) * 0.5f - pr);

    // Exact integer pixel origin: 1:1 unscaled ClearType copy (zero subpixel resampling blur!)
    const int ox = (int)std::lround(srcOriginXDip * s);
    const int oy = (int)std::lround(srcOriginYDip * s);

    int ix0 = std::max({ curClip_.l, (int)std::floor(x0), ox });
    int iy0 = std::max({ curClip_.t, (int)std::floor(y0), oy });
    int ix1 = std::min({ curClip_.r, (int)std::ceil(x1), ox + srcW });
    int iy1 = std::min({ curClip_.b, (int)std::ceil(y1), oy + srcH });
    if (ix0 >= ix1 || iy0 >= iy1) return;

    const int innerX0 = std::clamp((int)std::ceil(x0 + pr + 1.0f), ix0, ix1);
    const int innerX1 = std::clamp((int)std::floor(x1 - pr - 1.0f), ix0, ix1);
    const int innerY0 = std::clamp((int)std::ceil(y0 + pr + 1.0f), iy0, iy1);
    const int innerY1 = std::clamp((int)std::floor(y1 - pr - 1.0f), iy0, iy1);
    const int alpha256 = std::clamp((int)(alpha * 256.0f + 0.5f), 0, 256);
    const bool opaque = (alpha256 >= 256);

    for (int y = iy0; y < iy1; y++) {
        uint8_t* dstRow = RowPtr(y);
        const uint8_t* srcRow = srcBuf.data() + (size_t)(y - oy) * (size_t)srcStride;
        float py = (float)y + 0.5f;
        float qy = std::fabs(py - cy) - hy;
        bool midBand = (y >= innerY0 && y < innerY1);

        for (int x = ix0; x < ix1; ) {
            if (midBand && opaque && x >= innerX0 && x < innerX1) {
                int span = innerX1 - x;
                std::memcpy(dstRow + (size_t)x * 4, srcRow + (size_t)(x - ox) * 4, (size_t)span * 4);
                x = innerX1;
                continue;
            }
            int effA = alpha256;
            if (!(midBand && x >= innerX0 && x < innerX1)) {
                float px = (float)x + 0.5f;
                float qx = std::fabs(px - cx) - hx;
                float dist = (qx > 0.0f && qy > 0.0f) ? (std::sqrt(qx * qx + qy * qy) - pr) : (std::max(qx, qy) - pr);
                float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
                if (cov <= 0.002f) { x++; continue; }
                effA = (int)(alpha * cov * 256.0f + 0.5f);
                if (effA <= 0) { x++; continue; }
            }
            const uint8_t* sp = srcRow + (size_t)(x - ox) * 4;
            uint8_t* dp = dstRow + (size_t)x * 4;
            if (effA >= 256) {
                dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = 255;
            } else {
                int inv = 256 - effA;
                dp[0] = (uint8_t)((sp[0] * effA + dp[0] * inv + 128) >> 8);
                dp[1] = (uint8_t)((sp[1] * effA + dp[1] * inv + 128) >> 8);
                dp[2] = (uint8_t)((sp[2] * effA + dp[2] * inv + 128) >> 8);
                dp[3] = 255;
            }
            x++;
        }
    }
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

void D2DEngine::DrawArc(float cx, float cy, float r, float strokeW, float startRad, float sweepRad, D2D1_COLOR_F col) {
    if (!dibBits_ || col.a <= 0.002f || r <= 0.5f || strokeW <= 0.1f || sweepRad <= 0.01f) return;
    const float s = dpiScale_;
    const float pcx = cx * s, pcy = cy * s, pr = r * s;
    const float halfW = strokeW * s * 0.5f;
    const float pad = pr + halfW + 1.5f;
    int ix0 = std::max(curClip_.l, (int)std::floor(pcx - pad));
    int iy0 = std::max(curClip_.t, (int)std::floor(pcy - pad));
    int ix1 = std::min(curClip_.r, (int)std::ceil(pcx + pad));
    int iy1 = std::min(curClip_.b, (int)std::ceil(pcy + pad));
    if (ix0 >= ix1 || iy0 >= iy1) return;

    constexpr float kTwoPi = 6.283185307f;
    float a0 = std::fmod(startRad, kTwoPi);
    if (a0 < 0.0f) a0 += kTwoPi;
    float sweep = std::clamp(sweepRad, 0.0f, kTwoPi);
    float endA = a0 + sweep;
    float c0x = pcx + pr * std::cos(a0), c0y = pcy + pr * std::sin(a0);
    float c1x = pcx + pr * std::cos(endA), c1y = pcy + pr * std::sin(endA);
    bool fullRing = (sweep >= kTwoPi - 0.01f);

    uint8_t sr = ColByte(col.r), sg = ColByte(col.g), sb = ColByte(col.b);
    for (int y = iy0; y < iy1; y++) {
        uint8_t* row = RowPtr(y);
        float dy = (float)y + 0.5f - pcy;
        for (int x = ix0; x < ix1; x++) {
            float dx = (float)x + 0.5f - pcx;
            float dist = std::sqrt(dx * dx + dy * dy);
            float ringD = std::fabs(dist - pr) - halfW;
            if (ringD > 1.0f) continue;

            float d = ringD;
            if (!fullRing) {
                float ang = std::atan2(dy, dx);
                if (ang < 0.0f) ang += kTwoPi;
                float rel = ang - a0;
                if (rel < 0.0f) rel += kTwoPi;
                if (rel > sweep) {
                    // Round endcaps for crisp Apple-style spinner
                    float d0 = std::hypot(((float)x + 0.5f) - c0x, ((float)y + 0.5f) - c0y) - halfW;
                    float d1 = std::hypot(((float)x + 0.5f) - c1x, ((float)y + 0.5f) - c1y) - halfW;
                    d = std::min(d0, d1);
                }
            }
            float cov = std::clamp(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.002f) BlendPixel(row + x * 4, sr, sg, sb, col.a * cov);
        }
    }
}

void D2DEngine::DrawCheckmark(float cx, float cy, float size, float strokeW, float progress, D2D1_COLOR_F col) {
    float p = std::clamp(progress, 0.0f, 1.0f);
    if (p <= 0.01f || col.a <= 0.002f || size <= 1.0f) return;
    // Normalized 2-segment checkmark geometry centered at (cx, cy)
    float x0 = cx - size * 0.42f, y0 = cy + size * 0.02f;
    float x1 = cx - size * 0.12f, y1 = cy + size * 0.34f;
    float x2 = cx + size * 0.44f, y2 = cy - size * 0.32f;

    constexpr float kSplit = 0.38f;
    float p1 = std::clamp(p / kSplit, 0.0f, 1.0f);
    if (p1 > 0.01f) {
        DrawLine(x0, y0, x0 + (x1 - x0) * p1, y0 + (y1 - y0) * p1, col, strokeW);
    }
    if (p > kSplit) {
        float p2 = std::clamp((p - kSplit) / (1.0f - kSplit), 0.0f, 1.0f);
        DrawLine(x1, y1, x1 + (x2 - x1) * p2, y1 + (y2 - y1) * p2, col, strokeW);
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

void D2DEngine::PushClipPhys(int l, int t, int r, int b) {
    ClipRectI next{
        std::max(curClip_.l, l),
        std::max(curClip_.t, t),
        std::min(curClip_.r, r),
        std::min(curClip_.b, b)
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

    // Cache shaped IDWriteTextLayout to avoid re-shaping 200+ strings every 180Hz scroll/animation frame
    int qW = (int)std::lround(rw);
    int qH = (int)std::lround(rh);
    uint64_t key = 14695981039346656037ULL;
    for (unsigned char c : utf8) { key ^= c; key *= 1099511628211ULL; }
    uint64_t meta = ((uint64_t)(int)std::lround(px * 10.0f) & 0xFFFFULL) |
                    (((uint64_t)weight & 0xFFFULL) << 16) |
                    (((uint64_t)hAlign & 0x3ULL) << 28) |
                    (((uint64_t)vAlign & 0x3ULL) << 30) |
                    ((wrap ? 1ULL : 0ULL) << 32) |
                    ((ellipsis ? 1ULL : 0ULL) << 33) |
                    (((uint64_t)(qW & 0x3FFF)) << 34) |
                    (((uint64_t)(qH & 0x3FFF)) << 48);
    key ^= meta;
    key *= 1099511628211ULL;

    IDWriteTextLayout* lay = nullptr;
    auto it = layoutCache_.find(key);
    if (it != layoutCache_.end() && it->second.layout &&
        it->second.qW == qW && it->second.qH == qH &&
        it->second.weight == weight && std::fabs(it->second.px - px) < 0.05f &&
        it->second.hAlign == hAlign && it->second.vAlign == vAlign &&
        it->second.wrap == wrap && it->second.ellipsis == ellipsis &&
        it->second.text == utf8) {
        lay = it->second.layout;
    } else {
        std::wstring w = Utf8ToWide(utf8);
        if (FAILED(dw_->CreateTextLayout(w.c_str(), (UINT32)w.size(), fmt, rw, rh, &lay)) || !lay) return;
        if (layoutCache_.size() >= 320) ClearLayoutCache();
        if (it != layoutCache_.end()) {
            SafeRel(&it->second.layout);
        }
        CachedLayout cl;
        cl.text = utf8; cl.px = px; cl.weight = weight;
        cl.hAlign = hAlign; cl.vAlign = vAlign;
        cl.wrap = wrap; cl.ellipsis = ellipsis;
        cl.qW = qW; cl.qH = qH; cl.layout = lay;
        layoutCache_[key] = std::move(cl);
    }

    IDWriteRenderingParams* params = (grayscale && paramsGray_) ? paramsGray_ : paramsCT_;
    BitmapTextRenderer renderer(bmpRt_, params, ColorToRef(col));

    // DirectWrite IDWriteBitmapRenderTarget::DrawGlyphRun ignores GDI SelectClipRgn/IntersectClipRect!
    // Protect pixels outside curClip_ when a text rect straddles a clip edge so ClearType NEVER double-stamps or bleeds.
    int bx0 = std::max(0, (int)std::floor(r.left * s) - 3);
    int by0 = std::max(0, (int)std::floor(r.top * s) - 4);
    int bx1 = std::min(bufW_, (int)std::ceil(r.right * s) + 3);
    int by1 = std::min(bufH_, (int)std::ceil(r.bottom * s) + 4);
    bool straddles = (bx0 < curClip_.l || by0 < curClip_.t || bx1 > curClip_.r || by1 > curClip_.b);

    if (!straddles || !dibBits_ || bx0 >= bx1 || by0 >= by1) {
        lay->Draw(nullptr, &renderer, r.left, r.top);
        return;
    }

    int bw = bx1 - bx0;
    int bh = by1 - by0;
    size_t rowBytes = (size_t)bw * 4;
    clipSaveBuf_.resize(rowBytes * (size_t)bh);
    for (int y = 0; y < bh; y++) {
        std::memcpy(clipSaveBuf_.data() + (size_t)y * rowBytes,
                    RowPtr(by0 + y) + (size_t)bx0 * 4, rowBytes);
    }

    lay->Draw(nullptr, &renderer, r.left, r.top);

    // Restore every pixel outside curClip_ byte-for-byte
    int cl = std::clamp(curClip_.l, bx0, bx1);
    int cr = std::clamp(curClip_.r, cl, bx1);
    for (int y = by0; y < by1; y++) {
        const uint8_t* saved = clipSaveBuf_.data() + (size_t)(y - by0) * rowBytes;
        uint8_t* dst = RowPtr(y);
        if (y < curClip_.t || y >= curClip_.b) {
            std::memcpy(dst + (size_t)bx0 * 4, saved, rowBytes);
        } else {
            if (cl > bx0) {
                std::memcpy(dst + (size_t)bx0 * 4, saved, (size_t)(cl - bx0) * 4);
            }
            if (bx1 > cr) {
                std::memcpy(dst + (size_t)cr * 4, saved + (size_t)(cr - bx0) * 4, (size_t)(bx1 - cr) * 4);
            }
        }
    }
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
