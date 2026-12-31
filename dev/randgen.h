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
模块: randgen - 随机生成器
职责: 用系统加密随机数生成随机密码和 UUID(v4)
说明:
1.随机数走 Windows CryptoAPI 的 CryptGenRandom(Win7 可用), 不用 rand()/时间种子。
2.随机密码默认保证同时含有大写字母、小写字母和数字; 选了符号时也保证至少一个符号。
 */
#pragma once
#include "common.h"

//生成 len 位随机密码; symbols=true 时字符集包含常用符号。随机源不可用时返回空串
string RandGenPassword(int len,bool symbols);

//生成 UUID v4 (小写, 8-4-4-4-12)。随机源不可用时返回空串
string RandGenUuid();

//=================== 界面入口 ===================
void randgen_main();
