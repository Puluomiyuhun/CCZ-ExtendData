#pragma once
#include "Var.h"
#include "tool.h"
#include "resource.h"
#include "gdiplus.h" 

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib") 

bool button_enable[7] = { 1,1,1,1,1,1,1 };
int button_order[7] = { 0,0,0,0,0,0,0 };    //{ 0,1,2,6,3,4,255 };

const int xDirection[9] = { 3,1,-1,-3,-1,1,0,0,0 };
const int yDirection[9] = { 0,2,2,0,-2,-2,0,3,-3 };
int der_x[7];
int der_y[7];
int origin_pos[2] = { 100,100 };
int button_size[7] = { 48,48,48,48,48,48,48 };
const int MOVE_STEP = 10;
const float move_weight[9] = { 1,1.36,1.36,1,1.36, 1.36,0,1,1 };
int TIMER_ID = 4000;
const int TIMER_INTERVAL = 20;
bool refresh = true;
int steps = 0;

HWND hButtons[7];
HBRUSH hDialogBrush = CreateSolidBrush(RGB(0, 0, 0));
HWND dialog1 = NULL, dialog2 = NULL;
Gdiplus::Graphics* op_graphics;
Gdiplus::Bitmap* op_icon[7];
Gdiplus::Bitmap* op_icon_gray[7];
int bMouseHover = -1;

WNDPROC OldBtnProc;

int operate_result = -1;

void CheckButtonEnable() {
	int result = 0;
	ReadProcessMemory(hpro, (LPVOID)(0x4B5E98 + 0x34), &button_enable[0], 1, 0);
	ReadProcessMemory(hpro, (LPVOID)(0x4B5E98 + 0x38), &button_enable[1], 1, 0);
	ReadProcessMemory(hpro, (LPVOID)(0x4B5E98 + 0x3C), &button_enable[2], 1, 0);
	DWORD addr4 = 0x4225FB, addr5 = 0x419D6D, addr6 = 0x41BC16;
	__asm {
		mov ecx, dword ptr ds:[0x4CE7CC]
		call [addr4]
		mov button_enable[4], al
		push 0x4AC748
		call [addr5]
		mov button_enable[5], al
		call [addr6]
		mov button_enable[6], al
	}
}

void SetTransparentBackground(HWND hDlg) {
	SetWindowLong(hDlg, GWL_EXSTYLE, GetWindowLong(hDlg, GWL_EXSTYLE) | WS_EX_LAYERED);
	SetLayeredWindowAttributes(hDlg, RGB(0, 0, 0), 0, LWA_COLORKEY);
	//SetLayeredWindowAttributes(hDlg, 0, 100, LWA_ALPHA);
}

LRESULT CALLBACK NewBtnProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	int id = GetDlgCtrlID(hwnd) - IDC_OPERATE1;
	if (refresh == true)return CallWindowProc(OldBtnProc, hwnd, uMsg, wParam, lParam);
	switch (uMsg)
	{
		case WM_MOUSEMOVE://注意，只要当鼠标位于窗口内，即使没有移动，也会产生WM_MOUSEMOVE消息
		{
			if (bMouseHover != id)
			{
				bMouseHover = id;

				TRACKMOUSEEVENT tme;
				tme.cbSize = sizeof(tme);
				tme.hwndTrack = hwnd;
				tme.dwFlags = TME_LEAVE | TME_HOVER;
				tme.dwHoverTime = HOVER_DEFAULT;
				TrackMouseEvent(&tme);
			}
			break;
		}

		//可以用于显示ToolTip提示框
		case WM_MOUSEHOVER:
			break;

		case WM_MOUSELEAVE:
			bMouseHover = - 1;
			break;
		case WM_RBUTTONDOWN: {
			char path_wav[256] = "WAV//Se01.wav";
			LoadWave(path_wav);
			operate_result = 255;
			KillTimer(dialog2, TIMER_ID);
			EndDialog(dialog2, NULL);
			EndDialog(dialog1, NULL);
			return (INT_PTR)TRUE;
		}
	}
	return CallWindowProc(OldBtnProc, hwnd, uMsg, wParam, lParam);
}

INT_PTR CALLBACK OperateProc2(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
	static int counter = 0;
	TCHAR szCounter[32];
	DRAWITEMSTRUCT* pdis;
	switch (message) {
		case WM_INITDIALOG: {
			SetTransparentBackground(hDlg);
			if (!gdiplusToken)InitGDIPlus(gdiplusToken);

			origin_pos[0] = 100; origin_pos[1] = 100;
			steps = 0;
			for (int i = 0; i < 7; i++) {
				ReadProcessMemory(hpro, (LPVOID)(0x4F1000 + i), &button_order[i], 1, 0);
			}
			CheckButtonEnable();

			int war_id = 0;
			ReadProcessMemory(hpro, (LPVOID)0x4B5DDB, &war_id, 1, 0);
			int x = 0, y = 0;
			ReadProcessMemory(hpro, (LPVOID)(0x4A7B20 + war_id * 48 + 6), &x, 1, 0);
			ReadProcessMemory(hpro, (LPVOID)(0x4A7B20 + war_id * 48 + 7), &y, 1, 0);
			x *= 48; y *= 48;
			int off_x = 0, off_y = 0;
			ReadProcessMemory(hpro, (LPVOID)0x4B4254, &off_x, 4, 0);
			ReadProcessMemory(hpro, (LPVOID)0x4B4258, &off_y, 4, 0);
			x -= off_x;
			y -= off_y;

			RECT rect_main;
			GetWindowRect(h_wnd, &rect_main);

			SetWindowPos(hDlg, NULL, rect_main.left + x - 100, rect_main.top + y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

			char image_name1[30] = "BMP/icon_0.png";
			op_icon[0] = LoadPathImage(image_name1); op_icon_gray[0] = LoadPathImage(image_name1);
			char image_name2[30] = "BMP/icon_1.png";
			op_icon[1] = LoadPathImage(image_name2); op_icon_gray[1] = LoadPathImage(image_name2);
			char image_name3[30] = "BMP/icon_2.png";
			op_icon[2] = LoadPathImage(image_name3); op_icon_gray[2] = LoadPathImage(image_name3);
			char image_name4[30] = "BMP/icon_3.png";
			op_icon[3] = LoadPathImage(image_name4); op_icon_gray[3] = LoadPathImage(image_name4);
			char image_name5[30] = "BMP/icon_4.png";
			op_icon[4] = LoadPathImage(image_name5); op_icon_gray[4] = LoadPathImage(image_name5);
			char image_name6[30] = "BMP/icon_5.png";
			op_icon[5] = LoadPathImage(image_name6); op_icon_gray[5] = LoadPathImage(image_name6);
			char image_name7[30] = "BMP/icon_6.png";
			op_icon[6] = LoadPathImage(image_name7); op_icon_gray[6] = LoadPathImage(image_name7);

			for (int i = 0; i < 7; i++) {
				if (op_icon[i] == NULL)continue;
				ConvertToGrayscale(op_icon_gray[i]);
			}

			for (int i = 0; i < 7; i++) {
				der_x[i] = 0;
				der_y[i] = 0;
				button_size[i] = 48;
			}
			bMouseHover = -1;
			for (int i = 0; i < 7; i++) {
				if (button_order[i] == 255)continue;
				hButtons[i] = CreateWindow(
					TEXT("BUTTON"),
					TEXT("行动"),
					WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON | BS_OWNERDRAW,
					origin_pos[0], origin_pos[1], 48, 48,
					hDlg,
					(HMENU)(IDC_OPERATE1 + i),
					h_dll_ins,
					NULL
				);
				OldBtnProc = (WNDPROC)SetWindowLong(hButtons[i], GWL_WNDPROC, (LONG)NewBtnProc);
			}

			SetTimer(hDlg, TIMER_ID, TIMER_INTERVAL, NULL);

			return (INT_PTR)TRUE;
		}
		case WM_TIMER: {
			if (wParam == TIMER_ID) {
				if (steps >= 3) {
					if (refresh == true)
						bMouseHover = -1;
					refresh = false;
				}
				else {
					refresh = true;
					steps++;
				}
				for (int i = 0; i < 7; i++) {
					if (button_order[i] == 255)continue;
					int order_i = button_order[i];
					if (refresh) {
						/*检测一下是不是到边界了*/
						RECT rect_main, rect_op;
						GetWindowRect(h_wnd, &rect_main);
						GetWindowRect(hDlg, &rect_op);
						int global_x = rect_op.left + origin_pos[0] + der_x[i];
						int global_y = rect_op.top + origin_pos[1] + der_y[i];

						bool can_move_x = true, can_move_y = true;
						//if (xDirection[order_i] > 0 && global_x + 48 > rect_main.right)can_move_x = false;
						//if (xDirection[order_i] < 0 && global_x < rect_main.left)can_move_x = false;
						if (yDirection[order_i] > 0 && global_y + 72 > rect_main.bottom)can_move_y = false;
						//if (yDirection[order_i] < 0 && global_y < rect_main.top)can_move_y = false;

						if (can_move_x)
							der_x[i] += int(xDirection[order_i] * MOVE_STEP * move_weight[order_i]);
						if (can_move_y)
							der_y[i] += int(yDirection[order_i] * MOVE_STEP * move_weight[order_i]);
						//der_x[i] += int(xDirection[i] * MOVE_STEP * move_weight[i]);
						//der_y[i] += int(yDirection[i] * MOVE_STEP * move_weight[i]);
					}

					if (bMouseHover != i || refresh || !button_enable[i]) {
						if (button_size[i] == 48)SetWindowPos(hButtons[i], NULL, origin_pos[0] + der_x[i], origin_pos[1] + der_y[i], 0, 0, SWP_NOSIZE | SWP_NOZORDER);
						else {
							SetWindowPos(hButtons[i], NULL, origin_pos[0] + der_x[i], origin_pos[1] + der_y[i], 48, 48, SWP_NOZORDER);
							button_size[i] = 48;
							InvalidateRect(GetDlgItem(hDlg, IDC_OPERATE1 + i), NULL, true);
						}
					}
					else{
						if (button_size[i] == 64)SetWindowPos(hButtons[i], NULL, origin_pos[0] + der_x[i] - 8, origin_pos[1] + der_y[i] - 8, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
						else {
							SetWindowPos(hButtons[i], NULL, origin_pos[0] + der_x[i] - 8, origin_pos[1] + der_y[i] - 8, 64, 64, SWP_NOZORDER);
							button_size[i] = 64;
							InvalidateRect(GetDlgItem(hDlg, IDC_OPERATE1 + i), NULL, true);
							char path_wav[256] = "WAV//Se00.wav";
							LoadWave(path_wav);
						}
					}
				}
				if (refresh)InvalidateRect(hDlg, NULL, true);
			}
			return (INT_PTR)TRUE;
		}
		case WM_COMMAND: {
			if (LOWORD(wParam) >= IDC_OPERATE1 && LOWORD(wParam) <= IDC_OPERATE7) {
				if (button_enable[LOWORD(wParam) - IDC_OPERATE1] == false)break;
				operate_result = LOWORD(wParam) - IDC_OPERATE1 + 1;

				char path_wav[256] = "WAV//Se15.wav";
				LoadWave(path_wav);
				KillTimer(hDlg, TIMER_ID);
				EndDialog(hDlg, LOWORD(wParam));
				EndDialog(dialog1, NULL);
				return (INT_PTR)TRUE;
			}
			break;
		}
		case WM_CTLCOLORDLG:
			//SetBkMode((HDC)wParam, TRANSPARENT);
			//return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
			return (INT_PTR)hDialogBrush;
		case WM_CTLCOLORBTN:
			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		case WM_DRAWITEM: {
			DRAWITEMSTRUCT* pDIS = (DRAWITEMSTRUCT*)lParam;
			HDC hdcMem;
			RECT rcBitmap;
			BITMAP bitmap;

			int k = pDIS->CtlID - IDC_OPERATE1;
			op_graphics = new Gdiplus::Graphics(pDIS->hDC);

			if (button_enable[k])
				op_graphics->DrawImage(op_icon[k], int(pDIS->rcItem.left), pDIS->rcItem.top,
					pDIS->rcItem.right - pDIS->rcItem.left,
					pDIS->rcItem.bottom - pDIS->rcItem.top);
			else
				op_graphics->DrawImage(op_icon_gray[k], int(pDIS->rcItem.left), pDIS->rcItem.top,
					pDIS->rcItem.right - pDIS->rcItem.left,
					pDIS->rcItem.bottom - pDIS->rcItem.top);
			delete op_graphics;
			return TRUE;
		}
		case WM_CLOSE: {
			KillTimer(hDlg, TIMER_ID);
			EndDialog(hDlg, IDCANCEL);
			return (INT_PTR)TRUE;
		}
	}
	return (INT_PTR)FALSE;
}

INT_PTR CALLBACK OperateProc1(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
	switch (message) {
		case WM_INITDIALOG: {
			dialog1 = hDlg;
			RECT rect_main;
			GetWindowRect(h_wnd, &rect_main);
			int width = rect_main.right - rect_main.left;
			int height = rect_main.bottom - rect_main.top;
			SetWindowPos(hDlg, NULL, rect_main.left, rect_main.top, width, height, SWP_NOZORDER);
			dialog2 = CreateDialog(h_dll_ins, MAKEINTRESOURCE(IDD_OPERATE), hDlg, (DLGPROC)OperateProc2);
			ShowWindow(dialog2, SW_SHOW);
			return (INT_PTR)TRUE;
		}
		case WM_CTLCOLORDLG: {
			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
			//return (INT_PTR)hDialogBrush;
		}
		case WM_RBUTTONDOWN: {
			char path_wav[256] = "WAV//Se01.wav";
			LoadWave(path_wav);
			operate_result = 255;
			KillTimer(hDlg, TIMER_ID);
			EndDialog(dialog2, NULL);
			EndDialog(dialog1, NULL);
			return (INT_PTR)TRUE;
		}
		case WM_CLOSE: {
			KillTimer(hDlg, TIMER_ID);
			EndDialog(hDlg, IDCANCEL);
			return (INT_PTR)TRUE;
		}
	}
	return (INT_PTR)FALSE;
}

int OperateDialog()
{
	operate_result = -1;
	ReadProcessMemory(hpro, (LPVOID)0x4B2C50, &h_wnd, 4, 0);
	DialogBox(h_dll_ins, MAKEINTRESOURCE(IDD_OPERATE), h_wnd, (DLGPROC)OperateProc1);
	dialog1 = NULL; dialog2 = NULL;
	return operate_result;
}