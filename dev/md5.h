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
模块: md5 - MD5 校验工具
职责: 算文件的 MD5, 并和给定的值比对
说明:
1.按 RFC 1321 自己实现, 不用系统的 CryptoAPI。
  原因: 部分机器开了"FIPS 加密策略"后, 系统会直接禁用 MD5,
  走 CryptoAPI 会连算都算不出来; 自己算就不受这个策略影响。
2.文件按 64KB 分块读, 几百 MB 的文件也不会一次占满内存。
注意事项:
1.路径按 UTF-8 传进来。界面层用 PressTest("Free") 拿到的就是 UTF-8,
  内部会转成 UTF-16 再调 CreateFileW, 所以中文路径也能正常打开。
2.只读不写: 打开时带 FILE_SHARE_READ|FILE_SHARE_WRITE, 不会锁住别人的文件。
3.从资源管理器拖进窗口、或者从别处粘贴进来的路径, 通常带一对引号,
  交给 Md5CleanPath 处理后再用。
 */
#pragma once
#include "common.h"

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

//算一个文件的 MD5, 返回 32 位小写十六进制
//ok: 是否成功(文件不存在 / 打不开 / 读到一半出错 时为 false)
string Md5File(const string& path,bool& ok);

//算一段文本的 MD5, 返回 32 位小写十六进制(按 UTF-8 字节算)
string Md5Text(const string& text);

//比对两个 MD5 值
//比较前会统一成小写, 并去掉空格、连字符、冒号, 所以下面这几种写法都算相等:
//  D41D8CD98F00B204E9800998ECF8427E
//  d41d8cd98f00b204e9800998ecf8427e
//  d41d8cd9-8f00-b204-e980-0998ecf8427e
bool Md5Match(const string& actual,const string& expected);

//整理用户给的路径: 去掉首尾空白和成对的引号
string Md5CleanPath(const string& raw);

//=================== 界面入口 ===================
void md5_main();
