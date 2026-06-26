#pragma once

// 单挑(练武场)界面 — 程序化创建的模态窗口
// 由菜单 IDM_DUEL 触发(现已改为先进锦标赛, 由锦标赛调用以下引擎接口)。

// ---- 锦标赛引擎接口 (供 tournament.cpp 调用) ----
// 读取某 DataID 的角色名 + 武力; 角色无效(无名字/动态基址未就绪)返回 false。
bool DuelReadGeneral(int dataId, wchar_t* outName, int cap, int* outWu);
// 按 DataID 确定性分配 2 个固有绝招(A_PARRY..A_PLUNDER), 同一角色每次一致。
// 若已通过 DuelSetSkillOverride 设置覆盖, 则优先使用覆盖值。
void DuelAssignSkills(int dataId, int* outSkills, int* outNskill);
// 绝招覆盖: 锦标赛每届随机给选手分配 1~2 个绝招(取值 7弹反/8必杀/9固守/10掠夺)。
// DuelSetSkillOverride 注册; DuelClearSkillOverrides 清空(回落到确定性哈希)。
void DuelClearSkillOverrides();
void DuelSetSkillOverride(int dataId, const int* skills, int nskill);
// 无界面模拟一整场单挑; 返回 0=左(laId)胜, 1=右(raId)胜。
int  DuelSimulate(int laId, int raId);
// 交互式对战: mode=0 玩家操作左方; mode=1 观战(双方AI自动)。返回 0=左胜 1=右胜。
int  DuelPlay(int laId, int raId, int mode);
