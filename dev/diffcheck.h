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
模块: diffcheck - 文本差异比对
职责: 比对两个文本文件, 逐行列出增删, 并生成 unified diff 文件
说明:
1. 比对在"UTF-8 行数组"上做, 所以 GBK / UTF-16 的文件也能比 ——
   先按探测到的编码解成 UTF-8, 再统一换行符, 否则同一个文件
   只因为一个用 CRLF 一个用 LF 就会显示成"每一行都不同"。
2. 非 .txt 的文件会先问用户要不要转成 txt 副本再比, 副本放在
   out\temp\difference_check\ 下, 原文件一个字都不动。
3. 差异算法是行级 LCS(最长公共子序列)。为了不让内存失控,
   两个文件行数相乘超过 400 万就拒绝比对, 并说明原因。
 */
#pragma once
#include "common.h"

void diffcheck_main();   //入口: 从服务中心进入
