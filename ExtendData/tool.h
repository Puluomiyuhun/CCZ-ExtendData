#pragma once

#include <string>
#include <fstream>
#include <Wingdi.h>
#include <conio.h>
#include <gdiplus.h>
#include "Var.h"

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

// ����GDI+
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
	fflush(logFile);
}

void debugByte(char* p, int size)
{
	std::ofstream outFile("output.bin", std::ios::binary);
	outFile.write(reinterpret_cast<const char*>(p), size);
	// �ر��ļ�
	outFile.close();
}

void WriteIn(DWORD addr, DWORD value, int len)
{
	DWORD new_sun_value = value;
	WriteProcessMemory(hpro, (LPVOID)addr, &new_sun_value, len, 0);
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
		bmi->bmiHeader.biBitCount = 32; // �ָ�tcpsocketʱ�ĳ�32��
		bmi->bmiHeader.biCompression = BI_RGB;
		bmi->bmiHeader.biSizeImage = 48 * 48 * 4; // �ָ�tcpsocketʱ�ĳ�4��
		
		HBITMAP bitmaps = ::CreateBitmap(48, 48, 1, 32, data);
		Bitmap* image = NULL;
		//image = Bitmap::FromHBITMAP(bitmaps, NULL);
		image = Bitmap::FromBITMAPINFO(bmi, data);
		return image;
	}

	else {
		HGLOBAL hMemBmp = GlobalAlloc(GMEM_FIXED, length);
		IStream* pStmBmp = NULL;
		//CreateStreamOnHGlobal(hMemBmp, FALSE, &pStmBmp);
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
                    
					// 如果是透明色 (0,255,255)
					if (color.GetR() == ref.GetR() && color.GetG() == ref.GetG() && color.GetB() == ref.GetB())
					{
						image->SetPixel(x, y, Color(0, 0, 0, 0)); // 设置alpha为0
					}
					if (color.GetR() >= 247 && color.GetG() == 0 && color.GetB() == 255) {
						image->SetPixel(x, y, Color(0, 0, 0, 0)); // 设置alpha为0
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
		// ������Դ
		void* pResData = LockResource(hResData);

		// ��ȡ��Դ��С
		DWORD dwSize = SizeofResource(dll, res);

		// ��ȡλͼ��Ϣͷ
		BITMAPINFOHEADER* pBIH = (BITMAPINFOHEADER*)pResData;

		// �������ݵ� DC
		HDC hdc = GetDC(hWnd);
		HDC hdcMem = CreateCompatibleDC(hdc);

		// ������ɫ���Ĵ�С
		int colorTableSize = (pBIH->biClrUsed ? pBIH->biClrUsed : 256) * sizeof(RGBQUAD);
		if (pBIH->biBitCount == 24) colorTableSize = 0;
		// ��ȡλͼ����ָ��
		void* pBitmapData = (BYTE*)pResData + sizeof(BITMAPINFOHEADER) + colorTableSize;

		// ����λͼ
		//HBITMAP hBitmap = CreateDIBitmap(hdcMem, pBIH, CBM_INIT, (BYTE*)pResData + pBIH->biSize, (BITMAPINFO*)pBIH, DIB_RGB_COLORS);
		//HBITMAP hBitmap = CreateDIBitmap(hdcMem, pBIH, CBM_INIT, pBitmapData, (BITMAPINFO*)pBIH, DIB_RGB_COLORS);

		Bitmap* image = NULL;
		image = Bitmap::FromBITMAPINFO((BITMAPINFO*)pBIH, pBitmapData);
		//image = Bitmap::FromHBITMAP(hBitmap, NULL);
		
		// ����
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

			// Calculate the grayscale value
			BYTE gray = (BYTE)(0.299 * color.GetR() + 0.587 * color.GetG() + 0.114 * color.GetB());

			// Set the new color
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
				value = (value | int(pow(2, i)));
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

/*

void ReadS(HDC& hdc, ifstream& in, int file, int begin, int length, int idx, int x, int y, int type, int dir, bool js)
{
	BITMAPINFO* bmi = new BITMAPINFO;

	HDC mdc = CreateCompatibleDC(hdc);
	int nx = 48;
	int ny = 48;
	if (file == 1)
	{
		nx = 64;
		ny = 64;
	}
	int channels = 3;
	unsigned char* data = new unsigned char[nx * ny * channels];
	bool flip = false;

	if (type == 0) in.seekg(begin + idx * nx * ny, ios::beg);
	else if (type == 0x42)
	{
		in.seekg(begin + 25, ios::beg);
		char tmp;
		in.read(&tmp, 1);
		if ((unsigned char)(tmp) < 250)
		{
			flip = true;
			in.seekg(begin + 54 + (10 - idx) * nx * ny * 3, ios::beg);
		}
		else
			in.seekg(begin + 54 + idx * nx * ny * 3, ios::beg);
	}


	for (int j = 0; j < ny; j++) {
		for (int i = 0; i < nx; i++) {
			if (type == 0) {
				char tmp;
				in.read(&tmp, 1);
				int base;
				if (!dir) base = (ny - j - 1) * nx * 3 + 3 * i;
				else base = (ny - j - 1) * nx * 3 + 3 * (nx - i - 1);
				for (int k = 0; k < 3; k++) {
					if (!js)
						data[base + k] = 0;
					else if (!dir)
						data[base + k] = tsb[(unsigned char)tmp][k];
					else
						data[base + k] = tsb[(unsigned char)tmp][k];
				}
				if (tsb[(unsigned char)tmp][0] > 240 && tsb[(unsigned char)tmp][1] < 5 && tsb[(unsigned char)tmp][2] > 240)
				{
					data[base + 0] = 255;
					data[base + 1] = 0;
					data[base + 2] = 255;
				}
			}
			else if (type == 0x42)
			{
				char tmp[3];
				in.read(tmp, 3);
				int base;
				if (flip) {
					if (!dir) base = j * nx * 3 + 3 * i;
					else base = j * nx * 3 + 3 * (nx - i - 1);
					for (int k = 0; k < 3; k++) {
						if (!js)
							data[base + k] = 0;
						else if (!dir)
							data[base + k] = tmp[k];
						else
							data[base + k] = tmp[k];
					}
					if ((unsigned char)tmp[0] > 240 && (unsigned char)tmp[1] < 5 && (unsigned char)tmp[2] > 240)
					{
						data[base + 0] = 255;
						data[base + 1] = 0;
						data[base + 2] = 255;
					}
				}
				else
				{
					if (!dir) base = (ny - j - 1) * nx * 3 + 3 * i;
					else base = (ny - j - 1) * nx * 3 + 3 * (nx - i - 1);
					for (int k = 0; k < 3; k++) {
						if (!js)
							data[base + k] = 0;
						else if (!dir)
							data[base + k] = tmp[k];
						else
							data[base + k] = tmp[k];
					}
					if ((unsigned char)tmp[0] > 240 && (unsigned char)tmp[1] < 5 && (unsigned char)tmp[2] > 240)
					{
						data[base + 0] = 255;
						data[base + 1] = 0;
						data[base + 2] = 255;
					}
				}
			}
		}
	}
	bmi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi->bmiHeader.biWidth = nx;
	bmi->bmiHeader.biHeight = ny;
	bmi->bmiHeader.biPlanes = 1;
	bmi->bmiHeader.biBitCount = 24; // �ָ�tcpsocketʱ�ĳ�32��
	bmi->bmiHeader.biCompression = BI_RGB;
	bmi->bmiHeader.biSizeImage = nx * ny * channels; // �ָ�tcpsocketʱ�ĳ�4��
	// ִ�л���
	//int a = StretchDIBits(hdc, x, y, bmi.bmiHeader.biWidth,
	//	bmi.bmiHeader.biHeight, 0, 0, bmi.bmiHeader.biWidth,
	//	bmi.bmiHeader.biHeight, data, (BITMAPINFO*)&bmi.bmiHeader,
	//	DIB_RGB_COLORS, SRCCOPY);

	HBITMAP photo = ::CreateDIBitmap(hdc, &bmi->bmiHeader, CBM_INIT, data, bmi, DIB_RGB_COLORS);
	SelectObject(mdc, photo);
	float scale = 1.0f;
	TransparentBlt(hdc, x, y, nx,
		ny, mdc, 0, 0, nx,
		ny, 0xff00ff);
	DeleteObject(photo);
	DeleteObject(mdc);
	delete[]data;
	delete bmi;
	return;
}
*/

/*

void loadS(ifstream &in, HDC& hdc, int per, int file, int idx, int x, int y, int dir, int js)
{
	//char path_S[100];
	//strcpy(path_S, path);
	//strcat(path_S, "Unit_mov.e5");
	//strcpy(path, "D:/�ܲٴ�/�������Ŵ�6.4/");
	//char path_S[100];
	//strcpy(path_S, path);
	//if (file == 1)
	//	strcat(path_S, "Unit_atk.e5");
	//else if (file == 2)
	//	strcat(path_S, "Unit_mov.e5");
	//else if (file == 3)
	//	strcat(path_S, "Unit_spc.e5");
	//ifstream in = ifstream(path_S, ios::binary);

	in.seekg(16 * 17 + 12 * per, ios::beg);
	char temp[4];
	in.read(temp, 4);
	unsigned int length = char2int(temp);

	if (length <= 100) exit(1);

	in.seekg(16 * 17 + 8 + 12 * per, ios::beg);
	in.read(temp, 4);
	unsigned int pos = char2int(temp);
	//char txt[10];
	//_itoa(pos, txt, 10);

	in.seekg(pos, ios::beg);
	char tmp[4];
	in.read(tmp, 4);
	ReadS(hdc, in, file, pos, length, idx, x, y, tmp[0], dir, js);
	//in.close();
}

int loadBZS(int idx)
{
	if (idx < 20)return idx * 9;
	else return 180 + (idx - 20) * 3;
}

char* loadBZ(int idx)
{
	char name[9];
	for (int i = 0; i < 9; i++)
		name[i] = ReadIn(0x48C610 + idx * 9 + i, 1);
	return name;
}
*/