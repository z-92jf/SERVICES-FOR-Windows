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
模块: crashlog - 崩溃日志
职责: 捕获未处理异常, 把崩溃信息写到 <exe目录>\out\crash.log
说明:
1. 在 main() 最开头调用 InstallCrashHandler(); 只装一次。
2. 崩溃处理里只用 Win32 API 和栈上的缓冲区, 不分配内存、不抛异常。
3. 每次覆盖写最近一次崩溃; 内容: 时间、版本、异常代码、异常地址、所属模块与偏移。
4. 有控制台窗口时弹一个提示框告诉用户日志位置; 没有窗口(纯管道)时只写文件。
*/
#pragma once
#include "common.h"

void InstallCrashHandler();
