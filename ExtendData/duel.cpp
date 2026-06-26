// 单挑(练武场)界面 — 程序化创建的模态窗口, 复刻参考图布局。
// 全程使用宽字符(W)API + 自绘, 与游戏 GBK 编码无关; 数据为占位值, 功能后续接入。
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "duel.h"
#include "tool.h"
#include <fstream>
#include <gdiplus.h>
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "gdiplus.lib")

// 战场背景图: E5/Logo.e5(Ls12) 第 16 条目, 开阔草原山景 JPEG(604x364)
#define LOGO_FILE   "E5\\Logo.e5"
#define LOGO_BG_ID  16

// ---- 控件 ID ----  (天地人单挑: 出牌/看穿/重抽/强攻/逃跑; 弹反改为手牌)
#define IDC_DUEL_PLAY    4101  // 出牌(打出已选同属性牌, 可附带弹反牌)
#define IDC_DUEL_PEEK    4103  // 看穿(消耗MP, 显示对方手牌)
#define IDC_DUEL_REDRAW  4104  // 重抽(消耗MP, 重发本方手牌)
#define IDC_DUEL_FORCE   4105  // 强攻(消耗MP, 无视互克强制获胜)
#define IDC_DUEL_FLEE    4106  // 逃跑(关闭)

// ---- 客户区尺寸 (运行时按游戏实际客户区设定, 内容铺满) ----
static int CW = 640;
static int CH = 400;

// ---- 刷新定时器: 嵌入模式下周期性重绘, 防止游戏渲染覆盖 ----
#define IDT_DUEL_REFRESH 9911

// ---- 手牌卡片几何 (HAND_Y 运行时按 CH 计算) ----
#define CARD_W    46
#define CARD_H    50
#define CARD_GAP  6
#define AI_CARD_W 44
#define AI_CARD_H 38
#define AI_HAND_Y 10
static int HAND_Y = 316;   // 玩家手牌顶部 y, 在布局阶段按 CH 设定

// ---- 一方战斗单位的展示数据 (天地人单挑用 HP/MP/武力/敏捷/运气) ----
struct Combatant {
    wchar_t name[16];         // 角色名 (开局由 ReadGeneralName 按 dataId 从 char+0x08 读出)
    const wchar_t* unitType;  // 兵种   (短刀兵 / 轻骑兵)
    int hp, hpMax;
    int mp, mpMax;
    int wu;    // 武力(五围, char+0x21): 决定抽到高数值卡牌的概率
    int ag;    // 敏捷/速度(五围, char+0x24): 决定手牌数
    int luck;  // 运气(五围, char+0x25): 决定弹反成功率
    int spriteId;             // Unit_*.e5 中的精灵条目号(开局由 ResolveSpriteId 解析)
    int dataId;               // 角色 DataID(0-1023), 用于从动态内存读取固有属性
    int dataId2;              // 2v2 搭档 DataID, <0 表示单人; 队伍属性取两人各项最高值
    int spriteId2;            // 搭档 Unit_*.e5 精灵编号(开局解析)
    int skills[2];            // 该方固有绝招(静态, 整局不变): 取值 A_PARRY..A_PLUNDER(7..10)
    int nskill;               // 固有绝招数(0~2); 抽牌时绝招只从此池产生, 面板静态显示
};

// 占位数据; name/hpMax/mpMax/wu/ag/luck/spriteId 在开局按 dataId 覆盖,
// 读取失败(未加载存档)时保留此处缺省值。0号 vs 1号 人物单挑。
static Combatant g_left = {
    L"0号", L"短刀兵",
    160, 160,  40, 40,
    70, 60, 50,
    10, 0, 3, 0,
    { 7, 8 }, 2          // 固有绝招: 弹反+必杀
};
static Combatant g_right = {
    L"2号", L"轻骑兵",
    160, 160,  40, 40,
    70, 60, 50,
    100, 2, 5, 0,
    { 9, 10 }, 2         // 固有绝招: 固守+掠夺
};

// 队伍人数(1或2): 决定每次可带的绝招张数。dataId2<0 为单人。
static int TeamSize(const Combatant& c) { return c.dataId2 >= 0 ? 2 : 1; }

static int g_round = 1, g_roundMax = 10;

// ---- 按 DataID 从角色数据动态内存读取五围 + HP/MP上限 ----
// 动态基址 [0x4CEA00], 每角色 0x48 字节。
// 五围在 +0x21 起的 5 个【单字节】, 顺序: 武(0x21)/统(0x22)/智(0x23)/敏(0x24)/运(0x25), 范围 0~100。
//   (注: +0x11 起 word 步长2 的是能力值 攻/防/智/爆/士, 与五围不同, 勿混用)
//   +0x1B dword 最大HP | +0x1F word 最大MP
// 返回 false 表示动态基址未就绪(未加载存档), 调用方应保留缺省占位值。
static bool ReadGeneralStats(int dataId, int* hpMax, int* mpMax, int* wu, int* ag, int* luck) {
    DWORD base = 0;
    if (!ReadProcessMemory(hpro, (LPVOID)0x4CEA00, &base, 4, 0) || base == 0) return false;
    DWORD ch = base + (DWORD)dataId * 0x48;
    unsigned short w = 0; unsigned int dw = 0; unsigned char b = 0;
    ReadProcessMemory(hpro, (LPVOID)(ch + 0x21), &b, 1, 0);  *wu     = b;  // 五围 武力
    ReadProcessMemory(hpro, (LPVOID)(ch + 0x24), &b, 1, 0);  *ag     = b;  // 五围 敏捷
    ReadProcessMemory(hpro, (LPVOID)(ch + 0x25), &b, 1, 0);  *luck   = b;  // 五围 运气
    // ReadProcessMemory(hpro, (LPVOID)(ch + 0x1B), &dw, 4, 0); *hpMax  = (int)dw;
    *hpMax = 150;   // 统一血量上限, 不再读取角色真实 HP
    ReadProcessMemory(hpro, (LPVOID)(ch + 0x1F), &w, 2, 0);  *mpMax  = w;
    return true;
}

// ---- DataID → Unit_*.e5 图像编号 ----
// S形象紧凑编号表: 文件偏移 0xD2800 落在 .text3 节(直映射), 对应内存 VA 0x501000;
//   每条 WORD, 按 DataID 逐行对齐 (与人物表 6.5-0 人物 同序)。
// 阵营槽: 我军=1 / 友军=2 / 敌军=3。
// 映射规则 (阵营槽: 我军=1 友军=2 敌军=3; 最终图号 = 原始计算结果 - 1):
//   S==0       → 默认兵种形象: 兵种(char+0x2B) * 3 + 阵营槽
//   S in 1..32 → 三转特殊形象: 240 + (S-1)*3 + 阵营槽
//   S>=33      → 一转特殊形象: 336 + (S-32) = S + 304  (单槽, 无视阵营)
static int ResolveSpriteId(int dataId, int campSlot /*1我军 2友军 3敌军*/) {
    if (campSlot < 1 || campSlot > 3) campSlot = 1;
    unsigned short S = 0;
    ReadProcessMemory(hpro, (LPVOID)(0x501000 + (DWORD)dataId * 2), &S, 2, 0);
    int img;
    if (S == 0) {
        unsigned char unitType = 0;
        DWORD base = 0;
        if (ReadProcessMemory(hpro, (LPVOID)0x4CEA00, &base, 4, 0) && base) {
            ReadProcessMemory(hpro, (LPVOID)(base + (DWORD)dataId * 0x48 + 0x2B), &unitType, 1, 0);
        }
        img = unitType * 3 + campSlot;
    } else if (S <= 32) {
        img = 240 + (S - 1) * 3 + campSlot;
    } else {
        img = S + 304;
    }
    return img - 1;  // 最终 Unit_*.e5 图号 = 计算结果 - 1
}

// ---- 按 DataID 读取角色名 (引擎 0x407775: 名字 GBK 串存于 char+0x08, 最多8字节, 过滤ASCII数字后缀) ----
// 写入 out (宽字符), cap 为 out 容量(含结尾)。读取失败保留 out 原值。
static void ReadGeneralName(int dataId, wchar_t* out, int cap) {
    DWORD base = 0;
    if (!ReadProcessMemory(hpro, (LPVOID)0x4CEA00, &base, 4, 0) || base == 0) return;
    unsigned char raw[9] = {0};
    if (!ReadProcessMemory(hpro, (LPVOID)(base + (DWORD)dataId * 0x48 + 0x08), raw, 8, 0)) return;
    char gbk[9]; int g = 0;
    for (int i = 0; i < 8 && raw[i]; i++) {
        if (raw[i] >= '0' && raw[i] <= '9') continue;  // 过滤同名编号后缀
        gbk[g++] = (char)raw[i];
    }
    gbk[g] = 0;
    if (g == 0) return;
    MultiByteToWideChar(936, 0, gbk, -1, out, cap);  // GBK(936) → 宽字符
}

// 2v2: 把搭档(dataId2)各项属性按"取最高值"并入队伍, 并把搭档名追加为 "主·副"。
static void MergePartner(Combatant& c) {
    if (c.dataId2 < 0) return;
    int hpMax, mpMax, wu, ag, luck;
    if (!ReadGeneralStats(c.dataId2, &hpMax, &mpMax, &wu, &ag, &luck)) return;
    c.hpMax += hpMax;                       // HP 累加(两人血量相加)
    if (mpMax > c.mpMax) c.mpMax = mpMax;   // MP/五围 取最高值
    if (wu   > c.wu)   c.wu   = wu;
    if (ag   > c.ag)   c.ag   = ag;
    if (luck > c.luck) c.luck = luck;
    wchar_t pn[16] = L"";
    ReadGeneralName(c.dataId2, pn, 16);
    if (pn[0]) {
        wchar_t merged[16];
        swprintf_s(merged, L"%.6s·%.6s", c.name, pn);
        wcscpy_s(c.name, merged);
    }
}

// 五围 → 玩法派生值
#define HAND_MAX 7
#define HAND_FIXED 6   // 手牌固定 6 张(敏捷不再影响张数, 改为影响视野)
#define PEEK_BASE 3    // 基础视野: 敏捷相等时双方各能看到对方 3 张
#define REDRAW_PERIOD 2   // 每隔 N 回合整副重发一次手牌(三国志12式)
static int HandCount(int ag) { (void)ag; return HAND_FIXED; }
// 敏捷 → 视野: 基础可见 PEEK_BASE 张。设 diff = 本方敏捷 - 对方敏捷。
//   diff>0(本方更敏捷): 本方多看 (diff+5)/10 张;
//   diff<0(对方更敏捷): 本方少看 (-diff)/10 张。
// 对照: 高5→多看1; 高10→多看1且对方少看1; 高15→多看2且对方少看1; 高20→多看2且对方少看2 …
static int VisibleCount(int selfAg, int foeAg) {
    int diff = selfAg - foeAg;
    int vis = PEEK_BASE;
    if (diff > 0)      vis += (diff + 5) / 10;
    else if (diff < 0) vis -= (-diff) / 10;
    if (vis < 0) vis = 0;
    if (vis > HAND_FIXED) vis = HAND_FIXED;
    return vis;
}
// 武力 → 普通牌点数(1~9): 武力越高, 期望点数越高, 区分度拉大。
// 设计: 期望均值随武力线性, 斜率约 0.275/武力, 使 110 武力比 90 武力平均高 ~5 点。
//   mean(110)=9(上限), mean(90)≈3.5; 低于约 75 武力会贴近下限 1。
static double WuCardMean(int wu) {
    double mean = 9.0 - (110 - wu) * 0.275;
    if (mean < 1.0) mean = 1.0;
    if (mean > 9.0) mean = 9.0;
    return mean;
}
static int RollCardVal(int wu) {
    double mean = WuCardMean(wu);
    // 在均值附近 ±1.5 抖动(保留随机性)
    double jitter = (rand() % 301) / 100.0 - 1.5;   // -1.5 .. +1.5
    int v = (int)(mean + jitter + 0.5);
    if (v < 1) v = 1; if (v > 9) v = 9;
    return v;
}
// 卡牌数值倾向(相对中性均值5的百分比偏移, 仅用于面板显示)
static int WuQualityPct(int wu) {
    double shift = WuCardMean(wu) - 5.0;
    return (int)(shift / 5.0 * 100 + (shift >= 0 ? 0.5 : -0.5));
}

// ---- 字体 ----
static HFONT g_fTitle = nullptr;  // 标题
static HFONT g_fName  = nullptr;  // 角色名
static HFONT g_fText  = nullptr;  // 正文
static HFONT g_fSmall = nullptr;  // 小字

static bool g_running = false;

// ---- 嵌入模式状态 ----
static bool  g_embedded = false;      // true=作为子窗口嵌入游戏客户区
static LONG  g_oldParentStyle = 0;    // 嵌入前父窗口样式(退出时还原)
static int   g_ox = 0, g_oy = 0;      // 内容(CWxCH)在子窗口客户区内的居中偏移

// ---- 锦标赛对接状态 ----
static bool g_autoLeft = false;   // true=观战模式: 左方亦由AI自动出牌
static int  g_autoWait = 0;       // 观战自动出牌前的空闲等待计时
static int  g_matchWinner = -1;   // 本场胜方: 0左 1右 -1未决

static void EnsureFonts() {
    if (g_fTitle) return;
    auto mk = [](int h, int weight) {
        return CreateFontW(h, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"微软雅黑");
    };
    g_fTitle = mk(-20, FW_BOLD);
    g_fName  = mk(-16, FW_BOLD);
    g_fText  = mk(-14, FW_NORMAL);
    g_fSmall = mk(-12, FW_NORMAL);
}

static void FreeFonts() {
    if (g_fTitle) { DeleteObject(g_fTitle); g_fTitle = nullptr; }
    if (g_fName)  { DeleteObject(g_fName);  g_fName  = nullptr; }
    if (g_fText)  { DeleteObject(g_fText);  g_fText  = nullptr; }
    if (g_fSmall) { DeleteObject(g_fSmall); g_fSmall = nullptr; }
}

// ---- 通用: 画一条带边框的进度条, 填充比例 ratio(0..1) ----
// 填充使用竖向渐变(顶部 light -> 底部 base), 颜色取自 E5/Mark.e5 血条素材的真实像素值,
// 形成游戏一致的高光质感。
static void DrawBar(HDC hdc, int x, int y, int w, int h,
                    double ratio, COLORREF base, COLORREF light, COLORREF track) {
    if (ratio < 0) ratio = 0; else if (ratio > 1) ratio = 1;
    RECT rc = { x, y, x + w, y + h };
    // 轨道
    HBRUSH bt = CreateSolidBrush(track);
    FillRect(hdc, &rc, bt);
    DeleteObject(bt);
    // 填充(逐行竖向渐变)
    int fw = (int)(w * ratio + 0.5);
    if (fw > 0 && h > 0) {
        int lr = GetRValue(light), lg = GetGValue(light), lb = GetBValue(light);
        int br = GetRValue(base),  bg = GetGValue(base),  bb = GetBValue(base);
        for (int i = 0; i < h; i++) {
            double t = (h > 1) ? (double)i / (h - 1) : 0; // 0=顶 1=底
            int rr = (int)(lr + (br - lr) * t + 0.5);
            int gg = (int)(lg + (bg - lg) * t + 0.5);
            int bbv = (int)(lb + (bb - lb) * t + 0.5);
            RECT line = { x, y + i, x + fw, y + i + 1 };
            HBRUSH bf = CreateSolidBrush(RGB(rr, gg, bbv));
            FillRect(hdc, &line, bf);
            DeleteObject(bf);
        }
    }
    // 边框
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 90, 90));
    HPEN old = (HPEN)SelectObject(hdc, pen);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, x, y, x + w, y + h);
    SelectObject(hdc, ob);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

// ---- E5/Mark.e5 提取的真实血条颜色 (base / light) ----
#define BAR_HP_BASE   RGB(0, 219, 0)      // 00db00
#define BAR_HP_LIGHT  RGB(193, 253, 193)  // c1fdc1
#define BAR_MP_BASE   RGB(0, 76, 255)     // 004cff
#define BAR_MP_LIGHT  RGB(180, 217, 253)  // b4d9fd
#define BAR_BST_BASE  RGB(255, 140, 0)    // 爆发力: 橙
#define BAR_BST_LIGHT RGB(255, 220, 150)
#define BAR_MOR_BASE  RGB(200, 60, 60)    // 士气: 红
#define BAR_MOR_LIGHT RGB(255, 190, 190)

// ---- 统一窗体边框风格 (复刻曹操传灰框: 外深线 + 内高光/阴影双线立体, 浅底) ----
#define FRAME_DARK    RGB(96, 104, 120)   // 外框深灰蓝(统一描边)
#define FRAME_LIGHT   RGB(238, 241, 247)  // 内高光(左/上)
#define FRAME_SHADOW  RGB(150, 158, 172)  // 内阴影(右/下)
#define FRAME_FILL    RGB(222, 227, 236)  // 框内浅底

// 取当前选入字体的行内顶部留白(微软雅黑较大), 绘制时上移以抵消, 使字形顶端对齐 y。
static int FontTopPad(HDC hdc) {
    TEXTMETRICW tm; GetTextMetricsW(hdc, &tm);
    return tm.tmInternalLeading;
}

// ---- 文本左对齐 ----
static void TextL(HDC hdc, int x, int y, const wchar_t* s, HFONT f, COLORREF c) {
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, c);
    TextOutW(hdc, x, y - FontTopPad(hdc), s, (int)wcslen(s));
    SelectObject(hdc, old);
}

// ---- 文本右对齐(在 [x..xr] 区间右贴) ----
static void TextR(HDC hdc, int xr, int y, const wchar_t* s, HFONT f, COLORREF c) {
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, c);
    SIZE sz; GetTextExtentPoint32W(hdc, s, (int)wcslen(s), &sz);
    TextOutW(hdc, xr - sz.cx, y - FontTopPad(hdc), s, (int)wcslen(s));
    SelectObject(hdc, old);
}

// ---- 文本居中(以 cx 为水平中心) ----
static void TextC(HDC hdc, int cx, int y, const wchar_t* s, HFONT f, COLORREF c) {
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, c);
    SIZE sz; GetTextExtentPoint32W(hdc, s, (int)wcslen(s), &sz);
    TextOutW(hdc, cx - sz.cx / 2, y - FontTopPad(hdc), s, (int)wcslen(s));
    SelectObject(hdc, old);
}

// ---- 文本在矩形框 [top, top+h] 内水平(cx)+垂直居中, dy 为额外下移微调 ----
static void TextCV(HDC hdc, int cx, int top, int h, const wchar_t* s, HFONT f, COLORREF c, int dy = 0) {
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, c);
    TEXTMETRICW tm; GetTextMetricsW(hdc, &tm);
    int visH = tm.tmHeight - tm.tmInternalLeading;          // 字形可见高度
    int cellTop = top + (h - visH) / 2 - tm.tmInternalLeading + dy;
    SIZE sz; GetTextExtentPoint32W(hdc, s, (int)wcslen(s), &sz);
    TextOutW(hdc, cx - sz.cx / 2, cellTop, s, (int)wcslen(s));
    SelectObject(hdc, old);
}

// ---- 一行带条的资源(HP/MP/爆发力/士气): 标签 + 条 + "cur/max" 居中文字 ----
static void DrawResLine(HDC hdc, int x, int y, const wchar_t* label,
                        int cur, int max, COLORREF base, COLORREF light) {
    int bx = x + 44, bw = 196, bh = 17;
    TextCV(hdc, x + 14, y, bh, label, g_fText, RGB(0, 0, 0), 1);
    double r = (max > 0) ? (double)cur / max : 0;
    DrawBar(hdc, bx, y, bw, bh, r, base, light, RGB(210, 210, 210));
    wchar_t buf[32];
    swprintf_s(buf, L"%d/%d", cur, max);
    TextCV(hdc, bx + bw / 2, y, bh, buf, g_fSmall, RGB(0, 0, 0), 1);
}

// ---- 统一风格窗体边框: 外框深线 + 内高光/阴影形成轻微立体感。
//      fill>=0 时填充框内浅底; fill<0(如场景这类已有自身背景)只画边框。----
static void DrawFrame(HDC hdc, int l, int t, int r, int b, int fill) {
    if (fill >= 0) {
        RECT in = { l + 1, t + 1, r - 1, b - 1 };
        HBRUSH fb = CreateSolidBrush((COLORREF)fill);
        FillRect(hdc, &in, fb); DeleteObject(fb);
    }
    HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    // 外框深线
    HPEN pd = CreatePen(PS_SOLID, 1, FRAME_DARK);
    HPEN op = (HPEN)SelectObject(hdc, pd);
    Rectangle(hdc, l, t, r, b);
    SelectObject(hdc, op); DeleteObject(pd);
    // 内高光(左/上)
    HPEN ph = CreatePen(PS_SOLID, 1, FRAME_LIGHT);
    SelectObject(hdc, ph);
    MoveToEx(hdc, l + 1, b - 2, NULL); LineTo(hdc, l + 1, t + 1); LineTo(hdc, r - 1, t + 1);
    SelectObject(hdc, op); DeleteObject(ph);
    // 内阴影(右/下)
    HPEN ps = CreatePen(PS_SOLID, 1, FRAME_SHADOW);
    SelectObject(hdc, ps);
    MoveToEx(hdc, r - 2, t + 1, NULL); LineTo(hdc, r - 2, b - 2); LineTo(hdc, l + 1, b - 2);
    SelectObject(hdc, op); DeleteObject(ps);
    SelectObject(hdc, ob);
}

// ============================================================================
//  武将战斗精灵 (Unit_atk.e5 / Unit_spc.e5)
//  三文件均为 游戏根目录 Ls12 归档, 561 条目同一角色索引;
//  索引表偏移同 LoadMyImage(16*17+12*id), 帧为调色板索引像素, 索引0=透明,
//  调色板=tsb 全局(游戏内存 0x511400, BGR)。
//   - Unit_atk.e5: 攻击, 64×64, 小单位12帧(3方向×4); 帧0-3=右向挥砍, 帧1/3=中立站姿。
//   - Unit_spc.e5: 受击, 48×48, 小单位5帧(站立→踉跄→击退→倒地→起身)。
//  侧视对战的"相向": 左单位用右向帧, 右单位构建时水平镜像即面向左, 二者相对。
//  原地踏步: idle 切换 atk 帧1/3。
// ============================================================================
#define ATK_SPR   64   // 攻击帧尺寸
#define SPC_SPR   48   // 受击帧尺寸
#define MOV_SPR   48   // 行走帧尺寸

static unsigned int beU32(const unsigned char* c) {
    return ((unsigned)c[0] << 24) | ((unsigned)c[1] << 16) | ((unsigned)c[2] << 8) | c[3];
}

// 武将小精灵专用调色板(BGR, 取自游戏运行时 0x511400 的单位调色板)。
// 全局 tsb 在练武场打开时可能是其它界面的调色板, 故此处内嵌固定单位调色板。
// 索引 0 及 0xF6-0xFF 为透明色键(FF00F7)。
static const unsigned char g_unitPal[256][3] = {
    {0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},
    {0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0x63,0x8C,0xFF},{0x4A,0x6B,0xFF},{0x39,0x4A,0xF7},{0x29,0x31,0xAD},{0x5A,0xDE,0xFF},{0x52,0xCE,0xFF},
    {0x5A,0xBD,0xEF},{0x52,0x9C,0xBD},{0xFF,0xFF,0xFF},{0xEE,0xEE,0xEE},{0xDD,0xDD,0xDD},{0xCC,0xCC,0xCC},{0xBB,0xBB,0xBB},{0xAA,0xAA,0xAA},
    {0x99,0x99,0x99},{0x88,0x88,0x88},{0x77,0x77,0x77},{0x66,0x66,0x66},{0x55,0x55,0x55},{0x44,0x44,0x44},{0x22,0x22,0x22},{0x00,0x00,0x00},
    {0xE1,0xEF,0xFD},{0xB4,0xD9,0xFD},{0x96,0xCA,0xFE},{0x69,0xB3,0xFE},{0x2D,0x95,0xFF},{0x00,0x7F,0xFF},{0x00,0x6E,0xFF},{0x00,0x4C,0xFF},
    {0x00,0x00,0xFF},{0x00,0x00,0xE7},{0x00,0x00,0xC3},{0x00,0x00,0xB7},{0x00,0x00,0x9E},{0x00,0x00,0x86},{0x00,0x00,0x6E},{0x00,0x00,0x4A},
    {0xFD,0xFD,0xD2},{0xFD,0xFD,0xB4},{0xFD,0xFE,0x96},{0xFD,0xFE,0x69},{0xFF,0xFF,0x00},{0xFF,0xDD,0x00},{0xFF,0xBB,0x00},{0xFF,0x99,0x00},
    {0xFF,0x77,0x00},{0xFF,0x55,0x00},{0xFF,0x00,0x00},{0xE7,0x00,0x00},{0xC3,0x00,0x00},{0xAB,0x00,0x00},{0x7A,0x00,0x00},{0x56,0x00,0x00},
    {0xE1,0xFD,0xFD},{0xB4,0xFD,0xFD},{0x87,0xFE,0xFE},{0x5A,0xFE,0xFE},{0x2D,0xFF,0xFF},{0x00,0xFF,0xFF},{0x00,0xED,0xED},{0x00,0xDB,0xDB},
    {0x00,0xC9,0xC9},{0x00,0xB2,0xB2},{0x00,0x9F,0x9F},{0x00,0x8B,0x8B},{0x00,0x78,0x78},{0x00,0x65,0x65},{0x00,0x51,0x51},{0x00,0x3E,0x3E},
    {0xE1,0xFD,0xE1},{0xC1,0xFD,0xC1},{0xA1,0xFE,0xA1},{0x81,0xFE,0x81},{0x60,0xFE,0x60},{0x00,0xFF,0x00},{0x00,0xED,0x00},{0x00,0xDB,0x00},
    {0x00,0xC9,0x00},{0x00,0xB7,0x00},{0x00,0xA5,0x00},{0x00,0x92,0x00},{0x00,0x80,0x00},{0x00,0x6E,0x00},{0x00,0x5C,0x00},{0x00,0x4A,0x00},
    {0x6E,0x89,0xAE},{0x5E,0x76,0x98},{0x48,0x62,0x75},{0x3F,0x52,0x64},{0x36,0x40,0x4B},{0x1E,0x25,0x2E},{0xA5,0xCE,0xE7},{0x88,0xC3,0xEE},
    {0x72,0xAD,0xE1},{0x73,0xA2,0xD9},{0x6C,0x9A,0xCE},{0xBD,0xD6,0xE7},{0xB8,0xD1,0xE9},{0xA5,0xC6,0xE7},{0x94,0xBD,0xDE},{0x84,0xB5,0xDE},
    {0xFD,0xE1,0xF7},{0xE6,0xC1,0xDE},{0xCE,0xA1,0xC4},{0xB7,0x81,0xAB},{0x9F,0x61,0x92},{0x88,0x41,0x79},{0x70,0x21,0x5F},{0x59,0x01,0x46},
    {0xFD,0xE1,0xFD},{0xFE,0xA9,0xFE},{0xFD,0x86,0xFD},{0xFF,0x6A,0xFF},{0xFF,0x00,0xFF},{0xE8,0x17,0xE8},{0xD1,0x14,0xD1},{0xBA,0x12,0xBA},
    {0xCE,0xF0,0xF8},{0xAB,0xD0,0xD9},{0x88,0xB0,0xBA},{0x65,0x90,0x9B},{0x55,0x7F,0x8A},{0x45,0x6F,0x7A},{0x34,0x5E,0x69},{0x24,0x4D,0x58},
    {0xF2,0xDE,0xAB},{0xCD,0xB9,0x85},{0xA9,0x93,0x5E},{0x84,0x6E,0x38},{0x77,0x63,0x30},{0x6B,0x57,0x28},{0x5E,0x4C,0x20},{0x51,0x40,0x18},
    {0x80,0xC3,0x80},{0x70,0xB4,0x70},{0x61,0xA5,0x61},{0x51,0x96,0x51},{0x41,0x88,0x41},{0x31,0x79,0x31},{0x22,0x6A,0x22},{0x12,0x5B,0x12},
    {0x5D,0x92,0xBA},{0x50,0x84,0xAB},{0x44,0x76,0x9D},{0x37,0x68,0x8E},{0x2A,0x5B,0x80},{0x1D,0x4D,0x71},{0x11,0x3F,0x63},{0x04,0x31,0x54},
    {0x29,0xC6,0xBD},{0x29,0xBD,0xAD},{0x4A,0xAD,0xAD},{0x31,0xAD,0x94},{0x31,0x9C,0x8C},{0x31,0x94,0x73},{0x31,0x84,0x73},{0x31,0x7B,0x63},
    {0xBF,0xA0,0x22},{0xAE,0x80,0x1A},{0x9D,0x60,0x11},{0x8C,0x3F,0x09},{0x7B,0x1F,0x00},{0x02,0x55,0xC2},{0x40,0x70,0x80},{0x40,0x80,0x80},
    {0x50,0x80,0x90},{0x40,0x60,0x70},{0x40,0x70,0x70},{0x30,0x50,0x60},{0x30,0x50,0x50},{0x20,0x40,0x40},{0x30,0x60,0x60},{0x20,0x50,0x50},
    {0x20,0x30,0x30},{0x40,0x60,0x60},{0x30,0x40,0x50},{0x20,0x40,0x50},{0x10,0x40,0x40},{0x30,0x60,0x70},{0x20,0x50,0x60},{0x30,0x40,0x40},
    {0x20,0x60,0x60},{0x50,0x80,0x80},{0x40,0x50,0x60},{0x10,0x30,0x30},{0x50,0x70,0x80},{0x50,0x70,0x70},{0x10,0x20,0x20},{0x30,0x60,0x80},
    {0x60,0x90,0x90},{0x00,0x30,0x50},{0x10,0x30,0x60},{0x60,0x80,0x90},{0x10,0x40,0x70},{0x30,0x70,0x80},{0x20,0x50,0x70},{0x10,0x50,0x50},
    {0x10,0x60,0x60},{0x00,0x30,0x30},{0x30,0x70,0x30},{0x20,0x20,0x20},{0x20,0x60,0x20},{0x10,0x50,0x60},{0x30,0x70,0x60},{0x20,0x50,0x80},
    {0x10,0x60,0x70},{0x60,0x90,0xA0},{0x40,0x70,0x90},{0x40,0x40,0x40},{0x10,0x70,0x70},{0x50,0x50,0x50},{0x20,0x70,0x70},{0x60,0x80,0xA0},
    {0x50,0x80,0xA0},{0x00,0x50,0x50},{0x10,0x10,0x20},{0x60,0x60,0x60},{0x30,0x80,0x70},{0x80,0xB0,0xB0},{0x50,0x90,0xB0},{0x70,0x70,0x70},
    {0x80,0x80,0x80},{0x00,0x00,0x60},{0x00,0x60,0x60},{0x10,0x50,0x10},{0x00,0x00,0x01},{0x00,0x00,0x40},{0x10,0x00,0x50},{0x50,0x40,0x10},
    {0x60,0x90,0xC0},{0x50,0x70,0x90},{0x50,0x00,0x40},{0x00,0x70,0x70},{0x50,0xC0,0xF0},{0x00,0x40,0x00},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},
    {0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},{0xFF,0x00,0xF7},
};

// 读取指定 e5 文件(游戏根目录)某条目的原始字节(调用者 free), 返回长度。
static unsigned char* LoadUnitEntry(const char* file, int id, unsigned int* outLen) {
    char fn[256];
    strcpy_s(fn, path);
    strcat_s(fn, file);
    std::ifstream in(fn, std::ios::binary | std::ios::in);
    if (!in) return nullptr;
    unsigned char idx[12];
    in.seekg(16 * 17 + 12 * id, std::ios::beg);
    in.read((char*)idx, 12);
    unsigned int length = beU32(idx + 4);
    unsigned int pos = beU32(idx + 8);
    if (length == 0 || length > 4 * 1024 * 1024) return nullptr;
    unsigned char* buf = (unsigned char*)malloc(length);
    if (!buf) return nullptr;
    in.seekg(pos, std::ios::beg);
    in.read((char*)buf, length);
    in.close();
    if (outLen) *outLen = length;
    return buf;
}

// ---- 战场背景 (Logo.e5 内嵌 JPEG, 经 GDI+ 解码为 HBITMAP) ----
static HBITMAP g_bgBmp = nullptr;
static int     g_bgW = 0, g_bgH = 0;
static ULONG_PTR g_gdipToken = 0;

static void LoadBackground() {
    if (g_bgBmp) return;
    unsigned int len = 0;
    unsigned char* raw = LoadUnitEntry(LOGO_FILE, LOGO_BG_ID, &len);
    if (!raw) return;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len);
    if (hg) {
        void* p = GlobalLock(hg);
        memcpy(p, raw, len);
        GlobalUnlock(hg);
        IStream* st = nullptr;
        if (CreateStreamOnHGlobal(hg, FALSE, &st) == S_OK) {
            Gdiplus::Bitmap* bm = Gdiplus::Bitmap::FromStream(st);
            if (bm && bm->GetLastStatus() == Gdiplus::Ok) {
                g_bgW = bm->GetWidth(); g_bgH = bm->GetHeight();
                bm->GetHBITMAP(Gdiplus::Color(0, 0, 0), &g_bgBmp);
            }
            if (bm) delete bm;
            st->Release();
        }
        GlobalFree(hg);
    }
    free(raw);
}

static void FreeBackground() {
    if (g_bgBmp) { DeleteObject(g_bgBmp); g_bgBmp = nullptr; }
    g_bgW = g_bgH = 0;
}

// ---- 底纹花纹 (Pattern.e5, 仿 teji.cpp: 按当前 pattern_kind 取 48x48 平铺) ----
static HBITMAP g_patBmp = nullptr;

static void LoadPattern() {
    if (g_patBmp) return;
    int kind = 0;
    ReadProcessMemory(hpro, (LPCVOID)ADDR_PATTERN_KIND, &kind, 4, 0);
    kind %= 5; if (kind < 0) kind += 5;
    char file[30] = "Pattern.e5";
    Gdiplus::Bitmap* p = LoadMyImage(file, kind, false);
    if (p) {
        if (p->GetLastStatus() == Gdiplus::Ok)
            p->GetHBITMAP(Gdiplus::Color(0, 0, 0), &g_patBmp);
        delete p;
    }
}

static void FreePattern() {
    if (g_patBmp) { DeleteObject(g_patBmp); g_patBmp = nullptr; }
}

// 在目标 DC 上以 48x48 平铺花纹底 (覆盖 [0,0,w,h])
static void TilePattern(HDC hdc, int w, int h) {
    if (!g_patBmp) return;
    HDC src = CreateCompatibleDC(hdc);
    HBITMAP osb = (HBITMAP)SelectObject(src, g_patBmp);
    for (int y = 0; y < h; y += 48)
        for (int x = 0; x < w; x += 48)
            BitBlt(hdc, x, y, 48, 48, src, 0, 0, SRCCOPY);
    SelectObject(src, osb);
    DeleteDC(src);
}

// 把指定帧(sz×sz)解码为顶向下 32bpp DIBSection(预乘 BGRA, 索引0透明, flip=水平镜像)。
// outBotPad: 图形最底部非透明像素到画布底边的空行数(用于把脚部对齐到地面锚点)。
static HBITMAP MakeFrameDIB(const unsigned char* raw, unsigned int len, int frameIdx, int sz, bool flip, int* outBotPad) {
    unsigned int fsz = (unsigned int)sz * sz;
    unsigned int base = (unsigned int)frameIdx * fsz;
    if (outBotPad) *outBotPad = 0;
    if (!raw || base + fsz > len) return nullptr;
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;   // 顶向下
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bmp) return nullptr;
    unsigned char* p = (unsigned char*)bits;
    int maxy = -1;
    for (int yy = 0; yy < sz; yy++) {
        for (int xx = 0; xx < sz; xx++) {
            int sx = flip ? (sz - 1 - xx) : xx;
            unsigned char ci = raw[base + yy * sz + sx];
            int o = (yy * sz + xx) * 4;
            if (ci == 0) { p[o] = p[o + 1] = p[o + 2] = p[o + 3] = 0; }
            else { p[o] = g_unitPal[ci][0]; p[o + 1] = g_unitPal[ci][1]; p[o + 2] = g_unitPal[ci][2]; p[o + 3] = 255; if (yy > maxy) maxy = yy; }
        }
    }
    if (outBotPad) *outBotPad = (maxy < 0) ? 0 : (sz - 1 - maxy);
    return bmp;
}

// ---- 压缩精灵表(BMP/JPG/PNG)整张解码为 32bpp 顶向下、预乘 BGRA 缓冲 ----
// 特殊形象(S>=33 / S=1..32)的 e5 条目并非裸调色板像素, 而可能是:
//   首字节 0x42('B')=真彩BMP(24bpp, 洋红 255,0,255 为透明键)
//   首字节 0x89     =PNG(colortype 6, 自带 alpha)
//   首字节 0xFF     =JPG(无透明, 用洋红键)
//   其它(大概率 0x00)=256色裸索引像素(走 MakeFrameDIB 原路径)
// 返回 malloc 缓冲(调用者 free), 失败返回 nullptr。
static unsigned char* DecodeSheetToBGRA(const unsigned char* raw, unsigned int len, int* outW, int* outH) {
    *outW = *outH = 0;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len);
    if (!hg) return nullptr;
    void* gp = GlobalLock(hg); memcpy(gp, raw, len); GlobalUnlock(hg);
    unsigned char* out = nullptr;
    IStream* st = nullptr;
    if (CreateStreamOnHGlobal(hg, FALSE, &st) == S_OK) {
        Gdiplus::Bitmap* bm = Gdiplus::Bitmap::FromStream(st);
        if (bm && bm->GetLastStatus() == Gdiplus::Ok) {
            int w = (int)bm->GetWidth(), h = (int)bm->GetHeight();
            Gdiplus::Rect rc(0, 0, w, h);
            Gdiplus::BitmapData bd;
            if (bm->LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bd) == Gdiplus::Ok) {
                out = (unsigned char*)malloc((size_t)w * h * 4);
                if (out) {
                    // 透明键: S形象约定一律用"调色板 0 号色"做透明键(BMP/JPG/PNG 虽不含调色板,
                    // 但背景按此色填充)。g_unitPal 存 [B,G,R]; 加 ±8 容差吸收真彩图洋红色差。
                    int kB = g_unitPal[0][0], kG = g_unitPal[0][1], kR = g_unitPal[0][2];
                    for (int y = 0; y < h; y++) {
                        const unsigned char* sr = (const unsigned char*)bd.Scan0 + y * bd.Stride;
                        unsigned char* dr = out + (size_t)y * w * 4;
                        for (int x = 0; x < w; x++) {
                            unsigned char B = sr[x * 4 + 0], G = sr[x * 4 + 1], R = sr[x * 4 + 2], A = sr[x * 4 + 3];
                            if (abs((int)B - kB) <= 8 && abs((int)G - kG) <= 8 && abs((int)R - kR) <= 8) A = 0;  // 调色板0号色 → 透明
                            dr[x * 4 + 0] = (unsigned char)(B * A / 255);  // 预乘 BGRA
                            dr[x * 4 + 1] = (unsigned char)(G * A / 255);
                            dr[x * 4 + 2] = (unsigned char)(R * A / 255);
                            dr[x * 4 + 3] = A;
                        }
                    }
                    *outW = w; *outH = h;
                }
                bm->UnlockBits(&bd);
            }
        }
        if (bm) delete bm;
        st->Release();
    }
    GlobalFree(hg);
    return out;
}

// 从已解码的预乘 BGRA 精灵表切出第 frameIdx 帧(sz×sz)为顶向下 32bpp DIBSection。
static HBITMAP MakeFrameFromBGRA(const unsigned char* sheet, int sheetW, int sheetH, int frameIdx, int sz, bool flip, int* outBotPad) {
    if (outBotPad) *outBotPad = 0;
    if (!sheet || sz > sheetW) return nullptr;
    int y0 = frameIdx * sz;
    if (y0 + sz > sheetH) return nullptr;
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bmp) return nullptr;
    unsigned char* p = (unsigned char*)bits;
    int maxy = -1;
    for (int yy = 0; yy < sz; yy++) {
        for (int xx = 0; xx < sz; xx++) {
            int sx = flip ? (sz - 1 - xx) : xx;
            const unsigned char* s = sheet + (((size_t)(y0 + yy) * sheetW) + sx) * 4;
            int o = (yy * sz + xx) * 4;
            p[o] = s[0]; p[o + 1] = s[1]; p[o + 2] = s[2]; p[o + 3] = s[3];
            if (s[3] != 0 && yy > maxy) maxy = yy;
        }
    }
    if (outBotPad) *outBotPad = (maxy < 0) ? 0 : (sz - 1 - maxy);
    return bmp;
}

// 加载一个 e5 文件中某精灵的指定帧组: 按首字节自动区分裸像素 / 压缩(BMP/PNG/JPG)。
static void LoadFrameGroup(const char* file, int spriteId, HBITMAP* out, const int* frames, int nframes, int sz, bool flip, int* pad) {
    unsigned int len = 0;
    unsigned char* raw = LoadUnitEntry(file, spriteId, &len);
    if (!raw) return;
    unsigned char b0 = (len > 0) ? raw[0] : 0;
    if (b0 == 0x42 || b0 == 0x89 || b0 == 0xFF) {       // 压缩格式
        int sw = 0, sh = 0;
        unsigned char* sheet = DecodeSheetToBGRA(raw, len, &sw, &sh);
        if (sheet) {
            for (int i = 0; i < nframes; i++) out[i] = MakeFrameFromBGRA(sheet, sw, sh, frames[i], sz, flip, &pad[i]);
            free(sheet);
        }
    } else {                                            // 256色裸索引像素
        for (int i = 0; i < nframes; i++) out[i] = MakeFrameDIB(raw, len, frames[i], sz, flip, &pad[i]);
    }
    free(raw);
}

// 精灵帧在各 E5 表中的源序号(均为"朝右"方向; 朝左的一方镜像即可)
//  Unit_mov.e5: 0,1=朝下 2,3=朝上 4,5=朝右行走 ...
//  Unit_atk.e5: 0-3=朝左 4-7=朝上 8-11=朝右挥砍
//  Unit_spc.e5: 0=朝下 1=朝上 2,3,4=朝右受击(中招/击退/起身)
static const int MOV_WALK[2] = { 4, 5 };
static const int ATK_RIGHT[4] = { 8, 9, 10, 11 };
static const int SPC_RIGHT[3] = { 2, 3, 4 };

// 一方的精灵集 (源帧均朝右; flip=true 镜像为朝左)
struct UnitSprites {
    HBITMAP walk[2];  // 48×48 踏步行走(默认状态)
    HBITMAP atk[4];   // 64×64 挥砍
    HBITMAP spc[3];   // 48×48 受击反应
    int walkPad[2];   // 各帧脚部到画布底边的空行数(用于地面对齐)
    int atkPad[4];
    int spcPad[3];
    bool flip;
};
static UnitSprites g_lSpr = { {0,0}, {0,0,0,0}, {0,0,0}, {0,0}, {0,0,0,0}, {0,0,0}, false };  // 左单位朝右, 不镜像
static UnitSprites g_rSpr = { {0,0}, {0,0,0,0}, {0,0,0}, {0,0}, {0,0,0,0}, {0,0,0}, true  };  // 右单位朝左, 镜像
// 2v2 搭档精灵集(副将), flip 在加载时按所属方设定
static UnitSprites g_lSpr2 = { {0,0}, {0,0,0,0}, {0,0,0}, {0,0}, {0,0,0,0}, {0,0,0}, false };
static UnitSprites g_rSpr2 = { {0,0}, {0,0,0,0}, {0,0,0}, {0,0}, {0,0,0,0}, {0,0,0}, true  };

static void FreeSprites(UnitSprites& s) {
    for (int i = 0; i < 2; i++) { if (s.walk[i]) DeleteObject(s.walk[i]); s.walk[i] = nullptr; }
    for (int i = 0; i < 4; i++) { if (s.atk[i])  DeleteObject(s.atk[i]);  s.atk[i]  = nullptr; }
    for (int i = 0; i < 3; i++) { if (s.spc[i])  DeleteObject(s.spc[i]);  s.spc[i]  = nullptr; }
}

static void LoadSprites(UnitSprites& s, int spriteId, bool flip) {
    FreeSprites(s);
    s.flip = flip;
    LoadFrameGroup("Unit_mov.e5", spriteId, s.walk, MOV_WALK, 2, MOV_SPR, flip, s.walkPad);
    LoadFrameGroup("Unit_atk.e5", spriteId, s.atk, ATK_RIGHT, 4, ATK_SPR, flip, s.atkPad);
    LoadFrameGroup("Unit_spc.e5", spriteId, s.spc, SPC_RIGHT, 3, SPC_SPR, flip, s.spcPad);
}

// 按固定缩放绘制精灵帧, 使角色在不同画布尺寸(48/64)间保持一致大小。
// (cx,by)=地面锚点(脚底中心); botPad=该帧画布底部空行数, 据此下移使脚部落在 by。
#define SPR_SCALE 2
static void BlitSprite(HDC hdc, HBITMAP frame, int cx, int by, int sz, int botPad) {
    if (!frame) return;
    HDC src = CreateCompatibleDC(hdc);
    HBITMAP osb = (HBITMAP)SelectObject(src, frame);
    int dw = sz * SPR_SCALE, dh = sz * SPR_SCALE;
    int dx = cx - dw / 2;
    int dy = by - dh + botPad * SPR_SCALE;  // 抵消画布底部空白, 脚部贴地
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    AlphaBlend(hdc, dx, dy, dw, dh, src, 0, 0, sz, sz, bf);
    SelectObject(src, osb);
    DeleteDC(src);
}

// ============================================================================
//  天地人单挑 — 卡牌核心
//   玩家控制左方; 右方为 AI。每回合双方各持 5 张牌, 每张牌有属性(天/地/人)与数值(1-9)。
//   玩家选若干同属性牌"暗出", 出牌后 AI 同时选其最优同属性组, 翻牌 PK:
//     互克: 天克地、地克人、人克天 → 克方获胜; 同属性比数值和; 平局无伤害。
//   伤害 = 胜方牌面和 × (0.5 + 胜方士气/100 + 胜方爆发力/200); 强攻无视互克强制玩家胜。
//   士气/爆发力为武将固定面板值, 单挑中只作静态系数, 不增减。
// ============================================================================
enum Attr {
    A_TIAN = 0, A_DI = 1, A_REN = 2,   // 基础单属性
    A_TIANDI = 3,   // 天地: 视作天/地
    A_TIANREN = 4,  // 天人: 视作天/人
    A_DIREN = 5,    // 地人: 视作地/人
    A_HUANG = 6,    // 皇: 视作天/地/人 全属性
    // 绝招卡(7-10): 非攻击牌, 须搭配普通攻击牌打出, 每次出牌只能带1张
    A_PARRY = 7,    // 弹反: 翻转克制并清0己方判定点数(以小博大)
    A_LETHAL = 8,   // 必杀: 己方出牌点数翻倍(影响比点与伤害)
    A_GUARD = 9,    // 固守: 本回合若挨打, 受伤减半
    A_PLUNDER = 10  // 掠夺: 随机删对方本回合出的1张攻击牌(对方仅1张时不删)
};
static const wchar_t* ATTR_NAME[11] = { L"天", L"地", L"人", L"天地", L"天人", L"地人", L"皇", L"弹反", L"必杀", L"固守", L"掠夺" };
static bool IsVariant(int a) { return a >= A_TIANDI && a <= A_HUANG; }
static bool IsSkill(int a) { return a >= A_PARRY && a <= A_PLUNDER; }
// 绝招卡牌面中央显示的提示字
static const wchar_t* SkillGlyph(int a) {
    switch (a) { case A_PARRY: return L"反"; case A_LETHAL: return L"杀";
                 case A_GUARD: return L"守"; case A_PLUNDER: return L"夺"; }
    return L"";
}
// 属性覆盖的基础属性位掩码 (bit0=天 bit1=地 bit2=人)
static int AttrMask(int a) {
    switch (a) {
        case A_TIAN:    return 0b001;
        case A_DI:      return 0b010;
        case A_REN:     return 0b100;
        case A_TIANDI:  return 0b011;
        case A_TIANREN: return 0b101;
        case A_DIREN:   return 0b110;
        case A_HUANG:   return 0b111;
    }
    return 0;
}

struct Card { int attr; int val; };
struct Hand { Card c[HAND_MAX]; bool sel[HAND_MAX]; int n; }; // n=实际手牌数(由敏捷决定)
static Hand g_lHand, g_rHand;

struct Played { int attr; int sum; int n; int nskill; int skills[2]; }; // skills/nskill: 本次携带的绝招(0~2张)
static Played g_lPlay = { 0,0,0,0,{-1,-1} }, g_rPlay = { 0,0,0,0,{-1,-1} };

// 出牌是否携带某绝招
static bool PlayHasSkill(const Played& p, int s) { for (int i = 0; i < p.nskill; i++) if (p.skills[i] == s) return true; return false; }
// 绝招数组是否含某绝招
static bool HasSk(const int* a, int n, int s) { for (int i = 0; i < n; i++) if (a[i] == s) return true; return false; }

// 翻牌/策略状态
static bool g_revealed   = false;  // 本回合是否已翻牌(显示双方出牌)
static bool g_peek       = false;  // 看穿: 显示 AI 全部手牌
static bool g_rVis[HAND_MAX] = { false };  // 本回合对方哪些牌对玩家可见(随机, 发牌时刷新)
static bool g_forceWin   = false;  // 强攻已激活(无视互克)
static const wchar_t* g_clashText = nullptr; // 翻牌结果提示

static int RandRange(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

// 发 cnt 张随机牌(cnt 由敏捷决定); 余下槽位标记为无效(attr=-1)。
// luck 影响变异牌与弹反牌出现概率; wu 影响普通牌点数倾向(高武→更易抽到高点数)。
// 抽一张随机牌写入 c。luck 决定变异牌/绝招牌概率, wu 决定普通牌点数倾向。
// 千分比命中区间: [0,varP)=变异牌, [varP,varP+skillP)=绝招牌, 其余=普通牌。
// 绝招只从该角色固有绝招池(skills/nskill)中产生; 无固有绝招则该区间退化为普通牌。
static void DrawOneCard(Card& c, int luck, int wu, const int* skills, int nskill) {
    int varP   = 5 + luck * 25 / 100;     // 变异: 运0=5‰, 运100=30‰
    int skillP = (nskill > 0) ? (30 + luck * 70 / 100) : 0;  // 绝招: 运0=30‰, 运100=100‰
    int roll = rand() % 1000;
    if (roll < varP) {
        int r = rand() % 100;
        int va = (r < 10) ? A_HUANG : A_TIANDI + (r % 3);  // 皇10%, 其余三种各30%
        c.attr = va; c.val = 10 + rand() % 6;               // 变异牌随机 10~15 点
    } else if (roll < varP + skillP) {
        c.attr = skills[rand() % nskill]; c.val = 0;        // 绝招牌(仅限固有绝招)
    } else {
        c.attr = rand() % 3; c.val = RollCardVal(wu);
    }
}

// 发 cnt 张随机牌(cnt 由敏捷决定); 余下槽位标记为无效(attr=-1)。
static void DealHandN(Hand& h, int cnt, int luck, int wu, const int* skills, int nskill) {
    if (cnt < 1) cnt = 1; if (cnt > HAND_MAX) cnt = HAND_MAX;
    h.n = cnt;
    for (int i = 0; i < HAND_MAX; i++) {
        if (i < cnt) DrawOneCard(h.c[i], luck, wu, skills, nskill);
        else { h.c[i].attr = -1; h.c[i].val = 0; }
        h.sel[i] = false;
    }
}

// 手上是否有可出的攻击牌(普通/变异)。全是绝招牌则无法出牌。
static bool HasAttackCard(const Hand& h) {
    for (int i = 0; i < h.n; i++) if (h.c[i].attr >= 0 && !IsSkill(h.c[i].attr)) return true;
    return false;
}
// 三国志12式"重摸": 若手上无可出攻击牌(全绝招或已打光), 按满额 cnt 整副重发直到有牌可打。
static void EnsurePlayable(Hand& h, int cnt, int luck, int wu, const int* skills, int nskill) {
    int guard = 0;
    while (!HasAttackCard(h) && guard++ < 20) DealHandN(h, cnt, luck, wu, skills, nskill);
}
static void ClearSel(Hand& h) { for (int i = 0; i < h.n; i++) h.sel[i] = false; }

// 刷新"对玩家可见的对方牌": 按双方敏捷差决定可见张数, 随机挑选标记(每次发牌时调用, 回合内固定)。
static void RefreshVisibleFoe() {
    for (int i = 0; i < HAND_MAX; i++) g_rVis[i] = false;
    int order[HAND_MAX]; for (int i = 0; i < g_rHand.n; i++) order[i] = i;
    for (int i = g_rHand.n - 1; i > 0; i--) { int j = rand() % (i + 1); int t = order[i]; order[i] = order[j]; order[j] = t; }
    int vis = VisibleCount(g_left.ag, g_right.ag); if (vis > g_rHand.n) vis = g_rHand.n;
    for (int k = 0; k < vis; k++) g_rVis[order[k]] = true;
}

// 移除本回合打出(选中)的牌: 打几张少几张, 剩余牌前移压缩; 不补牌。
static void RemovePlayed(Hand& h) {
    int w = 0;
    for (int i = 0; i < h.n; i++) {
        if (h.sel[i]) continue;            // 打出的牌丢弃
        h.c[w] = h.c[i]; h.sel[w] = false; w++;
    }
    h.n = w;
    for (int i = w; i < HAND_MAX; i++) { h.c[i].attr = -1; h.c[i].val = 0; h.sel[i] = false; }
}

// 天克地、地克人、人克天; flip=true 时关系翻转(弹反: 以小攻大、被克反杀)。
static bool Beats(int a, int b, bool flip) {
    bool n = (((a + 1) % 3) == b);
    return flip ? (((b + 1) % 3) == a) : n;
}

// 翻牌判定: 返回 0=左胜 1=右胜 -1=平。
// 变异牌按掩码处理: 掩码相交(含同属性) → 比点数和; 不相交 → 按各自基础属性克制。
//   皇(全属性)与任何牌都相交 → 永远比点数。点数相等则平。
static int JudgeWinner(int la, int lsum, int ra, int rsum, bool flip) {
    int lm = AttrMask(la), rm = AttrMask(ra);
    if (lm & rm) {   // 属性相交 → 同属性比点数
        return (lsum > rsum) ? 0 : (rsum > lsum) ? 1 : -1;
    }
    // 不相交: 用各自基础属性判克制 (变异牌不相交的情形, 取其掩码最低位作代表基础属性)
    int lb = la, rb = ra;
    if (IsVariant(la)) { for (int k = 0; k < 3; k++) if (lm & (1 << k)) { lb = k; break; } }
    if (IsVariant(ra)) { for (int k = 0; k < 3; k++) if (rm & (1 << k)) { rb = k; break; } }
    return Beats(lb, rb, flip) ? 0 : 1;
}

// AI 选最优攻击组: 比较"各基础属性全出"与"单张变异牌"的点数, 取最大者。
// 同时在手牌上标记已选(sel), 供回合结束补抽。返回是否打出变异牌。
static bool AiPickAttack(Hand& h, Played& p) {
    ClearSel(h);
    int sum[3] = { 0,0,0 }, cnt[3] = { 0,0,0 };
    int bestVarIdx = -1, bestVarVal = -1;
    for (int i = 0; i < h.n; i++) {
        int a = h.c[i].attr;
        if (a < 0 || IsSkill(a)) continue;   // 跳过无效牌与绝招牌
        if (IsVariant(a)) {
            if (h.c[i].val > bestVarVal) { bestVarVal = h.c[i].val; bestVarIdx = i; }
        } else {
            sum[a] += h.c[i].val; cnt[a]++;
        }
    }
    int best = 0;
    for (int a = 1; a < 3; a++) if (sum[a] > sum[best]) best = a;
    p.nskill = 0;
    // 变异牌(单张高点)通常优于普通组合, 点数更高则出变异牌
    if (bestVarIdx >= 0 && bestVarVal >= sum[best]) {
        p.attr = h.c[bestVarIdx].attr; p.sum = bestVarVal; p.n = 1;
        h.sel[bestVarIdx] = true;
        return true;
    }
    p.attr = best; p.sum = sum[best]; p.n = cnt[best];
    for (int i = 0; i < h.n; i++) if (h.c[i].attr == best) h.sel[i] = true;
    return false;
}

// 策略型选牌: AI 随机抽看对方任意 foeVis 张牌(不暴露看了哪几张), 预测对方最可能打出的基础属性,
// 优先打克制属性直接判胜(克制为非相交关系, 不比点数); 否则退回最大点/变异牌。
//   天克地(0→1)、地克人(1→2)、人克天(2→0); 克 predAttr 的属性 = (predAttr+2)%3。
static bool AiPickAttackSmart(Hand& h, const Hand& foe, int foeVis, Played& p) {
    // 1) 预测对方出牌: 随机抽看任意 foeVis 张(而非固定前几张, 防止玩家反推 AI 视野)
    int vis = foeVis; if (vis > foe.n) vis = foe.n;
    int order[HAND_MAX]; for (int i = 0; i < foe.n; i++) order[i] = i;
    for (int i = foe.n - 1; i > 0; i--) { int j = rand() % (i + 1); int t = order[i]; order[i] = order[j]; order[j] = t; }
    int fsum[3] = { 0,0,0 }; int fbestVar = -1;
    for (int k = 0; k < vis; k++) {
        int i = order[k];
        int a = foe.c[i].attr;
        if (a < 0 || IsSkill(a)) continue;
        if (IsVariant(a)) { if (foe.c[i].val > fbestVar) fbestVar = foe.c[i].val; }
        else fsum[a] += foe.c[i].val;
    }
    int predAttr = 0; for (int a = 1; a < 3; a++) if (fsum[a] > fsum[predAttr]) predAttr = a;
    bool predBasic = (fsum[predAttr] > 0) && (fsum[predAttr] >= fbestVar); // 普通组比变异强→可被克制

    // 2) 统计自己手牌
    int sum[3] = { 0,0,0 }, cnt[3] = { 0,0,0 };
    int bestVarIdx = -1, bestVarVal = -1;
    for (int i = 0; i < h.n; i++) {
        int a = h.c[i].attr;
        if (a < 0 || IsSkill(a)) continue;
        if (IsVariant(a)) { if (h.c[i].val > bestVarVal) { bestVarVal = h.c[i].val; bestVarIdx = i; } }
        else { sum[a] += h.c[i].val; cnt[a]++; }
    }
    int best = 0; for (int a = 1; a < 3; a++) if (sum[a] > sum[best]) best = a;

    ClearSel(h);
    p.nskill = 0;

    // 3) 克制策略: 预测对方打基础属性且自己持克制牌 → 打克制牌(非相交直接判胜)
    int cb = (predAttr + 2) % 3;
    if (predBasic && sum[cb] > 0) {
        // 但若同时自己最大点属性 == cb 同种, 顺势; 若预测对方很可能改打克制 cb 的属性,
        // 仍以克制为主(信息有限, 取确定性胜势)。
        p.attr = cb; p.sum = sum[cb]; p.n = cnt[cb];
        for (int i = 0; i < h.n; i++) if (h.c[i].attr == cb) h.sel[i] = true;
        return false;
    }

    // 4) 退回: 变异牌(单张高点)优先, 否则最大点组
    if (bestVarIdx >= 0 && bestVarVal >= sum[best]) {
        p.attr = h.c[bestVarIdx].attr; p.sum = bestVarVal; p.n = 1;
        h.sel[bestVarIdx] = true;
        return true;
    }
    p.attr = best; p.sum = sum[best]; p.n = cnt[best];
    for (int i = 0; i < h.n; i++) if (h.c[i].attr == best) h.sel[i] = true;
    return false;
}
// 按局势构造偏好顺序, 取手上持有的、互不重复的前 maxSkills 种绝招, 标记 sel 并写入 outSkills。返回选中数。
static int AiChooseSkill(Hand& h, int pAttr, int pSum, int pCnt, int aAttr, int aSum, int maxSkills, int* outSkills) {
    int idx[11]; for (int k = 0; k < 11; k++) idx[k] = -1;
    for (int i = 0; i < h.n; i++) { int a = h.c[i].attr; if (IsSkill(a) && idx[a] < 0) idx[a] = i; }

    bool intersect = (AttrMask(pAttr) & AttrMask(aAttr)) != 0;
    int base = JudgeWinner(pAttr, pSum, aAttr, aSum, false); // 0玩家胜 1AI胜 -1平

    // 按局势构造偏好顺序(越靠前越想用)
    int pref[4]; int pn = 0;
    if (base == 0 && !intersect) {
        // 被克制将告负: 弹反翻盘 → 固守减伤 → 掠夺削点
        pref[pn++] = A_PARRY; pref[pn++] = A_GUARD; if (pCnt >= 2) pref[pn++] = A_PLUNDER;
    } else if (base == 0 && intersect) {
        // 同属性比点将告负: 必杀翻盘(翻倍能反超时) → 掠夺削点 → 固守减伤
        if (aSum * 2 > pSum) pref[pn++] = A_LETHAL;
        if (pCnt >= 2) pref[pn++] = A_PLUNDER;
        pref[pn++] = A_GUARD;
        pref[pn++] = A_LETHAL;   // 兜底
    } else {
        // 占优或平局: 必杀加大伤害/破平 → 掠夺 → 固守
        pref[pn++] = A_LETHAL; if (pCnt >= 2) pref[pn++] = A_PLUNDER; pref[pn++] = A_GUARD;
    }

    int cnt = 0;
    for (int k = 0; k < pn && cnt < maxSkills; k++) {
        int s = pref[k];
        if (idx[s] < 0) continue;                 // 手上没有该绝招
        bool dup = false; for (int j = 0; j < cnt; j++) if (outSkills[j] == s) dup = true;
        if (dup) continue;                        // 已选同种(偏好表兜底重复)
        h.sel[idx[s]] = true; outSkills[cnt++] = s;
    }
    return cnt;
}

// ============================================================================
//  回合战斗状态机
//   翻牌结算后由若干"步"组成的队列驱动, 定时器逐帧推进胜方挥砍/负方受击动画。
// ============================================================================
enum ActKind { AK_ATTACK, AK_HIT };
struct Step { int actor; ActKind kind; int dmg; }; // actor:0左1右; HIT步对 actor 自身扣 dmg

static Step g_q[8];
static int  g_qN = 0, g_qI = 0;     // 队列长度 / 当前步
static int  g_frame = 0, g_subTick = 0; // 当前步内帧 / 帧内子计时
static bool g_busy = false;         // 行动播放中
static int  g_idlePhase = 0, g_idleTick = 0;
static const wchar_t* g_result = nullptr;  // 胜负文字, 非空=结束
static int  g_dmgVal = 0, g_dmgSide = 0, g_dmgTick = 0; // 漂浮伤害
static int  g_holdTick = 0;          // 翻牌后停顿计时(给玩家看清双方出牌再开打)
static int  g_winSide  = -2;         // 本回合胜方: 0左 1右 -1平 -2未判定(高亮用)

static HWND g_btn[5] = { 0, 0, 0, 0, 0 };  // 出牌/看穿/重抽/强攻/逃跑

// 是否已选中至少1张攻击牌(绝招牌不算可出牌)
static bool SelHasAttack(const Hand& h) {
    for (int i = 0; i < h.n; i++) if (h.sel[i] && !IsSkill(h.c[i].attr)) return true;
    return false;
}

// 按钮可用性: 翻牌动画中或战斗结束则除逃跑外全禁用。
static void UpdateButtons() {
    bool idle = (!g_busy && !g_result && !g_revealed);
    bool human = idle && !g_autoLeft;   // 观战模式禁用玩家操作(仅保留逃跑/退出)
    bool hasSel = human && SelHasAttack(g_lHand);
    if (g_btn[0]) EnableWindow(g_btn[0], hasSel);                                  // 出牌
    if (g_btn[1]) EnableWindow(g_btn[1], human && !g_peek && g_left.mp >= 5);      // 看穿
    if (g_btn[2]) EnableWindow(g_btn[2], human && g_left.mp >= 8);                 // 重抽
    if (g_btn[3]) EnableWindow(g_btn[3], human && !g_forceWin && g_left.mp >= 12); // 强攻
    if (g_btn[4]) EnableWindow(g_btn[4], TRUE);                                    // 逃跑/退出
}

static const int TICKS_PER_FRAME = 2;

static void ApplyHit(int side, int dmg) {
    Combatant& c = (side == 0) ? g_left : g_right;
    c.hp -= dmg; if (c.hp < 0) c.hp = 0;
    g_dmgVal = dmg; g_dmgSide = side; g_dmgTick = 14;
}

static void StartStep() {
    g_frame = 0; g_subTick = 0;
    if (g_qI < g_qN && g_q[g_qI].kind == AK_HIT)
        ApplyHit(g_q[g_qI].actor, g_q[g_qI].dmg);  // 受击瞬间扣血
}

static void EndTurn() {
    g_busy = false; g_qN = g_qI = 0;
    g_round++;
    if (g_left.hp <= 0)            g_result = L"战败…";
    else if (g_right.hp <= 0)      g_result = L"胜利!";
    else if (g_round > g_roundMax) g_result = (g_left.hp >= g_right.hp) ? L"判定胜!" : L"判定负…";
    if (g_result) {
        // 判定本场胜方(供锦标赛): 0=左 1=右
        if (g_left.hp <= 0)        g_matchWinner = 1;
        else if (g_right.hp <= 0)  g_matchWinner = 0;
        else                       g_matchWinner = (g_left.hp >= g_right.hp) ? 0 : 1;
    }
    if (!g_result) {
        // 进入下一回合: 收起翻牌
        g_revealed = false; g_peek = false; g_clashText = nullptr;
        g_winSide = -2;
        if (g_autoLeft) g_peek = true;   // 观战模式: 双方始终明牌
        // 打出的牌消耗掉(打几张少几张); 每隔 REDRAW_PERIOD 回合整副重发(三国志12式)
        if (g_round % REDRAW_PERIOD == 1) {
            DealHandN(g_lHand, HandCount(g_left.ag),  g_left.luck,  g_left.wu,  g_left.skills,  g_left.nskill);
            DealHandN(g_rHand, HandCount(g_right.ag), g_right.luck, g_right.wu, g_right.skills, g_right.nskill);
        } else {
            RemovePlayed(g_lHand);
            RemovePlayed(g_rHand);
        }
        // 牌打光或无可出攻击牌 → 按满额自动重摸
        EnsurePlayable(g_lHand, HandCount(g_left.ag),  g_left.luck,  g_left.wu,  g_left.skills,  g_left.nskill);
        EnsurePlayable(g_rHand, HandCount(g_right.ag), g_right.luck, g_right.wu, g_right.skills, g_right.nskill);
        RefreshVisibleFoe();   // 重新随机本回合对玩家可见的对方牌
    }
}

// 推进一帧动画; 返回 true 表示场景需重绘。
static bool TickAnim() {
    if (g_dmgTick > 0) g_dmgTick--;
    // 翻牌停顿: 给玩家时间看清双方出牌与胜负, 停顿结束再开始播放攻击
    if (g_holdTick > 0) {
        g_holdTick--;
        if (g_holdTick == 0 && g_qN > 0) { g_busy = true; StartStep(); }
        return true;
    }
    if (!g_busy) {
        if (++g_idleTick >= 4) { g_idleTick = 0; g_idlePhase ^= 1; return true; }
        return (g_dmgTick >= 0);
    }
    if (++g_subTick < TICKS_PER_FRAME) return true;
    g_subTick = 0; g_frame++;
    int nf = (g_q[g_qI].kind == AK_ATTACK) ? 4 : 3;
    if (g_frame >= nf) {
        g_qI++;
        if (g_qI >= g_qN) EndTurn();
        else StartStep();
    }
    return true;
}

// 出牌结算: 玩家打出已选同属性攻击牌(可附带1张绝招牌), AI 同时选最优组并反应式选绝招, 翻牌 PK。
// 绝招结算顺序: 必杀翻倍 → 掠夺削对方出牌 → 弹反清0判定点数+克制翻转 → 判定 → 伤害 → 固守减半负方受伤。
static void CommitPlay() {
    if (g_busy || g_result || g_revealed) return;

    // 汇总玩家出牌: 攻击牌点数逐张收集, 绝招牌单独记录(队伍可带2张, 须不同种, 已由选择逻辑保证)
    int lVals[HAND_MAX]; int lvn = 0; int pattr = -1;
    int lSkills[2]; int lns = 0;
    for (int i = 0; i < g_lHand.n; i++) if (g_lHand.sel[i]) {
        int a = g_lHand.c[i].attr;
        if (IsSkill(a)) { if (lns < 2) lSkills[lns++] = a; continue; }
        pattr = a; lVals[lvn++] = g_lHand.c[i].val;
    }
    if (lvn == 0) return;   // 无攻击牌不可出

    // AI 选攻击组(标记sel) + 收集其出牌点数
    // AI 看到玩家若干张牌(由敏捷差决定), 据此做克制推演
    AiPickAttackSmart(g_rHand, g_lHand, VisibleCount(g_right.ag, g_left.ag), g_rPlay);
    int rattr = g_rPlay.attr;
    int rVals[HAND_MAX]; int rvn = 0;
    for (int i = 0; i < g_rHand.n; i++) if (g_rHand.sel[i]) {
        int a = g_rHand.c[i].attr;
        if (!IsSkill(a)) rVals[rvn++] = g_rHand.c[i].val;
    }
    int lBaseSum = 0; for (int i = 0; i < lvn; i++) lBaseSum += lVals[i];
    int rBaseSum = 0; for (int i = 0; i < rvn; i++) rBaseSum += rVals[i];
    // AI 反应式选绝招(基于双方基础出牌, 不知玩家绝招); 队伍可带2张
    int rSkills[2];
    int rns = AiChooseSkill(g_rHand, pattr, lBaseSum, lvn, rattr, rBaseSum, TeamSize(g_right), rSkills);

    g_revealed = true; g_peek = true;  // 翻牌后双方均明示

    bool lLethal = HasSk(lSkills, lns, A_LETHAL), rLethal = HasSk(rSkills, rns, A_LETHAL);
    bool lGuard  = HasSk(lSkills, lns, A_GUARD),  rGuard  = HasSk(rSkills, rns, A_GUARD);
    bool lPlunder= HasSk(lSkills, lns, A_PLUNDER),rPlunder= HasSk(rSkills, rns, A_PLUNDER);
    bool lParry  = HasSk(lSkills, lns, A_PARRY),  rParry  = HasSk(rSkills, rns, A_PARRY);

    // 1) 必杀: 己方出牌点数翻倍
    if (lLethal) for (int i = 0; i < lvn; i++) lVals[i] *= 2;
    if (rLethal) for (int i = 0; i < rvn; i++) rVals[i] *= 2;
    // 2) 掠夺: 随机删对方本回合出的1张攻击牌(对方≥2张才删)
    if (lPlunder && rvn >= 2) { int d = rand() % rvn; for (int i = d; i < rvn - 1; i++) rVals[i] = rVals[i + 1]; rvn--; }
    if (rPlunder && lvn >= 2) { int d = rand() % lvn; for (int i = d; i < lvn - 1; i++) lVals[i] = lVals[i + 1]; lvn--; }

    int lSum = 0; for (int i = 0; i < lvn; i++) lSum += lVals[i];
    int rSum = 0; for (int i = 0; i < rvn; i++) rSum += rVals[i];
    g_lPlay.attr = pattr; g_lPlay.sum = lSum; g_lPlay.n = lvn; g_lPlay.nskill = lns;
    for (int i = 0; i < lns; i++) g_lPlay.skills[i] = lSkills[i];
    g_rPlay.attr = rattr; g_rPlay.sum = rSum; g_rPlay.n = rvn; g_rPlay.nskill = rns;
    for (int i = 0; i < rns; i++) g_rPlay.skills[i] = rSkills[i];

    // 3) 弹反: 判定点数清0 + 克制翻转(双方弹反则抵消)
    bool flip = (lParry != rParry);
    int lJudge = lParry ? 0 : lSum;
    int rJudge = rParry ? 0 : rSum;

    // 4) 判定胜方: 0=玩家 1=AI -1=平
    int winner;
    if (g_forceWin) winner = 0;
    else winner = JudgeWinner(pattr, lJudge, rattr, rJudge, flip);

    const wchar_t* note = flip ? L"弹反!克制翻转" : nullptr;

    g_qN = g_qI = 0;
    if (winner < 0) {
        g_clashText = note ? note : L"平局";
        g_q[g_qN++] = { 0, AK_ATTACK, 0 };  // 空挥占位, 给玩家时间看清平局翻牌
    } else {
        // 5) 伤害 = 胜方实际出牌点数和 × 胜方队伍人数(2人队伤害翻倍, 与累加HP保持节奏)
        int dmg = (winner == 0) ? lSum : rSum;
        dmg *= TeamSize((winner == 0) ? g_left : g_right);
        // 6) 固守: 负方持固守 → 受伤减半
        bool loserGuard = (winner == 0) ? rGuard : lGuard;
        if (loserGuard) dmg = (dmg + 1) / 2;
        if (dmg < 1) dmg = 1;   // 保底1点
        if (note) g_clashText = note;
        else if (loserGuard) g_clashText = (winner == 0) ? L"我方克制!(固守)" : L"对方克制!(固守)";
        else g_clashText = (winner == 0) ? L"我方克制!" : L"对方克制!";
        // 动画: 胜方挥砍, 负方受击扣血
        g_q[g_qN++] = { winner,      AK_ATTACK, 0 };
        g_q[g_qN++] = { 1 - winner,  AK_HIT,    dmg };
    }
    g_forceWin = false;
    g_winSide = winner;
    // 先停顿(不立即播放攻击), 让玩家看清双方翻牌与胜负, 停顿结束后由 TickAnim 开打
    g_holdTick = 22;
    g_busy = false;
}

// 策略: 看穿(5MP 显示AI手牌) / 重抽(8MP 重发本方手牌) / 强攻(12MP 无视互克)
static void DoPeek() {
    if (g_left.mp < 5 || g_peek) return;
    g_left.mp -= 5; g_peek = true;
}
static void DoRedraw() {
    if (g_left.mp < 8) return;
    g_left.mp -= 8; DealHandN(g_lHand, HandCount(g_left.ag), g_left.luck, g_left.wu, g_left.skills, g_left.nskill);
    EnsurePlayable(g_lHand, HandCount(g_left.ag), g_left.luck, g_left.wu, g_left.skills, g_left.nskill);
}
static void DoForce() {
    if (g_left.mp < 12 || g_forceWin) return;
    g_left.mp -= 12; g_forceWin = true;
}

// ============================================================================
//  锦标赛引擎接口: 读人物 / 分配绝招 / 无界面模拟 / 观战自动出牌
// ============================================================================
// 绝招覆盖注册表: 锦标赛等场景按 DataID 临时指定 1~2 个绝招, 命中则优先于哈希。
// 未设置(g_skillOvN<0)时回落到确定性哈希分配。
#define SKILLOV_MAX 1024
static int g_skillOv[SKILLOV_MAX][2];
static int g_skillOvN[SKILLOV_MAX] = { 0 };   // 0 表示未初始化; -1=无覆盖; 1/2=覆盖张数

void DuelClearSkillOverrides() {
    for (int i = 0; i < SKILLOV_MAX; ++i) g_skillOvN[i] = -1;
}
void DuelSetSkillOverride(int dataId, const int* skills, int nskill) {
    if (dataId < 0 || dataId >= SKILLOV_MAX) return;
    if (nskill < 1) nskill = 1; if (nskill > 2) nskill = 2;
    g_skillOv[dataId][0] = skills[0];
    g_skillOv[dataId][1] = (nskill >= 2) ? skills[1] : skills[0];
    g_skillOvN[dataId] = nskill;
}

// 按 DataID 分配固有绝招(A_PARRY..A_PLUNDER)。
// 若该 DataID 有覆盖(锦标赛随机分配)则用覆盖值; 否则确定性哈希(同角色每次一致)。
void DuelAssignSkills(int dataId, int* outSkills, int* outNskill) {
    if (dataId >= 0 && dataId < SKILLOV_MAX && g_skillOvN[dataId] > 0) {
        outSkills[0] = g_skillOv[dataId][0];
        outSkills[1] = g_skillOv[dataId][1];
        *outNskill = g_skillOvN[dataId];
        return;
    }
    unsigned int h = (unsigned int)dataId * 2654435761u + 0x9E3779B9u;
    int s0 = A_PARRY + (int)(h % 4);
    int s1 = A_PARRY + (int)((h / 4) % 4);
    if (s1 == s0) s1 = A_PARRY + ((s0 - A_PARRY + 1) % 4);
    outSkills[0] = s0; outSkills[1] = s1; *outNskill = 2;
}

// 读取角色名 + 武力; 无效(动态基址未就绪 / 无名字)返回 false。
bool DuelReadGeneral(int dataId, wchar_t* outName, int cap, int* outWu) {
    int hpMax, mpMax, wu, ag, luck;
    if (!ReadGeneralStats(dataId, &hpMax, &mpMax, &wu, &ag, &luck)) return false;
    outName[0] = 0;
    ReadGeneralName(dataId, outName, cap);
    if (outName[0] == 0) return false;     // 无名字视为空槽
    if (outWu) *outWu = wu;
    return true;
}

// 用 DataID 构建一个单人(1v1)战斗单位(读真实五围, 分配绝招)。
static void SimBuildCombatant(int dataId, Combatant& c) {
    c.unitType = L""; c.dataId = dataId; c.dataId2 = -1;
    c.spriteId = c.spriteId2 = 0; c.name[0] = 0;
    c.hpMax = 160; c.mpMax = 40; c.wu = 50; c.ag = 50; c.luck = 50;
    int hpMax, mpMax, wu, ag, luck;
    if (ReadGeneralStats(dataId, &hpMax, &mpMax, &wu, &ag, &luck)) {
        c.hpMax = hpMax; c.mpMax = mpMax; c.wu = wu; c.ag = ag; c.luck = luck;
    }
    c.hp = c.hpMax; c.mp = c.mpMax;
    DuelAssignSkills(dataId, c.skills, &c.nskill);
}

// 一方按 AI 选攻击组并贪心附带绝招; foe/foeVis 给出可见的对方手牌(克制推演), 写入 sel/Played, 收集点数。
static void SimChoose(Hand& h, Combatant& c, const Hand& foe, int foeVis, Played& p, int* vals, int* vn, int* sk, int* skn) {
    AiPickAttackSmart(h, foe, foeVis, p);
    *vn = 0;
    for (int i = 0; i < h.n; i++) if (h.sel[i]) { int a = h.c[i].attr; if (!IsSkill(a)) vals[(*vn)++] = h.c[i].val; }
    int baseSum = 0; for (int i = 0; i < *vn; i++) baseSum += vals[i];
    *skn = AiChooseSkill(h, p.attr, baseSum, *vn, p.attr, baseSum, TeamSize(c), sk);
}

// 结算一次对拼(双方均已选好), 返回胜方 0左/1右/-1平, 并通过 outDmg 给出对负方伤害。
static int SimResolve(int la, int* lv, int lvn, const int* lsk, int lskn, int lTeam,
                      int ra, int* rv, int rvn, const int* rsk, int rskn, int rTeam, int* outDmg) {
    bool lLethal = HasSk(lsk, lskn, A_LETHAL), rLethal = HasSk(rsk, rskn, A_LETHAL);
    bool lGuard = HasSk(lsk, lskn, A_GUARD), rGuard = HasSk(rsk, rskn, A_GUARD);
    bool lPlunder = HasSk(lsk, lskn, A_PLUNDER), rPlunder = HasSk(rsk, rskn, A_PLUNDER);
    bool lParry = HasSk(lsk, lskn, A_PARRY), rParry = HasSk(rsk, rskn, A_PARRY);
    if (lLethal) for (int i = 0; i < lvn; i++) lv[i] *= 2;
    if (rLethal) for (int i = 0; i < rvn; i++) rv[i] *= 2;
    if (lPlunder && rvn >= 2) { int d = rand() % rvn; for (int i = d; i < rvn - 1; i++) rv[i] = rv[i + 1]; rvn--; }
    if (rPlunder && lvn >= 2) { int d = rand() % lvn; for (int i = d; i < lvn - 1; i++) lv[i] = lv[i + 1]; lvn--; }
    int lSum = 0; for (int i = 0; i < lvn; i++) lSum += lv[i];
    int rSum = 0; for (int i = 0; i < rvn; i++) rSum += rv[i];
    bool flip = (lParry != rParry);
    int lJudge = lParry ? 0 : lSum, rJudge = rParry ? 0 : rSum;
    int winner = JudgeWinner(la, lJudge, ra, rJudge, flip);
    *outDmg = 0;
    if (winner >= 0) {
        int dmg = (winner == 0) ? lSum : rSum;
        dmg *= (winner == 0) ? lTeam : rTeam;
        bool loserGuard = (winner == 0) ? rGuard : lGuard;
        if (loserGuard) dmg = (dmg + 1) / 2;
        if (dmg < 1) dmg = 1;
        *outDmg = dmg;
    }
    return winner;
}

// 无界面模拟一整场单挑; 返回 0=左(laId)胜 1=右(raId)胜。
int DuelSimulate(int laId, int raId) {
    Combatant L, R; SimBuildCombatant(laId, L); SimBuildCombatant(raId, R);
    Hand lh, rh;
    DealHandN(lh, HandCount(L.ag), L.luck, L.wu, L.skills, L.nskill);
    DealHandN(rh, HandCount(R.ag), R.luck, R.wu, R.skills, R.nskill);
    EnsurePlayable(lh, HandCount(L.ag), L.luck, L.wu, L.skills, L.nskill);
    EnsurePlayable(rh, HandCount(R.ag), R.luck, R.wu, R.skills, R.nskill);
    int round = 1, roundMax = g_roundMax;
    while (true) {
        Played lp, rp; int lv[HAND_MAX], rv[HAND_MAX], lvn, rvn, lsk[2], rsk[2], lskn, rskn;
        SimChoose(lh, L, rh, VisibleCount(L.ag, R.ag), lp, lv, &lvn, lsk, &lskn);
        SimChoose(rh, R, lh, VisibleCount(R.ag, L.ag), rp, rv, &rvn, rsk, &rskn);
        if (lvn == 0 && rvn == 0) { /* 双方均无攻击牌(极端): 强制重摸 */ }
        else {
            int dmg = 0;
            int winner = SimResolve(lp.attr, lv, lvn, lsk, lskn, TeamSize(L),
                                    rp.attr, rv, rvn, rsk, rskn, TeamSize(R), &dmg);
            if (winner == 0) R.hp -= dmg; else if (winner == 1) L.hp -= dmg;
            if (L.hp < 0) L.hp = 0; if (R.hp < 0) R.hp = 0;
        }
        if (L.hp <= 0 || R.hp <= 0) break;
        round++;
        if (round > roundMax) break;
        if (round % REDRAW_PERIOD == 1) {
            DealHandN(lh, HandCount(L.ag), L.luck, L.wu, L.skills, L.nskill);
            DealHandN(rh, HandCount(R.ag), R.luck, R.wu, R.skills, R.nskill);
        } else { RemovePlayed(lh); RemovePlayed(rh); }
        EnsurePlayable(lh, HandCount(L.ag), L.luck, L.wu, L.skills, L.nskill);
        EnsurePlayable(rh, HandCount(R.ag), R.luck, R.wu, R.skills, R.nskill);
    }
    if (R.hp <= 0 && L.hp > 0) return 0;
    if (L.hp <= 0 && R.hp > 0) return 1;
    return (L.hp >= R.hp) ? 0 : 1;
}

// 观战模式: 左方自动选牌(AI), 随后照常 CommitPlay(右方亦AI)。
static void AutoSelectLeft() {
    ClearSel(g_lHand);
    Played lp; AiPickAttackSmart(g_lHand, g_rHand, VisibleCount(g_left.ag, g_right.ag), lp);   // 按敏捷差决定可见张数做克制推演
    int vals[HAND_MAX], vn = 0;
    for (int i = 0; i < g_lHand.n; i++) if (g_lHand.sel[i]) { int a = g_lHand.c[i].attr; if (!IsSkill(a)) vals[vn++] = g_lHand.c[i].val; }
    int baseSum = 0; for (int i = 0; i < vn; i++) baseSum += vals[i];
    int sk[2];
    AiChooseSkill(g_lHand, lp.attr, baseSum, vn, lp.attr, baseSum, TeamSize(g_left), sk);  // 附带绝招(标记sel)
}

// 取某方当前应显示的帧及其源尺寸与脚部底部空行数。
static HBITMAP CurFrame(int side, UnitSprites& s, int* sz, int* botPad) {
    *sz = ATK_SPR; *botPad = 0;
    if (g_busy && g_qI < g_qN && g_q[g_qI].actor == side) {
        int f = g_frame;
        if (g_q[g_qI].kind == AK_ATTACK) { if (f > 3) f = 3; *sz = ATK_SPR; *botPad = s.atkPad[f]; return s.atk[f]; }
        else { if (f > 2) f = 2; *sz = SPC_SPR; *botPad = s.spcPad[f]; return s.spc[f]; }
    }
    // 默认: 踏步行走(两帧交替)
    int wf = g_idlePhase ? 1 : 0;
    *sz = MOV_SPR; *botPad = s.walkPad[wf];
    return s.walk[wf];
}

// ---- 卡牌渲染 ----
static COLORREF AttrColor(int a) {
    switch (a) {
        case A_TIAN: return RGB(60, 110, 210);
        case A_DI:   return RGB(170, 120, 40);
        case A_REN:  return RGB(50, 160, 70);
        case A_HUANG: return RGB(200, 30, 120);   // 皇: 紫红
        case A_PARRY: return RGB(40, 150, 160);    // 弹反: 青
        case A_LETHAL: return RGB(200, 50, 40);    // 必杀: 红
        case A_GUARD: return RGB(90, 110, 170);    // 固守: 蓝灰
        case A_PLUNDER: return RGB(150, 110, 30);  // 掠夺: 暗金
        default:     return RGB(150, 90, 200);    // 双属性变异: 紫
    }
}

// ---- 画一个角色面板 (px,py 为面板左上角, pw 为面板宽): 名+固有绝招彩框, HP/MP 条, 武力/敏捷/运气 三维 ----
//      绝招为角色固有(静态), 整局不变, 双方均明示。
static void DrawPanel(HDC hdc, int px, int py, int pw, const Combatant& c) {
    DrawFrame(hdc, px, py - 6, px + pw, py + 90, -1);   // 纯轮廓, 不填充背景
    int x = px + 12;
    TextL(hdc, x, py, c.name, g_fName, RGB(0, 0, 0));
    // 兵种名位置改画该角色固有绝招彩框: 从右往左排, 框色=绝招属性色
    int rx = px + pw - 12;
    for (int k = c.nskill - 1; k >= 0; k--) {
        int s = c.skills[k];
        int bw = 38, bh = 18, bx = rx - bw, by = py + 1;
        COLORREF sc = AttrColor(s);
        RECT bb = { bx, by, rx, by + bh };
        HBRUSH br = CreateSolidBrush(sc); FillRect(hdc, &bb, br); DeleteObject(br);
        HPEN pn = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        HPEN op = (HPEN)SelectObject(hdc, pn);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, bb.left, bb.top, bb.right, bb.bottom);
        SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pn);
        TextCV(hdc, bx + bw / 2, by, bh, ATTR_NAME[s], g_fSmall, RGB(255, 255, 255), 2);
        rx = bx - 4;
    }
    if (c.nskill == 0) TextR(hdc, px + pw - 12, py + 3, L"无绝招", g_fSmall, RGB(140, 140, 140));
    DrawResLine(hdc, x, py + 26, L"HP", c.hp, c.hpMax, BAR_HP_BASE, BAR_HP_LIGHT);
    DrawResLine(hdc, x, py + 52, L"MP", c.mp, c.mpMax, BAR_MP_BASE, BAR_MP_LIGHT);
    // 五围三维 + 派生效果(牌质/视野) 压成一行
    int q = WuQualityPct(c.wu);
    wchar_t b[80];
    const Combatant& foe = (&c == &g_left) ? g_right : g_left;
    int vis = VisibleCount(c.ag, foe.ag);
    swprintf_s(b, L"武%d  敏%d  运%d    牌质%+d%%  视野%d张", c.wu, c.ag, c.luck, q, vis);
    TextL(hdc, x, py + 76, b, g_fSmall, RGB(90, 75, 55));
}

// 第 i 张玩家手牌的矩形(底部居中一排, cnt=手牌总数)
static RECT HandCardRect(int i, int cnt) {
    int total = cnt * CARD_W + (cnt - 1) * CARD_GAP;
    int sx = (CW - total) / 2;
    int left = sx + i * (CARD_W + CARD_GAP);
    RECT r = { left, HAND_Y, left + CARD_W, HAND_Y + CARD_H };
    return r;
}

// 第 i 张对方手牌的矩形(顶部居中一排, 小卡, cnt=手牌总数)
static RECT AiCardRect(int i, int cnt) {
    int total = cnt * AI_CARD_W + (cnt - 1) * 4;
    int sx = (CW - total) / 2;
    int left = sx + i * (AI_CARD_W + 4);
    RECT r = { left, AI_HAND_Y, left + AI_CARD_W, AI_HAND_Y + AI_CARD_H };
    return r;
}

// 画一张牌。sel=选中(黄边); faceDown=牌背。卡片较小时自动用小字号。
static void DrawCard(HDC hdc, RECT r, const Card& c, bool sel, bool faceDown) {
    bool mini = (r.bottom - r.top) < 40;
    HBRUSH bg = CreateSolidBrush(faceDown ? RGB(110, 80, 64) : RGB(252, 250, 240));
    FillRect(hdc, &r, bg); DeleteObject(bg);
    if (faceDown) {
        RECT in = { r.left + 4, r.top + 4, r.right - 4, r.bottom - 4 };
        HBRUSH ib = CreateSolidBrush(RGB(150, 110, 90));
        FillRect(hdc, &in, ib); DeleteObject(ib);
    } else {
        COLORREF ac = AttrColor(c.attr);
        int hh = mini ? 16 : 22;
        RECT hd = { r.left, r.top, r.right, r.top + hh };
        HBRUSH hb = CreateSolidBrush(ac); FillRect(hdc, &hd, hb); DeleteObject(hb);
        TextCV(hdc, (r.left + r.right) / 2, r.top, hh, ATTR_NAME[c.attr],
              mini ? g_fSmall : g_fText, RGB(255, 255, 255));
        if (IsSkill(c.attr)) {
            // 绝招牌无点数, 中央画提示字(反/杀/守/夺)
            TextCV(hdc, (r.left + r.right) / 2, r.top + hh, (r.bottom - r.top) - hh,
                  SkillGlyph(c.attr), mini ? g_fName : g_fTitle, ac);
        } else {
            wchar_t vb[8]; swprintf_s(vb, L"%d", c.val);
            TextCV(hdc, (r.left + r.right) / 2, r.top + hh, (r.bottom - r.top) - hh,
                  vb, mini ? g_fName : g_fTitle, ac);
        }
    }
    COLORREF bc = sel ? RGB(255, 190, 0) : RGB(80, 80, 80);
    int pw = sel ? 2 : 1;
    HPEN pen = CreatePen(PS_SOLID, pw, bc);
    HPEN op = (HPEN)SelectObject(hdc, pen);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);
}

static void DrawScene(HDC hdc, int x, int y, int w, int h) {
    // 背景图(Logo.e5 草原山景), 缺失时退回程序化草地
    if (g_bgBmp) {
        HDC src = CreateCompatibleDC(hdc);
        HBITMAP osb = (HBITMAP)SelectObject(src, g_bgBmp);
        // 等比居中裁剪: 取与目标同宽高比的源子矩形, 避免拉伸变形
        int sw = g_bgW, sh = g_bgH, sx0 = 0, sy0 = 0;
        if (g_bgW * h > w * g_bgH) {           // 源更宽 → 裁左右
            sw = g_bgH * w / h; sx0 = (g_bgW - sw) / 2;
        } else {                                // 源更高 → 裁上下
            sh = g_bgW * h / w; sy0 = (g_bgH - sh) / 2;
        }
        SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, NULL);
        StretchBlt(hdc, x, y, w, h, src, sx0, sy0, sw, sh, SRCCOPY);
        SelectObject(src, osb);
        DeleteDC(src);
    } else {
        RECT top = { x, y, x + w, y + 22 };
        HBRUSH bm = CreateSolidBrush(RGB(120, 140, 160));
        FillRect(hdc, &top, bm); DeleteObject(bm);
        for (int i = 22; i < h; i++) {
            double t = (double)(i - 22) / (h - 22);
            int rr = (int)(150 - 70 * t);
            int gg = (int)(200 - 55 * t);
            int bb = (int)(120 - 60 * t);
            RECT line = { x, y + i, x + w, y + i + 1 };
            HBRUSH b = CreateSolidBrush(RGB(rr, gg, bb));
            FillRect(hdc, &line, b); DeleteObject(b);
        }
    }
    // 武将精灵 (左右相向; 2人队前后错位布阵)
    int groundY = y + h - 6;
    bool lTeam = g_left.dataId2 >= 0, rTeam = g_right.dataId2 >= 0;
    // 出牌卡/漂浮伤害锚点放在前排武将头顶
    int lcx = lTeam ? x + 150 : x + 128;
    int rcx = rTeam ? x + w - 150 : x + w - 128;
    auto drawUnit = [&](int side, UnitSprites& s, int cx, int gy) {
        int sz, pad; HBITMAP f = CurFrame(side, s, &sz, &pad);
        BlitSprite(hdc, f, cx, gy, sz, pad);
    };
    // 同阵营前后排列: 后排更靠己方边、略升高在后, 先画后排再画前排(前排压住后排)
    if (lTeam) drawUnit(0, g_lSpr2, x + 106, groundY - 22);
    drawUnit(0, g_lSpr, lcx, groundY);
    if (rTeam) drawUnit(1, g_rSpr2, x + w - 106, groundY - 22);
    drawUnit(1, g_rSpr, rcx, groundY);
    // 翻牌信息: 在双方武将头顶画醒目的"出牌卡" (属性色块 + 大点数), 胜方高亮
    if (g_revealed) {
        auto drawPlayCard = [&](int cx, const Played& p, bool win, bool lose) {
            int bw = 60, bh = 56;
            int bx = cx - bw / 2, by = y + 14;
            COLORREF ac = AttrColor(p.attr);
            // 外发光: 胜方金框, 负方暗淡
            RECT box = { bx, by, bx + bw, by + bh };
            if (win) {
                RECT glow = { bx - 3, by - 3, bx + bw + 3, by + bh + 3 };
                HBRUSH gb = CreateSolidBrush(RGB(255, 215, 0));
                FillRect(hdc, &glow, gb); DeleteObject(gb);
            }
            // 卡底白 + 属性色头
            HBRUSH wb = CreateSolidBrush(RGB(252, 250, 240));
            FillRect(hdc, &box, wb); DeleteObject(wb);
            RECT hd = { bx, by, bx + bw, by + 22 };
            HBRUSH hb = CreateSolidBrush(ac); FillRect(hdc, &hd, hb); DeleteObject(hb);
            TextCV(hdc, cx, by, 22, ATTR_NAME[p.attr], g_fName, RGB(255, 255, 255));
            wchar_t vb[16]; swprintf_s(vb, L"%d", PlayHasSkill(p, A_PARRY) ? 0 : p.sum);  // 弹反方点数视觉清0(以小博大)
            TextCV(hdc, cx, by + 22, bh - 22, vb, g_fTitle, lose ? RGB(150, 150, 150) : ac);
            // 绝招标记: 右上角自上而下堆叠色块 + 提示字(反/杀/守/夺), 可叠 2 个
            for (int si = 0; si < p.nskill; si++) {
                int sa = p.skills[si];
                COLORREF sc = AttrColor(sa);
                RECT pb = { bx + bw - 18, by + si * 16, bx + bw, by + si * 16 + 16 };
                HBRUSH pbb = CreateSolidBrush(sc);
                FillRect(hdc, &pb, pbb); DeleteObject(pbb);
                TextCV(hdc, bx + bw - 9, by + si * 16, 16, SkillGlyph(sa), g_fSmall, RGB(255, 255, 255));
            }
            // 边框
            HPEN pen = CreatePen(PS_SOLID, win ? 2 : 1, win ? RGB(220, 160, 0) : RGB(90, 90, 90));
            HPEN op = (HPEN)SelectObject(hdc, pen);
            HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, box.left, box.top, box.right, box.bottom);
            SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);
        };
        drawPlayCard(lcx, g_lPlay, g_winSide == 0, g_winSide == 1);
        drawPlayCard(rcx, g_rPlay, g_winSide == 1, g_winSide == 0);
        // 中央 VS / 克制提示横幅
        int cyc = y + 30;
        TextC(hdc, x + w / 2, cyc - 10, L"VS", g_fTitle, RGB(230, 60, 60));
        if (g_clashText) {
            SIZE sz; HFONT of = (HFONT)SelectObject(hdc, g_fName);
            GetTextExtentPoint32W(hdc, g_clashText, (int)wcslen(g_clashText), &sz);
            SelectObject(hdc, of);
            int bw = sz.cx + 16, bx = x + w / 2 - bw / 2, by = cyc + 18;
            RECT cb = { bx, by, bx + bw, by + 22 };
            HBRUSH bb = CreateSolidBrush(RGB(20, 20, 20));
            FillRect(hdc, &cb, bb); DeleteObject(bb);
            TextCV(hdc, x + w / 2, by, 22, g_clashText, g_fName, RGB(255, 230, 120));
        }
    }
    // 漂浮伤害数字
    if (g_dmgTick > 0) {
        wchar_t db[16];
        int cx = (g_dmgSide == 0) ? lcx : rcx;
        COLORREF col = (g_dmgVal < 0) ? RGB(40, 200, 40) : RGB(230, 40, 40);
        if (g_dmgVal < 0) swprintf_s(db, L"+%d", -g_dmgVal);
        else              swprintf_s(db, L"-%d", g_dmgVal);
        int rise = (14 - g_dmgTick);
        TextC(hdc, cx, groundY - 96 - 6 - rise, db, g_fName, col);
    }
    // 胜负文字
    if (g_result) {
        TextC(hdc, x + w / 2, y + h / 2 - 12, g_result, g_fTitle, RGB(255, 230, 60));
    }
    // 统一风格边框(场景已有自身背景, 不填充)
    DrawFrame(hdc, x, y, x + w, y + h, -1);
}

static void PaintAll(HWND hWnd, HDC hdc) {
    // 双缓冲 (覆盖整个子窗口客户区)
    RECT rc; GetClientRect(hWnd, &rc);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HBITMAP oldb = (HBITMAP)SelectObject(mem, bmp);
    SetBkMode(mem, TRANSPARENT);

    // 底纹: 优先平铺 Pattern.e5 花纹, 缺失时退回浅色纯底
    if (g_patBmp) {
        TilePattern(mem, rc.right, rc.bottom);
    } else {
        HBRUSH bg = CreateSolidBrush(RGB(245, 245, 245));
        FillRect(mem, &rc, bg); DeleteObject(bg);
    }

    // 回合数(右上角纯轮廓边框)
    RECT rrc = { CW - 122, 6, CW - 10, 28 };
    DrawFrame(mem, rrc.left, rrc.top, rrc.right, rrc.bottom, -1);
    wchar_t rbuf[32]; swprintf_s(rbuf, L"回合 %d/%d", g_round, g_roundMax);
    TextCV(mem, (rrc.left + rrc.right) / 2, rrc.top, rrc.bottom - rrc.top, rbuf, g_fText, RGB(0, 0, 0));

    // 对方手牌: 默认随机亮出若干张(由敏捷差决定, 回合内固定), 看穿/翻牌后亮出全部, 其余显示牌背
    bool aiShowAll = g_peek || g_revealed;
    TextL(mem, 10, AI_HAND_Y + 8, aiShowAll ? L"对方手牌" : L"对方手牌(部分)", g_fText, RGB(120, 60, 60));
    for (int i = 0; i < g_rHand.n; i++)
        DrawCard(mem, AiCardRect(i, g_rHand.n), g_rHand.c[i], false, !(aiShowAll || g_rVis[i]));

    // 中间区域动态布局: 场景在 AI 卡区下方, 面板锚定到玩家手牌正上方,
    // 场景自动撑高填满中间空白(窗口越高场景越大, 避免下方留白)。
    int aiBottom = AI_HAND_Y + AI_CARD_H;       // 对方手牌底部
    int panelY = HAND_Y - 12 - 90;              // 面板框底(py+90)贴近手牌上方
    int sceneY = aiBottom + 14;                 // 场景顶: 给 AI 卡区留呼吸空间
    int sceneH = (panelY - 6) - 10 - sceneY;    // 场景底贴面板上方
    DrawScene(mem, 8, sceneY, CW - 16, sceneH);

    // 两个角色面板 (左右对称, 中间留间距, 各自带纯轮廓边框)
    int gap = 16;
    int pw = (CW - 8 - 8 - gap) / 2;
    DrawPanel(mem, 8, panelY, pw, g_left);
    DrawPanel(mem, 8 + pw + gap, panelY, pw, g_right);

    // 玩家手牌(选中上浮) + 待发状态提示
    int selSk[2]; int selSkN = 0;
    for (int i = 0; i < g_lHand.n; i++) if (g_lHand.sel[i] && IsSkill(g_lHand.c[i].attr) && selSkN < 2)
        selSk[selSkN++] = g_lHand.c[i].attr;
    if (selSkN > 0) {
        wchar_t tip[48]; tip[0] = 0;
        wcscat_s(tip, L"[绝招:");
        for (int k = 0; k < selSkN; k++) { wcscat_s(tip, L" "); wcscat_s(tip, ATTR_NAME[selSk[k]]); }
        wcscat_s(tip, L"]");
        TextR(mem, CW - 10, HAND_Y - 16, tip, g_fSmall, AttrColor(selSk[0]));
    } else if (g_forceWin) TextR(mem, CW - 10, HAND_Y - 16, L"[强攻待发]", g_fSmall, RGB(180, 40, 40));
    for (int i = 0; i < g_lHand.n; i++) {
        RECT r = HandCardRect(i, g_lHand.n);
        if (g_lHand.sel[i]) { r.top -= 8; r.bottom -= 8; }
        DrawCard(mem, r, g_lHand.c[i], g_lHand.sel[i], false);
    }

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldb);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT CALLBACK DuelWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            EnsureFonts();
            int bi = 0;
            auto mkBtn = [&](const wchar_t* t, int id, int x, int y, int w, int h) {
                HWND b = CreateWindowW(L"BUTTON", t,
                    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                    x, y, w, h, hWnd, (HMENU)(INT_PTR)id, h_dll_ins, NULL);
                SendMessageW(b, WM_SETFONT, (WPARAM)g_fSmall, TRUE);
                if (bi < 5) g_btn[bi++] = b;
            };
            int bw = 72, bh = 24, bg = 10;
            int total = 5 * bw + 4 * bg;
            int bx = (CW - total) / 2;
            int by = CH - bh - 8;
            mkBtn(L"出牌", IDC_DUEL_PLAY,   bx + 0 * (bw + bg), by, bw, bh);
            mkBtn(L"看穿", IDC_DUEL_PEEK,   bx + 1 * (bw + bg), by, bw, bh);
            mkBtn(L"重抽", IDC_DUEL_REDRAW, bx + 2 * (bw + bg), by, bw, bh);
            mkBtn(L"强攻", IDC_DUEL_FORCE,  bx + 3 * (bw + bg), by, bw, bh);
            mkBtn(L"逃跑", IDC_DUEL_FLEE,   bx + 4 * (bw + bg), by, bw, bh);
            UpdateButtons();
            // 加载战场背景 + 底纹花纹 + 武将精灵(左单位面向右, 右单位面向左 → 相向)
            LoadBackground();
            LoadPattern();
            LoadSprites(g_lSpr, g_left.spriteId,  true);
            LoadSprites(g_rSpr, g_right.spriteId, false);
            if (g_left.dataId2  >= 0) LoadSprites(g_lSpr2, g_left.spriteId2,  true);
            if (g_right.dataId2 >= 0) LoadSprites(g_rSpr2, g_right.spriteId2, false);
            SetTimer(hWnd, 1, 90, NULL);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            if (!g_autoLeft && !g_busy && !g_result && !g_revealed) {
                int mx = (short)LOWORD(lParam), my = (short)HIWORD(lParam);
                for (int i = 0; i < g_lHand.n; i++) {
                    RECT r = HandCardRect(i, g_lHand.n);
                    if (g_lHand.sel[i]) { r.top -= 8; r.bottom -= 8; }
                    if (mx >= r.left && mx < r.right && my >= r.top && my < r.bottom) {
                        if (g_lHand.sel[i]) g_lHand.sel[i] = false;
                        else {
                            int ca = g_lHand.c[i].attr;
                            // 已选的非绝招属性(基础牌与复合/变异牌统一按 attr 值归类), -1=无
                            int selAttr = -1;
                            for (int j = 0; j < g_lHand.n; j++)
                                if (g_lHand.sel[j] && !IsSkill(g_lHand.c[j].attr)) { selAttr = g_lHand.c[j].attr; break; }
                            if (IsSkill(ca)) {
                                // 绝招: 可与任意攻击牌(含复合牌)共存; 队伍可带 TeamSize 张且须不同种
                                int skillCnt = 0, sameTypeIdx = -1, firstSkillIdx = -1;
                                for (int j = 0; j < g_lHand.n; j++) if (g_lHand.sel[j] && IsSkill(g_lHand.c[j].attr)) {
                                    if (firstSkillIdx < 0) firstSkillIdx = j;
                                    if (g_lHand.c[j].attr == ca) sameTypeIdx = j;
                                    skillCnt++;
                                }
                                if (sameTypeIdx >= 0) g_lHand.sel[sameTypeIdx] = false;          // 同种已选 → 改选这张
                                else if (skillCnt >= TeamSize(g_left)) g_lHand.sel[firstSkillIdx] = false; // 超额 → 顶替最早的绝招
                            } else {
                                // 攻击牌(基础或复合): 须与已选攻击牌同属性方可叠加, 否则清掉旧攻击牌(保留绝招)
                                // 同属性的复合牌可一起打出(点数相加); 不同属性互斥。
                                if (selAttr != -1 && selAttr != ca) {
                                    for (int j = 0; j < g_lHand.n; j++)
                                        if (g_lHand.sel[j] && !IsSkill(g_lHand.c[j].attr)) g_lHand.sel[j] = false;
                                }
                            }
                            g_lHand.sel[i] = true;
                        }
                        UpdateButtons();
                        InvalidateRect(hWnd, NULL, FALSE);
                        break;
                    }
                }
            }
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            switch (id) {
                case IDC_DUEL_FLEE:   DestroyWindow(hWnd); return 0;
                case IDC_DUEL_PLAY:   CommitPlay(); break;
                case IDC_DUEL_PEEK:   DoPeek();     break;
                case IDC_DUEL_REDRAW: DoRedraw();   break;
                case IDC_DUEL_FORCE:  DoForce();    break;
                default: break;
            }
            UpdateButtons();
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }
        case WM_TIMER:
            if (wParam == 1) {
                bool prevBusy = g_busy;
                if (TickAnim()) InvalidateRect(hWnd, NULL, FALSE);
                if (prevBusy && !g_busy) UpdateButtons();  // 行动结束恢复按钮
                // 观战模式: 空闲片刻后由AI自动出牌
                if (g_autoLeft && !g_busy && !g_result && !g_revealed && g_holdTick == 0) {
                    if (++g_autoWait >= 6) {
                        g_autoWait = 0;
                        AutoSelectLeft();
                        CommitPlay();
                        InvalidateRect(hWnd, NULL, FALSE);
                    }
                } else {
                    g_autoWait = 0;
                }
            } else if (wParam == IDT_DUEL_REFRESH && g_embedded) {
                InvalidateRect(hWnd, NULL, FALSE);  // 嵌入模式: 周期重绘防游戏渲染覆盖
            }
            return 0;
        case WM_ERASEBKGND:
            return 1; // 自绘背景, 跳过擦除避免闪烁
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            PaintAll(hWnd, hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(hWnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hWnd, 1);
            if (g_embedded) KillTimer(hWnd, IDT_DUEL_REFRESH);
            FreeBackground();
            FreePattern();
            FreeSprites(g_lSpr);
            FreeSprites(g_rSpr);
            FreeSprites(g_lSpr2);
            FreeSprites(g_rSpr2);
            for (int i = 0; i < 6; i++) g_btn[i] = nullptr;
            g_running = false;
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

int DuelPlay(int laId, int raId, int mode) {
    ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);

    // ---- 锦标赛 1v1 对战参数装配 ----
    g_left.dataId  = laId;  g_left.dataId2  = -1;
    g_right.dataId = raId;  g_right.dataId2 = -1;
    DuelAssignSkills(laId, g_left.skills,  &g_left.nskill);
    DuelAssignSkills(raId, g_right.skills, &g_right.nskill);
    g_autoLeft = (mode == 1);   // 观战模式: 左方亦由 AI 自动出牌
    g_matchWinner = -1;

    // 启动 GDI+ (用于解码 Logo.e5 内嵌 JPEG 背景)
    Gdiplus::GdiplusStartupInput gdipIn;
    Gdiplus::GdiplusStartup(&g_gdipToken, &gdipIn, NULL);

    const wchar_t* cls = L"CCZ_DuelWindow";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = { 0 };
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = DuelWndProc;
        wc.hInstance = h_dll_ins;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = cls;
        RegisterClassExW(&wc);
        registered = true;
    }

    // 重置战斗状态, 保证每次打开都是满血新局。
    // ⚠️ 必须在 CreateWindowExW 之前完成: CreateWindow 会同步触发 WM_CREATE,
    //    而 WM_CREATE 里要按 spriteId 加载精灵并按 CW/CH 摆按钮, 故此处先读好。
    int hpMax, mpMax, wu, ag, luck;
    if (ReadGeneralStats(g_left.dataId, &hpMax, &mpMax, &wu, &ag, &luck)) {
        g_left.hpMax = hpMax; g_left.mpMax = mpMax;
        g_left.wu = wu; g_left.ag = ag; g_left.luck = luck;
    }
    if (ReadGeneralStats(g_right.dataId, &hpMax, &mpMax, &wu, &ag, &luck)) {
        g_right.hpMax = hpMax; g_right.mpMax = mpMax;
        g_right.wu = wu; g_right.ag = ag; g_right.luck = luck;
    }
    // 按 DataID 解析真实 Unit 形象编号 (左=我军槽1, 右=敌军槽3)
    g_left.spriteId  = ResolveSpriteId(g_left.dataId,  1);
    g_right.spriteId = ResolveSpriteId(g_right.dataId, 3);
    if (g_left.dataId2  >= 0) g_left.spriteId2  = ResolveSpriteId(g_left.dataId2,  1);
    if (g_right.dataId2 >= 0) g_right.spriteId2 = ResolveSpriteId(g_right.dataId2, 3);
    // 按 DataID 读取角色名 (char+0x08 GBK)
    ReadGeneralName(g_left.dataId,  g_left.name,  16);
    ReadGeneralName(g_right.dataId, g_right.name, 16);
    // 锦标赛为 1v1, 不并入搭档(MergePartner 仅用于 2v2 单挑场景)
    g_left.hp = g_left.hpMax;    g_left.mp = g_left.mpMax;
    g_right.hp = g_right.hpMax;  g_right.mp = g_right.mpMax;

    g_round = 1; g_result = nullptr;
    g_busy = false; g_qN = g_qI = 0;
    g_frame = g_subTick = 0; g_idlePhase = g_idleTick = 0;
    g_dmgTick = 0;
    g_holdTick = 0; g_winSide = -2;
    g_revealed = g_peek = g_forceWin = false;
    g_clashText = nullptr;
    g_autoWait = 0;
    if (g_autoLeft) g_peek = true;   // 观战: 双方始终明牌
    srand((unsigned)GetTickCount());
    DealHandN(g_lHand, HandCount(g_left.ag), g_left.luck, g_left.wu, g_left.skills, g_left.nskill);
    DealHandN(g_rHand, HandCount(g_right.ag), g_right.luck, g_right.wu, g_right.skills, g_right.nskill);
    EnsurePlayable(g_lHand, HandCount(g_left.ag), g_left.luck, g_left.wu, g_left.skills, g_left.nskill);
    EnsurePlayable(g_rHand, HandCount(g_right.ag), g_right.luck, g_right.wu, g_right.skills, g_right.nskill);
    RefreshVisibleFoe();   // 初始化本回合对玩家可见的对方牌

    // ---- 优先尝试嵌入模式: 作为 WS_CHILD 子窗口铺满游戏客户区(640x400) ----
    g_embedded = false;
    if (h_wnd) {
        RECT rcClient;
        if (GetClientRect((HWND)h_wnd, &rcClient)) {
            int cw = rcClient.right - rcClient.left;
            int ch = rcClient.bottom - rcClient.top;
            // 内容铺满整个客户区: 布局尺寸直接取实际客户区
            CW = cw; CH = ch;
            HAND_Y = CH - CARD_H - 40;   // 手牌在按钮上方
            g_ox = g_oy = 0;

            g_oldParentStyle = GetWindowLong((HWND)h_wnd, GWL_STYLE);
            SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle | WS_CLIPCHILDREN);

            DWORD childStyle = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN;
            HWND hChild = CreateWindowExW(0, cls, NULL, childStyle,
                0, 0, cw, ch, (HWND)h_wnd, NULL, h_dll_ins, NULL);
            if (hChild) {
                g_embedded = true;
                SetFocus(hChild);
                ShowWindow(hChild, SW_SHOW);
                UpdateWindow(hChild);
                SetTimer(hChild, IDT_DUEL_REFRESH, 100, NULL);
                g_running = true;
                MSG msg;
                while (g_running && GetMessage(&msg, NULL, 0, 0)) {
                    if (!IsDialogMessage(hChild, &msg)) {
                        TranslateMessage(&msg);
                        DispatchMessage(&msg);
                    }
                }
                // 还原父窗口样式并强制整屏重绘
                SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle);
                InvalidateRect((HWND)h_wnd, NULL, TRUE);
                g_embedded = false;
                FreeFonts();
                if (g_gdipToken) { Gdiplus::GdiplusShutdown(g_gdipToken); g_gdipToken = 0; }
                // 未分胜负(玩家中途逃跑/关窗): 玩家场判负, 观战场用无界面模拟补足
                if (g_matchWinner < 0) g_matchWinner = (mode == 0) ? 1 : DuelSimulate(laId, raId);
                return g_matchWinner;
            }
            // 创建失败: 还原父样式, 回退弹窗模式
            SetWindowLong((HWND)h_wnd, GWL_STYLE, g_oldParentStyle);
        }
    }

    // ---- 回退: 居中弹窗(模态) ----
    g_ox = 0; g_oy = 0;
    CW = 640; CH = 400; HAND_Y = CH - CARD_H - 40;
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

    HWND hWnd = CreateWindowExW(0, cls, (mode == 1) ? L"卡牌单挑(观战)" : L"卡牌单挑",
        style, px, py, ww, wh, (HWND)h_wnd, NULL, h_dll_ins, NULL);
    if (!hWnd) return (mode == 0) ? 1 : DuelSimulate(laId, raId);

    // 左上角图标沿用游戏主窗口图标(显得是同一个游戏)
    if (h_wnd) {
        HICON icoSm = (HICON)SendMessageW((HWND)h_wnd, WM_GETICON, ICON_SMALL, 0);
        HICON icoBig = (HICON)SendMessageW((HWND)h_wnd, WM_GETICON, ICON_BIG, 0);
        if (!icoSm)  icoSm  = (HICON)GetClassLongPtrW((HWND)h_wnd, GCLP_HICONSM);
        if (!icoBig) icoBig = (HICON)GetClassLongPtrW((HWND)h_wnd, GCLP_HICON);
        if (icoSm)  SendMessageW(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)icoSm);
        if (icoBig) SendMessageW(hWnd, WM_SETICON, ICON_BIG, (LPARAM)icoBig);
    }

    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    // 模态化: 禁用父窗口, 跑嵌套消息循环
    if (h_wnd) EnableWindow((HWND)h_wnd, FALSE);
    g_running = true;
    MSG msg;
    while (g_running && GetMessage(&msg, NULL, 0, 0)) {
        if (!IsDialogMessage(hWnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    if (h_wnd) {
        EnableWindow((HWND)h_wnd, TRUE);
        SetForegroundWindow((HWND)h_wnd);
    }
    FreeFonts();
    if (g_gdipToken) { Gdiplus::GdiplusShutdown(g_gdipToken); g_gdipToken = 0; }
    if (g_matchWinner < 0) g_matchWinner = (mode == 0) ? 1 : DuelSimulate(laId, raId);
    return g_matchWinner;
}
