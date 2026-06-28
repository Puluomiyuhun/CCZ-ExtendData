#include "framework.h"
#include "constants.h"
#include "globals.h"

// ============================================================
// 全局变量定义
// ============================================================

// 程序句柄
HMODULE h_exe_ins = 0;
HMODULE h_dll_ins = 0;
HWND h_wnd = 0;
HANDLE hpro = NULL;
LONG OldWindowProc = 0;
char path[256] = {0};
HMENU menu = NULL;
HMENU submenu = NULL;

// 调色板
unsigned char tsb[300][3] = {0};

// 扩展数据
unsigned int person_mes[PERSON_MAX][MES_VAR_MAX] = {0};
unsigned char person_effect[PERSON_MAX][EFFECT_SLOT_MAX][4] = {0};
unsigned char person_meff[PERSON_MAX][MEFF_SLOT_MAX][2] = {0};
unsigned char effect_message[256][EFFECT_MSG_FIELDS] = {0};
unsigned int global_var[PERSON_MAX] = {0};
unsigned char forge[FORGE_MAX][FORGE_ENTRY_SIZE] = {0};

// 配置
bool forge_operate = true;
int item_len = 1;
bool suqing = false;

// GDI+
ULONG_PTR gdiplusToken = 0;
int pattern_kind = 0;
HBITMAP hbmp_pattern = NULL;

// 买兵系统
HBITMAP g_bg_bmp = NULL;
HWND maibing_wnd = NULL;
int bingzhong[30] = {0};
bool jiesuo[30] = {false};
int bingzhong_cost[30] = {0};
int selected_bingzhong = 0;
