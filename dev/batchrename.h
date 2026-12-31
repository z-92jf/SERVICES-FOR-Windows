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
模块: batchrename - 批量重命名
职责: 按规则批量改一个文件夹里文件的名字; 先预览, 确认后才执行
说明:
1.只处理指定文件夹的下一层文件, 不递归子目录; 默认只改主文件名, 扩展名保留。
2.支持四种规则: 查找替换、正则替换、按序号重命名、更改扩展名。
3.执行前会检查重名/目标已存在, 有冲突就整体不执行; 执行中途失败会停止并列出失败项。
 */
#pragma once
#include "common.h"

//=================== 界面入口 ===================
void batchrename_main();
