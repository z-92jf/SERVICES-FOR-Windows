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
模块: first_start - 首次启动配置工具
职责: 处理首次启动时的配置逻辑
说明: 本文件只放"声明", 具体实现见 first_start.cpp
 */
#pragma once
#include "common.h"

void first_start();         //首次启动配置流程(由 CheckFirstStart 调用, 不要直接调)
bool CheckFirstStart();     //检查是否需要首次配置: 需要则执行并记录, 已配置过则跳过
void ResetFirstStartFlag(); //重置标记, 让下次启动重新走首次配置(初始化时调用)
