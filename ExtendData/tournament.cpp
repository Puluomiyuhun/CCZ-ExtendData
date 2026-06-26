// 单挑锦标赛 — 自绘嵌入式窗口实现。
// 选手: data 0~149 号中武力前 15 名 + 主角(0号), 共 16 人。
// 赛制: 4 组(每组 4 人)单循环(每组 6 场), 各组前 2 名晋级 8 强淘汰赛(QF/SF/决赛)。
// 主角参与的比赛玩家亲自操作(主角置于左方); 其余比赛弹窗选择 观战/模拟/暂不进行。
// 进入锦标赛时把游戏窗口放大以容纳更多内容(头像形式展示选手); 进入具体单挑或退出时
// 还原为 640×400。内容大于客户区时支持鼠标拖动平移浏览。本测试阶段冠军不发放奖励。
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "duel.h"
#include "tool.h"
#include "tournament.h"
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

// ================= 数据模型 =================
#define TP_COUNT   16        // 参赛人数
#define GROUP_N    4         // 组数
#define GROUP_SZ   4         // 每组人数
#define GMATCH_N   6         // 每组比赛数(单循环 C(4,2))
#define KO_N       7         // 淘汰赛场次: QF0-3, SF0-1, 决赛

struct TPlayer {
    int     dataId;
    wchar_t name[16];
    int     wu;
};

static TPlayer           g_tp[TP_COUNT];
static Gdiplus::Bitmap*  g_face[TP_COUNT];        // 选手头像(Face.e5), 缺失为 nullptr
static int     g_group[GROUP_N][GROUP_SZ];        // 各组成员的全局选手下标
static int     g_gWin[GROUP_N][GMATCH_N];         // 小组赛胜者全局下标, -1=未赛
static int     g_koA[KO_N], g_koB[KO_N];          // 淘汰赛两方全局下标, -1=未定
static int     g_koWin[KO_N];                     // 淘汰赛胜者全局下标, -1=未赛
static int     g_champion = -1;                   // 冠军全局下标
static int     g_tpSkills[TP_COUNT][2];           // 本届随机分配的绝招(7弹反/8必杀/9固守/10掠夺)
static int     g_tpNskill[TP_COUNT];              // 每位选手的绝招张数(1~2)

// 绝招短名(已不再用于显示, 保留兼容)
static const wchar_t* SkillShort(int a) {
    switch (a) { case 7: return L"弹"; case 8: return L"杀"; case 9: return L"守"; case 10: return L"掠"; }
    return L"";
}
// 绝招全名
static const wchar_t* SkillFull(int a) {
    switch (a) { case 7: return L"弹反"; case 8: return L"必杀"; case 9: return L"固守"; case 10: return L"掠夺"; }
    return L"";
}
// 绝招主题色(框底色)
static COLORREF SkillColor(int a) {
    switch (a) {
        case 7:  return RGB(60, 110, 200);   // 弹反-蓝
        case 8:  return RGB(200, 70, 70);    // 必杀-红
        case 9:  return RGB(60, 160, 95);    // 固守-绿
        case 10: return RGB(155, 95, 195);   // 掠夺-紫
    }
    return RGB(90, 90, 90);
}
// 画一个绝招彩色徽章, 返回其宽度(用于排列下一个)
static int DrawSkillBadge(HDC dc, int x, int y, int h, int skill) {
    const wchar_t* txt = SkillFull(skill);
    SIZE sz; GetTextExtentPoint32W(dc, txt, (int)wcslen(txt), &sz);
    int w = sz.cx + 16;
    RECT bx = { x, y, x + w, y + h };
    COLORREF c = SkillColor(skill);
    HBRUSH bg = CreateSolidBrush(c);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(GetRValue(c) + 40 > 255 ? 255 : GetRValue(c) + 40,
                                          GetGValue(c) + 40 > 255 ? 255 : GetGValue(c) + 40,
                                          GetBValue(c) + 40 > 255 ? 255 : GetBValue(c) + 40));
    HGDIOBJ ob = SelectObject(dc, bg), op = SelectObject(dc, pen);
    RoundRect(dc, bx.left, bx.top, bx.right, bx.bottom, 8, 8);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(bg); DeleteObject(pen);
    int oldBk = SetBkMode(dc, TRANSPARENT);
    COLORREF oldTc = SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, txt, -1, &bx, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextColor(dc, oldTc); SetBkMode(dc, oldBk);
    return w;
}

// 每组单循环对阵(组内下标对)
static const int GPAIR[GMATCH_N][2] = { {0,1},{0,2},{0,3},{1,2},{1,3},{2,3} };

// ================= 布局(内容坐标, 不含平移) =================
#define TOP_MARGIN 50        // 内容顶部留白(标题固定占 0..44)
#define CONTENT_W  1800
#define CONTENT_H  1030
static RECT g_gmRect[GROUP_N][GMATCH_N];   // 小组赛每场点击区
static RECT g_panelRect[GROUP_N];          // 小组面板区
static RECT g_koRect[KO_N];                // 淘汰赛每场点击区

static int  g_panX = 0, g_panY = 0;        // 平移量(<=0)
static bool g_dragging = false, g_moved = false;
static int  g_dragX0, g_dragY0, g_panX0, g_panY0;

static HWND g_hwndT = NULL;
static bool g_runT = false;
static ULONG_PTR g_gdipTok = 0;
static HFONT g_fT = NULL, g_fTB = NULL, g_fTS = NULL;

#define IDT_T_REFRESH 9921

// ================= 头像 =================
static Gdiplus::Bitmap* LoadFaceBmp(int dataId) {
    WORD face_id = 0;
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_FACE_TABLE + dataId * 2), &face_id, 2, 0);
    if (face_id != 0) face_id += 7;
    char fn[30] = "E5\\Face.e5";
    return LoadMyImage(fn, face_id, true);
}

// ================= 选手匹配 =================
// 扫描 1~149 号取武力前 15, 再加入主角(0号), 共 16; 按武力蛇形分组。
// 返回 false 表示有效角色不足 16(通常因存档未加载)。
static bool BuildPlayers() {
    struct Cand { int dataId, wu; };
    static Cand cand[150];
    int n = 0;
    for (int id = 1; id <= 149; ++id) {
        wchar_t nm[16]; int wu = 0;
        if (DuelReadGeneral(id, nm, 16, &wu)) { cand[n].dataId = id; cand[n].wu = wu; ++n; }
    }
    wchar_t heroName[16]; int heroWu = 0;
    if (!DuelReadGeneral(0, heroName, 16, &heroWu)) return false;
    if (n < TP_COUNT - 1) return false;

    for (int i = 0; i < n - 1; ++i)
        for (int j = 0; j < n - 1 - i; ++j)
            if (cand[j].wu < cand[j + 1].wu) { Cand t = cand[j]; cand[j] = cand[j + 1]; cand[j + 1] = t; }

    int picked[TP_COUNT];
    for (int i = 0; i < TP_COUNT - 1; ++i) picked[i] = cand[i].dataId;
    picked[TP_COUNT - 1] = 0;   // 主角

    // 本届随机绝招分配: 清空上届覆盖, 重新播种
    srand((unsigned)GetTickCount());
    DuelClearSkillOverrides();

    for (int i = 0; i < TP_COUNT; ++i) {
        int wu = 0; g_tp[i].name[0] = 0;
        DuelReadGeneral(picked[i], g_tp[i].name, 16, &wu);
        g_tp[i].dataId = picked[i];
        g_tp[i].wu = wu;
        g_face[i] = LoadFaceBmp(picked[i]);
        // 随机分配 1~2 个不重复绝招(7弹反/8必杀/9固守/10掠夺)
        int ns = 1 + rand() % 2;
        int s0 = 7 + rand() % 4;
        int s1 = s0;
        if (ns == 2) { do { s1 = 7 + rand() % 4; } while (s1 == s0); }
        g_tpNskill[i] = ns;
        g_tpSkills[i][0] = s0;
        g_tpSkills[i][1] = s1;
        DuelSetSkillOverride(g_tp[i].dataId, g_tpSkills[i], ns);
    }
    int seed[TP_COUNT];
    for (int i = 0; i < TP_COUNT; ++i) seed[i] = i;
    for (int i = 0; i < TP_COUNT - 1; ++i)
        for (int j = 0; j < TP_COUNT - 1 - i; ++j)
            if (g_tp[seed[j]].wu < g_tp[seed[j + 1]].wu) { int t = seed[j]; seed[j] = seed[j + 1]; seed[j + 1] = t; }

    static const int SNAKE[TP_COUNT] = { 0,1,2,3, 3,2,1,0, 0,1,2,3, 3,2,1,0 };
    int gi[GROUP_N] = { 0,0,0,0 };
    for (int s = 0; s < TP_COUNT; ++s) { int g = SNAKE[s]; g_group[g][gi[g]++] = seed[s]; }
    return true;
}

static void FreeFaces() {
    for (int i = 0; i < TP_COUNT; ++i) {
        if (g_face[i]) { delete g_face[i]; g_face[i] = nullptr; }
    }
}

// ================= 布局计算 =================
static void Layout() {
    const int panelW = 460, panelH = 470, gapX = 18, gapY = 16;
    const int rowH = 64;   // 积分行高(含 60px 头像)
    for (int g = 0; g < GROUP_N; ++g) {
        int col = g & 1, row = g >> 1;
        int px = 14 + col * (panelW + gapX);
        int py = TOP_MARGIN + row * (panelH + gapY);
        g_panelRect[g] = { px, py, px + panelW, py + panelH };
        int mTop = py + 32 + GROUP_SZ * rowH + 10;   // 标题(32) + 4 行积分 + 间隔
        for (int m = 0; m < GMATCH_N; ++m) {
            int y = mTop + m * 27;
            g_gmRect[g][m] = { px + 12, y, px + panelW - 12, y + 25 };
        }
    }
    // 淘汰赛: 移到右侧, 三列(8强→4强→决赛)纵向展开
    int koX = 14 + 2 * panelW + gapX + 30;
    const int boxW = 250, boxH = 94, colGap = 26, qfGap = 26;
    int qfX = koX, sfX = koX + boxW + colGap, fX = sfX + boxW + colGap;
    int qfTop = TOP_MARGIN + 44;
    int qfY[4];
    for (int k = 0; k < 4; ++k) { qfY[k] = qfTop + k * (boxH + qfGap); g_koRect[k] = { qfX, qfY[k], qfX + boxW, qfY[k] + boxH }; }
    int sf0 = (qfY[0] + qfY[1]) / 2, sf1 = (qfY[2] + qfY[3]) / 2;
    g_koRect[4] = { sfX, sf0, sfX + boxW, sf0 + boxH };
    g_koRect[5] = { sfX, sf1, sfX + boxW, sf1 + boxH };
    int fy = (sf0 + sf1) / 2;
    g_koRect[6] = { fX, fy, fX + boxW, fy + boxH };
}

// ================= 赛程派生 =================
static int GroupMatchA(int g, int m) { return g_group[g][GPAIR[m][0]]; }
static int GroupMatchB(int g, int m) { return g_group[g][GPAIR[m][1]]; }

static bool GroupDone() {
    for (int g = 0; g < GROUP_N; ++g)
        for (int m = 0; m < GMATCH_N; ++m)
            if (g_gWin[g][m] < 0) return false;
    return true;
}

static void GroupStandings(int g, int outOrder[GROUP_SZ]) {
    int wins[GROUP_SZ] = { 0,0,0,0 };
    for (int i = 0; i < GROUP_SZ; ++i) {
        outOrder[i] = g_group[g][i];
        int gi = g_group[g][i];
        for (int m = 0; m < GMATCH_N; ++m) if (g_gWin[g][m] == gi) wins[i]++;
    }
    for (int i = 0; i < GROUP_SZ - 1; ++i) {
        int best = i;
        for (int j = i + 1; j < GROUP_SZ; ++j) {
            bool better = (wins[j] > wins[best]) ||
                (wins[j] == wins[best] && g_tp[outOrder[j]].wu > g_tp[outOrder[best]].wu);
            if (better) best = j;
        }
        if (best != i) {
            int to = outOrder[i]; outOrder[i] = outOrder[best]; outOrder[best] = to;
            int tw = wins[i]; wins[i] = wins[best]; wins[best] = tw;
        }
    }
}

static void RefreshBracket() {
    if (GroupDone()) {
        int ord[GROUP_N][GROUP_SZ];
        for (int g = 0; g < GROUP_N; ++g) GroupStandings(g, ord[g]);
        int A1 = ord[0][0], A2 = ord[0][1];
        int B1 = ord[1][0], B2 = ord[1][1];
        int C1 = ord[2][0], C2 = ord[2][1];
        int D1 = ord[3][0], D2 = ord[3][1];
        g_koA[0] = A1; g_koB[0] = B2;
        g_koA[1] = C1; g_koB[1] = D2;
        g_koA[2] = B1; g_koB[2] = A2;
        g_koA[3] = D1; g_koB[3] = C2;
    }
    if (g_koWin[0] >= 0 && g_koWin[1] >= 0) { g_koA[4] = g_koWin[0]; g_koB[4] = g_koWin[1]; }
    if (g_koWin[2] >= 0 && g_koWin[3] >= 0) { g_koA[5] = g_koWin[2]; g_koB[5] = g_koWin[3]; }
    if (g_koWin[4] >= 0 && g_koWin[5] >= 0) { g_koA[6] = g_koWin[4]; g_koB[6] = g_koWin[5]; }
    g_champion = g_koWin[6];
}

// ================= 进行一场比赛 =================
// 返回胜者全局下标, -1 表示用户取消(暂不进行)。
// 单挑会嵌入到 640×400 的游戏窗口里进行, 因此进入前隐藏锦标赛弹窗并临时启用游戏窗口,
// 结束后再恢复锦标赛弹窗(避免两窗口同父抢绘制导致的闪烁/点击失效)。
static int RunDuel(int laId, int raId, int mode) {
    ShowWindow(g_hwndT, SW_HIDE);
    if (h_wnd) { EnableWindow(h_wnd, TRUE); SetForegroundWindow(h_wnd); }
    int r = DuelPlay(laId, raId, mode);
    if (h_wnd) EnableWindow(h_wnd, FALSE);
    ShowWindow(g_hwndT, SW_SHOW);
    SetForegroundWindow(g_hwndT);
    SetFocus(g_hwndT);
    InvalidateRect(g_hwndT, NULL, TRUE);
    return r;
}

static int PlayMatch(int gia, int gib) {
    int da = g_tp[gia].dataId, db = g_tp[gib].dataId;
    bool heroA = (da == 0), heroB = (db == 0);
    int r;
    if (heroA || heroB) {
        int hero = heroA ? gia : gib;     // 主角置左方
        int foe = heroA ? gib : gia;
        MessageBoxW(g_hwndT, L"轮到你的比赛了, 准备上场!", L"锦标赛", MB_OK | MB_ICONINFORMATION);
        r = RunDuel(g_tp[hero].dataId, g_tp[foe].dataId, 0);
        return (r == 0) ? hero : foe;
    }
    int c = MessageBoxW(g_hwndT,
        L"这场比赛与你无关。\n\n是(Y) = 观战(全程动画)\n否(N) = 直接模拟结果\n取消 = 暂不进行",
        L"锦标赛", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (c == IDCANCEL) return -1;
    if (c == IDYES)  r = RunDuel(da, db, 1);
    else             r = DuelSimulate(da, db);   // 无界面模拟
    InvalidateRect(g_hwndT, NULL, TRUE);
    return (r == 0) ? gia : gib;
}

// 点击命中处理(content 坐标)
static void HandleClick(int cx, int cy) {
    if (!GroupDone()) {
        for (int g = 0; g < GROUP_N; ++g)
            for (int m = 0; m < GMATCH_N; ++m) {
                if (g_gWin[g][m] >= 0) continue;
                RECT& rc = g_gmRect[g][m];
                if (cx >= rc.left && cx < rc.right && cy >= rc.top && cy < rc.bottom) {
                    int w = PlayMatch(GroupMatchA(g, m), GroupMatchB(g, m));
                    if (w >= 0) { g_gWin[g][m] = w; RefreshBracket(); InvalidateRect(g_hwndT, NULL, TRUE); }
                    return;
                }
            }
        return;
    }
    for (int k = 0; k < KO_N; ++k) {
        if (g_koWin[k] >= 0 || g_koA[k] < 0 || g_koB[k] < 0) continue;
        RECT& rc = g_koRect[k];
        if (cx >= rc.left && cx < rc.right && cy >= rc.top && cy < rc.bottom) {
            int w = PlayMatch(g_koA[k], g_koB[k]);
            if (w >= 0) { g_koWin[k] = w; RefreshBracket(); InvalidateRect(g_hwndT, NULL, TRUE); }
            return;
        }
    }
}

// ================= 绘制 =================
// GDI 画框/文字; 头像由 GDI+ 叠加。avatar 槽背景在此先画。
static void DrawKoBox(HDC dc, const RECT& rc, int gia, int gib, int winIdx, bool clickable) {
    HBRUSH bg = CreateSolidBrush(clickable ? RGB(60, 72, 96) : RGB(40, 46, 60));
    FillRect(dc, &rc, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, clickable ? RGB(120, 170, 230) : RGB(70, 80, 100));
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen);

    // 头像槽背景(60×60)
    RECT fa = { rc.left + 8, rc.top + 8, rc.left + 68, rc.top + 68 };
    RECT fb = { rc.right - 68, rc.top + 8, rc.right - 8, rc.top + 68 };
    HBRUSH slot = CreateSolidBrush(RGB(20, 24, 32));
    FillRect(dc, &fa, slot); FillRect(dc, &fb, slot); DeleteObject(slot);

    SetBkMode(dc, TRANSPARENT);
    const wchar_t* na = (gia >= 0) ? g_tp[gia].name : L"?";
    const wchar_t* nb = (gib >= 0) ? g_tp[gib].name : L"?";
    SetTextColor(dc, (winIdx == gia && winIdx >= 0) ? RGB(255, 220, 120) : RGB(220, 235, 255));
    RECT ta = { rc.left + 72, rc.top + 8, (rc.left + rc.right) / 2 + 10, rc.top + 44 };
    DrawTextW(dc, na, -1, &ta, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_WORD_ELLIPSIS);
    SetTextColor(dc, (winIdx == gib && winIdx >= 0) ? RGB(255, 220, 120) : RGB(220, 235, 255));
    RECT tb = { (rc.left + rc.right) / 2 - 10, rc.top + 8, rc.right - 72, rc.top + 44 };
    DrawTextW(dc, nb, -1, &tb, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_WORD_ELLIPSIS);
    SetTextColor(dc, RGB(160, 170, 185));
    RECT vc = { rc.left + 72, rc.bottom - 32, rc.right - 72, rc.bottom - 6 };
    DrawTextW(dc, (winIdx >= 0) ? L"已结束" : (clickable ? L"VS (点击进行)" : L"VS"), -1, &vc,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void PaintAll(HDC dc, int cw, int ch) {
    RECT full = { 0,0,cw,ch };
    HBRUSH bgAll = CreateSolidBrush(RGB(24, 28, 38));
    FillRect(dc, &full, bgAll); DeleteObject(bgAll);

    int ox = g_panX, oy = g_panY;
    SetBkMode(dc, TRANSPARENT);

    // 标题(固定)
    SelectObject(dc, g_fTB);
    SetTextColor(dc, RGB(255, 230, 150));
    RECT ttl = { 0, 4, cw, 40 };
    if (g_champion >= 0) {
        wchar_t cb[64]; swprintf_s(cb, L"★ 冠军: %s ★   (拖动浏览, ESC 退出)", g_tp[g_champion].name);
        DrawTextW(dc, cb, -1, &ttl, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    } else {
        DrawTextW(dc, L"单挑锦标赛  —  点击比赛进行 / 拖动浏览 / ESC 退出", -1, &ttl,
            DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }

    HRGN clip = CreateRectRgn(0, 44, cw, ch);
    SelectClipRgn(dc, clip);

    int order[GROUP_N][GROUP_SZ];
    for (int g = 0; g < GROUP_N; ++g) GroupStandings(g, order[g]);

    // ---- 小组面板(GDI 框/文字, 头像槽) ----
    for (int g = 0; g < GROUP_N; ++g) {
        RECT pr = g_panelRect[g]; OffsetRect(&pr, ox, oy);
        HBRUSH pb = CreateSolidBrush(RGB(34, 40, 54));
        FillRect(dc, &pr, pb); DeleteObject(pb);
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(80, 92, 120));
        HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, pr.left, pr.top, pr.right, pr.bottom);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen);

        SelectObject(dc, g_fTB);
        SetTextColor(dc, RGB(150, 200, 255));
        wchar_t gt[16]; swprintf_s(gt, L"%c 组", L'A' + g);
        RECT gtr = { pr.left + 14, pr.top + 5, pr.right - 10, pr.top + 30 };
        DrawTextW(dc, gt, -1, &gtr, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

        SelectObject(dc, g_fT);
        for (int i = 0; i < GROUP_SZ; ++i) {
            int gi = order[g][i], wins = 0;
            for (int m = 0; m < GMATCH_N; ++m) if (g_gWin[g][m] == gi) wins++;
            int ry = pr.top + 32 + i * 64;
            // 头像槽(60×60)
            RECT fr = { pr.left + 14, ry + 2, pr.left + 74, ry + 62 };
            HBRUSH slot = CreateSolidBrush(RGB(20, 24, 32));
            FillRect(dc, &fr, slot); DeleteObject(slot);
            bool adv = GroupDone() && i < 2;
            SetTextColor(dc, adv ? RGB(160, 255, 170) : RGB(215, 220, 230));
            wchar_t rb[48];
            swprintf_s(rb, L"%d. %s", i + 1, g_tp[gi].name);
            RECT nr = { pr.left + 86, ry + 2, pr.right - 10, ry + 34 };
            DrawTextW(dc, rb, -1, &nr, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            SetTextColor(dc, RGB(170, 178, 195));
            wchar_t sb[24]; swprintf_s(sb, L"武%d 胜%d", g_tp[gi].wu, wins);
            RECT sr = { pr.left + 86, ry + 32, pr.right - 10, ry + 62 };
            DrawTextW(dc, sb, -1, &sr, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            // 绝招彩色徽章(紧跟在武/胜文字右侧)
            SIZE stsz; GetTextExtentPoint32W(dc, sb, (int)wcslen(sb), &stsz);
            int bx = pr.left + 86 + stsz.cx + 12;
            int by = ry + 34;
            for (int k = 0; k < g_tpNskill[gi]; ++k) {
                bx += DrawSkillBadge(dc, bx, by, 26, g_tpSkills[gi][k]) + 6;
            }
        }

        SelectObject(dc, g_fT);
        for (int m = 0; m < GMATCH_N; ++m) {
            RECT rc = g_gmRect[g][m]; OffsetRect(&rc, ox, oy);
            bool clickable = (g_gWin[g][m] < 0);
            HBRUSH mb = CreateSolidBrush(clickable ? RGB(50, 60, 80) : RGB(38, 44, 58));
            FillRect(dc, &rc, mb); DeleteObject(mb);
            int a = GroupMatchA(g, m), b = GroupMatchB(g, m), w = g_gWin[g][m];
            RECT tr = rc; tr.left += 8;
            if (w >= 0) {
                // 比赛已结束: 胜者名字绿色高亮, 负者灰色
                const wchar_t* na = g_tp[a].name;
                const wchar_t* nb = g_tp[b].name;
                SetTextColor(dc, (w == a) ? RGB(120, 240, 140) : RGB(150, 160, 175));
                RECT ra = tr;
                DrawTextW(dc, na, -1, &ra, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_CALCRECT);
                int aw = ra.right - ra.left;
                ra = tr; ra.right = tr.left + aw;
                DrawTextW(dc, na, -1, &ra, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SetTextColor(dc, RGB(150, 160, 175));
                RECT rv = tr; rv.left = tr.left + aw;
                DrawTextW(dc, L"  vs  ", -1, &rv, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_CALCRECT);
                int vw = rv.right - rv.left;
                rv = tr; rv.left = tr.left + aw; rv.right = tr.left + aw + vw;
                DrawTextW(dc, L"  vs  ", -1, &rv, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SetTextColor(dc, (w == b) ? RGB(120, 240, 140) : RGB(150, 160, 175));
                RECT rb = tr; rb.left = tr.left + aw + vw;
                DrawTextW(dc, nb, -1, &rb, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                // 右侧标注胜者
                wchar_t wb[24]; swprintf_s(wb, L"胜:%s", g_tp[w].name);
                SetTextColor(dc, RGB(120, 240, 140));
                RECT wr = rc; wr.right -= 8;
                DrawTextW(dc, wb, -1, &wr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            } else {
                wchar_t buf[48];
                swprintf_s(buf, L"%s  vs  %s", g_tp[a].name, g_tp[b].name);
                SetTextColor(dc, clickable ? RGB(205, 220, 240) : RGB(150, 160, 175));
                DrawTextW(dc, buf, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    // ---- 淘汰赛(右侧) ----
    SelectObject(dc, g_fTB);
    SetTextColor(dc, RGB(150, 200, 255));
    {
        RECT kr = { g_koRect[0].left + ox, g_koRect[0].top - 30 + oy, g_koRect[0].right + 200 + ox, g_koRect[0].top - 6 + oy };
        DrawTextW(dc, L"淘汰赛 (8强 → 4强 → 决赛)", -1, &kr, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    }
    SelectObject(dc, g_fT);
    for (int k = 0; k < KO_N; ++k) {
        RECT rc = g_koRect[k]; OffsetRect(&rc, ox, oy);
        bool ready = (g_koA[k] >= 0 && g_koB[k] >= 0 && g_koWin[k] < 0);
        DrawKoBox(dc, rc, g_koA[k], g_koB[k], g_koWin[k], ready);
    }

    SelectClipRgn(dc, NULL);
    DeleteObject(clip);

    // ---- 头像叠加(GDI+) ----
    {
        Gdiplus::Graphics gfx(dc);
        gfx.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        gfx.SetClip(Gdiplus::Rect(0, 44, cw, ch - 44));
        // 小组积分头像
        for (int g = 0; g < GROUP_N; ++g) {
            RECT pr = g_panelRect[g];
            for (int i = 0; i < GROUP_SZ; ++i) {
                int gi = order[g][i];
                if (!g_face[gi]) continue;
                int ry = pr.top + 32 + i * 64 + oy;
                gfx.DrawImage(g_face[gi], pr.left + 14 + ox, ry + 2, 60, 60);
            }
        }
        // 淘汰赛框头像
        for (int k = 0; k < KO_N; ++k) {
            RECT rc = g_koRect[k]; OffsetRect(&rc, ox, oy);
            if (g_koA[k] >= 0 && g_face[g_koA[k]])
                gfx.DrawImage(g_face[g_koA[k]], rc.left + 8, rc.top + 8, 60, 60);
            if (g_koB[k] >= 0 && g_face[g_koB[k]])
                gfx.DrawImage(g_face[g_koB[k]], rc.right - 68, rc.top + 8, 60, 60);
        }
    }
}

// ================= 平移钳制 =================
static void ClampPan(int cw, int ch) {
    int minX = (cw < CONTENT_W) ? (cw - CONTENT_W) : 0;
    int minY = (ch < CONTENT_H) ? (ch - CONTENT_H) : 0;
    if (g_panX > 0) g_panX = 0; if (g_panX < minX) g_panX = minX;
    if (g_panY > 0) g_panY = 0; if (g_panY < minY) g_panY = minY;
}

// ================= 窗口过程 =================
static LRESULT CALLBACK TWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(hWnd, &ps);
            RECT rc; GetClientRect(hWnd, &rc);
            int cw = rc.right, ch = rc.bottom;
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
            HGDIOBJ ob = SelectObject(mem, bmp);
            PaintAll(mem, cw, ch);
            BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
            SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            g_dragging = true; g_moved = false;
            g_dragX0 = (short)LOWORD(lParam); g_dragY0 = (short)HIWORD(lParam);
            g_panX0 = g_panX; g_panY0 = g_panY;
            SetCapture(hWnd);
            return 0;
        case WM_MOUSEMOVE:
            if (g_dragging) {
                int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
                int dx = x - g_dragX0, dy = y - g_dragY0;
                if (!g_moved && (abs(dx) > 4 || abs(dy) > 4)) g_moved = true;
                if (g_moved) {
                    RECT rc; GetClientRect(hWnd, &rc);
                    g_panX = g_panX0 + dx; g_panY = g_panY0 + dy;
                    ClampPan(rc.right, rc.bottom);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
            }
            return 0;
        case WM_LBUTTONUP:
            if (g_dragging) {
                g_dragging = false; ReleaseCapture();
                if (!g_moved) {
                    int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
                    HandleClick(x - g_panX, y - g_panY);
                }
            }
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) { g_runT = false; DestroyWindow(hWnd); }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_DESTROY:
            g_runT = false;
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// ================= 入口 =================
void TournamentDialog() {
    ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);

    Gdiplus::GdiplusStartupInput gi;
    Gdiplus::GdiplusStartup(&g_gdipTok, &gi, NULL);

    for (int i = 0; i < TP_COUNT; ++i) g_face[i] = nullptr;
    if (!BuildPlayers()) {
        FreeFaces();
        if (g_gdipTok) { Gdiplus::GdiplusShutdown(g_gdipTok); g_gdipTok = 0; }
        MessageBoxW(h_wnd, L"参赛选手不足(请先读取存档进入游戏)。", L"锦标赛", MB_OK | MB_ICONWARNING);
        return;
    }

    for (int g = 0; g < GROUP_N; ++g)
        for (int m = 0; m < GMATCH_N; ++m) g_gWin[g][m] = -1;
    for (int k = 0; k < KO_N; ++k) { g_koA[k] = g_koB[k] = g_koWin[k] = -1; }
    g_champion = -1;
    g_panX = g_panY = 0;
    Layout();

    g_fT  = CreateFontW(26, 0, 0, 0, FW_NORMAL, 0, 0, 0, GB2312_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"微软雅黑");
    g_fTB = CreateFontW(30, 0, 0, 0, FW_BOLD,   0, 0, 0, GB2312_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"微软雅黑");
    g_fTS = CreateFontW(22, 0, 0, 0, FW_NORMAL, 0, 0, 0, GB2312_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"微软雅黑");

    // 弹窗客户区: 尽量容纳全部内容, 受屏幕大小钳制(超出部分靠拖动浏览)
    int scrW = GetSystemMetrics(SM_CXSCREEN), scrH = GetSystemMetrics(SM_CYSCREEN);
    int cw = CONTENT_W;       if (cw > scrW - 60)  cw = scrW - 60;
    int ch = CONTENT_H + 4;   if (ch > scrH - 90)  ch = scrH - 90;

    const wchar_t* cls = L"CCZ_TournamentWindow";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = { 0 };
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = TWndProc;
        wc.hInstance = h_dll_ins;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
        registered = true;
    }

    // ---- 独立大号弹窗(不嵌入游戏窗口, 避免引擎固定 640×400 导致的缩放失败/闪烁) ----
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT wr = { 0, 0, cw, ch };
    AdjustWindowRect(&wr, style, FALSE);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    int px = (scrW - ww) / 2, py = (scrH - wh) / 2;
    if (px < 0) px = 0; if (py < 0) py = 0;

    HWND hWnd = CreateWindowExW(0, cls, L"单挑锦标赛", style, px, py, ww, wh, h_wnd, NULL, h_dll_ins, NULL);
    if (hWnd) {
        g_hwndT = hWnd;
        // 沿用游戏主窗口左上角图标
        if (h_wnd) {
            HICON hIcoSm = (HICON)SendMessageW(h_wnd, WM_GETICON, ICON_SMALL, 0);
            if (!hIcoSm) hIcoSm = (HICON)GetClassLongPtrW(h_wnd, GCLP_HICONSM);
            HICON hIcoBg = (HICON)SendMessageW(h_wnd, WM_GETICON, ICON_BIG, 0);
            if (!hIcoBg) hIcoBg = (HICON)GetClassLongPtrW(h_wnd, GCLP_HICON);
            if (!hIcoSm) hIcoSm = hIcoBg;
            if (!hIcoBg) hIcoBg = hIcoSm;
            if (hIcoSm) SendMessageW(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcoSm);
            if (hIcoBg) SendMessageW(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcoBg);
        }
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        SetForegroundWindow(hWnd);
        if (h_wnd) EnableWindow(h_wnd, FALSE);   // 锦标赛显示期间禁用游戏窗口(模态)
        g_runT = true;
        MSG m;
        while (g_runT && GetMessage(&m, NULL, 0, 0)) {
            if (!IsDialogMessage(hWnd, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
        }
        if (h_wnd) { EnableWindow(h_wnd, TRUE); SetForegroundWindow(h_wnd); }
    }

    g_hwndT = NULL;
    if (g_fT)  { DeleteObject(g_fT);  g_fT = NULL; }
    if (g_fTB) { DeleteObject(g_fTB); g_fTB = NULL; }
    if (g_fTS) { DeleteObject(g_fTS); g_fTS = NULL; }
    FreeFaces();
    DuelClearSkillOverrides();   // 锦标赛结束, 清除本届绝招覆盖(下次开赛重新随机)
    if (g_gdipTok) { Gdiplus::GdiplusShutdown(g_gdipTok); g_gdipTok = 0; }
}
