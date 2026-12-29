#pragma once
#include "../core/types.h"
#include "theme.h"
#include <dwrite_1.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2log {

enum class TextAlign { Left, Right, Center };
enum class VAlign { Top, Center, Bottom };

class D2DEngine {
public:
    D2DEngine();
    ~D2DEngine();

    bool Init(HWND hwnd);
    void Shutdown();
    void OnDpiChanged(HWND hwnd, float dpiScale);
    float DpiScale() const { return dpiScale_; }
    const std::wstring& PrimaryFontName() const { return primaryFont_; }

    // Pure CPU SDF + DirectWrite BitmapRenderTarget lifecycle (zero WARP / zero d2d1 / <10MB)
    bool BeginFrame(int physW, int physH, const RECT* dirtyRc = nullptr);
    void EndFrameAndBlit(HDC paintDc, const RECT* dirtyRc = nullptr);
    void ReleaseSurface();
    void ClearLayoutCache();
    bool SaveLastBufferToPng(const std::string& outPath);

    // Fast framebuffer snapshot, circular-reveal compositor & 1:1 crisp rounded alpha blit (zero GPU)
    bool CaptureFramebuffer(std::vector<uint8_t>& outBuf, int& outW, int& outH, int& outStride) const;
    bool CaptureRect(D2D1_RECT_F dipRect, std::vector<uint8_t>& outBuf, int& outW, int& outH, int& outStride) const;
    bool CaptureRectPhys(int x0, int y0, int x1, int y1, std::vector<uint8_t>& outBuf, int& outW, int& outH) const;
    void RestoreRectPhys(int x0, int y0, int w, int h, const std::vector<uint8_t>& buf);
    void CompositeCircularReveal(const std::vector<uint8_t>& oldBuf, const std::vector<uint8_t>& newBuf,
                                 int w, int h, int stride, float cxDip, float cyDip, float radiusDip);
    void CompositeHorizontalPush(const std::vector<uint8_t>& oldBuf, const std::vector<uint8_t>& newBuf,
                                 int w, int h, int stride, float topDip, float progress, int dir);
    void ScrollViewportPixels(int topPhys, int botPhys, int leftPhys, int rightPhys, int deltaPhysY);
    void BlitAlphaRoundedSurface(const std::vector<uint8_t>& srcBuf, int srcW, int srcH, int srcStride,
                                 D2D1_RECT_F dstClipDip, float dstRadDip,
                                 float srcOriginXDip, float srcOriginYDip, float alpha);

    IDWriteFactory* DWrite() const { return dw_; }

    // Drawing primitives (all coordinates in DIPs)
    void Clear(D2D1_COLOR_F col);
    void FillRect(D2D1_RECT_F r, D2D1_COLOR_F col);
    void StrokeRect(D2D1_RECT_F r, D2D1_COLOR_F col, float w = 1.0f);
    void FillRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col);
    void StrokeRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col, float w = 1.0f);
    void FillTopRoundRect(D2D1_RECT_F r, float rad, D2D1_COLOR_F col);
    void DrawLine(float x1, float y1, float x2, float y2, D2D1_COLOR_F col, float w = 1.0f, bool dashed = false);
    void FillCircle(float cx, float cy, float r, D2D1_COLOR_F col);
    void DrawArc(float cx, float cy, float r, float strokeW, float startRad, float sweepRad, D2D1_COLOR_F col);
    void DrawCheckmark(float cx, float cy, float size, float strokeW, float progress, D2D1_COLOR_F col);
    void PushClip(D2D1_RECT_F r);
    void PushClipPhys(int l, int t, int r, int b);
    void PopClip();

    // High-clarity DirectWrite Natural Symmetric text
    void DrawTextStr(const std::string& utf8, D2D1_RECT_F r, float px, int weight,
                     D2D1_COLOR_F col, TextAlign hAlign = TextAlign::Left,
                     VAlign vAlign = VAlign::Center, bool wrap = false, bool grayscale = false, bool ellipsis = true);
    float MeasureTextWidth(const std::string& utf8, float px, int weight);
    float MeasureTextHeight(const std::string& utf8, float px, int weight, float maxW);

    // Helper: save arbitrary BGRA32 memory buffer to PNG via WIC
    static bool SaveBgra32ToPng(const void* bits, int width, int height, int stride, bool bottomUp, const std::string& outPath);
    static void SetForceYaHei(bool v);

private:
    struct ClipRectI { int l, t, r, b; };

    void DetectBestFont();
    void RebuildParams(HWND hwnd);
    bool EnsureSoftwareSurface(int physW, int physH);
    void UpdateSurfaceMetrics();
    void ApplyGdiClip();
    IDWriteTextFormat* GetFormat(float px, int weight, TextAlign hAlign, VAlign vAlign, bool wrap, bool ellipsis);

    inline uint8_t* RowPtr(int y) const {
        int row = bottomUp_ ? (bufH_ - 1 - y) : y;
        return dibBits_ + (size_t)row * (size_t)stride_;
    }
    void BlendPixel(uint8_t* px, uint8_t sr, uint8_t sg, uint8_t sb, float a) const;

    IDWriteFactory* dw_ = nullptr;
    IDWriteGdiInterop* gdiInterop_ = nullptr;
    IDWriteBitmapRenderTarget* bmpRt_ = nullptr;
    IDWriteRenderingParams* paramsCT_ = nullptr;
    IDWriteRenderingParams* paramsGray_ = nullptr;

    HDC memDc_ = nullptr;
    uint8_t* dibBits_ = nullptr;
    int bufW_ = 0;
    int bufH_ = 0;
    int stride_ = 0;
    bool bottomUp_ = false;
    float dpiScale_ = 1.0f;
    std::wstring primaryFont_ = L"Microsoft YaHei UI";
    bool hasNotoSans_ = false;

    std::vector<ClipRectI> clipStack_;
    ClipRectI curClip_{ 0, 0, 0, 0 };
    std::vector<uint8_t> clipSaveBuf_;

    struct CachedLayout {
        std::string text;
        float px = 0.0f;
        int weight = 400;
        TextAlign hAlign = TextAlign::Left;
        VAlign vAlign = VAlign::Center;
        bool wrap = false;
        bool ellipsis = true;
        int qW = 0;
        int qH = 0;
        IDWriteTextLayout* layout = nullptr;
    };

    std::unordered_map<uint64_t, IDWriteTextFormat*> fmtCache_;
    std::unordered_map<uint64_t, float> widthCache_;
    std::unordered_map<uint64_t, CachedLayout> layoutCache_;
};

} // namespace cs2log
