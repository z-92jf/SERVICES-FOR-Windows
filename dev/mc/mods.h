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
模块: mods - SFWL 模组管理
职责: 从 Modrinth 搜索模组、下载安装到指定版本; 启用/禁用/删除已装模组
说明:
1. 只认 Modrinth 的公开 API(不需要 key): /v2/search 与 /v2/project/<id>/version
2. 目标版本 = 先选本机已有版本, 再按它的 MC 版本号和加载器(fabric/forge/neoforge/quilt)过滤
3. mods 目录跟着版本隔离走:
     版本隔离 开 -> <root>\versions\<版本名>\mods
     版本隔离 关 -> 自定义游戏目录 或 <root>\mods
4. 禁用模组 = 文件名加 .disabled 后缀(和 Fabric/Forge 一样, 加载器只认 .jar)
 */
#pragma once
#include "../common.h"

//模组管理主菜单
void mods_main();
