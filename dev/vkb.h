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
模块: vkb - 内置屏幕键盘
职责: 在控制台底部画一个可点击的键盘(配合 PressTest 使用)
说明: 键盘开关是 settings.ini 的 [general] is_vkb, 在设置中心里切换
 */
#pragma once
#include "common.h"

void VKB_Init();                          //打开控制台的鼠标输入(关掉快速编辑模式), 只做一次
void VKB_Release();                       //程序退出前还原控制台输入模式
void VKB_Draw(const string& validKeys);   //在窗口底部画键盘; validKeys 用空格分隔, 空=全部可用
bool VKB_Poll(string& key);               //取一次鼠标点击, 点中可用的键返回 true
bool VKB_PollMouseOnly(string& key);      //同上, 但绝不读走键盘事件(自由输入模式用)
