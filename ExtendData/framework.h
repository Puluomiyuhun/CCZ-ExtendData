#pragma once

#define WIN32_LEAN_AND_MEAN             // 从 Windows 头文件中排除极少使用的内容

// Windows 头文件
#include <AFXWIN.H>
#include <windows.h>
// C 运行时头文件
#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#include <tchar.h>

#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib, "WINMM.LIB")
#pragma comment( lib, "MSIMG32.LIB")