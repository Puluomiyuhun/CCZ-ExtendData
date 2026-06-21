#pragma once

#include "Var.h"
#include "tool.h"
#include <random>
#include <math.h>
using namespace std;

int map_size = 30;
unsigned char hexmap[30][30];
unsigned char hexmap2[30][30];

int path_sum = 0;
unsigned char random_path[900][2];

int end_x, end_y;

std::mt19937 generator;

int GetRandom(std::mt19937& generator, int k) {
	return generator() % k;
}

bool CheckPath(int x, int y) {
	unsigned char tmp = 0;
	if (x > 0)tmp += hexmap[x - 1][y];
	if (y > 0)tmp += hexmap[x][y - 1];
	if (x < map_size - 1)tmp += hexmap[x + 1][y];
	if (y < map_size - 1)tmp += hexmap[x][y + 1];
	if (tmp > 1)return false;
	return true;
}

void InitTaFang(int size, int seed)
{
	path_sum = 0;
	map_size = size;
	std::mt19937 generator(seed);
	for (int i = 0; i < map_size; i++)for (int j = 0; j < map_size; j++) {
		hexmap[i][j] = 0;
		hexmap2[i][j] = 0;
	}
	for (int i = 0; i < 900; i++)for (int j = 0; j < 2; j++)random_path[i][j] = 255;

	/*第一步，确定汇聚点*/
	int center_x, center_y;
	center_x = map_size / 2 + GetRandom(generator, map_size / 2) - map_size / 4;
	center_y = map_size / 2 + GetRandom(generator, map_size / 2) - map_size / 4;

	/*第二步，引出三条路径的起点*/
	int origin[3][2];
	for (int i = 0; i < 3; i++) {
		int pos = GetRandom(generator, (map_size - 1) * 4);
		if (pos < map_size - 1) {
			origin[i][0] = pos;
			origin[i][1] = 0;
		}
		else if (pos < (map_size - 1) * 2) {
			origin[i][0] = map_size - 1;
			origin[i][1] = pos - (map_size - 1);
		}
		else if (pos < (map_size - 1) * 3) {
			origin[i][0] = (map_size - 1) * 3 - pos;
			origin[i][1] = map_size - 1;
		}
		else {
			origin[i][0] = 0;
			origin[i][1] = (map_size - 1) * 4 - pos;
		}
		if (abs(origin[i][0] - center_x) < 8 && abs(origin[i][1] - center_y) < 8) {
			i--;
		}
	}

	/*第三步，连接三条路径到汇聚点*/
	for (int i = 0; i < 3; i++) {
		if (abs(origin[i][0] - center_x) >= abs(origin[i][1] - center_y))
		{
			if (origin[i][0] < center_x) {
				for (int j = origin[i][0]; j <= center_x; j++) {
					int tmp = (float)(j - origin[i][0]) / (center_x - origin[i][0]) * (center_y - origin[i][1]) + origin[i][1];
					hexmap[j][tmp] = 1;
				}
			}
			else {
				for (int j = origin[i][0]; j >= center_x; j--) {
					int tmp = (float)(j - origin[i][0]) / (center_x - origin[i][0]) * (center_y - origin[i][1]) + origin[i][1];
					hexmap[j][tmp] = 1;
				}
			}
		}
		else
		{
			if (origin[i][1] < center_y) {
				for (int j = origin[i][1]; j <= center_y; j++) {
					int tmp = (float)(j - origin[i][1]) / (center_y - origin[i][1]) * (center_x - origin[i][0]) + origin[i][0];
					hexmap[tmp][j] = 1;
				}
			}
			else {
				for (int j = origin[i][1]; j >= center_y; j--) {
					int tmp = (float)(j - origin[i][1]) / (center_y - origin[i][1]) * (center_x - origin[i][0]) + origin[i][0];
					hexmap[tmp][j] = 1;
				}
			}
		}
	}
	//备份
	for (int i = 0; i < map_size; i++) {
		for (int j = 0; j < map_size; j++)
			hexmap2[i][j] = hexmap[i][j];
	}

	//防止中心点被围死
	while (1) {
		if (hexmap[center_x - 1][center_y] == 1 && hexmap[center_x + 1][center_y] == 1 &&
			hexmap[center_x][center_y - 1] == 1 && hexmap[center_x - 1][center_y + 1] == 1)
		{
			center_x--;
		}
		else break;
	}
	hexmap[center_x][center_y] = 2;
	hexmap2[center_x][center_y] = 2;

	int now_x = center_x, now_y = center_y;
	int tmp_x, tmp_y;
	int end_x, end_y;
	/*第四步，汇聚点延伸到出口*/
	int times = 0;
	while (1) {
		times++;
		if (times > 3000) {
			for (int i = 0; i < map_size; i++) {
				for (int j = 0; j < map_size; j++)
					hexmap[i][j] = hexmap2[i][j];
			}
			now_x = center_x, now_y = center_y;
			times = 0;
		}
		int dir = GetRandom(generator, 4);
		tmp_x = now_x; tmp_y = now_y;
		if (dir == 0)now_x++;
		if (dir == 1)now_x--;
		if (dir == 2)now_y++;
		if (dir == 3)now_y--;
		if (CheckPath(now_x, now_y) == false && times != 0) {
			now_x = tmp_x;
			now_y = tmp_y;
			continue;
		}

		bool ok = true;
		for (int i = 0; i < 3; i++) {
			if (abs(now_x - origin[i][0]) < 5 && abs(now_y - origin[i][1]) < 5)
			{
				now_x = tmp_x;
				now_y = tmp_y;
				ok = false;
				break;
			}
		}
		if (ok == false)continue;

		hexmap[now_x][now_y] = 1;
		if (now_x == 0 || now_x == map_size - 1 || now_y == 0 || now_y == map_size - 1) {
			end_x = now_x;
			end_y = now_y;
			break;
		}
	}

	/*第五步，路径加厚*/
	for (int i = 0; i < map_size; i++) {
		for (int j = 0; j < map_size; j++) {
			int tmp = 0;
			tmp += hexmap[i][j];
			if (i > 0)tmp += hexmap[i - 1][j];
			if (j > 0)tmp += hexmap[i][j - 1];
			if (i < map_size - 1)tmp += hexmap[i + 1][j];
			if (j < map_size - 1)tmp += hexmap[i][j + 1];
			if (tmp > 0)hexmap2[i][j] = 1;
		}
	}

	/*第六步，将路径记录在列表*/
	for (int i = 0; i < map_size; i++) {
		for (int j = 0; j < map_size; j++) {
			hexmap[i][j] = hexmap2[i][j];
			if (hexmap[i][j] == 1) {
				random_path[path_sum][0] = i;
				random_path[path_sum][1] = j;
				path_sum++;
			}
		}
	}
	WriteProcessMemory(hpro, (LPVOID)(0x5048C8), &end_x, 4, 0);
	WriteProcessMemory(hpro, (LPVOID)(0x5048CC), &end_y, 4, 0);
	WriteProcessMemory(hpro, (LPVOID)(0x5048D0), &center_x, 4, 0);
	WriteProcessMemory(hpro, (LPVOID)(0x5048D4), &center_y, 4, 0);

	/*第七步，将190个敌人分配到起点*/
	for (int i = 0; i < 120; i++) {
		int id = i % 3;
		//DWORD addr = 0x495394 + 16 * i;
		DWORD addr = 0x494FD4 + (60 + i) * 16;
		WriteProcessMemory(hpro, (LPVOID)(addr + 4), &origin[id][0], 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(addr + 5), &origin[id][1], 1, 0);
		addr = 0x4A7B20 + (60 + i) * 0x30;
		WriteProcessMemory(hpro, (LPVOID)(addr + 9), &end_x, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(addr + 10), &end_y, 1, 0);
		//int data_id = GetRandom(generator, 1000) + 24;
		//WriteProcessMemory(hpro, (LPVOID)(addr), &data_id, 2, 0);
	}

	for (int i = 120; i < 170; i++) {
		int id = GetRandom(generator, 4);
		int x, y;
		if (id == 0) { x = 0; y = GetRandom(generator, map_size); }
		if (id == 1) { x = GetRandom(generator, map_size); y = 0; }
		if (id == 2) { x = map_size - 1; y = GetRandom(generator, map_size); }
		if (id == 3) { x = GetRandom(generator, map_size); y = map_size - 1; }
		DWORD addr = 0x494FD4 + (60 + i) * 16;
		WriteProcessMemory(hpro, (LPVOID)(addr + 4), &x, 1, 0);
		WriteProcessMemory(hpro, (LPVOID)(addr + 5), &y, 1, 0);
	}

	return;
}