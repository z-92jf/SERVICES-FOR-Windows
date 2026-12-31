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
模块: settingio - 设置导出 / 导入
职责: 把通用设置(语言、屏幕键盘、启动方式、快速启动、关闭行为)导出成 ini 文件, 换电脑时可导入
说明:
1.故意不导出账号、自动登录凭据、更新检查时间、断点记录, 避免把敏感信息带出去。
2.导入时会逐项校验取值, 不认识或不合法的值跳过并在界面上列出。
 */
#pragma once
#include "common.h"

//=================== 界面入口 ===================
void settingio_main();
