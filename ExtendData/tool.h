#pragma once

#include "framework.h"
#include "constants.h"
#include "globals.h"
#include <gdiplus.h>
#include <fstream>

// ============================================================
// 工具函数声明
// ============================================================

void InitGDIPlus(ULONG_PTR& gdiplusToken);
void ShutdownGDIPlus(ULONG_PTR gdiplusToken);

LPWSTR ConvertCharToLPWSTR(const char* szString);
unsigned int char2int(char* c);

void debugInt(int d);
void debugByte(char* p, int size);

void WriteIn(DWORD addr, DWORD value, int len);
DWORD ReadIn(DWORD addr, int len);

void LoadWave(char* filename);

Gdiplus::Bitmap* LoadMyImage(char* filename, int id, bool use_alpha);
Gdiplus::Bitmap* LoadDLLImage(HWND hWnd, HMODULE dll, int k);
Gdiplus::Bitmap* LoadPathImage(char* filename);
void ConvertToGrayscale(Gdiplus::Bitmap* bmp);

// 特技经验和升级
void EffectLevelUp(unsigned int per_id, unsigned int effect_index);
void AddEffectEXP(unsigned int per_id, unsigned int effect_index, unsigned int exp);

// 买兵系统辅助函数
void loadTSB();
int loadBZS(int bingzhong_id);
void loadS(std::ifstream& in, HDC hdc, int bzs, int mode, int flag, int x, int y, int param, bool unlocked);
