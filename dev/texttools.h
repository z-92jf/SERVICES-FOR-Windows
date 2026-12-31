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
模块: texttools - 文本处理套件
职责: 对一段文本做常用处理: 大小写、行去重、行排序、去空行、全角转半角、查找替换、字数统计
说明:
1.文本来源: 剪贴板读取或手动输入一行; 处理结果会替换当前文本, 可以连续处理。
2.大小写只转换英文字母, 汉字和其它字符不动; 行排序按 UTF-8 字节序(等于按码点序)。
3.所有操作都在内存里完成, 不改动磁盘文件。
 */
#pragma once
#include "common.h"

//=================== 界面入口 ===================
void texttools_main();
