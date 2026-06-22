#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"
#include "operate.h"
#include "resource.h"
#include <gdiplus.h>
#include <cstdio>

using namespace Gdiplus;
#pragma comment(lib, "gdiplus.lib")

static bool button_enable[7] = { 1,1,1,1,1,1,1 };
static int button_order[7] = { 0,0,0,0,0,0,0 };

static const int xDirection[9] = { 3,1,-1,-3,-1,1,0,0,0 };
static const int yDirection[9] = { 0,2,2,0,-2,-2,0,3,-3 };
static int der_x[7];
static int der_y[7];
static int origin_pos[2] = { 100,100 };
static int button_size[7] = { 48,48,48,48,48,48,48 };
static const int MOVE_STEP = 10;
static const float move_weight[9] = { 1,1.36f,1.36f,1,1.36f, 1.36f,0,1,1 };
static int TIMER_ID = 4000;
static const int TIMER_INTERVAL = 20;
static bool refresh = true;
static int steps = 0;

static HWND hButtons[7];
static HBRUSH hDialogBrush = CreateSolidBrush(RGB(0, 0, 0));
static HWND dialog1 = NULL, dialog2 = NULL;
static Gdiplus::Graphics* op_graphics;
static Gdiplus::Bitmap* op_icon[7];
static Gdiplus::Bitmap* op_icon_gray[7];
static int bMouseHover = -1;

static WNDPROC OldBtnProc;

static int operate_result = -1;

static void CheckButtonEnable() {
	int result = 0;
	ReadProcessMemory(hpro, (LPVOID)(ADDR_OPERATE_CTX + 0x34), &button_enable[0], 1, 0);
	ReadProcessMemory(hpro, (LPVOID)(ADDR_OPERATE_CTX + 0x38), &button_enable[1], 1, 0);
	ReadProcessMemory(hpro, (LPVOID)(ADDR_OPERATE_CTX + 0x3C), &button_enable[2], 1, 0);
	DWORD addr4 = ADDR_FN_AUTO_STRATEGY, addr5 = ADDR_FN_CHECK_TARGET, addr6 = ADDR_FN_CHECK_DEFEND;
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

static void SetTransparentBackground(HWND hDlg) {
	SetWindowLong(hDlg, GWL_EXSTYLE, GetWindowLong(hDlg, GWL_EXSTYLE) | WS_EX_LAYERED);
	SetLayeredWindowAttributes(hDlg, RGB(0, 0, 0), 0, LWA_COLORKEY);
}

static LRESULT CALLBACK NewBtnProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	int id = GetDlgCtrlID(hwnd) - IDC_OPERATE1;
	if (refresh == true)return CallWindowProc(OldBtnProc, hwnd, uMsg, wParam, lParam);
	switch (uMsg)
	{
		case WM_MOUSEMOVE:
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

static INT_PTR CALLBACK OperateProc2(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
	static int counter = 0;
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
			ReadProcessMemory(hpro, (LPVOID)(ADDR_UNIT_BASE + war_id * UNIT_ENTRY_SIZE + 6), &x, 1, 0);
			ReadProcessMemory(hpro, (LPVOID)(ADDR_UNIT_BASE + war_id * UNIT_ENTRY_SIZE + 7), &y, 1, 0);
			x *= 48; y *= 48;
			int off_x = 0, off_y = 0;
			ReadProcessMemory(hpro, (LPVOID)0x4B4254, &off_x, 4, 0);
			ReadProcessMemory(hpro, (LPVOID)0x4B4258, &off_y, 4, 0);
			x -= off_x;
			y -= off_y;

			RECT rect_main;
			GetWindowRect(h_wnd, &rect_main);

			SetWindowPos(hDlg, NULL, rect_main.left + x - 100, rect_main.top + y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

			for (int i = 0; i < 7; i++) {
				char image_name[30];
				sprintf_s(image_name, "BMP/icon_%d.png", i);
				op_icon[i] = LoadPathImage(image_name);
				op_icon_gray[i] = LoadPathImage(image_name);
			}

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
					TEXT(""),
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
						RECT rect_main, rect_op;
						GetWindowRect(h_wnd, &rect_main);
						GetWindowRect(hDlg, &rect_op);
						int global_x = rect_op.left + origin_pos[0] + der_x[i];
						int global_y = rect_op.top + origin_pos[1] + der_y[i];

						bool can_move_x = true, can_move_y = true;
						if (yDirection[order_i] > 0 && global_y + 72 > rect_main.bottom)can_move_y = false;

						if (can_move_x)
							der_x[i] += int(xDirection[order_i] * MOVE_STEP * move_weight[order_i]);
						if (can_move_y)
							der_y[i] += int(yDirection[order_i] * MOVE_STEP * move_weight[order_i]);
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
			return (INT_PTR)hDialogBrush;
		case WM_CTLCOLORBTN:
			SetBkMode((HDC)wParam, TRANSPARENT);
			return (BOOL)((HBRUSH)GetStockObject(NULL_BRUSH));
		case WM_DRAWITEM: {
			DRAWITEMSTRUCT* pDIS = (DRAWITEMSTRUCT*)lParam;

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

static INT_PTR CALLBACK OperateProc1(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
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
	ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);
	DialogBox(h_dll_ins, MAKEINTRESOURCE(IDD_OPERATE), h_wnd, (DLGPROC)OperateProc1);
	dialog1 = NULL; dialog2 = NULL;
	return operate_result;
}
