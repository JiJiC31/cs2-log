#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d2d1.h>
#include <dwrite_1.h>
#include <dwmapi.h>
#include <psapi.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

template <class T>
static void SafeRel(T** p) {
    if (*p) { (*p)->Release(); *p = nullptr; }
}

static D2D1_COLOR_F Hex(unsigned int rgb, float a = 1.0f) {
    return D2D1::ColorF(
        ((rgb >> 16) & 0xFF) / 255.0f,
        ((rgb >> 8) & 0xFF) / 255.0f,
        (rgb & 0xFF) / 255.0f,
        a
    );
}

static ID2D1Factory* g_d2d = nullptr;
static IDWriteFactory* g_dw = nullptr;
static IDWriteRenderingParams* g_params = nullptr;
static ID2D1HwndRenderTarget* g_hwRt = nullptr;
static ID2D1DCRenderTarget* g_dcRt = nullptr;
static HDC g_memDc = nullptr;
static HBITMAP g_dib = nullptr;
static HBITMAP g_oldBmp = nullptr;
static int g_bufW = 0, g_bufH = 0;
static bool g_useSoftware = true;
static bool g_headlessBench = false;
static double g_startMs = 0.0;

static double NowMs() {
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / (double)freq.QuadPart;
}

static void EnsureSoftwareBuf(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (g_memDc && g_bufW == w && g_bufH == h) return;
    if (g_memDc) {
        if (g_oldBmp) SelectObject(g_memDc, g_oldBmp);
        if (g_dib) DeleteObject(g_dib);
        DeleteDC(g_memDc);
        g_memDc = nullptr; g_dib = nullptr; g_oldBmp = nullptr;
    }
    HDC screen = GetDC(nullptr);
    g_memDc = CreateCompatibleDC(screen);
    ReleaseDC(nullptr, screen);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    g_dib = CreateDIBSection(g_memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    g_oldBmp = (HBITMAP)SelectObject(g_memDc, g_dib);
    g_bufW = w;
    g_bufH = h;
}

static void DrawScene(ID2D1RenderTarget* rt, float W, float H) {
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    if (g_params) rt->SetTextRenderingParams(g_params);

    D2D1_COLOR_F cBg = Hex(0xF4F6F9);
    D2D1_COLOR_F cSurf = Hex(0xFFFFFF);
    D2D1_COLOR_F cBorder = Hex(0xDCE2EC);
    D2D1_COLOR_F cText = Hex(0x111827);
    D2D1_COLOR_F cSec = Hex(0x4B5563);
    D2D1_COLOR_F cPri = Hex(0x181D27);
    D2D1_COLOR_F cPriTxt = Hex(0xF8FAFC);
    D2D1_COLOR_F cAcc = Hex(0xB36B00);
    D2D1_COLOR_F cBlue = Hex(0x1D6FE2);
    D2D1_COLOR_F cGreen = Hex(0x0D9462);

    ID2D1SolidColorBrush *bSurf = nullptr, *bBorder = nullptr, *bText = nullptr, *bSec = nullptr, *bPri = nullptr, *bPriT = nullptr, *bAcc = nullptr, *bBlue = nullptr, *bGreen = nullptr;
    rt->CreateSolidColorBrush(cSurf, &bSurf);
    rt->CreateSolidColorBrush(cBorder, &bBorder);
    rt->CreateSolidColorBrush(cText, &bText);
    rt->CreateSolidColorBrush(cSec, &bSec);
    rt->CreateSolidColorBrush(cPri, &bPri);
    rt->CreateSolidColorBrush(cPriTxt, &bPriT);
    rt->CreateSolidColorBrush(cAcc, &bAcc);
    rt->CreateSolidColorBrush(cBlue, &bBlue);
    rt->CreateSolidColorBrush(cGreen, &bGreen);

    IDWriteTextFormat *fTitle = nullptr, *fBody = nullptr, *fKpi = nullptr, *fSmall = nullptr;
    g_dw->CreateTextFormat(L"Noto Sans SC", nullptr, (DWRITE_FONT_WEIGHT)700, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 18.0f, L"zh-CN", &fTitle);
    g_dw->CreateTextFormat(L"Noto Sans SC", nullptr, (DWRITE_FONT_WEIGHT)450, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.5f, L"zh-CN", &fBody);
    g_dw->CreateTextFormat(L"Noto Sans SC", nullptr, (DWRITE_FONT_WEIGHT)700, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 34.0f, L"zh-CN", &fKpi);
    g_dw->CreateTextFormat(L"Noto Sans SC", nullptr, (DWRITE_FONT_WEIGHT)450, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"zh-CN", &fSmall);

    rt->BeginDraw();
    rt->Clear(cBg);
    rt->DrawLine(D2D1::Point2F(0, 54.5f), D2D1::Point2F(W, 54.5f), bBorder, 1.0f);
    rt->DrawText(L"CS2Log v2.0 Native C++", 22, fTitle, D2D1::RectF(28, 14, 300, 44), bText);

    // KPI card
    D2D1_RECT_F kpi = D2D1::RectF(28, 78, W - 28, 188);
    rt->FillRoundedRectangle(D2D1::RoundedRect(kpi, 6, 6), bSurf);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(kpi, 6, 6), bBorder, 1.0f);
    const wchar_t* lbls[4] = { L"平均帧", L"1% Low", L"0.1% Low", L"延迟 / 丢包" };
    const wchar_t* vals[4] = { L"693", L"432", L"403", L"18 ms" };
    float kw = (W - 56) / 4.0f;
    for (int i = 0; i < 4; i++) {
        float x = 28 + i * kw;
        if (i > 0) rt->DrawLine(D2D1::Point2F(x + 0.5f, 78), D2D1::Point2F(x + 0.5f, 188), bBorder, 1.0f);
        rt->DrawText(lbls[i], (UINT32)wcslen(lbls[i]), fBody, D2D1::RectF(x + 22, 92, x + kw - 10, 116), bSec);
        rt->DrawText(vals[i], (UINT32)wcslen(vals[i]), fKpi, D2D1::RectF(x + 22, 116, x + kw - 10, 162), bText);
    }

    // Button + bars
    D2D1_RECT_F btn = D2D1::RectF(W - 146, 208, W - 28, 240);
    rt->FillRoundedRectangle(D2D1::RoundedRect(btn, 5, 5), bPri);
    rt->DrawText(L"添加变更节点", 6, fBody, D2D1::RectF(btn.left + 18, btn.top + 6, btn.right, btn.bottom), bPriT);
    rt->DrawText(L"帧率统计 (9 局)  ·  变更前后对比  ·  帧耗时拆解", 29, fTitle, D2D1::RectF(28, 210, W - 160, 244), bText);

    D2D1_RECT_F card = D2D1::RectF(28, 254, W - 28, H - 64);
    rt->FillRoundedRectangle(D2D1::RoundedRect(card, 6, 6), bSurf);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(card, 6, 6), bBorder, 1.0f);
    ID2D1SolidColorBrush* barCols[3] = { bAcc, bBlue, bGreen };
    float bw = 20.0f;
    for (int i = 0; i < 9; i++) {
        float gx = 78.0f + i * ((W - 140.0f) / 9.0f);
        float heights[3] = { 160.0f + (i % 3) * 14.0f, 102.0f + (i % 4) * 10.0f, 92.0f + (i % 3) * 12.0f };
        for (int k = 0; k < 3; k++) {
            float bx = gx + k * 24.0f;
            float base = H - 102.0f;
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, base - heights[k], bx + bw, base), 2.5f, 2.5f), barCols[k]);
        }
    }

    rt->EndDraw();

    SafeRel(&fSmall); SafeRel(&fKpi); SafeRel(&fBody); SafeRel(&fTitle);
    SafeRel(&bGreen); SafeRel(&bBlue); SafeRel(&bAcc); SafeRel(&bPriT); SafeRel(&bPri); SafeRel(&bSec); SafeRel(&bText); SafeRel(&bBorder); SafeRel(&bSurf);
}

static void RenderToWindow(HWND hwnd, HDC paintDc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = std::max<int>(1, rc.right - rc.left);
    int h = std::max<int>(1, rc.bottom - rc.top);

    if (g_useSoftware) {
        EnsureSoftwareBuf(w, h);
        if (!g_dcRt) {
            D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
                96.0f, 96.0f
            );
            g_d2d->CreateDCRenderTarget(&props, &g_dcRt);
        }
        RECT brc = { 0, 0, w, h };
        if (g_dcRt && SUCCEEDED(g_dcRt->BindDC(g_memDc, &brc))) {
            DrawScene(g_dcRt, (float)w, (float)h);
            BitBlt(paintDc, 0, 0, w, h, g_memDc, 0, 0, SRCCOPY);
        }
    } else {
        if (!g_hwRt) {
            D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_HARDWARE,
                D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_IGNORE),
                96.0f, 96.0f
            );
            g_d2d->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(hwnd, D2D1::SizeU((UINT32)w, (UINT32)h)), &g_hwRt);
        }
        if (g_hwRt) {
            DrawScene(g_hwRt, (float)w, (float)h);
        }
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RenderToWindow(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_SIZE && g_hwRt) {
        g_hwRt->Resize(D2D1::SizeU(std::max<UINT32>(1, LOWORD(lp)), std::max<UINT32>(1, HIWORD(lp))));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int wmain(int argc, wchar_t** argv) {
    g_startMs = NowMs();
    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--hardware") == 0) g_useSoftware = false;
        if (wcscmp(argv[i], L"--software") == 0) g_useSoftware = true;
        if (wcscmp(argv[i], L"--bench") == 0) g_headlessBench = true;
    }

    typedef BOOL (WINAPI *FnSetDpiCtx)(HANDLE);
    if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
        if (auto fn = (FnSetDpiCtx)GetProcAddress(u32, "SetProcessDpiAwarenessContext")) {
            fn((HANDLE)-4);
        }
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&g_dw));
    g_dw->CreateCustomRenderingParams(1.8f, 1.0f, 0.7f, DWRITE_PIXEL_GEOMETRY_RGB, DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC, &g_params);

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"M0BenchCls";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"CS2Log M0 Bench", WS_OVERLAPPEDWINDOW, 100, 100, 1040, 680, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, g_headlessBench ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(hwnd);

    double firstFrameMs = NowMs() - g_startMs;

    // Benchmark 20 frames
    std::vector<double> frameMs;
    HDC dc = GetDC(hwnd);
    for (int i = 0; i < 20; i++) {
        double t0 = NowMs();
        RenderToWindow(hwnd, dc);
        frameMs.push_back(NowMs() - t0);
    }
    ReleaseDC(hwnd, dc);
    std::sort(frameMs.begin(), frameMs.end());
    double medFrameMs = frameMs[frameMs.size() / 2];

    PROCESS_MEMORY_COUNTERS_EX pmc = {};
    pmc.cb = sizeof(pmc);
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    // Also measure true Private Working Set (Task Manager "Memory" column)
    SIZE_T privWsBytes = 0;
    PSAPI_WORKING_SET_INFORMATION* wsi = nullptr;
    DWORD wsiSize = sizeof(PSAPI_WORKING_SET_INFORMATION) + 65536 * sizeof(PSAPI_WORKING_SET_BLOCK);
    wsi = (PSAPI_WORKING_SET_INFORMATION*)malloc(wsiSize);
    if (wsi && QueryWorkingSet(GetCurrentProcess(), wsi, wsiSize)) {
        for (ULONG_PTR i = 0; i < wsi->NumberOfEntries; i++) {
            if (!wsi->WorkingSetInfo[i].Shared) privWsBytes += 4096;
        }
    }
    free(wsi);

    wprintf(L"MODE=%s | FirstFrame=%.1f ms | MedianFrame=%.2f ms | TaskMgr_PrivateWS=%.2f MB | PrivateCommit=%.2f MB | TotalWS=%.2f MB\n",
        g_useSoftware ? L"SOFTWARE_D2D" : L"HARDWARE_D2D",
        firstFrameMs,
        medFrameMs,
        privWsBytes / (1024.0 * 1024.0),
        pmc.PrivateUsage / (1024.0 * 1024.0),
        pmc.WorkingSetSize / (1024.0 * 1024.0)
    );
    fflush(stdout);

    if (!g_headlessBench) {
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    DestroyWindow(hwnd);
    if (g_memDc) {
        if (g_oldBmp) SelectObject(g_memDc, g_oldBmp);
        if (g_dib) DeleteObject(g_dib);
        DeleteDC(g_memDc);
    }
    SafeRel(&g_dcRt);
    SafeRel(&g_hwRt);
    SafeRel(&g_params);
    SafeRel(&g_dw);
    SafeRel(&g_d2d);
    CoUninitialize();
    return 0;
}
