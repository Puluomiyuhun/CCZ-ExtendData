#pragma once
#include "Var.h"
#include "tool.h"
#include "resource.h"
#include "gdiplus.h" 

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib") 

Gdiplus::Bitmap* item_icon[4][8];
Graphics* forge_graphics;
WNDPROC oldListBoxProc;

int money_sum = 0;
int items_level[512];
int items_distribution[256][16];

int list_item_id[512];
int list_item_sum = 0;
int forge_page = 0;

int can_forge_item[1024][16];
int can_forge_mes[1024][5];  //0金钱 1左数 2商店编号 3可锻造 4剩余次数
int can_forge_map[1024];
int can_forge_sum = 0;


void ShowModuleSub(HWND hWnd, int k, int p) {
	ShowWindow(GetDlgItem(hWnd, IDC_IP1 + k * 8 + p), TRUE);
	ShowWindow(GetDlgItem(hWnd, IDC_IM1 + k * 8 + p), TRUE);
	if (p > 0) {
		ShowWindow(GetDlgItem(hWnd, IDC_ADD1 + k * 7 + p - 1), TRUE);
	}
}

void ShowModuleFrame(HWND hWnd, int i) {
	ShowWindow(GetDlgItem(hWnd, IDC_MONEY1 + i), TRUE);
	ShowWindow(GetDlgItem(hWnd, IDC_DZ1 + i), forge_operate);
}

void ShowModule(HWND hWnd, int i) {
	ShowWindow(GetDlgItem(hWnd, IDC_MONEY1 + i), TRUE);
	ShowWindow(GetDlgItem(hWnd, IDC_DZ1 + i), forge_operate);
	for (int j = 0; j < 8; j++) {
		ShowWindow(GetDlgItem(hWnd, IDC_IP1 + i * 8 + j), TRUE);
		ShowWindow(GetDlgItem(hWnd, IDC_IM1 + i * 8 + j), TRUE);
		if (j != 7)ShowWindow(GetDlgItem(hWnd, IDC_ADD1 + i * 7 + j), TRUE);
	}
}

void HideModuleSub(HWND hWnd, int k, int p) {
	item_icon[k][p] = NULL;
	ShowWindow(GetDlgItem(hWnd, IDC_IP1 + k * 8 + p), FALSE);
	ShowWindow(GetDlgItem(hWnd, IDC_IM1 + k * 8 + p), FALSE);
	if (p > 0) {
		ShowWindow(GetDlgItem(hWnd, IDC_ADD1 + k * 7 + p - 1), FALSE);
	}
}

void HideModule(HWND hWnd, int k) {
	for (int p = 0; p < 8; p++) {
		HideModuleSub(hWnd, k, p);
	}
	ShowWindow(GetDlgItem(hWnd, IDC_MONEY1 + k), FALSE);
	ShowWindow(GetDlgItem(hWnd, IDC_DZ1 + k), FALSE);
}

void GetItemName(int k, char *name) {
	ReadProcessMemory(hpro, (LPCVOID)(item_addr + k * 0x19), name, 16, 0);
}

void GetItemNameNum(int k, char* name, int num) {
	ReadProcessMemory(hpro, (LPCVOID)(item_addr + k * 0x19), name, 16, 0);
	name[8] = 0;
	if (strlen(name) <= 10)strcat_s(name, 30, "\n");
	if (k < 256) {
		strcat_s(name, 20, "Lv");
		num = num % 128;
	}
	else {
		if (strlen(name) <= 10)strcat_s(name, 30, "\n");
		strcat_s(name, 20, "量:");
	}
	char tmp[10];
	_itoa_s(num, tmp, 10);
	strcat_s(name, 30, tmp);

	char tmp2[10];
	_itoa_s(items_level[k], tmp2, 10);
	strcat_s(name, 50, " (");
	strcat_s(name, 50, tmp2);
	strcat_s(name, 50, ")");
}

int GetItemIcon(int k) {
	int icon_id = 0;
	//if (suqing)ReadProcessMemory(hpro, (LPCVOID)(item_addr + k * 0x19 + 0x12), &icon_id, 1, 0);
	//else ReadProcessMemory(hpro, (LPCVOID)(item_addr + k * 0x19 + 0x13), &icon_id, 1, 0);
	//icon_id = icon_id * 2 + 101;
	ReadProcessMemory(hpro, (LPCVOID)(item_addr + k * 0x19 + 0xf), &icon_id, 2, 0);
	return icon_id * 2 + 1;
}

void RefreshHouse(HWND hWnd) {
	/*先把仓库的空位补上*/
	int item_id = 0, item_level = 0, item_exp = 0, item_sum = 0;
	int house_list[200];
	int house_list_num = 0;
	for (int i = 0; i < 200; i++) {
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + i * 3), &item_id, 1, 0);
		if (item_id != 255) {
			house_list[house_list_num++] = i;
		}
	}
	for (int i = 0; i < house_list_num; i++) {
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + house_list[i] * 3), &item_id, 1, 0);
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + house_list[i] * 3 + 1), &item_level, 1, 0);
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + house_list[i] * 3 + 2), &item_exp, 1, 0);

		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3), &item_id, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3 + 1), &item_level, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3 + 2), &item_exp, 1, 0);
	}
	for (int i = house_list_num; i < 200; i++) {
		BYTE a = 255;
		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3), &a, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3 + 1), &a, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + i * 3 + 2), &a, 1, 0);
	}


	SendMessage(GetDlgItem(hWnd, IDC_LIST3), LB_RESETCONTENT, 0, 0);
	for (int i = 0; i < 200; i++) {
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + i * 3), &item_id, 1, 0);
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + i * 3 + 1), &item_level, 1, 0);
		if (item_id != 255) {
			char name[20];
			GetItemName(item_id, name);
			name[16] = 0;
			strcat_s(name, " Lv");
			char tmp[10];
			_itoa_s(item_level, tmp, 10);
			strcat_s(name, tmp);
			SendMessageA(GetDlgItem(hWnd, IDC_LIST3), LB_ADDSTRING, 0, (LPARAM)name);
		}
		else break;
	}
	for (int i = 0; i < 256; i++) {
		ReadProcessMemory(hpro, (LPCVOID)(item_count_addr + i * item_len), &item_sum, item_len, 0);
		if (item_sum != 0) {
			char name[20];
			GetItemName(i + 256, name);
			name[16] = 0;
			strcat_s(name, " ");
			char tmp[10];
			_itoa_s(item_sum, tmp, 10);
			strcat_s(name, tmp);
			SendMessageA(GetDlgItem(hWnd, IDC_LIST3), LB_ADDSTRING, 0, (LPARAM)name);
		}
	}
}

void RefreshForge(HWND hWnd, int list_id)
{
	char path_dll[256];
	strcpy_s(path_dll, path);
	strcat_s(path_dll, "Itemicon.dll");
	for (int i = 0; i < 4; i++)HideModule(hWnd, i);

	/*先把仓库里的所有装备枚举一遍，并列出最高等级*/
	for (int i = 0; i < 512; i++)items_level[i] = 0;
	for (int i = 0; i < 256; i++)
		for (int j = 0; j < 16; j++) {
			items_distribution[i][j] = 0;
		}
	for (int i = 0; i < 200; i++) {
		int item_id = 0, item_level = 0;
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + i * 3), &item_id, 1, 0);
		ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + i * 3 + 1), &item_level, 1, 0);
		if (item_id == 0xFF)break;
		items_level[item_id] = max(items_level[item_id], item_level);
		items_distribution[item_id][item_level]++;
	}
	for (int i = 0; i < 256; i++) {
		ReadProcessMemory(hpro, (LPCVOID)(item_count_addr + i * item_len), &items_level[i + 256], item_len, 0);
	}

	DWORD var_3994;
	ReadProcessMemory(hpro, (LPCVOID)0x505E68, &var_3994, 4, 0);

	can_forge_sum = 0;
	/*显示当前可用项*/
	if (list_id == 0) {
		for (int i = 0; i < 1024; i++) {
			if (forge[i][60] == 0)continue;
			if (forge[i][61] == 0)continue;
			int shop_id = SendMessageA(GetDlgItem(hWnd, IDC_TAB1), TCM_GETCURSEL, 0, 0);
			if (shop_id != 0 && shop_id - 1 != forge[i][59])continue;
			if (((var_3994 >> forge[i][59]) & 1) == 0)continue;

			int left_sum = forge[i][58];
			bool can_forge = true;
			for (int j = 0; j < left_sum; j++) {
				int item_id = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
				int item_num = forge[i][30 + j * 3 + 2];
				bool special = item_num / 128;
				item_num = item_num % 128;
				if (item_id % 256 != 255) {
					if (items_level[item_id] < item_num && !special)can_forge = false;
					if (items_distribution[item_id][item_num] == 0 && special)can_forge = false;
				}
			}
			ReadProcessMemory(hpro, (LPCVOID)0x4B077C, &money_sum, 4, 0);
			int* goal_money = (int*)(&forge[i][54]);
			if (money_sum < *goal_money)can_forge = false;
			if (!can_forge)continue;
			for (int j = 0; j < 8; j++) {
				can_forge_item[can_forge_sum][j * 2] = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
				can_forge_item[can_forge_sum][j * 2 + 1] = forge[i][30 + j * 3 + 2];
			}
			can_forge_mes[can_forge_sum][0] = forge[i][54] + forge[i][55] * 256 + forge[i][56] * 65536 + forge[i][57] * 16777216;
			can_forge_mes[can_forge_sum][1] = forge[i][58];
			can_forge_mes[can_forge_sum][2] = forge[i][59];
			can_forge_mes[can_forge_sum][3] = forge[i][60];
			can_forge_mes[can_forge_sum][4] = forge[i][61];
			can_forge_map[can_forge_sum] = i;
			can_forge_sum++;
		}
	}

	/*显示所有合成项*/
	else if (list_id == 1) {
		for (int i = 0; i < 1024; i++) {
			if (forge[i][60] == 0)continue;
			int shop_id = SendMessageA(GetDlgItem(hWnd, IDC_TAB1), TCM_GETCURSEL, 0, 0);
			if (shop_id != 0 && shop_id - 1 != forge[i][59])continue;
			if (((var_3994 >> forge[i][59]) & 1) == 0)continue;

			for (int j = 0; j < 8; j++) {
				can_forge_item[can_forge_sum][j * 2] = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
				can_forge_item[can_forge_sum][j * 2 + 1] = forge[i][30 + j * 3 + 2];
			}
			can_forge_mes[can_forge_sum][0] = forge[i][54] + forge[i][55] * 256 + forge[i][56] * 65536 + forge[i][57] * 16777216;
			can_forge_mes[can_forge_sum][1] = forge[i][58];
			can_forge_mes[can_forge_sum][2] = forge[i][59];
			can_forge_mes[can_forge_sum][3] = forge[i][60];
			can_forge_mes[can_forge_sum][4] = forge[i][61];
			can_forge_map[can_forge_sum] = i;
			can_forge_sum++;
		}
	}

	else {
		for (int i = 0; i < 1024; i++) {
			if (forge[i][60] == 0)continue;
			int shop_id = SendMessageA(GetDlgItem(hWnd, IDC_TAB1), TCM_GETCURSEL, 0, 0);
			if (shop_id != 0 && shop_id - 1 != forge[i][59])continue;
			if (((var_3994 >> forge[i][59]) & 1) == 0)continue;

			int left_sum = forge[i][58];
			bool can_forge = false;
			for (int j = left_sum; j < 8; j++) {
				int item_id = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
				if (item_id == list_item_id[list_id - 2]) {
					can_forge = true;
				}
			}
			if (!can_forge)continue;
			for (int j = 0; j < 8; j++) {
				can_forge_item[can_forge_sum][j * 2] = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
				can_forge_item[can_forge_sum][j * 2 + 1] = forge[i][30 + j * 3 + 2];
			}
			can_forge_mes[can_forge_sum][0] = forge[i][54] + forge[i][55] * 256 + forge[i][56] * 65536 + forge[i][57] * 16777216;
			can_forge_mes[can_forge_sum][1] = forge[i][58];
			can_forge_mes[can_forge_sum][2] = forge[i][59];
			can_forge_mes[can_forge_sum][3] = forge[i][60];
			can_forge_sum++;
		}
	}

	/*显示列表*/
	for (int i = 0; i < 4; i++) {
		int forge_id = forge_page * 4 + i;
		if (forge_id >= can_forge_sum)continue;
		int item_sum = 8;
		for (int j = 0; j < 8; j++) {
			char name[100];
			int item_id = can_forge_item[forge_id][j * 2];
			if (item_id % 256 != 255) {
				int nums = can_forge_item[forge_id][j * 2 + 1];
				GetItemNameNum(item_id, name, nums);
				SendMessageA(GetDlgItem(hWnd, IDC_IM1 + i * 8 + j), WM_SETTEXT, 0, (LPARAM)name);
				//item_icon[i][j] = LoadDLLImage(hWnd, item_icon_dll, GetItemIcon(item_id));
				char file_name[30] = "E5/Item.e5";
				int icon_id = GetItemIcon(item_id);
				if (icon_id > 258 || icon_id < 2) icon_id = 109;
				item_icon[i][j] = LoadMyImage(file_name, icon_id, true);
			}
			else {
				item_sum = j;
				break;
			}
		}
		ShowModuleFrame(hWnd, i);
		for (int k = 0; k < item_sum; k++)
			ShowModuleSub(hWnd, i, k);

		char str[30] = "耗钱:";
		char money_sums[15];
		_itoa_s(can_forge_mes[forge_id][0], money_sums, 10);
		strcat_s(str, money_sums);
		char str4[30] = "\n剩余:";
		strcat_s(str, str4);
		if (can_forge_mes[forge_id][4] < 255) _itoa_s(can_forge_mes[forge_id][4], money_sums, 10);
		else strcpy(money_sums, "∞");
		strcat_s(str, money_sums);
		SendMessageA(GetDlgItem(hWnd, IDC_MONEY1 + i), WM_SETTEXT, 0, (LPARAM)str);

		char str2[3] = "+";
		for (int j = 0; j < item_sum - 1; j++)
			SendMessageA(GetDlgItem(hWnd, IDC_ADD1 + i * 7 + j), WM_SETTEXT, 0, (LPARAM)str2);
		char str3[3] = "=";
		SendMessageA(GetDlgItem(hWnd, IDC_ADD1 + i * 7 + can_forge_mes[forge_id][1] - 1), WM_SETTEXT, 0, (LPARAM)str3);

		bool can_forge = true;
		for (int j = 0; j < can_forge_mes[forge_id][1]; j++) {
			int item_id = can_forge_item[forge_id][j * 2];
			int item_num = can_forge_item[forge_id][j * 2 + 1];
			bool special = item_num / 128;
			item_num = item_num % 128;
			if (item_id % 256 != 255) {
				if (items_level[item_id] < item_num && !special)can_forge = false;
				if (items_distribution[item_id][item_num] == 0 && special)can_forge = false;
			}
		}
		ReadProcessMemory(hpro, (LPCVOID)0x4B077C, &money_sum, 4, 0);
		if (money_sum < can_forge_mes[forge_id][0])can_forge = false;
		if (can_forge_mes[forge_id][4] == 0)can_forge = false;
		EnableWindow(GetDlgItem(hWnd, IDC_DZ1 + i), can_forge);
	}

	CRect rect;
	GetWindowRect(GetDlgItem(hWnd, IDC_LIST2), rect);
	POINT topLeft = { rect.left, rect.top };
	ScreenToClient(hWnd, &topLeft);
	POINT topRight = { rect.right, rect.bottom };
	ScreenToClient(hWnd, &topRight);
	rect.left = topLeft.x + 5; rect.top = topLeft.y + 5; rect.right = topRight.x + 100; rect.bottom = topRight.y - 5;
	InvalidateRect(hWnd, rect, true);

	GetWindowRect(GetDlgItem(hWnd, IDC_MONEY_CUR), rect);
	topLeft = { rect.left, rect.top };
	ScreenToClient(hWnd, &topLeft);
	topRight = { rect.right, rect.bottom };
	ScreenToClient(hWnd, &topRight);
	rect.left = topLeft.x; rect.top = topLeft.y; rect.right = topRight.x; rect.bottom = topRight.y;
	InvalidateRect(hWnd, rect, true);
}

/*LRESULT CALLBACK ListBoxProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_VSCROLL:
		{
			// 处理滚动消息并传递给父窗口
			SendMessage(GetParent(hwnd), uMsg, wParam, (LPARAM)hwnd);
			break;
		}
	}

	return CallWindowProc(oldListBoxProc, hwnd, uMsg, wParam, lParam);
}*/

LRESULT CALLBACK ForgeProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
		case WM_INITDIALOG:
		{
			HICON hIcon = LoadIcon(h_exe_ins, MAKEINTRESOURCE(137));
			SendMessage(hWnd, WM_SETICON, FALSE, (LPARAM)hIcon);
			if (!gdiplusToken)InitGDIPlus(gdiplusToken);

			SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_SETITEMHEIGHT, 0, (LPARAM)15);
			SendMessage(GetDlgItem(hWnd, IDC_LIST3), LB_SETITEMHEIGHT, 0, (LPARAM)15);

			TCITEM tcItem = { 0 };
			tcItem.mask = TCIF_IMAGE | TCIF_TEXT;
			tcItem.pszText = (LPTSTR)TEXT("全部类型");
			tcItem.iImage = 0;
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 0, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("原版武器");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 1, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("拓展武器");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 2, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("原版防具");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 3, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("拓展防具");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 4, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("原版辅助");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 5, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("拓展辅助");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 6, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("四圣锻造");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 7, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("四圣分解");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 8, (LPARAM)&tcItem);
			tcItem.pszText = (LPTSTR)TEXT("其他");
			SendMessage(GetDlgItem(hWnd, IDC_TAB1), TCM_INSERTITEM, 9, (LPARAM)&tcItem);
			SendMessageA(GetDlgItem(hWnd, IDC_TAB1), TCM_SETCURSEL, 0, 0);

			for (int i = 0; i < 4; i++) {
				ShowWindow(GetDlgItem(hWnd, IDC_DZ1 + i), forge_operate);
			}

			forge_page = 0;

			DWORD var_3994;
			ReadProcessMemory(hpro, (LPCVOID)0x505E68, &var_3994, 4, 0);
			BYTE wojun;
			ReadProcessMemory(hpro, (LPCVOID)(0x4CEA00), &data_addr, 4, 0);
			bool can_item[515];
			for (int i = 0; i < 512; i++)can_item[i] = false;
			for (int i = 0; i < 1024; i++) {
				if (forge[i][60] == 0)continue;
				if (((var_3994 >> forge[i][59]) & 1) == 0)continue;
				int left_sum = forge[i][58];
				for (int j = left_sum; j < 8; j++) {
					int right_item_id = forge[i][30 + j * 3] + forge[i][30 + j * 3 + 1] * 256;
					if (right_item_id % 256 == 255)continue;
					can_item[right_item_id] = true;
				}
			}
			SendMessageA(GetDlgItem(hWnd, IDC_LIST2), LB_ADDSTRING, 0, (LPARAM)"可合成");
			SendMessageA(GetDlgItem(hWnd, IDC_LIST2), LB_ADDSTRING, 0, (LPARAM)"全部合成");
			list_item_sum = 0;
			for (int i = 0; i < 512; i++) {
				if (can_item[i] == true) {
					char name[20];
					GetItemName(i, name);
					name[16] = 0;
					SendMessageA(GetDlgItem(hWnd, IDC_LIST2), LB_ADDSTRING, 0, (LPARAM)name);
					list_item_id[list_item_sum++] = i;
				}
			}
			//oldListBoxProc = (WNDPROC)SetWindowLongPtr(GetDlgItem(hWnd, IDC_LIST2), GWLP_WNDPROC, (LONG_PTR)ListBoxProc);
			SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_SETCURSEL, 0, 0);

			SetWindowTextA(GetDlgItem(hWnd, IDC_PAGE), "1");
			ReadProcessMemory(hpro, (LPCVOID)0x492E20, &pattern_kind, 4, 0);

			pattern_kind = pattern_kind % 5;
			//if (pattern_kind < 4) {
				char file_name[30] = "Pattern.e5";
				pattern = LoadMyImage(file_name, pattern_kind, false);
				pattern->GetHBITMAP(NULL, &hbmp_pattern);
			//}

			char str[30] = "剩余金钱：";
			ReadProcessMemory(hpro, (LPCVOID)0x4B077C, &money_sum, 4, 0);
			char money_sums[15];
			_itoa_s(money_sum, money_sums, 10);
			strcat_s(str, money_sums);
			SendMessageA(GetDlgItem(hWnd, IDC_MONEY_CUR), WM_SETTEXT, 0, (LPARAM)str);
			RefreshHouse(hWnd);
			RefreshForge(hWnd, 0);

			break;
		}
		case WM_COMMAND:
		{
			if (LOWORD(wParam) == IDCANCEL)
			{
				//ShutdownGDIPlus(gdiplusToken);
				EndDialog(hWnd, LOWORD(wParam));
				return (INT_PTR)TRUE;
			}

			if (LOWORD(wParam) == IDC_LIST2 && HIWORD(wParam) == LBN_SELCHANGE) {
				forge_page = 0;
				SetWindowTextA(GetDlgItem(hWnd, IDC_PAGE), "1");
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_GETCURSEL, 0, 0);
				RefreshForge(hWnd, iIndex);
				return TRUE;
			}

			if (LOWORD(wParam) == IDC_NEXT) {
				forge_page++;
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_GETCURSEL, 0, 0);
				RefreshForge(hWnd, iIndex);
				char pages[10];
				_itoa_s(forge_page + 1, pages, 10);
				SetWindowTextA(GetDlgItem(hWnd, IDC_PAGE), pages);
			}
			if (LOWORD(wParam) == IDC_LAST) {
				if (forge_page <= 0)break;
				forge_page--;
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_GETCURSEL, 0, 0);
				RefreshForge(hWnd, iIndex);
				char pages[10];
				_itoa_s(forge_page + 1, pages, 10);
				SetWindowTextA(GetDlgItem(hWnd, IDC_PAGE), pages);
			}

			if (LOWORD(wParam) >= IDC_DZ1 && HIWORD(wParam) <= IDC_DZ4) {
				int forge_id = forge_page * 4 + LOWORD(wParam) - IDC_DZ1;
				int left_num = can_forge_mes[forge_id][1];
				/*扣除左边*/
				for (int i = 0; i < left_num; i++) {
					int item_id = can_forge_item[forge_id][i * 2];
					int item_num = can_forge_item[forge_id][i * 2 + 1];
					bool special = item_num / 128;
					item_num = item_num % 128;
					if (item_id % 256 == 255)continue;
					if (item_id < 255) {
						int best_item_pos = -1, best_item_num = 256;
						/*找仓库里符合条件的最低级装备*/
						for (int j = 0; j < 200; j++) {
							int cangku_item_id = 0, cangku_item_level = 0;
							ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + j * 3), &cangku_item_id, 1, 0);
							ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + j * 3 + 1), &cangku_item_level, 1, 0);
							if (cangku_item_id == item_id && cangku_item_level >= item_num && !special) {
								if (cangku_item_level < best_item_num) {
									best_item_num = cangku_item_level;
									best_item_pos = j;
								}
							}
							if (cangku_item_id == item_id && cangku_item_level == item_num && special) {
								if (cangku_item_level < best_item_num) {
									best_item_num = cangku_item_level;
									best_item_pos = j;
								}
							}
						}
						BYTE a = 255;
						WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + best_item_pos * 3), &a, 1, 0);
						WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + best_item_pos * 3 + 1), &a, 1, 0);
						WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + best_item_pos * 3 + 2), &a, 1, 0);
					}
					else {
						int cangku_item_num = 0;
						ReadProcessMemory(hpro, (LPCVOID)(item_count_addr + (item_id - 256) * item_len), &cangku_item_num, 1, 0);
						cangku_item_num -= item_num;
						WriteProcessMemory(hpro, (LPVOID)(item_count_addr + (item_id - 256) * item_len), &cangku_item_num, 1, 0);
					}
				}
				/*增加右边*/
				for (int i = left_num; i < 8; i++) {
					int item_id = can_forge_item[forge_id][i * 2];
					int item_num = can_forge_item[forge_id][i * 2 + 1];
					if (item_id % 256 == 255)continue;
					if (item_id < 255) {
						for (int j = 0; j < 200; j++) {
							int cangku_item_id = 0, cangku_item_level = 0;
							ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + j * 3), &cangku_item_id, 1, 0);
							ReadProcessMemory(hpro, (LPCVOID)(0x4B0783 + j * 3 + 1), &cangku_item_level, 1, 0);
							if (cangku_item_id == 0xFF) {
								BYTE a = 0;
								WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + j * 3), &item_id, 1, 0);
								WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + j * 3 + 1), &item_num, 1, 0);
								WriteProcessMemory(hpro, (LPVOID)(0x4B0783 + j * 3 + 2), &a, 1, 0);
								break;
							}
						}
					}
					else {
						int cangku_item_num = 0;
						ReadProcessMemory(hpro, (LPCVOID)(item_count_addr + (item_id - 256) * item_len), &cangku_item_num, item_len, 0);
						cangku_item_num += item_num;
						WriteProcessMemory(hpro, (LPVOID)(item_count_addr + (item_id - 256) * item_len), &cangku_item_num, item_len, 0);
					}
				}
				/*扣除次数*/
				if (forge[can_forge_map[forge_id]][61] != 255)
					forge[can_forge_map[forge_id]][61]--;
				/*金钱变动*/
				ReadProcessMemory(hpro, (LPCVOID)0x4B077C, &money_sum, 4, 0);
				money_sum -= can_forge_mes[forge_id][0];
				WriteProcessMemory(hpro, (LPVOID)0x4B077C, &money_sum, 4, 0);
				char str[30] = "剩余金钱：";
				char money_sums[15];
				_itoa_s(money_sum, money_sums, 10);
				strcat_s(str, money_sums);
				SendMessageA(GetDlgItem(hWnd, IDC_MONEY_CUR), WM_SETTEXT, 0, (LPARAM)str);

				char path_wav[256] = "WAV//Se09.wav";
				LoadWave(path_wav);

				RefreshHouse(hWnd);
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_GETCURSEL, 0, 0);
				RefreshForge(hWnd, iIndex);
			}

			if (HIWORD(wParam) == STN_CLICKED)
			{
				int id = LOWORD(wParam);
				if (id < IDC_IP1 || id > IDC_IP32) break;
				int i = (id - IDC_IP1) / 8, j = (id - IDC_IP1) % 8;
				int item_id = can_forge_item[forge_page * 4 + i][j * 2];
				if (item_id % 256 != 255) {
					if (item_id >= 256) {
						byte a = 1;
						WriteProcessMemory(hpro, (LPVOID)0x4CDF00, &a, 1, 0);
						item_id -= 256;
					}
					DWORD addr = 0x40BE92;
					__asm {
						push 0
						push 0
						push 1
						push item_id
						push hWnd
						call [addr]
					}
					byte b = 0;
					WriteProcessMemory(hpro, (LPVOID)0x4CDF00, &b, 1, 0);
				}
			}

			break;
		}
		case WM_NOTIFY:
		{
			if ((INT)wParam == IDC_TAB1)
			{
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST2), LB_GETCURSEL, 0, 0);
				RefreshForge(hWnd, iIndex);
				break;
			}
		}
		/*case WM_VSCROLL:
		{
			// 滚动时重绘ListBox
			RedrawWindow(GetDlgItem(hWnd, IDC_LIST2), NULL, NULL, RDW_INTERNALPAINT | RDW_UPDATENOW);
			UpdateWindow(GetDlgItem(hWnd, IDC_LIST2));
			InvalidateRect(GetDlgItem(hWnd, IDC_LIST2), NULL, true);
			break;
		}
		case WM_CTLCOLORLISTBOX:
		{
			//InvalidateRect(GetDlgItem(hWnd, IDC_LIST2), NULL, false);
			//RedrawWindow(GetDlgItem(hWnd, IDC_LIST2), NULL, NULL, RDW_INTERNALPAINT | RDW_UPDATENOW);

			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		}*/
		case WM_CTLCOLORSTATIC:
		{
			SetBkMode((HDC)wParam, TRANSPARENT);

			COLORREF textColorRed = RGB(255, 0, 0);
			COLORREF textColorGreen = RGB(20, 127, 20);
			HDC hdcStatic = (HDC)wParam;
			HWND hStatic = (HWND)lParam;

			int static_id = GetDlgCtrlID(hStatic);
			if (static_id >= IDC_IM1 && static_id <= IDC_IM32) {
				static_id -= IDC_IM1;
				int i = static_id / 8;
				int j = static_id % 8;
				if (j >= can_forge_mes[forge_page * 4 + i][1]) {
					// 设置静态控件的文字颜色
					SetTextColor(hdcStatic, textColorRed);
					// 设置静态控件的背景颜色
					SetBkMode(hdcStatic, TRANSPARENT);
					//return (INT_PTR)hBrush;
				}
				else {
					int forge_id = forge_page * 4 + i;
					int item_id = can_forge_item[forge_id][j * 2];
					if (item_id != 255) {
						int item_num = can_forge_item[forge_id][j * 2 + 1];
						if (item_id >= 256 && items_level[item_id] >= item_num) {
							SetTextColor(hdcStatic, textColorGreen);
							SetBkMode(hdcStatic, TRANSPARENT);
						}
						if (item_id < 256 && item_num < 128 && items_level[item_id] >= item_num) {
							SetTextColor(hdcStatic, textColorGreen);
							SetBkMode(hdcStatic, TRANSPARENT);
						}
						if (item_id < 256 && item_num > 128 && items_distribution[item_id][item_num - 128] > 0) {
							SetTextColor(hdcStatic, textColorGreen);
							SetBkMode(hdcStatic, TRANSPARENT);
						}
					}
				}
			}

			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		}
		case WM_ERASEBKGND:
		{
			return 1;  // 防止擦除背景以减少闪烁
		}
		case WM_ACTIVATE:
		{
			InvalidateRect(hWnd, NULL, TRUE);
			return 1;
		}
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps);
			SetBkMode(hdc, TRANSPARENT);

			if (pattern_kind < 5) {
				HDC memdc = CreateCompatibleDC(hdc);  //内存DC
				SelectObject(memdc, hbmp_pattern);        //将g_bg_bmp选入内存DC
				for (int i = 0; i < 20; i++)
					for (int j = 0; j < 10; j++)
						BitBlt(hdc, i * 48, j * 48, 48, 48, memdc, 0, 0, SRCCOPY);  //贴图到目标DC 
				DeleteDC(memdc);
			}

			forge_graphics = new Graphics(hdc);
			for (int i = 0; i < 4; i++)
			{
				for (int j = 0; j < 8; j++) {
					if (item_icon[i][j] != NULL) {
						CRect rect;
						HWND pic = GetDlgItem(hWnd, IDC_IP1 + i * 8 + j);
						GetWindowRect(pic, rect);
						POINT topLeft = { rect.left, rect.top };
						ScreenToClient(hWnd, &topLeft);
						forge_graphics->DrawImage(item_icon[i][j], topLeft.x, topLeft.y, rect.Width(), rect.Height());
					}
				}
			}
			delete forge_graphics;
			EndPaint(hWnd, &ps);

			return TRUE;
		}
	}
	return (INT_PTR)FALSE;
}

void ForgeDialog()
{
	ReadProcessMemory(hpro, (LPVOID)0x4B2C50, &h_wnd, 4, 0);
	DialogBox(h_dll_ins, MAKEINTRESOURCE(IDD_FORGE), h_wnd, (DLGPROC)ForgeProc);

	/*HWND dialog = CreateDialog(h_dll_ins, MAKEINTRESOURCE(IDD_MAIBING1), h_wnd, (DLGPROC)MaibingProc);
	SetParent(dialog, h_wnd);
	ShowWindow(dialog, SW_SHOW);*/
}