#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"

#include <string>
#include <fstream>
#include <conio.h>
#include <gdiplus.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "gdiplus.lib")

using namespace std;
using namespace Gdiplus;

void InitGDIPlus(ULONG_PTR& gdiplusToken) {
	GdiplusStartupInput gdiplusStartupInput;
	GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);
}

void ShutdownGDIPlus(ULONG_PTR gdiplusToken) {
	GdiplusShutdown(gdiplusToken);
}


LPWSTR ConvertCharToLPWSTR(const char* szString)
{
	int dwLen = strlen(szString) + 1;
	int nwLen = MultiByteToWideChar(CP_ACP, 0, szString, dwLen, NULL, 0);
	LPWSTR lpszPath = new WCHAR[dwLen];
	MultiByteToWideChar(CP_ACP, 0, szString, dwLen, lpszPath, nwLen);
	return lpszPath;
}

unsigned int char2int(char* c)
{
	unsigned int result = 0;
	unsigned int accum = 1;
	for (int i = 0; i < 4; i++)
	{
		result += (unsigned char)(c[3 - i]) * accum;
		accum *= 256;
	}
	return result;
}

void debugInt(int d)
{
	FILE* logFile = fopen("debug.log", "w+");
	fprintf(logFile, "%d\n", d);
	fclose(logFile);
}

void debugByte(char* p, int size)
{
	std::ofstream outFile("output.bin", std::ios::binary);
	outFile.write(reinterpret_cast<const char*>(p), size);
	outFile.close();
}

void WriteIn(DWORD addr, DWORD value, int len)
{
	WriteProcessMemory(hpro, (LPVOID)addr, &value, len, 0);
}
DWORD ReadIn(DWORD addr, int len)
{
	int number = 0;
	ReadProcessMemory(hpro, (LPVOID)addr, &number, len, 0);
	return number;
}

void LoadWave(char* filename)
{
	char path_wav[256];
	strcpy_s(path_wav, path);
	strcat_s(path_wav, filename);
	PlaySoundA(path_wav, NULL, SND_FILENAME | SND_ASYNC);
}

Gdiplus::Bitmap* LoadMyImage(char *filename, int id, bool use_alpha)
{
	char path_image[256];
	strcpy_s(path_image, path);
	strcat_s(path_image, filename);
	ifstream in = ifstream(path_image, ios::binary | ios::in);
	in.seekg(16 * 17 + 12 * id + 4, ios::beg);
	char temp[4];
	in.read(temp, 4);
	unsigned int length = char2int(temp);

	in.seekg(16 * 17 + 8 + 12 * id, ios::beg);
	in.read(temp, 4);
	unsigned int pos = char2int(temp);

	in.seekg(pos, ios::beg);
	char tmp[60000];
	in.read(tmp, length);
	in.close();

	unsigned char t = tmp[0];
	if (t != 0x42 && t != 0xFF && t != 0x89) {
		unsigned char* data = new unsigned char[48 * 48 * 4];
		for (int i = 0; i < length; i++) {
			for (int j = 0; j < 3; j++) {
				data[i * 4 + j] = tsb[tmp[i]][j];
			}
			data[i * 4 + 3] = 255;
		}
		BITMAPINFO* bmi = new BITMAPINFO;
		bmi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi->bmiHeader.biWidth = 48;
		bmi->bmiHeader.biHeight = 48;
		bmi->bmiHeader.biPlanes = 1;
		bmi->bmiHeader.biBitCount = 32;
		bmi->bmiHeader.biCompression = BI_RGB;
		bmi->bmiHeader.biSizeImage = 48 * 48 * 4;

		Bitmap* image = Bitmap::FromBITMAPINFO(bmi, data);
		return image;
	}

	else {
		HGLOBAL hMemBmp = GlobalAlloc(GMEM_FIXED, length);
		IStream* pStmBmp = NULL;
		void* m_pbyBmp = GlobalLock(hMemBmp);
		memcpy(m_pbyBmp, tmp, length);
		GlobalUnlock(hMemBmp);
		CreateStreamOnHGlobal(hMemBmp, TRUE, &pStmBmp);

		Bitmap* image;
		image = Bitmap::FromStream(pStmBmp);
		pStmBmp->Release();

		int width = image->GetWidth();
		int height = image->GetHeight();

		if (use_alpha)
		{
			Color ref;
			image->GetPixel(0, 0, &ref);
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++) {
					Color color;
					image->GetPixel(x, y, &color);

					if (color.GetR() == ref.GetR() && color.GetG() == ref.GetG() && color.GetB() == ref.GetB())
					{
						image->SetPixel(x, y, Color(0, 0, 0, 0));
					}
					if (color.GetR() >= 247 && color.GetG() == 0 && color.GetB() == 255) {
						image->SetPixel(x, y, Color(0, 0, 0, 0));
					}
				}
			}
		}
		return image;
	}
}

Gdiplus::Bitmap* LoadDLLImage(HWND hWnd, HMODULE dll, int k) {
	HRSRC res = FindResource(dll, MAKEINTRESOURCE(k), RT_BITMAP);
	HGLOBAL hResData = LoadResource(dll, res);
	if (hResData) {
		void* pResData = LockResource(hResData);
		DWORD dwSize = SizeofResource(dll, res);
		BITMAPINFOHEADER* pBIH = (BITMAPINFOHEADER*)pResData;

		HDC hdc = GetDC(hWnd);
		HDC hdcMem = CreateCompatibleDC(hdc);

		int colorTableSize = (pBIH->biClrUsed ? pBIH->biClrUsed : 256) * sizeof(RGBQUAD);
		if (pBIH->biBitCount == 24) colorTableSize = 0;
		void* pBitmapData = (BYTE*)pResData + sizeof(BITMAPINFOHEADER) + colorTableSize;

		Bitmap* image = NULL;
		image = Bitmap::FromBITMAPINFO((BITMAPINFO*)pBIH, pBitmapData);

		DeleteDC(hdcMem);
		ReleaseDC(hWnd, hdc);
		return image;
	}
	return NULL;
}

Gdiplus::Bitmap* LoadPathImage(char* filename)
{
	char path_image[256];
	strcpy_s(path_image, path);
	strcat_s(path_image, filename);
	int length = MultiByteToWideChar(CP_ACP, 0, path_image, -1, NULL, 0);
	wchar_t* wcharString = new wchar_t[length];
	MultiByteToWideChar(CP_ACP, 0, path_image, -1, wcharString, length);
	Gdiplus::Bitmap* img = Gdiplus::Bitmap::FromFile(wcharString);
	delete[] wcharString;
	return img;
}

void ConvertToGrayscale(Gdiplus::Bitmap* bmp)
{
	UINT width = bmp->GetWidth();
	UINT height = bmp->GetHeight();

	for (UINT y = 0; y < height; ++y)
	{
		for (UINT x = 0; x < width; ++x)
		{
			Color color;
			bmp->GetPixel(x, y, &color);

			BYTE gray = (BYTE)(0.299 * color.GetR() + 0.587 * color.GetG() + 0.114 * color.GetB());

			Color grayColor(gray, gray, gray);
			bmp->SetPixel(x, y, grayColor);
		}
	}
}

void EffectLevelUp(unsigned int per_id, unsigned int effect_index) {
	int effect_id = person_effect[per_id][effect_index][0];
	if (effect_id <= 127 || effect_id >= 157)person_effect[per_id][effect_index][1]++;
	else {
		int value = person_effect[per_id][effect_index][1];
		int power[5];
		power[0] = (value & 1) != 0;
		power[1] = (value & 2) != 0;
		power[2] = (value & 4) != 0;
		power[3] = (value & 8) != 0;
		power[4] = (value & 16) != 0;
		if (power[0] + power[1] + power[2] + power[3] + power[4] == 5)return;
		for (int i = 0; i < 5; i++) {
			if (power[i] == 0) {
				value |= (1 << i);
				break;
			}
		}
		person_effect[per_id][effect_index][1] = value;
	}
}

void AddEffectEXP(unsigned int per_id, unsigned int effect_index, unsigned int exp)
{
	int exp_cur = person_effect[per_id][effect_index][2];
	exp_cur += exp;
	if (exp_cur >= 200) {
		EffectLevelUp(per_id, effect_index);
		exp_cur -= 200;
	}
	person_effect[per_id][effect_index][2] = exp_cur;
}

// ============================================================
// 买兵系统辅助函数
// ============================================================

void loadTSB()
{
	// 加载调色板（如果需要的话）
	// 调色板已经在InitData中加载，这里可以为空或做其他初始化
}

int loadBZS(int bingzhong_id)
{
	// 根据兵种ID返回对应的图像索引
	// 这里返回一个简单的映射，实际应该从配置文件读取
	if (bingzhong_id >= 0 && bingzhong_id < 30) {
		return bingzhong_id;  // 简单映射：兵种ID对应图像ID
	}
	return 0;
}

void loadS(std::ifstream& in, HDC hdc, int bzs, int mode, int flag, int x, int y, int param, bool unlocked)
{
	// 绘制兵种图标
	// mode: 绘制模式
	// flag: 状态标志（4=正常高亮, 8=锁定灰暗）
	// x, y: 绘制坐标

	if (!unlocked) {
		// 未解锁时绘制灰色矩形
		HBRUSH grayBrush = CreateSolidBrush(RGB(80, 80, 80));
		RECT rect = {x, y, x + 48, y + 48};
		FillRect(hdc, &rect, grayBrush);
		DeleteObject(grayBrush);
		return;
	}

	// 从.e5文件读取兵种图像并绘制
	// 这里简化处理：绘制一个占位矩形
	HBRUSH colorBrush = (flag == 4) ? CreateSolidBrush(RGB(150, 150, 200)) : CreateSolidBrush(RGB(100, 100, 100));
	RECT rect = {x, y, x + 48, y + 48};
	FillRect(hdc, &rect, colorBrush);
	DeleteObject(colorBrush);

	// TODO: 实际应该从.e5文件读取图像数据并使用LoadMyImage渲染
}
