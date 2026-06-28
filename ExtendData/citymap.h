#pragma once
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"
#include "maibing.h"
#include "tournament.h"
#include "blackjack.h"
#include <gdiplus.h>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;
using namespace std;

// ============================================================
// 前向声明
// ============================================================
void EnterCityDialog(int cityId);

// ============================================================
// 城市数据结构
// ============================================================

struct City {
    int id;
    wchar_t name[32];
    int x;  // 在大地图上的坐标
    int y;
    int iconIndex;  // 城市图标索引
    bool unlocked;  // 是否解锁
};

// 暂定10个城市
City g_cities[] = {
    {0, L"洛阳", 614, 410, 0, true},
    {1, L"长安", 307, 409, 0, true},
    {2, L"许昌", 717, 492, 0, true},
    {3, L"襄阳", 614, 614, 0, false},
    {4, L"江陵", 512, 717, 0, false},
    {5, L"建业", 921, 717, 0, false},
    {6, L"成都", 205, 614, 0, false},
    {7, L"汉中", 307, 512, 0, false},
    {8, L"邺城", 717, 205, 0, false},
    {9, L"北平", 819, 102, 0, false}
};

const int CITY_COUNT = sizeof(g_cities) / sizeof(City);

// ============================================================
// 全局变量
// ============================================================

HWND g_hMapWnd = NULL;
HWND g_hCityWnd = NULL;
Bitmap* g_pWorldMapBitmap = NULL;
Graphics* g_pWorldMapGraphics = NULL;
int g_currentCityId = -1;
int g_hoverCityId = -1;
POINT g_mapOffset = {0, 0};
POINT g_lastMousePos = {0, 0};
bool g_mapDragging = false;

// ============================================================
// 大地图窗口
// ============================================================

void DrawWorldMap(HDC hdc) {
    if (!g_pWorldMapBitmap) {
        // 加载大地图图片
        char mapPath[256];
        strcpy_s(mapPath, path);
        strcat_s(mapPath, "ExtendData\\worldmap.png");

        WCHAR wMapPath[256];
        MultiByteToWideChar(CP_ACP, 0, mapPath, -1, wMapPath, 256);
        g_pWorldMapBitmap = Bitmap::FromFile(wMapPath);

        if (!g_pWorldMapBitmap || g_pWorldMapBitmap->GetLastStatus() != Ok) {
            // 如果加载失败，创建一个灰色占位图
            g_pWorldMapBitmap = new Bitmap(1228, 819, PixelFormat32bppARGB);
            Graphics g(g_pWorldMapBitmap);
            SolidBrush brush(Color(255, 100, 100, 100));
            g.FillRectangle(&brush, 0, 0, 1228, 819);
        }
    }

    // 双缓冲绘制
    RECT clientRect;
    GetClientRect(g_hMapWnd, &clientRect);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, clientRect.right, clientRect.bottom);
    HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, memBitmap);

    Graphics graphics(memDC);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);

    // 绘制地图背景
    graphics.DrawImage(g_pWorldMapBitmap, (INT)g_mapOffset.x, (INT)g_mapOffset.y);

    // 绘制城市节点
    for (int i = 0; i < CITY_COUNT; i++) {
        if (!g_cities[i].unlocked) continue;

        int cx = g_mapOffset.x + g_cities[i].x;
        int cy = g_mapOffset.y + g_cities[i].y;

        // 城市图标（圆形）
        Color cityColor = (i == g_hoverCityId) ? Color(255, 255, 200, 0) : Color(255, 0, 120, 215);
        SolidBrush cityBrush(cityColor);
        graphics.FillEllipse(&cityBrush, cx - 15, cy - 15, 30, 30);

        // 城市名称
        FontFamily fontFamily(L"微软雅黑");
        Font font(&fontFamily, 12, FontStyleBold, UnitPixel);
        SolidBrush textBrush(Color(255, 255, 255, 255));
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        RectF textRect((REAL)(cx - 30), (REAL)(cy + 20), 60, 20);
        graphics.DrawString(g_cities[i].name, -1, &font, textRect, &format, &textBrush);
    }

    // 绘制悬停信息框
    if (g_hoverCityId >= 0 && g_cities[g_hoverCityId].unlocked) {
        int cx = g_mapOffset.x + g_cities[g_hoverCityId].x;
        int cy = g_mapOffset.y + g_cities[g_hoverCityId].y;

        // 信息框背景
        SolidBrush infoBrush(Color(230, 40, 40, 40));
        Pen infoPen(Color(255, 200, 200, 200), 2);
        graphics.FillRectangle(&infoBrush, cx + 30, cy - 40, 150, 80);
        graphics.DrawRectangle(&infoPen, cx + 30, cy - 40, 150, 80);

        // 城市信息文本
        FontFamily fontFamily(L"微软雅黑");
        Font font(&fontFamily, 11, FontStyleRegular, UnitPixel);
        SolidBrush textBrush(Color(255, 255, 255, 255));

        WCHAR infoText[256];
        swprintf_s(infoText, L"%s\n\n点击进入城市", g_cities[g_hoverCityId].name);
        RectF infoRect((REAL)(cx + 35), (REAL)(cy - 35), 140, 70);
        graphics.DrawString(infoText, -1, &font, infoRect, NULL, &textBrush);
    }

    // 拷贝到屏幕
    BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);
}

LRESULT CALLBACK WorldMapProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    // 如果窗口不可见，不处理鼠标消息
    if (!IsWindowVisible(hWnd) && (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)) {
        return DefWindowProc(hWnd, message, wParam, lParam);
    }

    switch (message) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            DrawWorldMap(hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            g_mapDragging = false;
            g_lastMousePos.x = LOWORD(lParam);
            g_lastMousePos.y = HIWORD(lParam);
            SetCapture(hWnd);
            return 0;
        }

        case WM_LBUTTONUP: {
            ReleaseCapture();

            if (!g_mapDragging) {
                // 检测点击的城市（只有在没有拖拽的情况下）
                int mouseX = LOWORD(lParam);
                int mouseY = HIWORD(lParam);

                for (int i = 0; i < CITY_COUNT; i++) {
                    if (!g_cities[i].unlocked) continue;

                    int cx = g_mapOffset.x + g_cities[i].x;
                    int cy = g_mapOffset.y + g_cities[i].y;
                    int dx = mouseX - cx;
                    int dy = mouseY - cy;

                    if (dx * dx + dy * dy <= 15 * 15) {
                        g_currentCityId = i;
                        ShowWindow(g_hMapWnd, SW_HIDE);
                        EnterCityDialog(i);
                        g_mapDragging = false;
                        return 0;
                    }
                }
            }

            g_mapDragging = false;
            return 0;
        }

        case WM_MOUSEMOVE: {
            int mouseX = LOWORD(lParam);
            int mouseY = HIWORD(lParam);

            if (wParam & MK_LBUTTON) {
                int dx = mouseX - g_lastMousePos.x;
                int dy = mouseY - g_lastMousePos.y;

                // 任何移动都立即更新地图位置
                if (dx != 0 || dy != 0) {
                    // 如果移动超过2像素阈值，标记为拖拽
                    if (!g_mapDragging && (abs(dx) > 2 || abs(dy) > 2)) {
                        g_mapDragging = true;
                    }

                    // 无论是否标记为拖拽，都更新地图偏移
                    g_mapOffset.x += dx;
                    g_mapOffset.y += dy;
                    g_lastMousePos.x = mouseX;
                    g_lastMousePos.y = mouseY;
                    InvalidateRect(hWnd, NULL, FALSE);
                }
            } else {
                // 检测悬停的城市
                int oldHover = g_hoverCityId;
                g_hoverCityId = -1;

                for (int i = 0; i < CITY_COUNT; i++) {
                    if (!g_cities[i].unlocked) continue;

                    int cx = g_mapOffset.x + g_cities[i].x;
                    int cy = g_mapOffset.y + g_cities[i].y;
                    int dx = mouseX - cx;
                    int dy = mouseY - cy;

                    if (dx * dx + dy * dy <= 15 * 15) {
                        g_hoverCityId = i;
                        break;
                    }
                }

                if (oldHover != g_hoverCityId) {
                    InvalidateRect(hWnd, NULL, FALSE);
                }
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == VK_ESCAPE) {
                ShowWindow(hWnd, SW_HIDE);
                return 0;
            }
            return 0;
        }

        case WM_CLOSE: {
            ShowWindow(hWnd, SW_HIDE);
            return 0;
        }
    }

    return DefWindowProc(hWnd, message, wParam, lParam);
}

// ============================================================
// 城市内政窗口
// ============================================================

void DrawCityPanel(HDC hdc) {
    RECT clientRect;
    GetClientRect(g_hCityWnd, &clientRect);

    // 背景色
    HBRUSH bgBrush = CreateSolidBrush(RGB(40, 35, 30));
    FillRect(hdc, &clientRect, bgBrush);
    DeleteObject(bgBrush);

    Graphics graphics(hdc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(TextRenderingHintAntiAlias);

    // 城市名称标题
    FontFamily titleFont(L"微软雅黑");
    Font font(&titleFont, 24, FontStyleBold, UnitPixel);
    SolidBrush textBrush(Color(255, 255, 230, 180));
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    RectF titleRect(0, 20, (REAL)clientRect.right, 40);

    if (g_currentCityId >= 0) {
        graphics.DrawString(g_cities[g_currentCityId].name, -1, &font, titleRect, &format, &textBrush);
    }

    // 绘制左侧设施菜单
    const wchar_t* facilities[] = {L"市场", L"农场", L"兵营", L"练武场", L"酒馆"};
    const int facilityCount = 5;

    Font menuFont(&titleFont, 16, FontStyleRegular, UnitPixel);
    SolidBrush menuBrush(Color(255, 200, 200, 200));
    SolidBrush hoverBrush(Color(255, 255, 220, 100));
    Pen borderPen(Color(255, 150, 150, 150), 2);

    for (int i = 0; i < facilityCount; i++) {
        RectF btnRect(20, 80 + i * 70, 120, 50);

        // 按钮背景
        SolidBrush btnBgBrush(Color(200, 60, 60, 60));
        graphics.FillRectangle(&btnBgBrush, btnRect);
        graphics.DrawRectangle(&borderPen, btnRect);

        // 文字
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        graphics.DrawString(facilities[i], -1, &menuFont, btnRect, &format, &menuBrush);
    }

    // 右下角返回按钮
    RectF backBtn((REAL)(clientRect.right - 140), (REAL)(clientRect.bottom - 60), 120, 40);
    SolidBrush backBrush(Color(200, 100, 50, 50));
    graphics.FillRectangle(&backBrush, backBtn);
    graphics.DrawRectangle(&borderPen, backBtn);
    graphics.DrawString(L"返回大地图", -1, &menuFont, backBtn, &format, &menuBrush);
}

LRESULT CALLBACK CityPanelProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    // 如果窗口不可见，不处理消息
    if (!IsWindowVisible(hWnd)) {
        return DefWindowProc(hWnd, message, wParam, lParam);
    }

    switch (message) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            DrawCityPanel(hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int mouseX = LOWORD(lParam);
            int mouseY = HIWORD(lParam);

            RECT clientRect;
            GetClientRect(hWnd, &clientRect);

            // 检测返回按钮
            if (mouseX >= clientRect.right - 140 && mouseX <= clientRect.right - 20 &&
                mouseY >= clientRect.bottom - 60 && mouseY <= clientRect.bottom - 20) {
                ShowWindow(hWnd, SW_HIDE);
                ShowWindow(g_hMapWnd, SW_SHOW);
                SetFocus(g_hMapWnd);
                InvalidateRect(g_hMapWnd, NULL, FALSE);
                return 0;
            }

            // 检测设施按钮
            for (int i = 0; i < 5; i++) {
                if (mouseX >= 20 && mouseX <= 140 &&
                    mouseY >= 80 + i * 70 && mouseY <= 130 + i * 70) {

                    ShowWindow(hWnd, SW_HIDE);

                    switch (i) {
                        case 0: // 市场
                            MessageBoxW(h_wnd, L"市场功能开发中...", L"提示", MB_OK);
                            break;
                        case 1: // 农场
                            MessageBoxW(h_wnd, L"农场功能开发中...", L"提示", MB_OK);
                            break;
                        case 2: // 兵营
                            Maibing();
                            break;
                        case 3: // 练武场
                            TournamentDialog();
                            break;
                        case 4: // 酒馆
                            BlackjackDialog();
                            break;
                    }

                    ShowWindow(hWnd, SW_SHOW);
                    SetFocus(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            // 吞掉鼠标移动消息，防止传递到父窗口
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == VK_ESCAPE) {
                ShowWindow(hWnd, SW_HIDE);
                ShowWindow(g_hMapWnd, SW_SHOW);
                SetFocus(g_hMapWnd);
                InvalidateRect(g_hMapWnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }

        case WM_CLOSE: {
            ShowWindow(hWnd, SW_HIDE);
            ShowWindow(g_hMapWnd, SW_SHOW);
            SetFocus(g_hMapWnd);
            InvalidateRect(g_hMapWnd, NULL, FALSE);
            return 0;
        }
    }

    return DefWindowProc(hWnd, message, wParam, lParam);
}

void EnterCityDialog(int cityId) {
    g_currentCityId = cityId;

    if (!g_hCityWnd) {
        // 注册城市窗口类
        WNDCLASSEX wcex = {0};
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_HREDRAW | CS_VREDRAW;
        wcex.lpfnWndProc = CityPanelProc;
        wcex.hInstance = h_dll_ins;
        wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
        wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wcex.lpszClassName = L"CityCaoPanelWndClass";
        RegisterClassEx(&wcex);

        // 创建嵌入式子窗口
        RECT gameRect;
        GetClientRect(h_wnd, &gameRect);
        g_hCityWnd = CreateWindowEx(
            0,
            L"CityCaoPanelWndClass",
            L"",
            WS_CHILD | WS_VISIBLE,
            0, 0, gameRect.right, gameRect.bottom,
            h_wnd,
            NULL,
            h_dll_ins,
            NULL
        );
    }

    ShowWindow(g_hCityWnd, SW_SHOW);
    SetFocus(g_hCityWnd);
    InvalidateRect(g_hCityWnd, NULL, FALSE);
}

void WorldMapDialog() {
    // 初始化 GDI+
    static ULONG_PTR gdiplusToken = 0;
    if (gdiplusToken == 0) {
        GdiplusStartupInput gdiplusStartupInput;
        GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);
    }

    if (!g_hMapWnd) {
        // 注册窗口类
        WNDCLASSEX wcex = {0};
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_HREDRAW | CS_VREDRAW;
        wcex.lpfnWndProc = WorldMapProc;
        wcex.hInstance = h_dll_ins;
        wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
        wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wcex.lpszClassName = L"WorldCaoMapWndClass";
        RegisterClassEx(&wcex);

        // 创建嵌入式子窗口（铺满游戏客户区）
        RECT gameRect;
        GetClientRect(h_wnd, &gameRect);
        g_hMapWnd = CreateWindowEx(
            0,
            L"WorldCaoMapWndClass",
            L"",
            WS_CHILD | WS_VISIBLE,
            0, 0, gameRect.right, gameRect.bottom,
            h_wnd,
            NULL,
            h_dll_ins,
            NULL
        );

        // 居中地图
        g_mapOffset.x = (gameRect.right - 1228) / 2;
        g_mapOffset.y = (gameRect.bottom - 819) / 2;
    }

    ShowWindow(g_hMapWnd, SW_SHOW);
    SetFocus(g_hMapWnd);
    InvalidateRect(g_hMapWnd, NULL, FALSE);
}
