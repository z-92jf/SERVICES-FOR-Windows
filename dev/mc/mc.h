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
模块: mc - SFWL (MC 启动器)
职责: 扫描本机已有的 Minecraft 版本, 并直接启动; 支持多个自定义游戏目录
说明:
1. 本模块只"用"已经装好的版本, 不下载游戏资源。
   版本必须是官方启动器 / HMCL / PCL 之类装过的(versions 目录里有 json 和 jar)。
2. 扫描范围 = 默认目录(%APPDATA%\.minecraft) + 用户自己加的路径(可以多个)。
3. 所有缓存都放在 <exe目录>\out\mc\find:
     paths.txt     自定义 MC 根目录, 一行一个(UTF-8)
     versions.txt  上次扫描结果, 每行 "版本名<TAB>根目录"
     config.ini    启动配置(用户名/内存/JVM 参数/Java 路径), 用 INI 接口读写
4. 启动走 javaw.exe, 不弹黑窗口; 参数按版本 json 里的 arguments 拼,
   老版本(1.12 及以前)的 minecraftArguments 也兼容。
*/
#pragma once
#include "../common.h"
#include "mcbase.h"

//一个本机版本(目录里的 json / jar)
struct McVersion
{
	string name;      //版本名(= versions 下的目录名)
	string root;      //MC 根目录(里面有 versions / libraries / assets)
	string jsonPath;  //<root>\versions\<name>\<name>.json
	string jarPath;   //<root>\versions\<name>\<name>.jar
};

//SFWL 主菜单
void mc_main();

//=================== 给 mods.cpp 用的入口 ===================
//上次扫描缓存的版本列表
vector<McVersion> McCachedVersions();
string McCfgRead(const char* key,const string& def);
void McCfgWrite(const char* key,const string& value);
//这个版本实际使用的游戏目录(自定义目录 > 版本隔离 > MC 根目录)
string McGameDirFor(const McVersion& v);
//读合并了 inheritsFrom 的版本 json
bool McLoadMergedJson(const McVersion& v,JsonValue& out,string& err);

//版本号/加载器推断(主页列表标签、模组筛选共用)
string McDetectMcVer(const string& name);
string McDetectLoader(const McVersion& v);
