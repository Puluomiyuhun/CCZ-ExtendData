// relation.cpp — 角色关系网可视化(嵌入式子窗口)
// 以网状图形式展示角色之间的关系(好感/敌对/血缘/主从等)。
// 点击角色节点可切换为以该角色为中心的关系视图。
// 关系数据从 "ExtendData\\relation.txt" 配置文件读取。
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"
#include "relation.h"
#include <gdiplus.h>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <vector>
#include <string>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "msimg32.lib")

using namespace Gdiplus;

// ---- 关系类型 ----
enum RelationType {
    REL_ALLY    = 0,  // 盟友/好友
    REL_RIVAL   = 1,  // 宿敌/敌对
    REL_FAMILY  = 2,  // 血缘/亲族
    REL_LORD    = 3,  // 主从(主公→臣下)
    REL_LOVER   = 4,  // 恋人/夫妻
    REL_MASTER  = 5,  // 师徒(师→徒)
    REL_COUNT
};

static const wchar_t* RelationName[] = {
    L"盟友", L"宿敌", L"亲族", L"主从", L"恋人", L"师徒"
};

// 关系线颜色
static const COLORREF RelationColor[] = {
    RGB(60, 160, 60),    // 盟友 绿
    RGB(200, 40, 40),    // 宿敌 红
    RGB(180, 120, 40),   // 亲族 橙
    RGB(60, 80, 180),    // 主从 蓝
    RGB(200, 60, 160),   // 恋人 粉
    RGB(100, 60, 180),   // 师徒 紫
};

// ---- 数据结构 ----
struct RelEdge {
    int from;       // DataID
    int to;         // DataID
    int type;       // RelationType
    int affinity;   // 好感度 -100 ~ 100
};

struct RelNode {
    int dataId;
    wchar_t name[16];
    Bitmap* portrait;
    float x, y;     // 布局坐标(像素)
    bool visible;   // 当前视图是否可见
};

static std::vector<RelEdge> g_edges;
static std::vector<RelNode> g_nodes;
static int g_focusId = -1;        // 当前聚焦角色DataID (-1=全部)
static int g_hoverId = -1;        // 鼠标悬停节点

// ---- 视图状态 ----
static float g_viewX = 0, g_viewY = 0;  // 视图偏移(平移)
static bool g_dragging = false;
static int g_dragStartX, g_dragStartY;
static float g_dragViewX, g_dragViewY;

static bool g_relRunning = false;
static HWND g_relHwnd = NULL;
static LONG g_relOldParentStyle = 0;
static ULONG_PTR g_relGdipToken = 0;
#define IDT_REL_REFRESH 9902

// ---- 字体 ----
static HFONT g_rfTitle = nullptr;
static HFONT g_rfText  = nullptr;
static HFONT g_rfSmall = nullptr;

static void EnsureRelFonts() {
    if (g_rfTitle) return;
    auto mk = [](int h, int weight, const wchar_t* face) {
        return CreateFontW(h, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    };
    g_rfTitle = mk(-14, FW_BOLD, L"黑体");
    g_rfText  = mk(-12, FW_NORMAL, L"宋体");
    g_rfSmall = mk(-11, FW_NORMAL, L"宋体");
}

static void FreeRelFonts() {
    if (g_rfTitle) { DeleteObject(g_rfTitle); g_rfTitle = nullptr; }
    if (g_rfText)  { DeleteObject(g_rfText);  g_rfText  = nullptr; }
    if (g_rfSmall) { DeleteObject(g_rfSmall); g_rfSmall = nullptr; }
}

// ---- 角色名读取 ----
static void ReadName(int dataId, wchar_t* out, int cap) {
    DWORD base = 0;
    if (!ReadProcessMemory(hpro, (LPVOID)0x4CEA00, &base, 4, 0) || base == 0) return;
    unsigned char raw[9] = {0};
    if (!ReadProcessMemory(hpro, (LPVOID)(base + (DWORD)dataId * 0x48 + 0x08), raw, 8, 0)) return;
    char gbk[9]; int g = 0;
    for (int i = 0; i < 8 && raw[i]; i++) {
        if (raw[i] >= '0' && raw[i] <= '9') continue;
        gbk[g++] = (char)raw[i];
    }
    gbk[g] = 0;
    if (g == 0) return;
    MultiByteToWideChar(936, 0, gbk, -1, out, cap);
}

// ---- 头像加载 ----
static Bitmap* LoadFace(int dataId) {
    WORD face_id = 0;
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_FACE_TABLE + dataId * 2), &face_id, 2, 0);
    if (face_id != 0) face_id += 7;
    char file_name[30] = "E5\\Face.e5";
    return LoadMyImage(file_name, face_id, true);
}

// ---- 从配置文件加载关系数据 ----
// 格式: 每行 "from_id, to_id, type, affinity"
// 例: "0, 1, 0, 80" 表示 角色0和角色1是盟友, 好感度80
static void LoadRelationData() {
    g_edges.clear();
    g_nodes.clear();

    char filepath[256];
    strcpy_s(filepath, path);
    strcat_s(filepath, "ExtendData\\relation.txt");

    std::ifstream fin(filepath);
    if (!fin.is_open()) {
        // 如果文件不存在, 生成一些演示数据
        // 姜维传常见角色: 0=姜维, 1=诸葛亮, 2=赵云, 3=关兴, 4=张苞, 5=魏延, 6=马岱
        RelEdge demo[] = {
            {0, 1, REL_MASTER, 95},   // 姜维←诸葛亮(师徒)
            {0, 2, REL_ALLY, 80},     // 姜维-赵云(盟友)
            {0, 3, REL_ALLY, 70},     // 姜维-关兴
            {0, 4, REL_ALLY, 65},     // 姜维-张苞
            {1, 2, REL_LORD, 90},     // 诸葛亮→赵云(主从)
            {1, 5, REL_RIVAL, -30},   // 诸葛亮-魏延(敌对)
            {3, 4, REL_FAMILY, 85},   // 关兴-张苞(亲族/义兄弟)
            {2, 6, REL_ALLY, 60},     // 赵云-马岱
            {5, 6, REL_ALLY, 50},     // 魏延-马岱
            {0, 5, REL_RIVAL, -20},   // 姜维-魏延
        };
        for (auto& e : demo) g_edges.push_back(e);
    } else {
        char line[128];
        while (fin.getline(line, sizeof(line))) {
            if (line[0] == '#' || line[0] == '\0' || line[0] == '/') continue;
            int from, to, type, aff;
            if (sscanf(line, "%d,%d,%d,%d", &from, &to, &type, &aff) == 4 ||
                sscanf(line, "%d, %d, %d, %d", &from, &to, &type, &aff) == 4) {
                if (type < 0 || type >= REL_COUNT) type = 0;
                if (aff < -100) aff = -100;
                if (aff > 100) aff = 100;
                g_edges.push_back({from, to, type, aff});
            }
        }
        fin.close();
    }

    // 收集所有出现的节点
    auto findNode = [](int id) -> int {
        for (int i = 0; i < (int)g_nodes.size(); i++)
            if (g_nodes[i].dataId == id) return i;
        return -1;
    };
    for (auto& e : g_edges) {
        if (findNode(e.from) < 0) {
            RelNode n = {};
            n.dataId = e.from;
            wcscpy_s(n.name, L"???");
            ReadName(e.from, n.name, 16);
            n.portrait = LoadFace(e.from);
            n.visible = true;
            g_nodes.push_back(n);
        }
        if (findNode(e.to) < 0) {
            RelNode n = {};
            n.dataId = e.to;
            wcscpy_s(n.name, L"???");
            ReadName(e.to, n.name, 16);
            n.portrait = LoadFace(e.to);
            n.visible = true;
            g_nodes.push_back(n);
        }
    }
}

// ---- 布局: 以聚焦角色为中心的环形布局 ----
static void DoLayout(int centerW, int centerH) {
    if (g_nodes.empty()) return;

    int focusIdx = -1;
    if (g_focusId >= 0) {
        for (int i = 0; i < (int)g_nodes.size(); i++) {
            if (g_nodes[i].dataId == g_focusId) { focusIdx = i; break; }
        }
    }

    // 确定可见节点
    if (focusIdx >= 0) {
        // 只显示与焦点角色直接相关的节点
        for (auto& n : g_nodes) n.visible = false;
        g_nodes[focusIdx].visible = true;
        for (auto& e : g_edges) {
            if (e.from == g_focusId || e.to == g_focusId) {
                for (auto& n : g_nodes) {
                    if (n.dataId == e.from || n.dataId == e.to)
                        n.visible = true;
                }
            }
        }
    } else {
        for (auto& n : g_nodes) n.visible = true;
    }

    // 收集可见节点索引
    std::vector<int> visible;
    for (int i = 0; i < (int)g_nodes.size(); i++)
        if (g_nodes[i].visible) visible.push_back(i);

    if (visible.empty()) return;

    float cx = (float)centerW / 2.0f;
    float cy = (float)centerH / 2.0f;

    if (focusIdx >= 0 && visible.size() > 1) {
        // 焦点角色在中心, 其余环绕
        g_nodes[focusIdx].x = cx;
        g_nodes[focusIdx].y = cy;

        float radius = min(centerW, centerH) * 0.32f;
        int ring = 0;
        for (int vi : visible) {
            if (vi == focusIdx) continue;
            float angle = (float)ring / (float)(visible.size() - 1) * 6.2832f - 1.5708f;
            g_nodes[vi].x = cx + radius * cosf(angle);
            g_nodes[vi].y = cy + radius * sinf(angle);
            ring++;
        }
    } else {
        // 全部环形分布
        float radius = min(centerW, centerH) * 0.30f;
        for (int i = 0; i < (int)visible.size(); i++) {
            float angle = (float)i / (float)visible.size() * 6.2832f - 1.5708f;
            g_nodes[visible[i]].x = cx + radius * cosf(angle);
            g_nodes[visible[i]].y = cy + radius * sinf(angle);
        }
    }
}

// ---- 命中测试: 点击坐标 → 节点索引 ----
static int HitTest(int mx, int my) {
    float fx = (float)mx - g_viewX;
    float fy = (float)my - g_viewY;
    for (int i = 0; i < (int)g_nodes.size(); i++) {
        if (!g_nodes[i].visible) continue;
        float dx = fx - g_nodes[i].x;
        float dy = fy - g_nodes[i].y;
        if (dx * dx + dy * dy < 28.0f * 28.0f) return i;
    }
    return -1;
}

// ---- 绘制 ----
static void OnRelPaint(HWND hWnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hWnd, &ps);
    RECT rcCli;
    GetClientRect(hWnd, &rcCli);
    int PW = rcCli.right, PH = rcCli.bottom;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, PW, PH);
    SelectObject(memDC, memBmp);

    EnsureRelFonts();
    SetBkMode(memDC, TRANSPARENT);

    // 背景: 浅灰蓝 + 网格暗纹
    HBRUSH bgBr = CreateSolidBrush(RGB(225, 230, 238));
    RECT rcAll = { 0, 0, PW, PH };
    FillRect(memDC, &rcAll, bgBr);
    DeleteObject(bgBr);

    // 网格点阵
    for (int gx = ((int)g_viewX % 40); gx < PW; gx += 40) {
        for (int gy = ((int)g_viewY % 40); gy < PH; gy += 40) {
            SetPixel(memDC, gx, gy, RGB(190, 195, 205));
        }
    }

    // 顶部标题栏
    HBRUSH titleBr = CreateSolidBrush(RGB(50, 65, 85));
    RECT rcTitle = { 0, 0, PW, 28 };
    FillRect(memDC, &rcTitle, titleBr);
    DeleteObject(titleBr);
    SetTextColor(memDC, RGB(255, 255, 255));
    SelectObject(memDC, g_rfTitle);
    wchar_t titleBuf[64];
    if (g_focusId >= 0) {
        // 查找焦点角色名字
        wchar_t focusName[16] = L"???";
        for (auto& n : g_nodes)
            if (n.dataId == g_focusId) { wcscpy_s(focusName, n.name); break; }
        wsprintfW(titleBuf, L"关系网 —— %s 的人际关系  (右键返回全局)", focusName);
    } else {
        wsprintfW(titleBuf, L"关系网 —— 全局视图  (点击角色查看其关系 | 拖拽平移 | 右键返回)");
    }
    RECT rcTT = { 10, 5, PW - 60, 25 };
    DrawTextW(memDC, titleBuf, -1, &rcTT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // "关闭"文字按钮
    SetTextColor(memDC, RGB(200, 200, 200));
    RECT rcClose = { PW - 50, 5, PW - 8, 25 };
    DrawTextW(memDC, L"[关闭]", -1, &rcClose, DT_RIGHT);

    // 偏移变换
    int ox = (int)g_viewX, oy = (int)g_viewY;

    // 绘制边(关系线)
    for (auto& e : g_edges) {
        int fi = -1, ti = -1;
        for (int i = 0; i < (int)g_nodes.size(); i++) {
            if (g_nodes[i].dataId == e.from) fi = i;
            if (g_nodes[i].dataId == e.to) ti = i;
        }
        if (fi < 0 || ti < 0) continue;
        if (!g_nodes[fi].visible || !g_nodes[ti].visible) continue;

        int x1 = (int)g_nodes[fi].x + ox, y1 = (int)g_nodes[fi].y + oy;
        int x2 = (int)g_nodes[ti].x + ox, y2 = (int)g_nodes[ti].y + oy;

        // 线宽根据好感度
        int penW = 1 + abs(e.affinity) / 40;
        COLORREF lineClr = RelationColor[e.type % REL_COUNT];
        int penStyle = (e.affinity < 0) ? PS_DASH : PS_SOLID;
        HPEN pen = CreatePen(penStyle, penW, lineClr);
        SelectObject(memDC, pen);
        MoveToEx(memDC, x1, y1, NULL);
        LineTo(memDC, x2, y2);
        DeleteObject(pen);

        // 边中点标签(关系名+好感度)
        int mx = (x1 + x2) / 2, my = (y1 + y2) / 2;
        wchar_t edgeLabel[32];
        wsprintfW(edgeLabel, L"%s %d", RelationName[e.type % REL_COUNT], e.affinity);
        SetTextColor(memDC, lineClr);
        SelectObject(memDC, g_rfSmall);
        RECT rcEdge = { mx - 40, my - 8, mx + 40, my + 8 };
        DrawTextW(memDC, edgeLabel, -1, &rcEdge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // 绘制节点
    for (int i = 0; i < (int)g_nodes.size(); i++) {
        if (!g_nodes[i].visible) continue;
        RelNode& n = g_nodes[i];
        int nx = (int)n.x + ox, ny = (int)n.y + oy;

        // 节点圆形背景
        int nodeR = 26;
        bool isFocus = (n.dataId == g_focusId);
        bool isHover = (i == g_hoverId);
        COLORREF nodeFill = isFocus ? RGB(255, 240, 180) : (isHover ? RGB(200, 220, 255) : RGB(240, 242, 248));
        COLORREF nodeBorder = isFocus ? RGB(180, 140, 30) : (isHover ? RGB(60, 100, 180) : RGB(100, 110, 130));
        HBRUSH nBr = CreateSolidBrush(nodeFill);
        HPEN nPen = CreatePen(PS_SOLID, isFocus ? 3 : 2, nodeBorder);
        SelectObject(memDC, nBr);
        SelectObject(memDC, nPen);
        Ellipse(memDC, nx - nodeR, ny - nodeR, nx + nodeR, ny + nodeR);
        DeleteObject(nBr);
        DeleteObject(nPen);

        // 头像(缩小到36x36, 居中)
        if (n.portrait) {
            Graphics g(memDC);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.DrawImage(n.portrait, nx - 18, ny - 18, 36, 36);
        } else {
            // 无头像时显示名字首字
            SetTextColor(memDC, RGB(60, 60, 60));
            SelectObject(memDC, g_rfTitle);
            RECT rcN = { nx - 12, ny - 8, nx + 12, ny + 8 };
            DrawTextW(memDC, n.name, 1, &rcN, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        // 名字标签(节点下方)
        SetTextColor(memDC, RGB(40, 40, 60));
        SelectObject(memDC, g_rfText);
        RECT rcName = { nx - 36, ny + nodeR + 2, nx + 36, ny + nodeR + 16 };
        DrawTextW(memDC, n.name, -1, &rcName, DT_CENTER);
    }

    // 底部图例
    HBRUSH legBr = CreateSolidBrush(RGB(50, 55, 65));
    RECT rcLeg = { 0, PH - 22, PW, PH };
    FillRect(memDC, &rcLeg, legBr);
    DeleteObject(legBr);
    SetTextColor(memDC, RGB(200, 200, 200));
    SelectObject(memDC, g_rfSmall);
    RECT rcLegT = { 10, PH - 20, PW - 10, PH - 2 };
    DrawTextW(memDC, L"图例: \u2500\u2500盟友(绿) ---宿敌(红) \u2500\u2500亲族(橙) \u2500\u2500主从(蓝) \u2500\u2500恋人(粉) \u2500\u2500师徒(紫) | 数字=好感度(-100~100)", -1, &rcLegT, DT_LEFT);

    BitBlt(hdc, 0, 0, PW, PH, memDC, 0, 0, SRCCOPY);
    DeleteObject(memBmp);
    DeleteDC(memDC);
    EndPaint(hWnd, &ps);
}

// ---- 窗口过程 ----
static LRESULT CALLBACK RelWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        RECT rc;
        GetClientRect(hWnd, &rc);
        DoLayout(rc.right, rc.bottom);
        return 0;
    }

    case WM_PAINT:
        OnRelPaint(hWnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (wParam == IDT_REL_REFRESH) {
            InvalidateRect(hWnd, NULL, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        int mx = LOWORD(lParam), my = HIWORD(lParam);
        // 检查"关闭"
        RECT rcCli;
        GetClientRect(hWnd, &rcCli);
        if (mx > rcCli.right - 55 && my < 28) {
            DestroyWindow(hWnd);
            return 0;
        }
        // 命中节点
        int hit = HitTest(mx, my);
        if (hit >= 0) {
            g_focusId = g_nodes[hit].dataId;
            DoLayout(rcCli.right, rcCli.bottom);
            g_viewX = 0; g_viewY = 0;
            InvalidateRect(hWnd, NULL, TRUE);
        } else {
            // 开始拖拽平移
            g_dragging = true;
            g_dragStartX = mx; g_dragStartY = my;
            g_dragViewX = g_viewX; g_dragViewY = g_viewY;
            SetCapture(hWnd);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        int mx = LOWORD(lParam), my = HIWORD(lParam);
        if (g_dragging) {
            g_viewX = g_dragViewX + (float)(mx - g_dragStartX);
            g_viewY = g_dragViewY + (float)(my - g_dragStartY);
            InvalidateRect(hWnd, NULL, FALSE);
        } else {
            int oldHover = g_hoverId;
            g_hoverId = HitTest(mx, my);
            if (g_hoverId != oldHover) {
                InvalidateRect(hWnd, NULL, FALSE);
                // 设置光标
                SetCursor(LoadCursor(NULL, g_hoverId >= 0 ? IDC_HAND : IDC_ARROW));
            }
        }
        return 0;
    }

    case WM_LBUTTONUP:
        if (g_dragging) {
            g_dragging = false;
            ReleaseCapture();
        }
        return 0;

    case WM_RBUTTONDOWN: {
        // 右键: 返回全局视图
        if (g_focusId >= 0) {
            g_focusId = -1;
            RECT rc;
            GetClientRect(hWnd, &rc);
            DoLayout(rc.right, rc.bottom);
            g_viewX = 0; g_viewY = 0;
            InvalidateRect(hWnd, NULL, TRUE);
        } else {
            // 全局视图下右键=关闭
            DestroyWindow(hWnd);
        }
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hWnd, IDT_REL_REFRESH);
        g_relRunning = false;
        return 0;

    case WM_CLOSE:
        DestroyWindow(hWnd);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// ---- 释放节点头像 ----
static void FreeNodes() {
    for (auto& n : g_nodes) {
        if (n.portrait) { delete n.portrait; n.portrait = nullptr; }
    }
    g_nodes.clear();
    g_edges.clear();
}

// ---- 外部入口 ----
void RelationDialog() {
    ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);

    GdiplusStartupInput gdipIn;
    GdiplusStartup(&g_relGdipToken, &gdipIn, NULL);

    EnsureRelFonts();

    // 加载关系数据
    LoadRelationData();
    g_focusId = -1;
    g_viewX = 0; g_viewY = 0;
    g_hoverId = -1;

    const wchar_t* cls = L"CCZ_RelationWindow";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = { 0 };
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = RelWndProc;
        wc.hInstance = h_dll_ins;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
        registered = true;
    }

    // 嵌入模式
    if (h_wnd) {
        RECT rcClient;
        GetClientRect((HWND)h_wnd, &rcClient);
        int cw = rcClient.right, ch = rcClient.bottom;

        g_relOldParentStyle = GetWindowLong((HWND)h_wnd, GWL_STYLE);
        SetWindowLong((HWND)h_wnd, GWL_STYLE, g_relOldParentStyle | WS_CLIPCHILDREN);

        DWORD childStyle = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN;
        g_relHwnd = CreateWindowExW(0, cls, NULL,
            childStyle, 0, 0, cw, ch, (HWND)h_wnd, NULL, h_dll_ins, NULL);

        if (g_relHwnd) {
            SetTimer(g_relHwnd, IDT_REL_REFRESH, 100, NULL);

            g_relRunning = true;
            MSG msg;
            while (g_relRunning && GetMessage(&msg, NULL, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

            SetWindowLong((HWND)h_wnd, GWL_STYLE, g_relOldParentStyle);
            InvalidateRect((HWND)h_wnd, NULL, TRUE);

            FreeNodes();
            FreeRelFonts();
            if (g_relGdipToken) { GdiplusShutdown(g_relGdipToken); g_relGdipToken = 0; }
            return;
        }
        // fallback
        SetWindowLong((HWND)h_wnd, GWL_STYLE, g_relOldParentStyle);
    }

    FreeNodes();
    FreeRelFonts();
    if (g_relGdipToken) { GdiplusShutdown(g_relGdipToken); g_relGdipToken = 0; }
}
