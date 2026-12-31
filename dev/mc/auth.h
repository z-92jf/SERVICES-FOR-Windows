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
模块: auth - SFWL 账号 (离线玩家名)
职责: 离线玩家名的保存 / 账号页面
说明:
1. 1.2.0 起不再提供微软正版登录, 统一使用离线玩家名。
2. 账号保存在 <exe>\out\mc\find\account.json(mode=1 离线)。
3. 没设置账号时, 启动用全局启动设置里的离线用户名(config.ini 的 username)。
*/
#pragma once
#include "../common.h"

struct McAccount
{
	int mode;             //0=未设置 1=离线
	string name;          //游戏内名字
	McAccount():mode(0) {}
};

//读缓存账号; 没有账号文件返回 false
bool McAccountLoad(McAccount& a);
void McAccountSave(const McAccount& a);
//清掉账号文件
void McAccountClear();
//给界面显示用: "名字 (离线)" / "未设置 (启动时用全局离线用户名)"
string McAccountDisplay();
//账号页面
void auth_main();
