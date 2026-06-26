// blackjack.cpp — 21点(Blackjack)赌博小游戏
// 程序化创建的模态自绘窗口, 仿三国志曹操传UI风格。
// 支持1玩家+最多3个NPC庄家(可配置), 使用游戏内头像。
// 布局: 左侧玩家头像, 右侧NPC头像列表, 中央牌区, 底部按钮。
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"
#include "blackjack.h"
#include <gdiplus.h>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <cwchar>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "msimg32.lib")

using namespace Gdiplus;

// ---- 客户区尺寸 ----
static const int CW = 660;
static const int CH = 440;

// ---- 控件 ID ----
#define IDC_BJ_HIT      5001
#define IDC_BJ_STAND    5002
#define IDC_BJ_DOUBLE   5003
#define IDC_BJ_NEWGAME  5004
#define IDC_BJ_QUIT     5005
#define IDC_BJ_BET10    5006
#define IDC_BJ_BET50    5007
#define IDC_BJ_BET100   5008
#define IDC_BJ_DEAL     5009

// ---- 扑克牌定义 ----
struct Card {
    int suit;   // 0-3 (黑桃/红心/方块/梅花)
    int rank;   // 1-13 (A~K)
};

// ---- 参与者结构 ----
#define MAX_SEATS 4  // 1玩家 + 最多3NPC

struct Seat {
    int dataId;              // 角色DataID
    wchar_t name[16];       // 角色名
    Bitmap* portrait;        // 头像Bitmap(48x48)
    Card hand[12];           // 手牌
    int handCount;           // 手牌数
    bool busted;             // 是否爆牌
    bool standing;           // 是否停牌
    bool isDealer;           // 是否庄家(NPC)
    int result;              // 结算: 1=赢, -1=输, 0=平
};

// ---- 游戏状态 ----
enum GamePhase {
    PHASE_BETTING,
    PHASE_PLAYING,
    PHASE_DEALER_TURN,
    PHASE_RESULT
};

static Card g_deck[52];
static int g_deckPos = 0;

static Seat g_seats[MAX_SEATS];
static int g_seatCount = 0;       // 实际座位数(1+NPC数)
static GamePhase g_phase = PHASE_BETTING;
static int g_bet = 0;
static int g_money = 0;
static int g_totalWin = 0;
static const wchar_t* g_resultText = nullptr;
static bool g_bjRunning = false;
static bool g_embedded = false;       // 是否嵌入模式
static HWND g_bjHwnd = NULL;          // 子窗口句柄
static LONG g_oldParentStyle = 0;     // 父窗口原始样式
#define IDT_BJ_REFRESH 9901           // 定时器ID(用于嵌入模式刷新)

// ---- 字体 ----
static HFONT g_fTitle = nullptr;
static HFONT g_fCard  = nullptr;
static HFONT g_fText  = nullptr;
static HFONT g_fSmall = nullptr;
static HFONT g_fBig   = nullptr;

static ULONG_PTR g_gdipToken = 0;

// ---- 颜色(三国志UI风格) ----
static const COLORREF CLR_BG      = RGB(180, 195, 210);
static const COLORREF CLR_PANEL   = RGB(220, 228, 235);
static const COLORREF CLR_BORDER  = RGB(80, 100, 120);
static const COLORREF CLR_DARK    = RGB(40, 55, 70);
static const COLORREF CLR_GOLD    = RGB(180, 140, 30);
static const COLORREF CLR_RED     = RGB(180, 40, 40);
static const COLORREF CLR_WHITE   = RGB(255, 255, 255);
static const COLORREF CLR_CARD_BG = RGB(240, 235, 220);
static const COLORREF CLR_INFO_BG = RGB(50, 65, 85);
static const COLORREF CLR_WIN     = RGB(30, 140, 60);
static const COLORREF CLR_LOSE    = RGB(160, 40, 40);

// ---- NPC配置(DataID列表, 用来做庄家) ----
// 默认: 1=second主角, 2=第三人 等, 可按需调整
static int g_npcDataIds[3] = { 1, 2, 3 };
static int g_npcCount = 3;  // 默认3个NPC

// ---- 字体管理 ----
static void EnsureFonts() {
    if (g_fTitle) return;
    auto mk = [](int h, int weight, const wchar_t* face) {
        return CreateFontW(h, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    };
    g_fTitle = mk(-15, FW_BOLD, L"黑体");
    g_fCard  = mk(-14, FW_BOLD, L"Arial");
    g_fText  = mk(-13, FW_NORMAL, L"宋体");
    g_fSmall = mk(-11, FW_NORMAL, L"宋体");
    g_fBig   = mk(-20, FW_BOLD, L"黑体");
}

static void FreeFonts() {
    if (g_fTitle) { DeleteObject(g_fTitle); g_fTitle = nullptr; }
    if (g_fCard)  { DeleteObject(g_fCard);  g_fCard  = nullptr; }
    if (g_fText)  { DeleteObject(g_fText);  g_fText  = nullptr; }
    if (g_fSmall) { DeleteObject(g_fSmall); g_fSmall = nullptr; }
    if (g_fBig)   { DeleteObject(g_fBig);   g_fBig   = nullptr; }
}

// ---- 内存读写 ----
static int ReadGameMoney() {
    int money = 0;
    ReadProcessMemory(hpro, (LPCVOID)ADDR_MONEY, &money, 4, 0);
    return money;
}
static void WriteGameMoney(int money) {
    DWORD written = 0;
    WriteProcessMemory(hpro, (LPVOID)ADDR_MONEY, &money, 4, &written);
}

// ---- 角色名(GBK→宽字符) ----
static void ReadCharName(int dataId, wchar_t* out, int cap) {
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

// ---- 加载头像(使用已有LoadMyImage) ----
static Bitmap* LoadFaceImage(int dataId) {
    WORD face_id = 0;
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_FACE_TABLE + dataId * 2), &face_id, 2, 0);
    if (face_id != 0) face_id += 7;
    char file_name[30] = "E5\\Face.e5";
    return LoadMyImage(file_name, face_id, true);
}

// ---- 洗牌 ----
static void ShuffleDeck() {
    for (int i = 0; i < 52; i++) {
        g_deck[i].suit = i / 13;
        g_deck[i].rank = (i % 13) + 1;
    }
    for (int i = 51; i > 0; i--) {
        int j = rand() % (i + 1);
        Card tmp = g_deck[i];
        g_deck[i] = g_deck[j];
        g_deck[j] = tmp;
    }
    g_deckPos = 0;
}

static Card DealOne() {
    if (g_deckPos >= 52) ShuffleDeck();
    return g_deck[g_deckPos++];
}

// ---- 点数计算 ----
static int HandValue(Card* hand, int count) {
    int value = 0, aces = 0;
    for (int i = 0; i < count; i++) {
        int r = hand[i].rank;
        if (r == 1) { value += 11; aces++; }
        else if (r >= 10) value += 10;
        else value += r;
    }
    while (value > 21 && aces > 0) { value -= 10; aces--; }
    return value;
}

static bool IsBlackjack(Card* hand, int count) {
    return count == 2 && HandValue(hand, count) == 21;
}

// ---- NPC AI(所有NPC同时行动) ----
static void DealersPlay() {
    for (int i = 1; i < g_seatCount; i++) {
        Seat& s = g_seats[i];
        while (!s.busted && !s.standing) {
            int v = HandValue(s.hand, s.handCount);
            if (v >= 17) {
                s.standing = true;
            } else {
                s.hand[s.handCount++] = DealOne();
                if (HandValue(s.hand, s.handCount) > 21) {
                    s.busted = true;
                }
            }
        }
    }
}

// ---- 结算 ----
static void Settle(HWND hWnd) {
    // NPC行动
    DealersPlay();

    int pv = HandValue(g_seats[0].hand, g_seats[0].handCount);
    bool pBJ = IsBlackjack(g_seats[0].hand, g_seats[0].handCount);
    int totalWin = 0;

    // 与每个NPC比较
    for (int i = 1; i < g_seatCount; i++) {
        Seat& d = g_seats[i];
        int dv = HandValue(d.hand, d.handCount);
        bool dBJ = IsBlackjack(d.hand, d.handCount);

        if (g_seats[0].busted) {
            d.result = 1;  // 玩家爆,NPC赢
            totalWin -= g_bet;
        } else if (pBJ && !dBJ) {
            d.result = -1;
            totalWin += (int)(g_bet * 1.5);
        } else if (d.busted) {
            d.result = -1;
            totalWin += g_bet;
        } else if (pv > dv) {
            d.result = -1;
            totalWin += g_bet;
        } else if (pv < dv) {
            d.result = 1;
            totalWin -= g_bet;
        } else {
            d.result = 0;
        }
    }

    // 玩家总结果
    if (totalWin > 0) g_resultText = L"你赢了！";
    else if (totalWin < 0) g_resultText = L"你输了！";
    else g_resultText = L"平局！";
    if (pBJ && totalWin > 0) g_resultText = L"天牌21点！大获全胜！";
    if (g_seats[0].busted) g_resultText = L"爆牌！你输了！";

    g_seats[0].result = (totalWin > 0) ? 1 : (totalWin < 0) ? -1 : 0;
    g_totalWin += totalWin;
    g_money += totalWin;
    WriteGameMoney(g_money);

    g_phase = PHASE_RESULT;
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_HIT), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_STAND), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_DOUBLE), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_NEWGAME), SW_SHOW);
    InvalidateRect(hWnd, NULL, TRUE);
}

// ---- 花色/点数文字 ----
static const wchar_t* SuitSymbol(int suit) {
    static const wchar_t* syms[] = { L"\u2660", L"\u2665", L"\u2666", L"\u2663" };
    return (suit >= 0 && suit <= 3) ? syms[suit] : L"?";
}
static const wchar_t* RankText(int rank) {
    static const wchar_t* names[] = {
        L"?", L"A", L"2", L"3", L"4", L"5", L"6",
        L"7", L"8", L"9", L"10", L"J", L"Q", L"K"
    };
    return (rank >= 1 && rank <= 13) ? names[rank] : L"?";
}

// ---- 绘制辅助 ----
static void DrawPanel(HDC hdc, int x, int y, int w, int h, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 2, border);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, x, y, x + w, y + h, 8, 8);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

// ---- 绘制头像(使用GDI+绘制Bitmap) ----
static void DrawFace(HDC hdc, int x, int y, Bitmap* bmp, int size) {
    if (!bmp) {
        // 无头像时画占位框
        HBRUSH br = CreateSolidBrush(RGB(200, 200, 210));
        HPEN pen = CreatePen(PS_SOLID, 1, CLR_BORDER);
        SelectObject(hdc, br);
        SelectObject(hdc, pen);
        Rectangle(hdc, x, y, x + size, y + size);
        DeleteObject(br);
        DeleteObject(pen);
        return;
    }
    Graphics g(hdc);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.DrawImage(bmp, x, y, size, size);
    // 边框
    Pen borderPen(Color(200, 60, 80, 100), 2.0f);
    g.DrawRectangle(&borderPen, x, y, size, size);
}

// ---- 绘制扑克牌 ----
static void DrawCard(HDC hdc, int x, int y, int cw, int ch, Card* card, bool faceDown) {
    if (faceDown) {
        HBRUSH br = CreateSolidBrush(RGB(35, 55, 100));
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(160, 130, 40));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        RoundRect(hdc, x, y, x + cw, y + ch, 5, 5);
        HPEN pen2 = CreatePen(PS_SOLID, 1, RGB(100, 120, 170));
        SelectObject(hdc, pen2);
        RoundRect(hdc, x + 3, y + 3, x + cw - 3, y + ch - 3, 4, 4);
        // 菱格装饰
        HPEN pen3 = CreatePen(PS_SOLID, 1, RGB(55, 75, 130));
        SelectObject(hdc, pen3);
        int cx = x + cw / 2, cy = y + ch / 2;
        MoveToEx(hdc, cx, y + 5, NULL); LineTo(hdc, cx, y + ch - 5);
        MoveToEx(hdc, x + 5, cy, NULL); LineTo(hdc, x + cw - 5, cy);
        DeleteObject(br); DeleteObject(pen); DeleteObject(pen2); DeleteObject(pen3);
        return;
    }
    HBRUSH br = CreateSolidBrush(RGB(255, 252, 240));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(100, 100, 100));
    SelectObject(hdc, br); SelectObject(hdc, pen);
    RoundRect(hdc, x, y, x + cw, y + ch, 5, 5);

    COLORREF suitClr = (card->suit == 1 || card->suit == 2)
        ? RGB(190, 30, 30) : RGB(20, 20, 20);
    SetTextColor(hdc, suitClr);
    SetBkMode(hdc, TRANSPARENT);

    SelectObject(hdc, g_fCard);
    RECT rc = { x + 3, y + 2, x + cw - 3, y + 18 };
    DrawTextW(hdc, RankText(card->rank), -1, &rc, DT_LEFT | DT_TOP);

    SelectObject(hdc, g_fBig);
    RECT rcC = { x, y + ch / 2 - 12, x + cw, y + ch / 2 + 12 };
    DrawTextW(hdc, SuitSymbol(card->suit), -1, &rcC, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, g_fSmall);
    RECT rcBR = { x + 3, y + ch - 16, x + cw - 3, y + ch - 2 };
    DrawTextW(hdc, RankText(card->rank), -1, &rcBR, DT_RIGHT | DT_BOTTOM);

    DeleteObject(br); DeleteObject(pen);
}

// ---- 绘制点数标签 ----
static void DrawPointLabel(HDC hdc, int cx, int y, int points, bool busted) {
    wchar_t buf[16];
    wsprintfW(buf, L"%d点", points);
    int tw = 38, th = 16;
    int lx = cx - tw / 2;
    HBRUSH br = CreateSolidBrush(busted ? RGB(160, 40, 40) : RGB(50, 70, 100));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(30, 40, 60));
    SelectObject(hdc, br); SelectObject(hdc, pen);
    RoundRect(hdc, lx, y, lx + tw, y + th, 4, 4);
    DeleteObject(br); DeleteObject(pen);
    SetTextColor(hdc, CLR_WHITE);
    SelectObject(hdc, g_fSmall);
    RECT rc = { lx, y + 1, lx + tw, y + th };
    DrawTextW(hdc, buf, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// ---- 绘制背景 ----
static void DrawBackground(HDC hdc, int PW, int PH) {
    HBRUSH bgBr = CreateSolidBrush(CLR_BG);
    RECT rcAll = { 0, 0, PW, PH };
    FillRect(hdc, &rcAll, bgBr);
    DeleteObject(bgBr);
    // 菱格暗纹
    HPEN linePen = CreatePen(PS_SOLID, 1, RGB(168, 183, 198));
    SelectObject(hdc, linePen);
    for (int i = -PH; i < PW + PH; i += 28) {
        MoveToEx(hdc, i, 0, NULL); LineTo(hdc, i + PH, PH);
        MoveToEx(hdc, i + PH, 0, NULL); LineTo(hdc, i, PH);
    }
    DeleteObject(linePen);
}

// ---- 主绘制 ----
static void OnPaint(HWND hWnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hWnd, &ps);

    // 取实际客户区尺寸
    RECT rcCli;
    GetClientRect(hWnd, &rcCli);
    int PW = rcCli.right, PH = rcCli.bottom;  // Paint Width/Height

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, PW, PH);
    SelectObject(memDC, memBmp);

    EnsureFonts();
    SetBkMode(memDC, TRANSPARENT);

    // 1. 背景
    DrawBackground(memDC, PW, PH);

    // 2. 顶部信息栏
    DrawPanel(memDC, 8, 5, PW - 16, 26, CLR_INFO_BG, RGB(30, 40, 55));
    SetTextColor(memDC, CLR_WHITE);
    SelectObject(memDC, g_fText);
    wchar_t infoText[128];
    wsprintfW(infoText, L"金钱: %d      赌注: %d (x%d人)      盈亏: %s%d",
        g_money, g_bet, g_seatCount - 1, g_totalWin >= 0 ? L"+" : L"", g_totalWin);
    RECT rcInfo = { 20, 8, PW - 20, 28 };
    DrawTextW(memDC, infoText, -1, &rcInfo, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // 3. 左侧: 玩家头像+名字
    int faceSize = 56;
    int leftX = 12, faceY = 42;
    DrawFace(memDC, leftX, faceY, g_seats[0].portrait, faceSize);
    SetTextColor(memDC, CLR_DARK);
    SelectObject(memDC, g_fSmall);
    RECT rcPN = { leftX - 4, faceY + faceSize + 2, leftX + faceSize + 4, faceY + faceSize + 16 };
    DrawTextW(memDC, g_seats[0].name, -1, &rcPN, DT_CENTER);
    // 玩家标记
    if (g_phase == PHASE_RESULT) {
        const wchar_t* tag = g_seats[0].result > 0 ? L"胜" : g_seats[0].result < 0 ? L"败" : L"平";
        COLORREF tagClr = g_seats[0].result > 0 ? CLR_WIN : g_seats[0].result < 0 ? CLR_LOSE : CLR_GOLD;
        SetTextColor(memDC, tagClr);
        SelectObject(memDC, g_fTitle);
        RECT rcTag = { leftX, faceY + faceSize + 16, leftX + faceSize, faceY + faceSize + 34 };
        DrawTextW(memDC, tag, -1, &rcTag, DT_CENTER);
    }

    // 4. 右侧: NPC头像列表(纵排)
    int rightX = PW - faceSize - 16;
    for (int i = 1; i < g_seatCount; i++) {
        int ny = faceY + (i - 1) * (faceSize + 28);
        DrawFace(memDC, rightX, ny, g_seats[i].portrait, faceSize);
        SetTextColor(memDC, CLR_DARK);
        SelectObject(memDC, g_fSmall);
        RECT rcNN = { rightX - 4, ny + faceSize + 2, rightX + faceSize + 4, ny + faceSize + 16 };
        DrawTextW(memDC, g_seats[i].name, -1, &rcNN, DT_CENTER);
        // NPC结果标记
        if (g_phase == PHASE_RESULT) {
            // NPC result是从NPC角度, 对玩家显示相反
            const wchar_t* ntag = g_seats[i].result > 0 ? L"胜" : g_seats[i].result < 0 ? L"败" : L"平";
            COLORREF nClr = g_seats[i].result > 0 ? CLR_LOSE : g_seats[i].result < 0 ? CLR_WIN : CLR_GOLD;
            SetTextColor(memDC, nClr);
            SelectObject(memDC, g_fSmall);
            RECT rcNT = { rightX, ny + faceSize + 16, rightX + faceSize, ny + faceSize + 28 };
            DrawTextW(memDC, ntag, -1, &rcNT, DT_CENTER);
        }
    }

    // 5. 中央牌桌
    int tableX = leftX + faceSize + 14;
    int tableY = 36;
    int tableW = rightX - tableX - 14;
    int tableH = 310;
    DrawPanel(memDC, tableX, tableY, tableW, tableH, CLR_CARD_BG, CLR_BORDER);

    // 标题
    SetTextColor(memDC, CLR_GOLD);
    SelectObject(memDC, g_fTitle);
    RECT rcTitle = { tableX, tableY + 3, tableX + tableW, tableY + 20 };
    DrawTextW(memDC, L"~ 二十一点 ~", -1, &rcTitle, DT_CENTER);

    if (g_phase == PHASE_BETTING) {
        SetTextColor(memDC, CLR_DARK);
        SelectObject(memDC, g_fText);
        RECT rcB1 = { tableX + 20, tableY + 100, tableX + tableW - 20, tableY + 120 };
        DrawTextW(memDC, L"请选择下注金额", -1, &rcB1, DT_CENTER);
        RECT rcB2 = { tableX + 20, tableY + 125, tableX + tableW - 20, tableY + 145 };
        DrawTextW(memDC, L"然后点击「发牌」开始", -1, &rcB2, DT_CENTER);
        if (g_bet > 0) {
            wchar_t betBuf[48];
            wsprintfW(betBuf, L"当前赌注: %d (共计 %d)", g_bet, g_bet * (g_seatCount - 1));
            SetTextColor(memDC, CLR_GOLD);
            SelectObject(memDC, g_fTitle);
            RECT rcCB = { tableX + 20, tableY + 165, tableX + tableW - 20, tableY + 185 };
            DrawTextW(memDC, betBuf, -1, &rcCB, DT_CENTER);
        }
    } else {
        // 牌区: 上半部NPC手牌, 下半部玩家手牌
        int cardW = 44, cardH = 62;
        int cardGap = 6;

        // --- NPC手牌区(可能多行, 每个NPC一行) ---
        int npcAreaY = tableY + 24;
        int npcRowH = cardH + 22;
        for (int n = 1; n < g_seatCount; n++) {
            Seat& s = g_seats[n];
            int rowY = npcAreaY + (n - 1) * npcRowH;
            // NPC名字小标签
            SetTextColor(memDC, CLR_DARK);
            SelectObject(memDC, g_fSmall);
            RECT rcNL = { tableX + 6, rowY, tableX + 80, rowY + 14 };
            DrawTextW(memDC, s.name, -1, &rcNL, DT_LEFT);

            // 牌
            int startX = tableX + (tableW - s.handCount * (cardW + cardGap)) / 2;
            for (int c = 0; c < s.handCount; c++) {
                bool hide = (g_phase == PHASE_PLAYING && c == 1);  // 游戏中第二张暗牌
                DrawCard(memDC, startX + c * (cardW + cardGap), rowY + 14, cardW, cardH, &s.hand[c], hide);
            }
            // 点数
            if (g_phase == PHASE_RESULT || g_phase == PHASE_DEALER_TURN) {
                int dv = HandValue(s.hand, s.handCount);
                DrawPointLabel(memDC, tableX + tableW / 2, rowY + 14 + cardH + 2, dv, s.busted);
            }
        }

        // --- 分隔线 ---
        int sepY = npcAreaY + (g_seatCount - 1) * npcRowH - 4;
        HPEN sepPen = CreatePen(PS_DOT, 1, CLR_BORDER);
        SelectObject(memDC, sepPen);
        MoveToEx(memDC, tableX + 15, sepY, NULL);
        LineTo(memDC, tableX + tableW - 15, sepY);
        DeleteObject(sepPen);

        // --- 玩家手牌 ---
        int pY = sepY + 6;
        SetTextColor(memDC, CLR_DARK);
        SelectObject(memDC, g_fSmall);
        RECT rcPL = { tableX + 6, pY, tableX + 80, pY + 14 };
        DrawTextW(memDC, g_seats[0].name, -1, &rcPL, DT_LEFT);

        int pStartX = tableX + (tableW - g_seats[0].handCount * (cardW + cardGap)) / 2;
        for (int c = 0; c < g_seats[0].handCount; c++) {
            DrawCard(memDC, pStartX + c * (cardW + cardGap), pY + 14, cardW, cardH, &g_seats[0].hand[c], false);
        }
        int pv = HandValue(g_seats[0].hand, g_seats[0].handCount);
        DrawPointLabel(memDC, tableX + tableW / 2, pY + 14 + cardH + 2, pv, g_seats[0].busted);

        // --- 结算文字 ---
        if (g_phase == PHASE_RESULT && g_resultText) {
            HBRUSH resBr = CreateSolidBrush(RGB(40, 40, 60));
            RECT rcResBg = { tableX + 20, sepY - 14, tableX + tableW - 20, sepY + 12 };
            FillRect(memDC, &rcResBg, resBr);
            DeleteObject(resBr);
            SetTextColor(memDC, RGB(255, 230, 100));
            SelectObject(memDC, g_fBig);
            RECT rcRes = { tableX + 20, sepY - 12, tableX + tableW - 20, sepY + 10 };
            DrawTextW(memDC, g_resultText, -1, &rcRes, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    // 6. 底部状态栏
    DrawPanel(memDC, 8, PH - 42, PW - 16, 36, RGB(240, 238, 230), CLR_BORDER);
    SetTextColor(memDC, CLR_DARK);
    SelectObject(memDC, g_fSmall);
    RECT rcHelp = { 20, PH - 36, PW - 20, PH - 12 };
    if (g_phase == PHASE_BETTING)
        DrawTextW(memDC, L"A=1或11  JQK=10  超21爆牌  天牌赔1.5倍  庄家17点停牌  每注对每个NPC独立结算", -1, &rcHelp, DT_CENTER);
    else if (g_phase == PHASE_PLAYING)
        DrawTextW(memDC, L"要牌=再抽一张    停牌=结束本轮    加倍=赌注翻倍且仅抽一张", -1, &rcHelp, DT_CENTER);
    else
        DrawTextW(memDC, L"点击「再来一局」继续, 或「离开」退出", -1, &rcHelp, DT_CENTER);

    BitBlt(hdc, 0, 0, PW, PH, memDC, 0, 0, SRCCOPY);
    DeleteObject(memBmp);
    DeleteDC(memDC);
    EndPaint(hWnd, &ps);
}

// ---- 开始新一局 ----
static void StartNewRound(HWND hWnd) {
    if (g_bet <= 0) return;
    if (g_bet > g_money) { g_bet = g_money; }
    if (g_bet <= 0) return;

    // 重置所有座位
    for (int i = 0; i < g_seatCount; i++) {
        g_seats[i].handCount = 0;
        g_seats[i].busted = false;
        g_seats[i].standing = false;
        g_seats[i].result = 0;
    }
    g_resultText = nullptr;

    if (g_deckPos > 36) ShuffleDeck();

    // 发初始牌: 每人2张
    for (int round = 0; round < 2; round++) {
        for (int i = 0; i < g_seatCount; i++) {
            g_seats[i].hand[g_seats[i].handCount++] = DealOne();
        }
    }

    g_phase = PHASE_PLAYING;

    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET10), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET50), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET100), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_DEAL), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_HIT), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_STAND), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_DOUBLE), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_NEWGAME), SW_HIDE);

    // 天牌直接结算
    if (IsBlackjack(g_seats[0].hand, g_seats[0].handCount)) {
        Settle(hWnd);
    }
    InvalidateRect(hWnd, NULL, TRUE);
}

// ---- 进入下注 ----
static void EnterBetting(HWND hWnd) {
    g_phase = PHASE_BETTING;
    g_bet = 0;
    g_resultText = nullptr;
    g_money = ReadGameMoney();
    if (g_money <= 0) g_money = 500;  // 保底赌本

    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET10), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET50), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_BET100), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_DEAL), SW_SHOW);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_HIT), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_STAND), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_DOUBLE), SW_HIDE);
    ShowWindow(GetDlgItem(hWnd, IDC_BJ_NEWGAME), SW_HIDE);
    InvalidateRect(hWnd, NULL, TRUE);
}

// ---- 窗口过程 ----
static LRESULT CALLBACK BjWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        // 获取实际客户区尺寸(嵌入模式下可能不是CW/CH)
        RECT rcCli;
        GetClientRect(hWnd, &rcCli);
        int actW = rcCli.right, actH = rcCli.bottom;
        if (actW < 200) actW = CW;
        if (actH < 200) actH = CH;

        int btnY = actH - 82;
        int btnW = 66, btnH = 26;
        int startX = (actW - (4 * btnW + 3 * 14)) / 2;

        CreateWindowW(L"BUTTON", L"+10", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            startX, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_BET10, h_dll_ins, NULL);
        CreateWindowW(L"BUTTON", L"+50", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            startX + btnW + 14, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_BET50, h_dll_ins, NULL);
        CreateWindowW(L"BUTTON", L"+100", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            startX + (btnW + 14) * 2, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_BET100, h_dll_ins, NULL);
        CreateWindowW(L"BUTTON", L"发牌", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            startX + (btnW + 14) * 3, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_DEAL, h_dll_ins, NULL);

        CreateWindowW(L"BUTTON", L"要牌", WS_CHILD | BS_PUSHBUTTON,
            startX, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_HIT, h_dll_ins, NULL);
        CreateWindowW(L"BUTTON", L"停牌", WS_CHILD | BS_PUSHBUTTON,
            startX + btnW + 14, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_STAND, h_dll_ins, NULL);
        CreateWindowW(L"BUTTON", L"加倍", WS_CHILD | BS_PUSHBUTTON,
            startX + (btnW + 14) * 2, btnY, btnW, btnH, hWnd, (HMENU)IDC_BJ_DOUBLE, h_dll_ins, NULL);

        CreateWindowW(L"BUTTON", L"再来一局", WS_CHILD | BS_PUSHBUTTON,
            startX + btnW + 14, btnY, btnW * 2 + 14, btnH, hWnd, (HMENU)IDC_BJ_NEWGAME, h_dll_ins, NULL);

        CreateWindowW(L"BUTTON", L"离开", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            actW - 78, btnY, 58, btnH, hWnd, (HMENU)IDC_BJ_QUIT, h_dll_ins, NULL);
        return 0;
    }

    case WM_PAINT:
        OnPaint(hWnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (wParam == IDT_BJ_REFRESH && g_embedded) {
            // 嵌入模式: 定时强制重绘, 防止游戏渲染覆盖
            InvalidateRect(hWnd, NULL, FALSE);
        }
        return 0;

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        switch (id) {
        case IDC_BJ_BET10:
        case IDC_BJ_BET50:
        case IDC_BJ_BET100:
            if (g_phase == PHASE_BETTING) {
                int add = (id == IDC_BJ_BET10) ? 10 : (id == IDC_BJ_BET50) ? 50 : 100;
                if (g_money >= g_bet + add) { g_bet += add; }
                else if (g_money > g_bet) { g_bet = g_money; }
                InvalidateRect(hWnd, NULL, TRUE);
            }
            break;
        case IDC_BJ_DEAL:
            StartNewRound(hWnd);
            break;
        case IDC_BJ_HIT:
            if (g_phase == PHASE_PLAYING) {
                g_seats[0].hand[g_seats[0].handCount++] = DealOne();
                if (HandValue(g_seats[0].hand, g_seats[0].handCount) > 21) {
                    g_seats[0].busted = true;
                    Settle(hWnd);
                }
                InvalidateRect(hWnd, NULL, TRUE);
            }
            break;
        case IDC_BJ_STAND:
            if (g_phase == PHASE_PLAYING) {
                g_seats[0].standing = true;
                Settle(hWnd);
            }
            break;
        case IDC_BJ_DOUBLE:
            if (g_phase == PHASE_PLAYING && g_seats[0].handCount == 2) {
                if (g_money >= g_bet * 2) {
                    g_bet *= 2;
                }
                g_seats[0].hand[g_seats[0].handCount++] = DealOne();
                if (HandValue(g_seats[0].hand, g_seats[0].handCount) > 21)
                    g_seats[0].busted = true;
                Settle(hWnd);
            }
            break;
        case IDC_BJ_NEWGAME:
            EnterBetting(hWnd);
            break;
        case IDC_BJ_QUIT:
            DestroyWindow(hWnd);
            break;
        }
        return 0;
    }

    case WM_DESTROY:
        if (g_embedded) KillTimer(hWnd, IDT_BJ_REFRESH);
        g_bjRunning = false;
        return 0;

    case WM_CLOSE:
        DestroyWindow(hWnd);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// ---- 释放头像 ----
static void FreePortraits() {
    for (int i = 0; i < MAX_SEATS; i++) {
        if (g_seats[i].portrait) {
            delete g_seats[i].portrait;
            g_seats[i].portrait = nullptr;
        }
    }
}

// ---- 外部入口 ----
void BlackjackDialog() {
    ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);

    Gdiplus::GdiplusStartupInput gdipIn;
    Gdiplus::GdiplusStartup(&g_gdipToken, &gdipIn, NULL);

    EnsureFonts();
    srand((unsigned)GetTickCount());
    ShuffleDeck();

    g_money = ReadGameMoney();
    g_totalWin = 0;
    g_bet = 0;
    g_phase = PHASE_BETTING;

    // Debug: 如果金钱为0, 给个初始赌本
    if (g_money <= 0) g_money = 500;

    // 初始化座位
    memset(g_seats, 0, sizeof(g_seats));
    g_seatCount = 1 + g_npcCount;  // 1玩家 + N个NPC
    if (g_seatCount > MAX_SEATS) g_seatCount = MAX_SEATS;

    // 玩家(seat 0): DataID=0 (主角)
    g_seats[0].dataId = 0;
    g_seats[0].isDealer = false;
    wcscpy_s(g_seats[0].name, L"玩家");
    ReadCharName(0, g_seats[0].name, 16);
    g_seats[0].portrait = LoadFaceImage(0);

    // NPC(seat 1~3)
    for (int i = 0; i < g_npcCount && i < 3; i++) {
        int idx = i + 1;
        g_seats[idx].dataId = g_npcDataIds[i];
        g_seats[idx].isDealer = true;
        wcscpy_s(g_seats[idx].name, L"庄家");
        ReadCharName(g_npcDataIds[i], g_seats[idx].name, 16);
        g_seats[idx].portrait = LoadFaceImage(g_npcDataIds[i]);
    }

    const wchar_t* cls = L"CCZ_BlackjackWindow";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = { 0 };
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = BjWndProc;
        wc.hInstance = h_dll_ins;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
        registered = true;
    }

    // === 尝试嵌入模式: 作为主窗口的子窗口 ===
    g_embedded = true;
    if (g_embedded && h_wnd) {
        // 获取主窗口客户区大小
        RECT rcClient;
        GetClientRect((HWND)h_wnd, &rcClient);
        int cw = rcClient.right - rcClient.left;
        int ch = rcClient.bottom - rcClient.top;

        // 给父窗口加 WS_CLIPCHILDREN, 让游戏 BitBlt 跳过子窗口区域
        g_oldParentStyle = GetWindowLong((HWND)h_wnd, GWL_STYLE);
        SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle | WS_CLIPCHILDREN);

        // 创建子窗口, 填满整个客户区
        DWORD childStyle = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN;
        g_bjHwnd = CreateWindowExW(0, cls, NULL,
            childStyle, 0, 0, cw, ch, (HWND)h_wnd, NULL, h_dll_ins, NULL);

        if (!g_bjHwnd) {
            // 嵌入失败, fallback到弹窗模式
            SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle);
            g_embedded = false;
        } else {
            // 启动定时器: 每100ms刷新一次(防止游戏渲染覆盖)
            SetTimer(g_bjHwnd, IDT_BJ_REFRESH, 100, NULL);

            // 嵌入模式的消息循环(仍然模态化, 禁用菜单等)
            g_bjRunning = true;
            MSG msg;
            while (g_bjRunning && GetMessage(&msg, NULL, 0, 0)) {
                if (!IsDialogMessage(g_bjHwnd, &msg)) {
                    TranslateMessage(&msg);
                    DispatchMessage(&msg);
                }
            }

            // 清理: 还原父窗口样式
            SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle);
            // 强制父窗口重绘
            InvalidateRect((HWND)h_wnd, NULL, TRUE);

            FreePortraits();
            FreeFonts();
            if (g_gdipToken) { Gdiplus::GdiplusShutdown(g_gdipToken); g_gdipToken = 0; }
            return;
        }
    }

    // === 备选: 弹窗模式(fallback) ===
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT wr = { 0, 0, CW, CH };
    AdjustWindowRect(&wr, style, FALSE);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;

    int px = 0, py = 0;
    RECT pr;
    if (h_wnd && GetWindowRect((HWND)h_wnd, &pr)) {
        px = pr.left + ((pr.right - pr.left) - ww) / 2;
        py = pr.top + ((pr.bottom - pr.top) - wh) / 2;
    }

    HWND hWnd = CreateWindowExW(0, cls, L"赌坊 - 二十一点",
        style, px, py, ww, wh, (HWND)h_wnd, NULL, h_dll_ins, NULL);
    if (!hWnd) { FreePortraits(); return; }

    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    if (h_wnd) EnableWindow((HWND)h_wnd, FALSE);
    g_bjRunning = true;
    MSG msg;
    while (g_bjRunning && GetMessage(&msg, NULL, 0, 0)) {
        if (!IsDialogMessage(hWnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    if (h_wnd) {
        EnableWindow((HWND)h_wnd, TRUE);
        SetForegroundWindow((HWND)h_wnd);
    }
    FreePortraits();
    FreeFonts();
    if (g_gdipToken) { Gdiplus::GdiplusShutdown(g_gdipToken); g_gdipToken = 0; }
}
