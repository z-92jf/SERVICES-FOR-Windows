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
职责: 见 auth.h
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#include <string>
#include "auth.h"
#include "mc.h"
#include "mcbase.h"

static string AccountFile()
{
	return McFindDir()+"account.json";
}

static string JsonEsc(const string& s)
{
	string out;
	for(size_t i=0;i<s.size();i++)
	{
		char c=s[i];
		if(c=='"'||c=='\\')
		{
			out+='\\';
			out+=c;
		}
		else
		{
			out+=c;
		}
	}
	return out;
}

//=================== 账号存取 ===================
bool McAccountLoad(McAccount& a)
{
	a=McAccount();
	string text;
	if(!ReadTextFile(AccountFile(),text))
	{
		return false;
	}
	JsonValue root;
	string jerr;
	if(!JsonParse(text,root,jerr))
	{
		return false;
	}
	a.mode=(int)root.GetNum("mode",0);
	a.name=root.GetStr("name","");
	//1.2.0 起只有离线账号: 老版本留下的微软记录(mode=2)一律当作未设置
	if(a.mode!=1||a.name.empty())
	{
		return false;
	}
	return true;
}

void McAccountSave(const McAccount& a)
{
	string s="{\n";
	s+="  \"mode\": "+to_string(a.mode)+",\n";
	s+="  \"name\": \""+JsonEsc(a.name)+"\"\n";
	s+="}\n";
	WriteTextFile(AccountFile(),s);
}

void McAccountClear()
{
	DeleteFileW(W(AccountFile()).c_str());
}

string McAccountDisplay()
{
	McAccount a;
	if(McAccountLoad(a))
	{
		return a.name+Z(" (离线)"," (offline)");
	}
	return Z("未设置 (启动时用全局离线用户名)","Not set (uses the global offline username)");
}

//离线玩家名是否合法: 1~16 位字母/数字/下划线
static bool ValidOfflineName(const string& nm)
{
	if(nm.size()<1||nm.size()>16)
	{
		return false;
	}
	for(size_t i=0;i<nm.size();i++)
	{
		unsigned char ch=(unsigned char)nm[i];
		if(!(isalnum(ch)||ch=='_'))
		{
			return false;
		}
	}
	return true;
}

//=================== 账号页 ===================
void auth_main()
{
	while(true)
	{
		TwoPane pane;
		pane.leftRatio=42;

		McAccount cur;
		McAccountLoad(cur);

		pane.left.push_back(Z("当前账号","Current account"));
		pane.left.push_back("  "+McAccountDisplay());
		pane.left.push_back("");
		pane.left.push_back(string(Z("全局离线用户名: ","Global offline username: "))+McCfgRead("username","Steve"));

		pane.right.push_back(Z("1.设置离线玩家名","1. Set offline player name"));
		pane.right.push_back(Z("2.清除 (改用全局离线用户名)","2. Clear (use global offline username)"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("离线账号","Offline account"));

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			return;
		}
		if(c=="1")
		{
			clearScreen();
			string nm=CinString("name",Z("请输入离线玩家名(1~16 位字母/数字/下划线)","Enter offline player name (1-16 letters/digits/_)"));
			nm=Trim(nm);
			if(!ValidOfflineName(nm))
			{
				clearScreen();
				cout<<Z("名字不合法(1~16 位字母/数字/下划线)","Invalid name (1-16 letters/digits/_)")<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			McAccount a;
			a.mode=1;
			a.name=nm;
			McAccountSave(a);
			clearScreen();
			cout<<Z("已设置离线账号: ","Offline account set: ")<<nm<<'\n';
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c=="2")
		{
			McAccountClear();
			clearScreen();
			cout<<Z("已清除账号设置(启动时使用全局离线用户名)。","Cleared (launching uses the global offline username).")<<'\n';
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
	}
}
