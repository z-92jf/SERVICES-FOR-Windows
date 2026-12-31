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
模块: crypto - 密码加密
职责: 把明文密码变成"盐$哈希"的存储串, 以及校验输入的密码
说明: 
1.采用 SHA-256 + 每用户独立随机盐(16字节)
2.哈希不可逆, 程序里不保存任何明文密码
3.存储格式: <32位十六进制盐>$<64位十六进制哈希>
注意事项:
1.本模块依赖 Windows CryptoAPI, 编译时必须链接 advapi32
2.一旦改成这种格式, 旧的明文密码将无法登录, 需要重新注册
3.<Windows.h> 必须先于 using namespace std 出现,
  否则 std::byte 会和 Windows SDK 里的 byte 冲突
 */
#pragma once
#include <string>
#include <Windows.h>
using namespace std;

//=================== 密码加密 ===================

//把明文密码做成存储串("盐$哈希")
string MakePasswordHash(const string& password);

//校验明文密码是否正确
//stored 是 Password.txt 里读到的那一行("盐$哈希")
bool VerifyPassword(const string& password, const string& stored);

//判断一个存储串是否是合法的加密格式
bool IsPasswordHash(const string& stored);
