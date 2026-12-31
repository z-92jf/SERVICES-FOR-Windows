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
模块: nettools - 网络小工具
职责: TCP 端口连通测试 + DNS 解析
说明:
1. 用 Winsock2 的 getaddrinfo / connect; connect 用非阻塞 + select 做总超时, 不会卡死。
2. 只测试能否建立连接, 不发送任何数据。
3. DNS 解析只做正向查询并去重, 域名或 IP 字面量都行。
4. 底层函数内部自己 WSAStartup / WSACleanup, 谁调用都行, 可以反复调用。
*/
#pragma once
#include "common.h"

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

//TCP 端口连通测试; 成功返回 true
//addrUsed: 实际连上的地址(IPv6 带方括号); err: 失败原因
//costMs: 从开始解析到连上/放弃的总耗时(毫秒)
//timeoutMs: 总超时; 会依次尝试解析出的每个地址, 但总耗时不超过它
bool NetTcpCheck(const string& host,int port,int timeoutMs,string& addrUsed,string& err,unsigned long& costMs);

//DNS 解析(域名或 IP 字面量都行); 成功返回 true
//v4 / v6: 解析到的 IPv4 / IPv6 地址(已去重); err: 失败原因
bool NetDnsLookup(const string& host,vector<string>& v4,vector<string>& v6,string& err);

//=================== 界面入口 ===================
void nettools_main();
