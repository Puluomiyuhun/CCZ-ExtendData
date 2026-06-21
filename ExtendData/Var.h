#pragma once


/*关于一些控件的id定义*/
#define IDM_MENUITEM1 0x2001
#define IDM_MENUITEM2 0x2002
#define IDM_MENUITEM3 0x2003
#define IDM_MENUITEM4 0x2004


/*关于程序的各种句柄*/
HMODULE h_exe_ins = 0;
HMODULE h_dll_ins = 0;
HWND h_wnd = 0;
HANDLE hpro;
LONG OldWindowProc;
char path[256];
HMENU menu;
HMENU submenu;

unsigned char tsb[300][3];

/*扩展数据*/
static unsigned int person_mes[1024][50];
int mes_max = 50;

static unsigned char person_effect[1024][256][4];
int effect_max = 256;

static unsigned char person_meff[1024][32][2];
int meff_max = 32;

static unsigned char effect_message[256][8];

static unsigned int global_var[1024];

static unsigned char forge[1024][64];
int forge_max = 1024;

bool forge_operate = true;


int item_len = 1;
bool suqing = false;

DWORD item_addr = 0x49f820;
DWORD item_count_addr = 0x493af0;
/*global_var的含义：
0  战场日志的条目数
1000  兵种招募点
*/

/*战场日志*/
struct war_log
{
	BYTE id;
	BYTE round;
	char message[100];
	DWORD score;
};
war_log war_log_item[100];
//HBITMAP hbmp_pattern;

/*兵种招募*/
static HBITMAP g_bg_bmp;
HWND maibing_wnd;
int bingzhong[30] = { 1,2,3,4,5,6,7,8,9,10,11,14,16,17,18,20,22,26,27,28,29,30,31,32,33,34,35,36,37,38 };
bool jiesuo[30] = { true,true,true,false,false,true,false,false,true,false,
					false,false,true,false,false,true,true,true,false,false,
					true,false,false,true,false,false,false,true,false,false, };
int bingzhong_cost[30] = { 20, 25,30,50,40,35,35,35,60,40,25,70,15,55,55,
						   20, 25,30,50,40,35,35,35,60,40,25,70,15,55,55};
int selected_bingzhong = -1;



ULONG_PTR gdiplusToken;
int pattern_kind;
HBITMAP hbmp_pattern;