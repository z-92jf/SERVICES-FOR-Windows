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
说明: 1.2.1 起支持保存多个离线玩家名; account.json 记当前选中的, accounts.txt 记已保存的名单
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include "auth.h"
#include "mc.h"
#include "mcbase.h"

static string AccountFile()
{
	return McFindDir()+"account.json";
}

//已保存的离线玩家名名单: 一行一个
static string AccountsFile()
{
	return McFindDir()+"accounts.txt";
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

//=================== 已保存的账号名单 ===================
static void LoadNames(vector<string>& out)
{
	out.clear();
	string text;
	if(!ReadTextFile(AccountsFile(),text))
	{
		return;
	}
	vector<string> lines;
	SplitLines(text,lines);
	for(size_t i=0;i<lines.size();i++)
	{
		string nm=Trim(lines[i]);
		if(nm.empty())
		{
			continue;
		}
		if(find(out.begin(),out.end(),nm)==out.end())
		{
			out.push_back(nm);
		}
	}
}

static void SaveNames(const vector<string>& names)
{
	string data;
	for(size_t i=0;i<names.size();i++)
	{
		data+=names[i];
		data+="\r\n";
	}
	WriteTextFile(AccountsFile(),data);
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

	//顺手把这个名字记进已保存名单(没有才加)
	vector<string> names;
	LoadNames(names);
	if(find(names.begin(),names.end(),a.name)==names.end())
	{
		names.push_back(a.name);
		SaveNames(names);
	}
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
	int page=0;
	const int perPage=9;
	while(true)
	{
		vector<string> names;
		LoadNames(names);
		McAccount cur;
		bool hasCur=McAccountLoad(cur);

		int total=(int)names.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1)
		{
			pages=1;
		}
		if(page>=pages)
		{
			page=pages-1;
		}
		if(page<0)
		{
			page=0;
		}
		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total)
		{
			end=total;
		}

		TwoPane pane;
		pane.leftRatio=46;
		pane.left.push_back(Z("当前账号: ","Current: ")+
		                   (hasCur?cur.name+Z(" (离线)"," (offline)")
		                          :string(Z("未设置 (用全局离线用户名)","not set (uses global username)"))));
		pane.left.push_back(string(Z("全局离线用户名: ","Global offline username: "))+McCfgRead("username","Steve"));
		pane.left.push_back("");
		if(total==0)
		{
			pane.left.push_back(Z("还没有保存过账号, 按 A 添加。","No saved accounts yet; press A to add."));
		}
		else
		{
			pane.left.push_back(string(Z("已保存的账号 (","Saved accounts ("))+to_string(total)+Z(" 个):",")"));
			for(int i=begin;i<end;i++)
			{
				string line=to_string(i-begin+1)+". "+names[i];
				if(hasCur&&cur.name==names[i])
				{
					line+=Z("  [当前]","  [current]");
				}
				pane.left.push_back("  "+line);
			}
		}
		if(pages>1)
		{
			pane.left.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+Z(" 页  N/P 翻页","  N/P"));
		}
		pane.right.push_back(Z("输入编号切换到该账号","Type a number to switch to that account"));
		pane.right.push_back(Z("A.添加新账号","A. Add a new account"));
		pane.right.push_back(Z("D.删除已保存的账号","D. Delete a saved account"));
		pane.right.push_back(Z("C.清除当前账号 (用全局离线用户名)","C. Clear current (use global username)"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("离线账号","Offline accounts"));

		string keys="0 A D C N P";
		for(int i=1;i<=perPage;i++)
		{
			keys+=" ";
			keys+=(char)('0'+i);
		}
		string c=PressTest(keys);
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="N"||c=="n")
		{
			if(page+1<pages)
			{
				page++;
			}
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(page>0)
			{
				page--;
			}
			continue;
		}
		if(c=="A"||c=="a")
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
			cout<<Z("已保存并切换到账号: ","Saved and switched to: ")<<nm<<'\n';
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c=="C"||c=="c")
		{
			McAccountClear();
			clearScreen();
			cout<<Z("已清除当前账号(启动时使用全局离线用户名)。","Current account cleared (launching uses the global offline username).")<<'\n';
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c=="D"||c=="d")
		{
			if(total==0)
			{
				continue;
			}
			clearScreen();
			cout<<Z("输入要删除的账号编号(0 取消): ","Enter the number of the account to delete (0 to cancel): ")<<'\n';
			string dc=PressTest("0 1 2 3 4 5 6 7 8 9");
			if(dc=="0"||dc=="Esc")
			{
				continue;
			}
			int real=begin+(dc[0]-'1');
			if(real<0||real>=total)
			{
				continue;
			}
			string nm=names[real];
			vector<string> keep;
			for(size_t i=0;i<names.size();i++)
			{
				if(names[i]!=nm)
				{
					keep.push_back(names[i]);
				}
			}
			SaveNames(keep);
			if(hasCur&&cur.name==nm)
			{
				McAccountClear();
			}
			clearScreen();
			cout<<Z("已删除账号: ","Deleted account: ")<<nm<<'\n';
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='9')
		{
			int real=begin+(c[0]-'1');
			if(real<0||real>=total)
			{
				continue;
			}
			McAccount a;
			a.mode=1;
			a.name=names[real];
			McAccountSave(a);
			continue;
		}
	}
}
