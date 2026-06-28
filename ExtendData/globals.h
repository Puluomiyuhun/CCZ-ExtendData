#pragma once

#include "framework.h"
#include "constants.h"
#include <gdiplus.h>

// ============================================================
// 全局变量声明 (定义在 globals.cpp)
// ============================================================

// 程序句柄
extern HMODULE h_exe_ins;
extern HMODULE h_dll_ins;
extern HWND h_wnd;
extern HANDLE hpro;
extern LONG OldWindowProc;
extern char path[256];
extern HMENU menu;
extern HMENU submenu;

// 调色板
extern unsigned char tsb[300][3];

// 扩展数据
extern unsigned int person_mes[PERSON_MAX][MES_VAR_MAX];
extern unsigned char person_effect[PERSON_MAX][EFFECT_SLOT_MAX][4];
extern unsigned char person_meff[PERSON_MAX][MEFF_SLOT_MAX][2];
extern unsigned char effect_message[256][EFFECT_MSG_FIELDS];
extern unsigned int global_var[PERSON_MAX];
extern unsigned char forge[FORGE_MAX][FORGE_ENTRY_SIZE];

// 配置
extern bool forge_operate;
extern int item_len;
extern bool suqing;

// GDI+
extern ULONG_PTR gdiplusToken;
extern int pattern_kind;
extern HBITMAP hbmp_pattern;

// 买兵系统
extern HBITMAP g_bg_bmp;
extern HWND maibing_wnd;
extern int bingzhong[30];
extern bool jiesuo[30];
extern int bingzhong_cost[30];
extern int selected_bingzhong;
