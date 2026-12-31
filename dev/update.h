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
模块: update - 自动检查更新
职责: 向官网请求版本信息, 提示用户更新
说明: 采用 WinINet(A3方案), 只"提示 + 下载", 不自动替换程序
注意事项:
1. 构建时需要在链接参数里加 -lwininet
2. 任何网络失败都必须静默跳过, 绝对不能拖慢或卡住启动
3. 官网数据源: https://sfw.us.ci/version.txt (key=value 纯文本)
 */
#pragma once
#include "common.h"

void checkUpdate();          //启动时检查更新(带24小时缓存)
void checkUpdateManually();  //手动检查更新(忽略缓存)
void ResetUpdateCache();     //清掉更新检查的缓存与"跳过此版本"记录(初始化时调用)
