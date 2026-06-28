#pragma once
#include "constants.h"
#include "globals.h"
#include "framework.h"
#include "tool.h"
#include "resource.h"
#include <stdlib.h>
#include <commctrl.h>
#include <windows.h>
#include <wchar.h>
using namespace std;

HDC g_hDc;
int gy_condition = 0;
HBRUSH hBrush1;
HBRUSH hBrush2;
HBRUSH hBrush3;
HBRUSH hBrush4;
BOOL bMouseHover[30];
WNDPROC OldBtnProc;

void refreshS(HDC hdc)
{
	char path_S[100];
	strcpy(path_S, path);
	strcat(path_S, "Unit_mov.e5");
	ifstream in = ifstream(path_S, ios::binary);
	for (int i = 0; i < 30; i++) {
		loadS(in, hdc, loadBZS(bingzhong[i]),2, jiesuo[i] ? 4 + gy_condition : 8, 40 + (i % 10) * 48, 65 + (i / 10) * 115, 0, jiesuo[i]);
	}
	in.close();
}

void refreshS_B(HWND hwnd)
{
	for (int i = 0; i < 30; i++)
	{
		char r[10]; char q[10];
		_itoa_s(bingzhong_cost[i], r, 10);
		strcpy(q, r);
		::SendMessageA(GetDlgItem(hwnd, 1000 + i), WM_SETTEXT, 0, (LPARAM)(LPCSTR)q);

		if (jiesuo[i] == false)
		{
			::SendMessageA(GetDlgItem(hwnd, 1000 + i), WM_SETTEXT, 0, (LPARAM)(LPCSTR)"未解锁");
			EnableWindow(GetDlgItem(hwnd, 1000 + i), false);
		}

		if (i == selected_bingzhong)
		{
			::SendMessageA(GetDlgItem(hwnd, 1000 + i), WM_SETTEXT, 0, (LPARAM)(LPCSTR)"[已选]");
		}
	}
}

VOID CALLBACK TimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime)
{
	LPRECT rect = new RECT;
	rect->left = 40; rect->right = 520; rect->top = 65; rect->bottom = 65 + 50;
	InvalidateRect(maibing_wnd, rect, FALSE);
	rect->left = 40; rect->right = 520; rect->top = 180; rect->bottom = 180 + 50;
	InvalidateRect(maibing_wnd, rect, FALSE);
	rect->left = 40; rect->right = 520; rect->top = 295; rect->bottom = 295 + 50;
	InvalidateRect(maibing_wnd, rect, FALSE);
	/*rect->left = 40; rect->right = 520; rect->top = 65; rect->bottom = 295 + 50;
	InvalidateRect(maibing_wnd, rect, FALSE);*/
	gy_condition = 1 - gy_condition;
}

LRESULT CALLBACK NewBtnProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	int id = GetDlgCtrlID(hwnd) - 1000;
	switch (uMsg)
	{
	case WM_MOUSEMOVE://注意，只要当鼠标位于窗口内，即使没有移动，也会产生WM_MOUSEMOVE消息
	{
		if (!bMouseHover[id])
		{
			bMouseHover[id] = TRUE;//特别注意：这条语句不能放在TrackMouseEvent函数调用之后
			LPRECT rect = new RECT;
			/*rect->left = 42; rect->right = 530; rect->top = 125; rect->bottom = 125 + 35;
			InvalidateRect(hwnd, rect, FALSE); 
			rect->top = 240; rect->bottom = 240 + 35;
			InvalidateRect(hwnd, rect, FALSE); 
			rect->top = 355; rect->bottom = 355 + 35;
			InvalidateRect(hwnd, rect, FALSE);*/
			//UpdateWindow(hwnd);
			rect->left = 42; rect->right = 530; rect->top = 125; rect->bottom = 355 + 35;
			InvalidateRect(hwnd, rect, FALSE);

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
		bMouseHover[id] = FALSE;
		LPRECT rect = new RECT;
		/*rect->left = 42; rect->right = 530; rect->top = 125; rect->bottom = 125 + 35;
		InvalidateRect(hwnd, rect, FALSE);
		rect->top = 240; rect->bottom = 240 + 35;
		InvalidateRect(hwnd, rect, FALSE);
		rect->top = 355; rect->bottom = 355 + 35;
		InvalidateRect(hwnd, rect, FALSE);*/
		//UpdateWindow(hwnd);
		rect->left = 42; rect->right = 530; rect->top = 125; rect->bottom = 355 + 35;
		InvalidateRect(hwnd, rect, FALSE);
		break;

	}
	return CallWindowProc(OldBtnProc, hwnd, uMsg, wParam, lParam);
}

LRESULT CALLBACK MaibingProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	static HWND hBtn[30];
	DRAWITEMSTRUCT* pdis;
	switch (message) {
		case WM_INITDIALOG:
		{
			CRect rc;
			int cx, cy;
			GetWindowRect(hWnd, rc);
			SetWindowPos(hWnd, NULL, 0, 40, 0, 0, SWP_NOSIZE);
			/*设置基础参数和时间表*/
			maibing_wnd = hWnd;
			g_bg_bmp = LoadBitmap(h_dll_ins, (LPCTSTR)IDB_BITMAP1);

			SetTimer(hWnd, 2000, 500, TimerProc);
			g_hDc = GetDC(hWnd);
			loadTSB();

			for (int i = 0; i < 30; i++) {
				hBtn[i] = CreateWindow(L"Button", L"按钮一", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON | BS_OWNERDRAW,
					42 + (i % 10) * 48, 125 + (i / 10) * 115, 45, 35, hWnd, (HMENU)(1000 + i), h_dll_ins, NULL);
				OldBtnProc = (WNDPROC)SetWindowLong(hBtn[i], GWL_WNDPROC, (LONG)NewBtnProc);
			}
			hBrush1 = CreateSolidBrush(RGB(185, 185, 185));
			hBrush2 = CreateSolidBrush(RGB(220, 220, 220));
			hBrush3 = CreateSolidBrush(RGB(115, 115, 115));
			hBrush4 = CreateSolidBrush(RGB(55, 55, 55));
			SetFocus(hBtn[0]);

			refreshS_B(hWnd);

			break;
		}
		case WM_ERASEBKGND:
		{
			return (INT_PTR)TRUE;
		}
		case WM_DRAWITEM:
		{
			pdis = (LPDRAWITEMSTRUCT)lParam;
			if (jiesuo[(INT)wParam - 1000] != false)
			{
				if (bMouseHover[(INT)wParam - 1000] == TRUE)
				{
					FillRect(pdis->hDC, &pdis->rcItem, hBrush1);//初始按钮样式：绿色
				}
				else
				{
					FillRect(pdis->hDC, &pdis->rcItem, hBrush2);//初始按钮样式：红色
				}
				if (pdis->itemState & ODS_FOCUS)//如果按钮获得焦点
				{
					DrawFocusRect(pdis->hDC, &pdis->rcItem);
				}
				if (pdis->itemState & ODS_SELECTED)//如果鼠标选中按钮
				{
					FillRect(pdis->hDC, &pdis->rcItem, hBrush3);//蓝色
				}
			}
			else
				FillRect(pdis->hDC, &pdis->rcItem, hBrush4);//蓝色*/
			HDC dc = pdis->hDC;
			RECT captionRect = pdis->rcItem;
			char sTitle[100];
			SetBkMode(dc, TRANSPARENT);
			GetWindowTextA(GetDlgItem(hWnd, (INT)wParam), sTitle, 100);//得到按钮的文本

			// 绘制文本
			if (jiesuo[(INT)wParam - 1000]) {
				int dis = 1;
				if (selected_bingzhong == (INT)wParam - 1000)SetTextColor(dc, RGB(255, 0, 0));
				else SetTextColor(dc, RGB(255, 255, 255));
				OffsetRect(&captionRect, 1 * dis, 0); // 偏移绘制描边
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				OffsetRect(&captionRect, -2 * dis, 0); // 偏移绘制描边
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				OffsetRect(&captionRect, 1 * dis, 1 * dis); // 偏移绘制描边
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
				OffsetRect(&captionRect, 0, -2 * dis); // 偏移绘制描边
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

				if (selected_bingzhong == (INT)wParam - 1000)SetTextColor(dc, RGB(255, 255, 255));
				else SetTextColor(dc, RGB(0, 0, 0));
				OffsetRect(&captionRect, 0, 1 * dis); // 偏移绘制描边
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			else {
				SetTextColor(dc, RGB(0, 0, 0));
				DrawTextA(dc, sTitle, -1, &captionRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
			}
			break;
		}
		case WM_COMMAND:
		{
			if (LOWORD(wParam) == IDCANCEL)
			{
				EndDialog(hWnd, LOWORD(wParam));
				return (INT_PTR)TRUE;
			}
			if (LOWORD(wParam) >= 1000 && LOWORD(wParam) < 1030)
			{
				int id = LOWORD(wParam) - 1000;
				selected_bingzhong = id;
				refreshS_B(hWnd);
			}
		}
		case WM_PAINT:
		{
			HDC hdc;
			PAINTSTRUCT ps;
			BITMAP	bminfo;

			hdc = BeginPaint(hWnd, &ps);

			HDC memdc = CreateCompatibleDC(hdc);  //内存DC
			GetObject(g_bg_bmp, sizeof(bminfo), &bminfo);  //获取图片大小信息
			SelectObject(memdc, g_bg_bmp);        //将g_bg_bmp选入内存DC
			BitBlt(hdc, 0, 0, bminfo.bmWidth, bminfo.bmHeight, memdc, 0, 0, SRCCOPY);  //贴图到目标DC 
			DeleteDC(memdc);

			refreshS(hdc);

			char sTitle[100] = "招募点数:  ";
			char r[10];
			_itoa_s(global_var[1000], r, 10);
			strcat(sTitle, r);
			int dis = 1;
			LPRECT rect = new RECT;
			rect->left = 10; rect->right = 100; rect->top = 10; rect->bottom = 60;
			SetBkMode(hdc, TRANSPARENT);
			SetTextColor(hdc, RGB(0, 0, 0));
			OffsetRect(rect, 1 * dis, 0); // 偏移绘制描边
			DrawTextA(hdc, sTitle, -1, rect, DT_CENTER);
			OffsetRect(rect, -2 * dis, 0); // 偏移绘制描边
			DrawTextA(hdc, sTitle, -1, rect, DT_CENTER);
			OffsetRect(rect, 1 * dis, 1 * dis); // 偏移绘制描边
			DrawTextA(hdc, sTitle, -1, rect, DT_CENTER);
			OffsetRect(rect, 0, -2 * dis); // 偏移绘制描边
			DrawTextA(hdc, sTitle, -1, rect, DT_CENTER);

			SetTextColor(hdc, RGB(255, 255, 255));
			OffsetRect(rect, 0, 1 * dis); // 偏移绘制描边
			DrawTextA(hdc, sTitle, -1, rect, DT_CENTER);
			EndPaint(hWnd, &ps);
			ReleaseDC(hWnd, hdc);
		}/**/
	}
	return (INT_PTR)FALSE;
}


void Maibing()
{
	HWND dialog = CreateDialog(h_dll_ins, MAKEINTRESOURCE(IDD_MAIBING1), h_wnd, (DLGPROC)MaibingProc);
	SetParent(dialog, h_wnd);
	ShowWindow(dialog, SW_SHOW);
	//DialogBox(h_dll_ins, MAKEINTRESOURCE(IDD_MAIBING1), h_wnd, (DLGPROC)MaibingProc);
}