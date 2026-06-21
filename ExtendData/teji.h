#pragma once
#include "Var.h"
#include "tool.h"
#include "resource.h"
#include "gdiplus.h" 

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib") 

Gdiplus::Bitmap* photo, *pattern;

int list_teji_id[35];
int list_teji_sum = 0;
int teji_page = 0;
DWORD data_addr;

Gdiplus::Graphics* graphics;

typedef void (*ShowPersonFunction)(DWORD a);

typedef void (*EffectTextFunction)(char *a, DWORD b, DWORD c);
EffectTextFunction etfPtr;

void RefreshPerson(HWND hWnd, int data_id)
{
	/*刷新头像*/
	WORD face_id;
	ReadProcessMemory(hpro, (LPCVOID)(0x50F000 + data_id * 2), &face_id, 4, 0);
	if (face_id != 0)face_id += 7;
	char file_name[30] = "E5\\Face.e5";
	delete photo;
	photo = LoadMyImage(file_name, face_id, true);
	/*刷新区域*/
	/*CRect rect;
	GetWindowRect(GetDlgItem(hWnd, IDC_STATIC_HEAD), rect);
	POINT topLeft = { rect.left, rect.top };
	ScreenToClient(hWnd, &topLeft);
	POINT topRight = { rect.right, rect.bottom };
	ScreenToClient(hWnd, &topRight);
	rect.left = topLeft.x + 5; rect.top = topLeft.y + 5; rect.right = topRight.x - 5; rect.bottom = topRight.y - 5;
	InvalidateRect(hWnd, rect, true);

	GetWindowRect(GetDlgItem(hWnd, IDC_LIST1), rect);
	topLeft = { rect.left, rect.top };
	ScreenToClient(hWnd, &topLeft);
	topRight = { rect.right, rect.bottom };
	ScreenToClient(hWnd, &topRight);
	rect.left = topLeft.x; rect.top = topLeft.y; rect.right = topRight.x; rect.bottom = topRight.y;
	InvalidateRect(hWnd, rect, true);*/

	/*更新名称*/
	char name[40];
	ReadProcessMemory(hpro, (LPCVOID)(data_addr + data_id * 0x48 + 0x8), name, 8, 0);
	name[8] = 0;
	SendMessageA(GetDlgItem(hWnd, IDC_BUTTON7), WM_SETTEXT, 0, (LPARAM)name);

	char nums_show[40];
	/*检测特技 IDC_PROGRESS1 + i * 3*/
	for (int i = 0; i < 4; i++) {
		int effect_index = teji_page * 4 + i;
		int effect_id = person_effect[data_id][effect_index][0];
		if (effect_id != 0xFF) {
			char name2[40];
			ReadProcessMemory(hpro, (LPCVOID)(0x4CC600 + effect_id * 0x10), name2, 15, 0);
			name2[15] = 0;
			int nums_kind = 0;
			ReadProcessMemory(hpro, (LPCVOID)(0x4CC600 + effect_id * 0x10 + 0xF), &nums_kind, 1, 0);
			etfPtr = reinterpret_cast<EffectTextFunction>(0x428372);
			etfPtr(nums_show, (DWORD)person_effect[data_id][effect_index][1], nums_kind);
			__asm {sub esp, 0xC}

			nums_show[15] = 0;
			strcat_s(name2, " ");
			strcat_s(name2, nums_show);
			SendMessageA(GetDlgItem(hWnd, IDC_STATIC_TEJI1 + i * 3), WM_SETTEXT, 0, (LPARAM)name2);

			EnableWindow(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), FALSE);

			int book_sum = 0;
			ReadProcessMemory(hpro, (LPCVOID)(item_count_addr + 20 * item_len), &book_sum, 1, 0);

			char cur_exp[5];
			_itoa_s(person_effect[data_id][effect_index][2], cur_exp, 10);
			SendMessageA(GetDlgItem(hWnd, IDC_JINGYAN1 + i), WM_SETTEXT, 0, (LPARAM)cur_exp);

			if (book_sum == 0)
				SendMessageA(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), WM_SETTEXT, 0, (LPARAM)"缺经验书");
			else if (effect_message[effect_id][0] == 0)
				SendMessageA(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), WM_SETTEXT, 0, (LPARAM)"不可成长");
			else if (person_effect[data_id][effect_index][1] >= effect_message[effect_id][2])
				SendMessageA(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), WM_SETTEXT, 0, (LPARAM)"已达上限");
			else {
				EnableWindow(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), true);
				char str[30] = "经验+";
				char book_sums[5];
				_itoa_s(effect_message[effect_id][4], book_sums, 10);
				strcat_s(str, book_sums);
				SendMessageA(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), WM_SETTEXT, 0, (LPARAM)str);
			}
			SendMessage(GetDlgItem(hWnd, IDC_PROGRESS1 + i * 3), PBM_SETPOS, (WPARAM)(person_effect[data_id][effect_index][2] / 2), 0);
			//SendMessage(GetDlgItem(hWnd, IDC_PROGRESS1 + i * 3), PBM_SETPOS, (WPARAM)(i*25), 0);
		}
		else {
			SendMessageA(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), WM_SETTEXT, 0, (LPARAM)"无特技");
			EnableWindow(GetDlgItem(hWnd, IDC_BUTTON_EXP1 + i * 3), false);
			SendMessageA(GetDlgItem(hWnd, IDC_STATIC_TEJI1 + i * 3), WM_SETTEXT, 0, (LPARAM)"无");
			SendMessage(GetDlgItem(hWnd, IDC_PROGRESS1 + i * 3), PBM_SETPOS, 0, 0);
			SendMessageA(GetDlgItem(hWnd, IDC_JINGYAN1 + i), WM_SETTEXT, 0, (LPARAM)"");
		}

	}

	InvalidateRect(hWnd, NULL, true);
}

LRESULT CALLBACK TejiProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
		case WM_INITDIALOG:
		{
			HICON hIcon = LoadIcon(h_exe_ins, MAKEINTRESOURCE(137));
			SendMessage(hWnd, WM_SETICON, FALSE, (LPARAM)hIcon);
			if (!gdiplusToken)InitGDIPlus(gdiplusToken);

			list_teji_sum = 0;

			SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_SETITEMHEIGHT, 0, (LPARAM)15);
			BYTE wojun;
			ReadProcessMemory(hpro, (LPCVOID)(0x4CEA00), &data_addr, 4, 0);
			for (int i = 0; i < 1024; i++) {
				ReadProcessMemory(hpro, (LPCVOID)(data_addr + i * 0x48 + 0x2A), &wojun, 1, 0);
				if (wojun == 0) {
					char name[20];
					ReadProcessMemory(hpro, (LPCVOID)(data_addr + i * 0x48 + 0x8), name, 8, 0);
					name[8] = 0;
					SendMessageA(GetDlgItem(hWnd,IDC_LIST1), LB_ADDSTRING, 0, (LPARAM)name);
					list_teji_id[list_teji_sum++] = i;
				}
			}
			SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_SETCURSEL, 0, 0);

			ReadProcessMemory(hpro, (LPCVOID)0x492E20, &pattern_kind, 4, 0);
			if (pattern_kind < 5) {
				char file_name[30] = "Pattern.e5";
				pattern = LoadMyImage(file_name, pattern_kind, false);
				pattern->GetHBITMAP(NULL, &hbmp_pattern);
			}
			char str[30] = "书数：";
			int book_sum = 0;
			ReadProcessMemory(hpro, (LPCVOID)(LPCVOID)(item_count_addr + 20 * item_len), &book_sum, 1, 0);
			char book_sums[5];
			_itoa_s(book_sum, book_sums, 10);
			strcat_s(str, book_sums);
			SendMessageA(GetDlgItem(hWnd, IDC_STATIC_BOOK), WM_SETTEXT, 0, (LPARAM)str);

			SetWindowTextA(GetDlgItem(hWnd, IDC_EDIT1), "1");

			if (list_teji_sum > 0)
				RefreshPerson(hWnd, list_teji_id[0]);
			else
				for (int i = 0; i < 4; i++)SendMessageA(GetDlgItem(hWnd, IDC_JINGYAN1 + i), WM_SETTEXT, 0, (LPARAM)"");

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

			if (LOWORD(wParam) == IDC_LIST1 && HIWORD(wParam) == LBN_SELCHANGE) {
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_GETCURSEL, 0, 0);
				RefreshPerson(hWnd, list_teji_id[iIndex]);
				return TRUE;
			}

			if (LOWORD(wParam) == IDC_BUTTON5) {
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_GETCURSEL, 0, 0);
				if (teji_page <= 0)break;
				teji_page--;
				RefreshPerson(hWnd, list_teji_id[iIndex]);
				char pages[10];
				_itoa_s(teji_page + 1, pages, 10);
				SetWindowTextA(GetDlgItem(hWnd, IDC_EDIT1), pages);
			}

			if (LOWORD(wParam) == IDC_BUTTON6) {
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_GETCURSEL, 0, 0);
				teji_page++;
				RefreshPerson(hWnd, list_teji_id[iIndex]);
				char pages[10];
				_itoa_s(teji_page + 1, pages, 10);
				SetWindowTextA(GetDlgItem(hWnd, IDC_EDIT1), pages);
			}

			if (LOWORD(wParam) == IDC_BUTTON7) {
				if (list_teji_sum == 0)break;
				ShowPersonFunction funcPtr = reinterpret_cast<ShowPersonFunction>(0x479728);
				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_GETCURSEL, 0, 0);
				funcPtr(list_teji_id[iIndex]);
				__asm{sub esp, 4}
			}

			int button_id = LOWORD(wParam) - IDC_BUTTON1;
			if (button_id % 3 != 0)button_id = -1;
			else button_id /= 3;
			if (button_id >= 0 && button_id < 4)
			{
				int book_sum = 0;
				ReadProcessMemory(hpro, (LPCVOID)(LPCVOID)(item_count_addr + 20 * item_len), &book_sum, 1, 0);
				book_sum--;
				WriteProcessMemory(hpro, (LPVOID)(LPCVOID)(item_count_addr + 20 * item_len), &book_sum, 1, 0);
				char str[30] = "书数：";
				char book_sums[5];
				_itoa_s(book_sum, book_sums, 10);
				strcat_s(str, book_sums);
				SendMessageA(GetDlgItem(hWnd, IDC_STATIC_BOOK), WM_SETTEXT, 0, (LPARAM)str);

				int iIndex = SendMessage(GetDlgItem(hWnd, IDC_LIST1), LB_GETCURSEL, 0, 0);
				int data_id = list_teji_id[iIndex];
				int effect_index = teji_page * 4 + button_id;
				int effect_id = person_effect[data_id][effect_index][0];
				AddEffectEXP(data_id, effect_index, effect_message[effect_id][4]);
				RefreshPerson(hWnd, data_id);
				return TRUE;
			}
			break;
		}
		/*case WM_CTLCOLORLISTBOX:
		{
			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		}*/
		case WM_CTLCOLORSTATIC:
		{
			SetBkMode((HDC)wParam, TRANSPARENT);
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

			if (list_teji_sum > 0) {
				graphics = new Gdiplus::Graphics(hdc);
				CRect rect;
				HWND pic = GetDlgItem(hWnd, IDC_STATIC_HEAD);
				GetWindowRect(pic, rect);
				POINT topLeft = { rect.left, rect.top };
				ScreenToClient(hWnd, &topLeft);
				graphics->DrawImage(photo, topLeft.x + 5, topLeft.y + 5, rect.Width() - 10, rect.Height() - 10);
				delete graphics;
			}
			EndPaint(hWnd, &ps);
			return TRUE;
		}
	}
	return (INT_PTR)FALSE;
}

void TejiDialog()
{
	ReadProcessMemory(hpro, (LPVOID)0x4B2C50, &h_wnd, 4, 0);
	DialogBox(h_dll_ins, MAKEINTRESOURCE(IDD_TEJI), h_wnd, (DLGPROC)TejiProc);

	/*HWND dialog = CreateDialog(h_dll_ins, MAKEINTRESOURCE(IDD_MAIBING1), h_wnd, (DLGPROC)MaibingProc);
	SetParent(dialog, h_wnd);
	ShowWindow(dialog, SW_SHOW);*/
}