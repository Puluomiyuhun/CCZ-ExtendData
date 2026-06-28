// dllmain.cpp : 定义 DLL 应用程序的入口点。
#include "framework.h"
#include "constants.h"
#include "globals.h"
#include "tool.h"
#include "teji.h"
#include "forge.h"
#include "operate.h"
#include "tafang.h"
#include "duel.h"
#include "tournament.h"
#include "blackjack.h"
#include "relation.h"
#include "citymap.h"
#include <iostream>
#include <fstream>
using namespace std;
#ifdef _X86_
extern "C" { int _afxForceUSRDLL; }
#else
extern "C" { int __afxForceUSRDLL; }
#endif

// 前向声明
void DeleteEffectPos(unsigned int per_id, unsigned int pos);
extern "C" __declspec(dllexport) unsigned short GetPersonMes(unsigned int per_id, unsigned int var_id)
{
    if (per_id > 1024 || var_id > 100)return 0;
    return person_mes[per_id][var_id];
}
extern "C" __declspec(dllexport) void SetPersonMes(unsigned int per_id, unsigned int var_id, unsigned int value)
{
    if (per_id > 1024 || var_id > 100)return;
    person_mes[per_id][var_id] = value;
}
extern "C" __declspec(dllexport) unsigned char GetPersonEffect(unsigned int per_id, unsigned int effect_id)
{
    unsigned char result[3] = { 0,0,0 };
    for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
        if (person_effect[per_id][i][0] == 0xFF)break;
        if (person_effect[per_id][i][0] == effect_id) {
            result[0] = person_effect[per_id][i][1];
            result[1] = person_effect[per_id][i][2];
            result[2] = person_effect[per_id][i][3];
            break;
        }
    }
    return result[0] + result[1] * 256 + result[2] * 256 * 256;
}

extern "C" __declspec(dllexport) int AddPersonEffect(unsigned int per_id, unsigned int effect_id, unsigned int effect_value, unsigned int effect_round)
{
    for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
        if (person_effect[per_id][i][0] == effect_id) {
            if (person_effect[per_id][i][3] < (unsigned char)effect_round) {
                person_effect[per_id][i][3] = (unsigned char)effect_round;
                return 1;
            }
            else return 0;
        }
    }
    for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
        if (person_effect[per_id][i][0] == 0xFF) {
            person_effect[per_id][i][0] = (unsigned char)effect_id;
            person_effect[per_id][i][1] = (unsigned char)effect_value;
            person_effect[per_id][i][2] = 0;
            person_effect[per_id][i][3] = (unsigned char)effect_round;
            return 1;
        }
    }
    return 0;
}

extern "C" __declspec(dllexport) void ChangePersonEffect(unsigned int per_id, unsigned int effect_id, unsigned int effect_value)
{
    for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
        if (person_effect[per_id][i][0] == effect_id) {
            person_effect[per_id][i][1] = (unsigned char)effect_value;
            if (effect_value == 0) {
                person_effect[per_id][i][1] = 0;
                person_effect[per_id][i][0] = 0xFF;
                DeleteEffectPos(per_id, i);
            }
            break;
        }
    }
}

void DeleteEffectPos(unsigned int per_id, unsigned int pos) {
    for (int j = pos; j < EFFECT_SLOT_MAX - 1; j++) {
        person_effect[per_id][j][0] = person_effect[per_id][j + 1][0];
        person_effect[per_id][j][1] = person_effect[per_id][j + 1][1];
        person_effect[per_id][j][2] = person_effect[per_id][j + 1][2];
        person_effect[per_id][j][3] = person_effect[per_id][j + 1][3];
        if (person_effect[per_id][j + 1][0] == 0xFF)break;
    }
}

extern "C" __declspec(dllexport) unsigned char GetPersonMeff(unsigned int per_id, unsigned int meff_id)
{
    unsigned char result = 0;
    for (int i = 0; i < MEFF_SLOT_MAX; i++) {
        if (person_meff[per_id][i][0] == meff_id) {
            result = person_meff[per_id][i][1];
            break;
        }
    }
    return result;
}
extern "C" __declspec(dllexport) int AddPersonMeff(unsigned int per_id, unsigned int effect_id, unsigned int effect_times)
{
    for (int i = 0; i < MEFF_SLOT_MAX; i++) {
        if (person_meff[per_id][i][0] == effect_id) {
            if (person_meff[per_id][i][1] < effect_times) {
                person_meff[per_id][i][1] = effect_times;
                return 1;
            }
            else return 0;
        }
    }
    for (int i = 0; i < MEFF_SLOT_MAX; i++) {
        if (person_meff[per_id][i][0] == 0xFF) {
            person_meff[per_id][i][0] = (unsigned char)effect_id;
            person_meff[per_id][i][1] = (unsigned char)effect_times;
            return 1;
        }
    }
    return 0;
}
extern "C" __declspec(dllexport) void ChangePersonMeff(unsigned int per_id, unsigned int effect_id, unsigned int effect_times)
{
    for (int i = 0; i < MEFF_SLOT_MAX; i++) {
        if (person_meff[per_id][i][0] == effect_id) {
            person_meff[per_id][i][1] = (unsigned char)effect_times;
            if (effect_times == 0) {
                person_meff[per_id][i][1] = 0;
                person_meff[per_id][i][0] = 0xFF;
                for (int j = i; j < MEFF_SLOT_MAX - 1; j++) {
                    person_meff[per_id][j][0] = person_meff[per_id][j + 1][0];
                    person_meff[per_id][j][1] = person_meff[per_id][j + 1][1];
                }
            }
            break;
        }
    }
}

extern "C" __declspec(dllexport) void GetRoundChange(unsigned char kind)
{
    if (kind == 0) {
        /*给每个临时特技的剩余回合数-1*/
        bool flag[PERSON_MAX];
        for (int i = 0; i < PERSON_MAX; i++)flag[i] = false;
        for (int i = 0; i < UNIT_MAX_COUNT; i++) {
            DWORD data_id_addr = ADDR_UNIT_BASE + i * UNIT_ENTRY_SIZE;
            WORD data_id;
            ReadProcessMemory(hpro, (LPCVOID)data_id_addr, &data_id, 2, 0);
            if (data_id == 0xFFFF)continue;
            if (flag[data_id] == true)continue;
            for (int j = 0; j < EFFECT_SLOT_MAX; j++) {
                if (person_effect[data_id][j][0] == 0xFF)break;
                if (person_effect[data_id][j][3] != 0xFF) {
                    person_effect[data_id][j][3]--;
                    if (person_effect[data_id][j][3] == 0) {
                        DeleteEffectPos(data_id, j);
                        j--;
                    }
                }
            }
            flag[data_id] = true;
        }
    }
    else if (kind == 1) {
        /*关卡结束，清空所有临时特技。只有3990=1的时候生效*/
        DWORD var_3990;
        ReadProcessMemory(hpro, (LPCVOID)ADDR_VAR_3990, &var_3990, 4, 0);
        if (var_3990 == 1) {
            for (int i = 0; i < PERSON_MAX; i++) {
                for (int j = 0; j < EFFECT_SLOT_MAX; j++) {
                    if (person_effect[i][j][0] == 0xFF)break;
                    if (person_effect[i][j][3] != 0xFF) {
                        DeleteEffectPos(i, j);
                        j--;
                    }
                }
            }
        }
        DWORD var_3992;
        ReadProcessMemory(hpro, (LPCVOID)ADDR_VAR_3992, &var_3992, 4, 0);
        if (var_3992 == 1) {
            for (int i = 0; i < PERSON_MAX; i++) {
                for (int j = 0; j < MEFF_SLOT_MAX; j++) {
                    if (person_meff[i][j][0] == 0xFF)break;
                    if (person_meff[i][j][1] != 0xFF) {
                        ChangePersonMeff(i, person_meff[i][j][0], 0);
                        j--;
                    }
                }
            }
        }
    }
}

extern "C" __declspec(dllexport) void GetAttack(unsigned char kind)  //kind = 0 表示物理攻击，kind = 1 表示策略攻击
{
    //发动攻击的人
    WORD data_id;
    BYTE var_id;
    if (kind == 0) ReadProcessMemory(hpro, (LPCVOID)(ADDR_COMBAT_DATA + 4), &data_id, 2, 0);
    else {
        /*先判断一下策略有没有成功使用*/
        BYTE success;
        ReadProcessMemory(hpro, (LPCVOID)(ADDR_STRATEGY_SUCCESS), &success, 1, 0);
        if (success == 0)return;
        ReadProcessMemory(hpro, (LPCVOID)(ADDR_STRATEGY_DATA + 1), &var_id, 1, 0);
        DWORD data_id_addr = ADDR_UNIT_BASE + var_id * UNIT_ENTRY_SIZE;
        ReadProcessMemory(hpro, (LPCVOID)data_id_addr, &data_id, 2, 0);

        /*这里补充一下，发动策略减少次数*/
        BYTE meff_id;
        ReadProcessMemory(hpro, (LPCVOID)(ADDR_STRATEGY_DATA), &meff_id, 1, 0);
        for (int i = 0; i < MEFF_SLOT_MAX; i++) {
            if (person_meff[data_id][i][0] == 0xFF)break;
            if (person_meff[data_id][i][0] == meff_id) {
                if (person_meff[data_id][i][1] != 0xFF) {
                    person_meff[data_id][i][1]--;
                    if (person_meff[data_id][i][1] == 0) {
                        ChangePersonMeff(data_id, meff_id, 0);
                    }
                }
            }
        }
    }
    for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
        int effect_id = person_effect[data_id][i][0];
        if (effect_id == 0xFF)break;
        if (person_effect[data_id][i][3] != 0xFF)continue;
        if (effect_message[effect_id][0] == 0)continue;
        if (person_effect[data_id][i][1] >= effect_message[effect_id][2])continue;
        AddEffectEXP(data_id, i, effect_message[effect_id][5]);
    }
    WORD atk_id = data_id;

    //受到攻击的人
    for (int k = 0; k < UNIT_MAX_COUNT; k++) {
        if (kind == 0) ReadProcessMemory(hpro, (LPCVOID)(ADDR_COMBAT_DATA + 0x10 + k), &var_id, 1, 0);
        else ReadProcessMemory(hpro, (LPCVOID)(ADDR_STRATEGY_DATA + 0x0D + k), &var_id, 1, 0);
        if (var_id == 0xFF)break;
        DWORD data_id_addr = ADDR_UNIT_BASE + var_id * UNIT_ENTRY_SIZE;
        ReadProcessMemory(hpro, (LPCVOID)data_id_addr, &data_id, 2, 0);
        for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
            int effect_id = person_effect[data_id][i][0];
            if (effect_id == 0xFF)break;
            if (person_effect[data_id][i][3] != 0xFF)continue;
            if (effect_message[effect_id][0] == 0)continue;
            if (person_effect[data_id][i][1] >= effect_message[effect_id][2])continue;
            AddEffectEXP(data_id, i, effect_message[effect_id][6]);
        }

        //检测有没有被打死
        DWORD hp_cur;
        DWORD var_addr = ADDR_UNIT_BASE + var_id * UNIT_ENTRY_SIZE + 0x10;
        ReadProcessMemory(hpro, (LPCVOID)var_addr, &hp_cur, 4, 0);

        if (hp_cur != 0)continue;
        for (int i = 0; i < EFFECT_SLOT_MAX; i++) {
            int effect_id = person_effect[atk_id][i][0];
            if (effect_id == 0xFF)break;
            if (person_effect[atk_id][i][3] != 0xFF)continue;
            if (effect_message[effect_id][0] == 0)continue;
            if (person_effect[atk_id][i][1] >= effect_message[effect_id][2])continue;
            AddEffectEXP(atk_id, i, effect_message[effect_id][7]);
        }
    }
}

typedef void (*ShowMessageFunction)(DWORD a, DWORD b);

void ShowMessage(DWORD a, DWORD b)
{
    ShowMessageFunction funcPtr = reinterpret_cast<ShowMessageFunction>(ADDR_FN_SHOW_MESSAGE);
    funcPtr(a, b);
}

extern "C" __declspec(dllexport) int GetBook()
{
    BYTE item_id, item_kind;
    DWORD war_addr;
    WORD data_id;
    ReadProcessMemory(hpro, (LPCVOID)ADDR_ITEM_USE, &item_id, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_ITEM_USE + 1), &item_kind, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_ITEM_USE + 8), &war_addr, 4, 0);
    ReadProcessMemory(hpro, (LPCVOID)war_addr, &data_id, 2, 0);

    if (item_kind < 0x2C || item_kind > 0x2F)return 1;

    WORD value;
    ReadProcessMemory(hpro, (LPCVOID)(ADDR_ITEM_DATA + (item_id + 160) * 25 + 0x15), &value, 2, 0);
    DWORD goal_addr = ADDR_FN_CONSUME_ITEM;
    if (item_kind == 0x2C) {
        int res = AddPersonEffect(data_id, value, effect_message[value][1], 255);
        if (res == 0)return 0;
        __asm {
            push 0xFF
            mov ecx,0x497750
            call [goal_addr]
        }
        char str[80] = "已获得永久特技【";
        strcat(str, reinterpret_cast<char*>(ADDR_EFFECT_NAME + value * EFFECT_NAME_SIZE));
        strcat(str, "】。");
        ShowMessage(2, (DWORD)str);
    }
    else if (item_kind == 0x2D) {
        int res = AddPersonEffect(data_id, value, effect_message[value][1], effect_message[value][3]);
        if (res == 0)return 0;
        __asm {
            push 0xFF
            mov ecx, 0x497750
            call[goal_addr]
        }
        char str[80] = "已获得临时特技【";
        strcat(str, reinterpret_cast<char*>(ADDR_EFFECT_NAME + value * EFFECT_NAME_SIZE));
        strcat(str, "】，可持续");
        char tmp[10];
        _itoa(effect_message[value][3], tmp, 10);
        strcat(str, tmp);
        strcat(str, "回合。");
        ShowMessage(2, (DWORD)str);
    }
    else if (item_kind == 0x2E) {
        int res = AddPersonMeff(data_id, value, 255);
        if (res == 0)return 0;
        __asm {
            push 0xFF
            mov ecx, 0x497750
            call[goal_addr]
        }
        char str[80] = "已学会永久策略【";
        strcat(str, reinterpret_cast<char*>(ADDR_CHAR_FIXED + value * CHAR_FIXED_ENTRY_SIZE));
        strcat(str, "】。");
        ShowMessage(2, (DWORD)str);
    }
    else if (item_kind == 0x2F) {
        int times = value / 256;
        value = value % 256;
        int res = AddPersonMeff(data_id, value, times);
        if (res == 0)return 0;
        __asm {
            push 0xFF
            mov ecx, 0x497750
            call[goal_addr]
        }
        char str[80] = "已学会临时策略【";
        strcat(str, reinterpret_cast<char*>(ADDR_CHAR_FIXED + value * CHAR_FIXED_ENTRY_SIZE));
        strcat(str, "】，可使用");
        char times_str[10];
        _itoa_s(times, times_str, 10);
        strcat(str, times_str);
        strcat(str, "次。");
        ShowMessage(2, (DWORD)str);
    }
    return 1;
}

extern "C" __declspec(dllexport) void ChangeDir(unsigned int war_addr) {
    DWORD var_3991;
    ReadProcessMemory(hpro, (LPCVOID)ADDR_VAR_3991, &var_3991, 4, 0);
    if (var_3991 != 1)return;
    int per_x=0, per_y=0;
    int mouse_x=0, mouse_y=0;
    int origin_dir=0, goal_dir=0;
    ReadProcessMemory(hpro, (LPCVOID)(war_addr + 6), &per_x, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)(war_addr + 7), &per_y, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)(war_addr + 15), &origin_dir, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)ADDR_MOUSE_X, &mouse_x, 1, 0);
    ReadProcessMemory(hpro, (LPCVOID)ADDR_MOUSE_Y, &mouse_y, 1, 0);
    //0上  1右  2下  3左
    if (abs(per_x - mouse_x) >= abs(per_y - mouse_y)) {
        if (mouse_x > per_x) goal_dir = 1;
        else goal_dir = 3;
    }
    else {
        if (mouse_y > per_y) goal_dir = 2;
        else goal_dir = 0;
    }
    if (goal_dir == origin_dir) {
        goal_dir = (goal_dir + 2) % 4;
    }
    DWORD goal_addr = 0x457428;
    int data_id = 0;
    ReadProcessMemory(hpro, (LPCVOID)(war_addr), &data_id, 4, 0);
    data_id = data_id % 1024;
    __asm {
        push 0
        push goal_dir
        push 0xFFFF
        push data_id
        mov ecx, 0x4B5DF0
        call[goal_addr]
    }
}

extern "C" __declspec(dllexport) void CanForge(unsigned int forge_id, unsigned int can_forge) {
    if (forge_id < FORGE_MAX)
        forge[forge_id][60] = can_forge;
    else
    {
        forge_id -= 1024;
        DWORD var_3994;
        ReadProcessMemory(hpro, (LPCVOID)ADDR_VAR_3994, &var_3994, 4, 0);
        if (can_forge == 0) {
            var_3994 &= ~(1u << forge_id);
        }
        else {
            var_3994 |= (1u << forge_id);
        }
        WriteProcessMemory(hpro, (LPVOID)ADDR_VAR_3994, &var_3994, 4, 0);
    }
}

extern "C" __declspec(dllexport) void ReloadForge() {
    ifstream file5("Forge.e5", ios::binary);
    if (file5) {
        file5.read(reinterpret_cast<char*>(&forge), sizeof(unsigned char) * 65536);
        file5.close();
    }
    else
        MessageBoxA(h_wnd, "锻造重读入失败", "", MB_OK);
}

static void BuildSaveFilename(unsigned int id, char* filename, size_t size) {
    strcpy_s(filename, size, "SV/SV");
    int zero_sum = 0;
    if (id < 10)zero_sum = 2;
    else if (id < 100)zero_sum = 1;
    for (int i = 0; i < zero_sum; i++)strcat_s(filename, size, "0");
    char id_str[5];
    _itoa_s(id, id_str, 10);
    strcat_s(filename, size, id_str);
    strcat_s(filename, size, ".EXS");
}

extern "C" __declspec(dllexport) void SaveVar(unsigned int id)
{
    char filename[20];
    BuildSaveFilename(id, filename, sizeof(filename));
    ofstream file(filename, ios::binary | ios::out | ios::trunc);
    if (file) {
        file.write(reinterpret_cast<char*>(person_mes), sizeof(person_mes));
        file.write(reinterpret_cast<char*>(person_effect), sizeof(person_effect));
        file.write(reinterpret_cast<char*>(person_meff), sizeof(person_meff));
        file.write(reinterpret_cast<char*>(forge), sizeof(forge));
        file.close();
    }
}
extern "C" __declspec(dllexport) void LoadVar(unsigned int id)
{
    char filename[20];
    BuildSaveFilename(id, filename, sizeof(filename));
    ifstream file(filename, ios::binary);
    if (file) {
        file.read(reinterpret_cast<char*>(person_mes), sizeof(person_mes));
        file.read(reinterpret_cast<char*>(person_effect), sizeof(person_effect));
        file.read(reinterpret_cast<char*>(person_meff), sizeof(person_meff));
        file.read(reinterpret_cast<char*>(forge), sizeof(forge));
        file.close();
    }

    /*取消全屏移动*/
    int content = -2081649835;
    WriteProcessMemory(hpro, (LPVOID)ADDR_FULLSCREEN_MOVE, &content, 4, 0);

    /*取消半身像*/
    DWORD addr;
    ReadProcessMemory(hpro, (LPCVOID)ADDR_PORTRAIT_FN_PTR, &addr, 4, 0);
    if (addr != 0) {
        __asm { call[addr] }
    }
}

LRESULT CALLBACK NewWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
        case WM_COMMAND: {
            SHORT nMenuID = LOWORD(wParam);
            switch (nMenuID)
            {
            case IDM_MENUITEM1:
            {
                TejiDialog();
                break;
            }
            case IDM_MENUITEM2:
            {
                DWORD var_3993;
                ReadProcessMemory(hpro, (LPCVOID)ADDR_VAR_3993, &var_3993, 4, 0);
                if (var_3993 == 0) {
                    /*MessageBoxA(h_wnd, "当前无法进入这里", "打开失败", MB_OK | MB_ICONERROR);
                    break;*/
                    forge_operate = false;
                }
                ForgeDialog();
                forge_operate = true;
                break;
            }
            case IDM_DUEL:
            {
                TournamentDialog();
                break;
            }
            case IDM_BLACKJACK:
            {
                BlackjackDialog();
                break;
            }
            case IDM_RELATION:
            {
                RelationDialog();
                break;
            }
            case IDM_CITYMAP:
            {
                WorldMapDialog();
                break;
            }
            default:
                break;
            }
            break;
        }
    }
    return CallWindowProc((WNDPROC)OldWindowProc, hWnd, message, wParam, lParam);
}

DWORD APIENTRY MainThread(LPVOID lpParameter)
{
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}

DWORD APIENTRY InitThread(LPVOID lpParameter)
{
    while (true)
    {
        ReadProcessMemory(hpro, (LPVOID)ADDR_HWND, &h_wnd, 4, 0);
        if (h_wnd != 0) {
            Sleep(500);
            menu = LoadMenuA(h_exe_ins, (LPCSTR)"APPMENU");
            submenu = CreatePopupMenu();
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_MENUITEM1, L"特技学习");
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_MENUITEM2, L"锻造大商店");
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_DUEL, L"单挑锦标赛");
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_BLACKJACK, L"21点赌场");
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_RELATION, L"关系网");
            AppendMenu(submenu, MF_STRING | MF_ENABLED, IDM_CITYMAP, L"大地图");
            AppendMenu(menu, MF_ENABLED | MF_POPUP | MF_STRING, (UINT)submenu, TEXT("扩展系统"));

            SetMenu(h_wnd, menu);

            OldWindowProc = GetWindowLong(h_wnd, GWL_WNDPROC);
            SetWindowLong(h_wnd, GWL_WNDPROC, (LONG)NewWndProc);

            /*获取游戏路径*/
            int len = 0, flag = -1;
            for (int i = 0; i < 256; i++) {
                ReadProcessMemory(hpro, (LPVOID)(ADDR_GAME_PATH + i), &path[i], 1, 0);
                if (path[i] == '\0') {
                    len = i;
                    break;
                }
            }
            for (int i = len; i >= 0; i--)
            {
                if (path[i] == '\\' || path[i] == '/') {
                    flag = i;
                    break;
                }
            }
            path[flag + 1] = '\0';

            break;
        }
    }
    return 0;
}

void InitData()
{
    memset(person_mes, 0, sizeof(person_mes));
    memset(person_effect, 0, sizeof(person_effect));

    ifstream file("Effect.e5", ios::binary);
    if (file) {
        file.read(reinterpret_cast<char*>(person_effect), sizeof(person_effect));
        file.close();
    }

    ifstream file4("Effectmsg.e5", ios::binary);
    if (file4) {
        file4.read(reinterpret_cast<char*>(effect_message), sizeof(effect_message));
        file4.close();
    }

    ifstream file5("Forge.e5", ios::binary);
    if (file5) {
        file5.read(reinterpret_cast<char*>(forge), sizeof(forge));
        file5.close();
    }

    ifstream file6("MeffStudy.e5", ios::binary);
    if (file6) {
        file6.read(reinterpret_cast<char*>(person_meff), sizeof(person_meff));
        file6.close();
    }

    GetCurrentDirectoryA(104, path);
    strcat_s(path, "\\");

    DWORD dwCurrentProcessId = GetCurrentProcessId();
    hpro = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, dwCurrentProcessId);
    DWORD addr = (DWORD)person_mes;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x00), &addr, 4, 0);
    addr = (DWORD)person_effect;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x04), &addr, 4, 0);
    addr = (DWORD)GetPersonEffect;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x08), &addr, 4, 0);
    addr = (DWORD)AddPersonEffect;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x0C), &addr, 4, 0);
    addr = (DWORD)LoadVar;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x10), &addr, 4, 0);
    addr = (DWORD)SaveVar;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x14), &addr, 4, 0);
    addr = (DWORD)ChangePersonEffect;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x18), &addr, 4, 0);
    addr = (DWORD)GetRoundChange;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x28), &addr, 4, 0);
    addr = (DWORD)GetAttack;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x2C), &addr, 4, 0);
    addr = (DWORD)GetBook;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x30), &addr, 4, 0);
    addr = (DWORD)person_meff;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x34), &addr, 4, 0);
    addr = (DWORD)GetPersonMeff;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x38), &addr, 4, 0);
    addr = (DWORD)AddPersonMeff;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x3C), &addr, 4, 0);
    addr = (DWORD)ChangePersonMeff;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x40), &addr, 4, 0);
    addr = (DWORD)ChangeDir;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x44), &addr, 4, 0);
    addr = (DWORD)forge;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x48), &addr, 4, 0);
    addr = (DWORD)ForgeDialog;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x50), &addr, 4, 0);
    addr = (DWORD)CanForge;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x54), &addr, 4, 0);
    addr = (DWORD)InitTaFang;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x58), &addr, 4, 0);
    addr = (DWORD)random_path;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x5C), &addr, 4, 0);
    addr = (DWORD)ReloadForge;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x60), &addr, 4, 0);
    addr = (DWORD)OperateDialog;
    WriteProcessMemory(hpro, (LPVOID)(ADDR_FUNC_TABLE + 0x100), &addr, 4, 0);

    /*载入调色板*/
    for (int i = 0; i < 256; i++) {
        for (int j = 0; j < 3; j++) {
            ReadProcessMemory(hpro, (LPCVOID)(0x511400 + i * 4 + j), &tsb[i][j], 1, 0);
        }
    }
}

#ifdef WIN32
BOOL APIENTRY DllMain(HMODULE hModule,
    DWORD  ul_reason_for_call,
    LPVOID lpReserved
)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        h_dll_ins = hModule;
        h_exe_ins = GetModuleHandle(NULL);
        InitData();
        CreateThread(NULL, 0, MainThread, hModule, 0, NULL);
        CreateThread(NULL, 0, InitThread, hModule, 0, NULL);
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }
    return TRUE;
}
#else
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    PSTR szCmdLine, int iCmdShow)
{
    h_dll_ins = hInstance;
    h_exe_ins = GetModuleHandle(NULL);
    CreateThread(NULL, 0, MainThread, hInstance, 0, NULL);
    //CreateThread(NULL, 0, InitThread, hInstance, 0, NULL);
    strcpy(path, "D:/曹操传/楚汉韩信传6.4/");
    loadTSB();
    Maibing();
    return 0;
}
#endif

