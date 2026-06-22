#pragma once

// 塔防路径生成
void InitTaFang(int size, int seed);

// 随机路径数据 (供外部获取地址)
extern unsigned char random_path[900][2];
