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
模块: cli - 命令行模式
职责: 识别 --version / --help / --tool 等参数, 不弹界面直接执行并退出
说明:
1. 参数用 GetCommandLineW + CommandLineToArgvW 取, 再转 UTF-8, 中文路径不乱码。
2. 在 main() 最开头调用, 早于 ApplyStartWay / 首次启动向导 / 更新检查,
   所以命令行模式下不会重开窗口, 也不会读写任何配置文件。
3. 不作为命令行使用时返回 false, 主程序照常进交互界面。
*/
#pragma once
#include "common.h"

//尝试按命令行方式执行; 返回 true 表示已处理, 调用方用 code 作为进程退出码
bool CliTryRun(int& code);
