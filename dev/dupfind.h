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
模块: dupfind - 重复文件查找
职责: 扫描指定目录, 找出内容完全相同的文件(按大小分组后再比对 MD5)
说明:
1. 只读不删: 只列出重复组和可回收空间, 不改动/删除任何文件。
2. 先按文件大小分组(大小不同不可能相同), 只对大小相同的文件算 MD5。
3. 目录遍历用宽字符 API, 中文路径可用; 跳过符号链接 / junction 目录, 避免目录循环。
4. 0 字节文件不参与比对(空文件全都一样, 没有意义)。
5. 文件数有上限(见 dupfind.cpp 的 DUP_MAX_FILES), 超过就停止并提示结果可能不完整。
*/
#pragma once
#include "common.h"

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

struct DupFileGroup
{
	string md5;                   //这一组的内容 MD5
	unsigned long long size;      //每个文件的大小(字节)
	vector<string> files;         //组内文件的完整路径(UTF-8), 至少 2 个
};

//扫描目录并找出重复文件组; 成功(目录存在)返回 true
//groups: 找到的重复组(按可回收空间从大到小排好)
//fileCount: 扫描到的非空文件总数; hashCount: 实际算过 MD5 的文件数
//truncated: 是否因文件数超过上限而提前停止
bool DupFindInDir(const string& dir,vector<DupFileGroup>& groups,
                  size_t& fileCount,size_t& hashCount,bool& truncated);

//=================== 界面入口 ===================
void dupfind_main();
