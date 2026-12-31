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
模块: clock - 时间工具
职责: 时间校对 / 时钟 / 倒计时 / 正计时 / 时间转换 / 设置
说明: 本模块的设置单独存在 <exe目录>\system\clock.ini, 不放进 settings.ini
      (时钟显示项和校对网站属于这个工具的私有配置, 混在主配置里会很杂)
 */
#pragma once
#include "common.h"

void clock_main();   //时间工具入口

//把本工具的设置恢复成出厂状态(删掉 clock.ini 再按默认值重建)
//由 main.cpp 的 RunFullInitialize() 调用, 保证"初始化"能把这个工具也一起清干净
void ResetClockIni();
