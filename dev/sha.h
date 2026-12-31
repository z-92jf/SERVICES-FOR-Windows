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
模块: sha - SHA-256 / SHA-512 校验工具
职责: 算文件的 SHA-256 / SHA-512, 并和给定的值比对
说明:
1.按 FIPS 180-4 自己实现, 不走 CryptoAPI / CNG。
  原因和 md5.cpp 一样: 部分机器开了 FIPS 策略后系统组件会限制算法,
  自己算不受系统策略影响, 也不用多链接 bcrypt。
2.文件按 64KB 分块读, 大文件不会一次占满内存。
注意事项:
1.路径按 UTF-8 传进来, 内部转 UTF-16 再调 CreateFileW, 中文路径可用。
2.只读不写: 共享读/写打开, 不锁住别的程序正在用的文件。
3.从资源管理器拖进来、粘贴进来的路径通常带一对引号, 交给 ShaCleanPath 处理。
*/
#pragma once
#include "common.h"

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

//算一个文件的 SHA-256 / SHA-512, 返回小写十六进制(256: 64 位, 512: 128 位)
//ok: 是否成功(文件不存在 / 打不开 / 读到一半出错 时为 false)
string Sha256File(const string& path,bool& ok);
string Sha512File(const string& path,bool& ok);

//算一段文本的 SHA-256 / SHA-512(按 UTF-8 字节算)
string Sha256Text(const string& text);
string Sha512Text(const string& text);

//比对两个哈希值
//比较前会统一成小写, 并去掉空格、连字符、冒号
bool ShaHashMatch(const string& actual,const string& expected);

//整理用户给的路径: 去掉首尾空白和成对的引号
string ShaCleanPath(const string& raw);

//=================== 界面入口 ===================
void sha_main();
