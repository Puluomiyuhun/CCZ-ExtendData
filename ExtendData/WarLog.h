#pragma once
#include "Var.h"
#include "tool.h"
#include "resource.h"
#include <stdlib.h>
#include <commctrl.h>

void Insert_log(BYTE id, BYTE round, char* message, DWORD score)
{
	war_log_item[global_var[0]].id = id;
	war_log_item[global_var[0]].round = round;
	strcpy_s(war_log_item[global_var[0]].message, 100, message);
	war_log_item[global_var[0]].score = score;
}

void init(HWND h_dialog)
{
	HWND h_list1 = GetDlgItem(h_dialog, IDC_WARLOG_LIST1);
	LONG style = GetWindowLong(h_list1, GWL_STYLE);
	style |= LBS_MULTICOLUMN | LBS_HASSTRINGS;
	SetWindowLong(h_list1, GWL_STYLE, style);

	char filename[30] = "E5\\Logo.e5";
	hbmp_pattern = (HBITMAP)LoadImageA(NULL, "D:\\曹操传\\楚汉韩信传6.5\\BMP\\pattern1.bmp", IMAGE_BITMAP, 48, 48, LR_LOADFROMFILE);
	if (hbmp_pattern == NULL)exit(1);

	LVCOLUMN column;
	ZeroMemory(&column, sizeof(column));
	column.pszText = ConvertCharToLPWSTR("编号");
	column.cx = 40;
	column.mask = LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM;
	ListView_InsertColumn(h_list1, 0, &column);

	column.pszText = ConvertCharToLPWSTR("回合");
	column.cx = 40;
	ListView_InsertColumn(h_list1, 1, &column);

	column.pszText = ConvertCharToLPWSTR("事件");
	column.cx = 200;
	ListView_InsertColumn(h_list1, 2, &column);

	column.pszText = ConvertCharToLPWSTR("分数影响");
	column.cx = 70;
	ListView_InsertColumn(h_list1, 3, &column);

	LVITEM lvItem = { 0 };
	lvItem.mask = LVIF_TEXT | LVIF_IMAGE;
	lvItem.iItem = 0;
	lvItem.iSubItem = 0;
	lvItem.pszText = (LPTSTR)TEXT("0");
	lvItem.iImage = 0;
	ListView_InsertItem(h_list1, &lvItem);
	lvItem.iSubItem = 1;
	lvItem.pszText = (LPTSTR)TEXT("1");
	SendMessage(h_list1, LVM_SETITEMTEXT, 0, (LPARAM)&lvItem);
	lvItem.iSubItem = 2;
	lvItem.pszText = (LPTSTR)TEXT("战斗开始。");
	SendMessage(h_list1, LVM_SETITEMTEXT, 0, (LPARAM)&lvItem);

	lvItem.iItem = 1;
	lvItem.iSubItem = 0;
	lvItem.pszText = (LPTSTR)TEXT("1");
	lvItem.iImage = 0;
	ListView_InsertItem(h_list1, &lvItem);
	lvItem.iSubItem = 1;
	lvItem.pszText = (LPTSTR)TEXT("3");
	SendMessage(h_list1, LVM_SETITEMTEXT, 1, (LPARAM)&lvItem);
	lvItem.iSubItem = 2;
	lvItem.pszText = (LPTSTR)TEXT("敌军主将阵亡。");
	SendMessage(h_list1, LVM_SETITEMTEXT, 1, (LPARAM)&lvItem);
	lvItem.iSubItem = 3;
	lvItem.pszText = (LPTSTR)TEXT("+2");
	SendMessage(h_list1, LVM_SETITEMTEXT, 1, (LPARAM)&lvItem);
}

LRESULT CALLBACK WarLogProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
		case WM_INITDIALOG:
			init(hWnd);
			break;
		case WM_COMMAND:
		{
			if (LOWORD(wParam) == IDCANCEL)
			{
				EndDialog(hWnd, LOWORD(wParam));
				return (INT_PTR)TRUE;
			}
		}
		case WM_CTLCOLORSTATIC:
		{
			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		}
		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps); 
			SetBkMode(hdc, TRANSPARENT);

			HDC memdc = CreateCompatibleDC(hdc);  //内存DC
			SelectObject(memdc, hbmp_pattern);        //将g_bg_bmp选入内存DC
			for (int i = 0; i < 20; i++)
				for (int j = 0; j < 10; j++)
					BitBlt(hdc, i * 48, j * 48, 48, 48, memdc, 0, 0, SRCCOPY);  //贴图到目标DC 
			DeleteDC(memdc);

			EndPaint(hWnd, &ps);
		}
	}
	return (INT_PTR)FALSE;
}

void WarLog()
{
	HWND dialog = CreateDialog(h_dll_ins, MAKEINTRESOURCE(IDD_WARLOG), h_wnd, (DLGPROC)WarLogProc);
	ShowWindow(dialog, SW_SHOW);
}