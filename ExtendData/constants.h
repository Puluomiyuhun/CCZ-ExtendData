#pragma once

// ============================================================
// 引擎内存地址常量
// ============================================================

// 战场单位基址: 每个单位 0x30(48) 字节, 最多250单位
#define ADDR_UNIT_BASE          0x4A7B20
#define UNIT_ENTRY_SIZE         48
#define UNIT_MAX_COUNT          250

// 角色动态数据基址指针 (DWORD, 需解引用)
#define ADDR_CHAR_DYN_PTR       0x4CEA00
#define CHAR_DYN_ENTRY_SIZE     0x48

// 物理战斗数据基址
#define ADDR_COMBAT_DATA        0x4927F0

// 策略战斗数据基址
#define ADDR_STRATEGY_DATA      0x497AF8
#define ADDR_STRATEGY_SUCCESS   0x498048

// 道具系统
#define ADDR_ITEM_DATA          0x49F820
#define ADDR_ITEM_COUNT         0x493AF0
#define ADDR_ITEM_USE           0x497750
#define ADDR_WAREHOUSE          0x4B0783
#define ADDR_MONEY              0x4B077C

// 窗口句柄
#define ADDR_HWND               0x4B2C50

// 鼠标坐标
#define ADDR_MOUSE_X            0x4B4248
#define ADDR_MOUSE_Y            0x4B4249

// 头像表
#define ADDR_FACE_TABLE         0x50F000

// 特技名称表: 每个特技 0x10 字节
#define ADDR_EFFECT_NAME        0x4CC600
#define EFFECT_NAME_SIZE        0x10

// 0x4A3E77/0x61: dllmain 用作【策略名字符串表】索引(name = 0x4A3E77 + 策略号*0x61)。
// ⚠️ 注意: 此地址曾被误标为"角色数据基址", 那是错误的——
//    角色数据请用 ADDR_CHAR_DYN_PTR([0x4CEA00], 0x48字节/角色)。
//    角色名在 char+0x08(GBK,≤8字节); 五围在 char+0x21 起单字节(武统智敏运)。
#define ADDR_CHAR_FIXED         0x4A3E77
#define CHAR_FIXED_ENTRY_SIZE   0x61

// 引擎函数地址
#define ADDR_FN_SHOW_MESSAGE    0x42F699
#define ADDR_FN_CONSUME_ITEM    0x41C74D
#define ADDR_FN_SHOW_PERSON     0x479728
#define ADDR_FN_CHANGE_DIR      0x457428
#define ADDR_FN_ITEM_TOOLTIP    0x40BE92
#define ADDR_FN_EFFECT_TEXT     0x428372
#define ADDR_FN_AUTO_STRATEGY   0x4225FB
#define ADDR_FN_CHECK_TARGET    0x419D6D
#define ADDR_FN_CHECK_DEFEND    0x41BC16

// 操作菜单上下文
#define ADDR_OPERATE_CTX        0x4B5E98
#define ADDR_ECX_OPERATE        0x4B5DF0
#define ADDR_BATTLE_CONTEXT     0x4CE7CC

// 函数指针表 (DLL向引擎注册的接口)
#define ADDR_FUNC_TABLE         0x4F0000

// 游戏变量 (脚本变量区)
#define ADDR_VAR_3990           0x505E58
#define ADDR_VAR_3991           0x505E5C
#define ADDR_VAR_3992           0x505E60
#define ADDR_VAR_3993           0x505E64
#define ADDR_VAR_3994           0x505E68

// 全屏移动 patch 地址
#define ADDR_FULLSCREEN_MOVE    0x43F74F

// 半身像函数指针
#define ADDR_PORTRAIT_FN_PTR    0x4F020C

// 游戏路径字符串
#define ADDR_GAME_PATH          0x4BCCD8

// 道具扩展标志
#define ADDR_ITEM_EXT_FLAG      0x4CDF00

// 当前战斗场景ID
#define ADDR_PATTERN_KIND       0x492E20

// ============================================================
// 数据容量常量
// ============================================================

#define PERSON_MAX              1024
#define EFFECT_SLOT_MAX         256
#define MEFF_SLOT_MAX           32
#define MES_VAR_MAX             50
#define FORGE_MAX               1024
#define FORGE_ENTRY_SIZE        64
#define EFFECT_MSG_FIELDS       8

// ============================================================
// 菜单 ID
// ============================================================

#define IDM_MENUITEM1           0x2001
#define IDM_MENUITEM2           0x2002
#define IDM_MENUITEM3           0x2003
#define IDM_MENUITEM4           0x2004
#define IDM_RENDER_HOOK         0x2005
#define IDM_DUEL                0x2006
#define IDM_BLACKJACK           0x2007
#define IDM_RELATION            0x2008
#define IDM_CITYMAP             0x2009
