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
模块: setting - 软件设置工具
职责: 设置中心
说明: 本模块负责应用的设置中心相关服务
 */

#pragma once
#include "common.h"

void setting();     //设置中心函数
void setLanguage(); //语言选择(中文 / English)
void setVKB();      //内置屏幕键盘开关(在窗口底部画一个可点击的键盘)
void setStartWay(); //启动方式(cmd / PowerShell / PowerShell 管理员)