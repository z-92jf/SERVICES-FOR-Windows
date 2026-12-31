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

/*
模块: base64 - Base64 编码解码工具
职责: 提供 Base64 编码和解码功能
说明: 本模块提供简单的 Base64 编码和解码函数
 */

#pragma once
#include "common.h"

void base64_encode(); // Base64 编码函数
void base64_decode(); // Base64 解码函数
void base64_main(); // Base64 编码解码主函数

//底层函数(不弹界面, 只做转换; 界面层和别的地方都能直接调)
string Base64Encode(const string& raw);             //把任意字节编成 Base64
string Base64Decode(const string& text, bool& ok);  //把 Base64 解回字节; ok 表示是否成功