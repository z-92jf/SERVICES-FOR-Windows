/*
 * SERVICES FOR Windows
 * Copyright (C) 2026-2027 Additive Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*author: z_92jf*/
/*
模块: bin_to_dec - 进制转换工具
职责: 十进制/任意进制互转(原 bin_to_dec 及其辅助函数)
说明: 本文件只放"声明", 具体实现见 bin_to_dec.cpp
 */
#pragma once
#include "common.h"

void bin_to_dec(); //进制转换归总函数

//底层函数(不弹界面, 命令行模式等也会直接调):
//  pzs = 任意进制串 -> 十进制(大小写都认; 不认识的字符直接忽略, 调用方自己先校验)
//  szp = 十进制 -> 任意进制(结果用大写字母)
long long pzs(int p,string s);
string szp(int p,long long n);
