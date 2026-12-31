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
模块: regtest - 正则表达式测试
职责: 输入一条正则表达式和一段测试文本, 显示匹配位置、匹配内容和捕获组
说明: 用 C++ 自带的 <regex>(ECMAScript 语法), 不引第三方库。
      ECMAScript 是 JavaScript 用的那套正则, 语法和大多数人熟悉的写法一致。
*/
#pragma once
#include "common.h"

void regtest_main();
