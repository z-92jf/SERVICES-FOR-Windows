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
职责: 具体实现见 settingio.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "settingio.h"
using namespace std;

//要导出/导入的键(只限 general 段里这几个用户偏好项)
static const char* SIO_KEYS[]={
	"language","is_vkb","start_way","fast_start","after_close"
};
static const char* SIO_DEFAULTS[]={
	"zh_cn","0","powershell","0","normal"
};
#define SIO_KEY_COUNT 5

static wstring SioToWide(const string& s)
{
	wstring w;
	if(s.empty())
	{
		return w;
	}
	int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(n<=0)
	{
		return w;
	}
	w.resize(n);
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
	return w;
}

static string SioToUtf8(const wstring& w)
{
	string s;
	if(w.empty())
	{
		return s;
	}
	int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),NULL,0,NULL,NULL);
	if(n<=0)
	{
		return s;
	}
	s.resize(n);
	WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],n,NULL,NULL);
	return s;
}

//去掉首尾空白和成对的引号
static string SioCleanPath(const string& raw)
{
	string s=raw;
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	s=s.substr(a,b-a+1);
	if(s.size()>=2)
	{
		char f=s[0];
		char l=s[s.size()-1];
		if((f=='"'&&l=='"')||(f=='\''&&l=='\''))
		{
			s=s.substr(1,s.size()-2);
			a=s.find_first_not_of(" \t");
			if(a==string::npos)
			{
				return "";
			}
			b=s.find_last_not_of(" \t");
			s=s.substr(a,b-a+1);
		}
	}
	return s;
}

static string SioDefaultPath()
{
	return GetExecutableDirWithDoubleSlash()+"out\\sfw-settings.ini";
}

//导入时检查取值是否认识
static bool SioValidValue(const string& key,const string& val)
{
	if(key=="language")
	{
		return val=="zh_cn"||val=="en";
	}
	if(key=="is_vkb"||key=="fast_start")
	{
		return val=="0"||val=="1";
	}
	if(key=="start_way")
	{
		return val=="cmd"||val=="powershell"||val=="powershell_admin";
	}
	if(key=="after_close")
	{
		return val=="normal"||val=="smallest"||val=="under";
	}
	return false;
}

static void SioWaitKey()
{
	cout<<'\n'<<Z("按任意键返回","Press any key to return")<<'\n';
	PressTest();
}

//=================== 导出 ===================

static void SioExport()
{
	clearScreen();
	cout<<Z("导出设置","Export settings")<<'\n';
	cout<<"-----------------------------"<<'\n';
	string outDir=GetExecutableDirWithDoubleSlash()+"out";
	CreateDirectoryW(SioToWide(outDir).c_str(),NULL);
	string path=SioDefaultPath();
	wstring wpath=SioToWide(path);

	for(int i=0;i<SIO_KEY_COUNT;i++)
	{
		string val=GetSetting("general",SIO_KEYS[i],SIO_DEFAULTS[i]);
		wstring wkey=SioToWide(SIO_KEYS[i]);
		wstring wval=SioToWide(val);
		WritePrivateProfileStringW(L"general",wkey.c_str(),wval.c_str(),wpath.c_str());
	}
	cout<<'\n'<<Z("已导出通用设置到: ","General settings exported to: ")<<'\n'<<path<<'\n';
	cout<<'\n'<<Z("包含: 语言、屏幕键盘、启动方式、快速启动、关闭窗口行为。","Includes: language, on-screen keyboard, launch mode, fast start, close behaviour.")<<'\n';
	cout<<Z("不含账号、自动登录凭据和更新检查记录。","Accounts, auto sign-in credentials and update check history are not included.")<<'\n';
	SioWaitKey();
}

//=================== 导入 ===================

static void SioImport()
{
	clearScreen();
	cout<<Z("导入设置","Import settings")<<'\n';
	cout<<"-----------------------------"<<'\n';
	string defPath=SioDefaultPath();
	cout<<Z("默认导出文件: ","Default export file: ")<<defPath<<'\n';
	cout<<'\n'<<Z("输入要导入的 ini 文件路径(直接回车用默认路径)","Enter the ini file to import (Enter for the default path)")<<'\n';
	cout<<Z("路径: ","Path: ");
	string raw=PressTest("Free");
	string path=SioCleanPath(raw);
	if(path.empty())
	{
		path=defPath;
	}
	wstring wpath=SioToWide(path);
	DWORD attr=GetFileAttributesW(wpath.c_str());
	if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_DIRECTORY))
	{
		cout<<'\n'<<Z("找不到这个文件: ","File not found: ")<<path<<'\n';
		SioWaitKey();
		return;
	}

	int applied=0;
	int skipped=0;
	vector<string> skippedList;
	for(int i=0;i<SIO_KEY_COUNT;i++)
	{
		wstring wkey=SioToWide(SIO_KEYS[i]);
		wchar_t buf[256];
		buf[0]=0;
		GetPrivateProfileStringW(L"general",wkey.c_str(),L"",buf,256,wpath.c_str());
		string val=SioToUtf8(buf);
		if(val.empty())
		{
			//文件里没有这一项: 跳过, 不算错误
			continue;
		}
		if(!SioValidValue(SIO_KEYS[i],val))
		{
			skipped++;
			skippedList.push_back(string(SIO_KEYS[i])+"="+val);
			continue;
		}
		SetSetting("general",SIO_KEYS[i],val);
		applied++;
	}
	if(applied>0)
	{
		ReadVariable();   //让新设置立刻在内存里生效(语言等)
	}
	cout<<'\n'<<Z("已应用 ","Applied ")<<applied<<Z(" 项设置。"," setting(s).")<<'\n';
	if(skipped>0)
	{
		cout<<Z("跳过 ","Skipped ")<<skipped<<Z(" 项无法识别的值:"," unrecognised value(s):")<<'\n';
		for(size_t i=0;i<skippedList.size();i++)
		{
			cout<<"  "<<skippedList[i]<<'\n';
		}
	}
	if(applied>0)
	{
		cout<<'\n'<<Z("提示: 启动方式等设置需要下次启动才会生效。","Note: launch mode and similar settings take effect on the next start.")<<'\n';
	}
	SioWaitKey();
}

//=================== 界面 ===================

void settingio_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("导出 / 导入设置","Export / import settings")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("只导出通用设置(语言、屏幕键盘、启动方式、快速启动、关闭窗口行为),","Exports general settings only (language, on-screen keyboard, launch mode, fast start, close behaviour);")<<'\n';
		cout<<Z("不包含账号和自动登录凭据。","accounts and auto sign-in credentials are not included.")<<'\n';
		cout<<'\n';
		cout<<Z("1.导出设置","1. Export settings")<<'\n';
		cout<<Z("2.导入设置","2. Import settings")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string c=PressTest("0 1 2");
		if(c=="0")
		{
			clearScreen();
			return;
		}
		if(c=="1")
		{
			SioExport();
		}
		else if(c=="2")
		{
			SioImport();
		}
	}
}
