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
职责: 具体实现见 batchrename.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include <regex>
#include "batchrename.h"
using namespace std;

static string BrTrim(const string& s)
{
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	return s.substr(a,b-a+1);
}

//=================== 路径与 UTF-8 小工具 ===================

static wstring BrToWide(const string& s)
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

static string BrToUtf8(const wstring& w)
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

static string BrLower(string s)
{
	for(size_t i=0;i<s.size();i++)
	{
		char c=s[i];
		if(c>='A'&&c<='Z')
		{
			s[i]=(char)(c-'A'+'a');
		}
	}
	return s;
}

//去掉首尾空白和成对的引号
static string BrCleanPath(const string& raw)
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

//按 UTF-8 字符数截断, 避免切出半个汉字
static string BrCut(const string& s,size_t maxChars)
{
	size_t chars=0;
	size_t i=0;
	while(i<s.size()&&chars<maxChars)
	{
		unsigned char c=(unsigned char)s[i];
		size_t len=1;
		if(c>=0xF0)
		{
			len=4;
		}
		else if(c>=0xE0)
		{
			len=3;
		}
		else if(c>=0xC0)
		{
			len=2;
		}
		if(i+len>s.size())
		{
			break;
		}
		i+=len;
		chars++;
	}
	string r=s.substr(0,i);
	if(i<s.size())
	{
		r+="...";
	}
	return r;
}

static bool BrIsDir(const string& path)
{
	if(path.empty())
	{
		return false;
	}
	DWORD a=GetFileAttributesW(BrToWide(path).c_str());
	return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);
}

static bool BrExists(const string& path)
{
	return GetFileAttributesW(BrToWide(path).c_str())!=INVALID_FILE_ATTRIBUTES;
}

//列出文件夹下一层的文件名(不含路径), 已按名称排序
static vector<string> BrListFiles(const string& folder)
{
	vector<string> out;
	wstring pattern=BrToWide(folder)+L"\\*";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return out;
	}
	do
	{
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			continue;
		}
		out.push_back(BrToUtf8(fd.cFileName));
	} while(FindNextFileW(h,&fd));
	FindClose(h);
	sort(out.begin(),out.end());
	return out;
}

//拆出主文件名和扩展名(扩展名带点)。".xxx" 这种开头点的按无扩展名处理
static void BrSplitExt(const string& name,string& stem,string& ext)
{
	size_t dot=name.find_last_of('.');
	if(dot==string::npos||dot==0||dot==name.size()-1)
	{
		stem=name;
		ext="";
		return;
	}
	stem=name.substr(0,dot);
	ext=name.substr(dot);
}

//解析非负整数; 全部是数字才返回 true
static bool BrParseInt(const string& s,int& v)
{
	if(s.empty()||s.size()>9)
	{
		return false;
	}
	for(size_t i=0;i<s.size();i++)
	{
		if(s[i]<'0'||s[i]>'9')
		{
			return false;
		}
	}
	v=atoi(s.c_str());
	return true;
}

//字面量替换全部
static string BrReplaceAll(string s,const string& from,const string& to)
{
	if(from.empty())
	{
		return s;
	}
	size_t pos=0;
	while(true)
	{
		pos=s.find(from,pos);
		if(pos==string::npos)
		{
			break;
		}
		s.replace(pos,from.size(),to);
		pos+=to.size();
	}
	return s;
}

static string BrAsk(const char* zh,const char* en)
{
	cout<<Z(zh,en)<<Z(": ",": ");
	return PressTest("Free");
}

static void BrWaitKey()
{
	cout<<'\n'<<Z("按任意键继续","Press any key to continue")<<'\n';
	PressTest();
}

//=================== 界面 ===================

void batchrename_main()
{
	clearScreen();
	cout<<Z("批量重命名","Batch rename")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<'\n';
	cout<<Z("输入文件夹路径(可以直接把文件夹拖进窗口; 直接回车返回)",
	        "Enter the folder path (drag a folder here; Enter to go back)")<<'\n';
	cout<<'\n';
	string folder=BrCleanPath(BrAsk("文件夹路径","Folder path"));
	if(folder.empty())
	{
		clearScreen();
		return;
	}
	for(size_t i=0;i<folder.size();i++)
	{
		if(folder[i]=='/')
		{
			folder[i]='\\';
		}
	}
	//去掉末尾的分隔符, 但保留 "D:\" 这种盘符根
	while(folder.size()>1&&folder[folder.size()-1]=='\\')
	{
		if(folder.size()==3&&folder[1]==':')
		{
			break;
		}
		folder.erase(folder.size()-1);
	}
	if(!BrIsDir(folder))
	{
		clearScreen();
		cout<<Z("找不到这个文件夹: ","Folder not found: ")<<folder<<'\n';
		BrWaitKey();
		return;
	}

	vector<string> files=BrListFiles(folder);
	if(files.empty())
	{
		clearScreen();
		cout<<Z("这个文件夹里没有文件。","There are no files in this folder.")<<'\n';
		BrWaitKey();
		return;
	}

	while(true)
	{
		clearScreen();
		cout<<Z("批量重命名","Batch rename")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("文件夹: ","Folder: ")<<folder<<'\n';
		cout<<Z("文件数: ","Files: ")<<files.size()<<'\n';
		cout<<'\n';
		cout<<Z("1.查找替换（只改主文件名）","1. Find and replace (base name only)")<<'\n';
		cout<<Z("2.正则替换（支持 $1 等分组引用）","2. Regex replace ($1 etc. supported)")<<'\n';
		cout<<Z("3.按序号重命名（前缀 + 编号）","3. Numbered rename (prefix + number)")<<'\n';
		cout<<Z("4.更改扩展名","4. Change extension")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<Z("说明: 只处理此文件夹的第一层文件, 不改子文件夹; 扩展名默认保留。",
		        "Note: files directly under this folder only; subfolders are left alone.")<<'\n';
		ccb();
		string mode=PressTest("0 1 2 3 4");
		if(mode=="0")
		{
			clearScreen();
			return;
		}

		//--------------- 收集参数 ---------------
		string findStr,replStr,prefix,newExt;
		int startNo=1;
		int width=3;
		bool paramsOk=true;

		if(mode=="1")
		{
			clearScreen();
			cout<<Z("查找替换","Find and replace")<<'\n';
			cout<<"-----------------------------"<<'\n';
			findStr=BrAsk("要查找的文字(不能为空)","Find text (must not be empty)");
			if(findStr.empty())
			{
				paramsOk=false;
			}
			else
			{
				cout<<'\n'<<Z("替换为(留空 = 删除找到的文字)","Replace with (empty = delete)")<<Z(": ",": ");
				replStr=PressTest("Free");
			}
		}
		else if(mode=="2")
		{
			clearScreen();
			cout<<Z("正则替换","Regex replace")<<'\n';
			cout<<"-----------------------------"<<'\n';
			string pattern=BrAsk("正则表达式(不能为空)","Pattern (must not be empty)");
			if(pattern.empty())
			{
				paramsOk=false;
			}
			else
			{
				try
				{
					//先编译一遍, 写错了马上告诉用户
					regex test(pattern);
					(void)test;
					cout<<'\n'<<Z("替换为(可用 $1 $2 引用分组; 留空 = 删除匹配部分)","Replace with ($1 $2 backrefs; empty = delete)")<<Z(": ",": ");
					replStr=PressTest("Free");
				}
				catch(const regex_error&)
				{
					cout<<'\n'<<Z("正则表达式写错了, 请检查括号和量词。","Invalid regular expression; check brackets and quantifiers.")<<'\n';
					BrWaitKey();
					paramsOk=false;
				}
			}
			//把表达式存回 findStr 供后面统一使用
			findStr=pattern;
		}
		else if(mode=="3")
		{
			clearScreen();
			cout<<Z("按序号重命名","Numbered rename")<<'\n';
			cout<<"-----------------------------"<<'\n';
			prefix=BrAsk("前缀(可以留空)","Prefix (optional)");
			cout<<'\n'<<Z("起始编号(直接回车 = 1)","Start number (Enter = 1)")<<Z(": ",": ");
			string sStart=BrTrim(PressTest("Free"));
			if(sStart.empty())
			{
				startNo=1;
			}
			else if(!BrParseInt(sStart,startNo)||startNo>999999)
			{
				cout<<'\n'<<Z("起始编号要是 0~999999 的整数。","Start number must be an integer 0-999999.")<<'\n';
				BrWaitKey();
				paramsOk=false;
			}
			cout<<'\n'<<Z("位数(1~8, 直接回车 = 3)","Digits (1-8, Enter = 3)")<<Z(": ",": ");
			string sWidth=BrTrim(PressTest("Free"));
			if(!sWidth.empty())
			{
				if(!BrParseInt(sWidth,width)||width<1||width>8)
				{
					cout<<'\n'<<Z("位数要在 1~8 之间。","Digits must be between 1 and 8.")<<'\n';
					BrWaitKey();
					paramsOk=false;
				}
			}
		}
		else
		{
			clearScreen();
			cout<<Z("更改扩展名","Change extension")<<'\n';
			cout<<"-----------------------------"<<'\n';
			newExt=BrTrim(BrAsk("新扩展名(如 bak 或 .bak; 留空 = 去掉扩展名)","New extension (e.g. bak or .bak; empty = remove)"));
			if(!newExt.empty()&&newExt[0]!='.')
			{
				newExt="."+newExt;
			}
			//扩展名里不允许出现路径分隔符
			if(newExt.find('\\')!=string::npos||newExt.find('/')!=string::npos||newExt.find(':')!=string::npos)
			{
				cout<<'\n'<<Z("扩展名里不能包含路径分隔符。","The extension cannot contain path separators.")<<'\n';
				BrWaitKey();
				paramsOk=false;
			}
		}

		if(!paramsOk)
		{
			continue;
		}

		//--------------- 算新名字 ---------------
		regex re;
		bool useRegex=(mode=="2");
		if(useRegex)
		{
			try
			{
				re=regex(findStr);
			}
			catch(const regex_error&)
			{
				cout<<'\n'<<Z("正则表达式写错了。","Invalid regular expression.")<<'\n';
				BrWaitKey();
				continue;
			}
		}

		vector<pair<string,string> > plans;
		string buildErr;
		for(size_t i=0;i<files.size();i++)
		{
			string stem,ext;
			BrSplitExt(files[i],stem,ext);
			string newStem=stem;
			string newExtPart=ext;
			if(mode=="1")
			{
				newStem=BrReplaceAll(stem,findStr,replStr);
			}
			else if(mode=="2")
			{
				try
				{
					newStem=regex_replace(stem,re,replStr);
				}
				catch(const regex_error&)
				{
					buildErr=Z("正则替换格式不对(检查替换串里的 $)。","Invalid regex replacement (check $ usage).");
					break;
				}
			}
			else if(mode=="3")
			{
				string num=to_string(startNo+(int)i);
				while((int)num.size()<width)
				{
					num="0"+num;
				}
				newStem=prefix+num;
			}
			else
			{
				newExtPart=newExt;
			}
			string newName=newStem+newExtPart;
			if(newName.empty())
			{
				buildErr=Z("规则把某个文件名变成了空名字, 已取消。","The rule produced an empty name; cancelled.");
				break;
			}
			if(newName!=files[i])
			{
				plans.push_back(make_pair(files[i],newName));
			}
		}
		if(!buildErr.empty())
		{
			clearScreen();
			cout<<Z("无法执行: ","Cannot run: ")<<buildErr<<'\n';
			BrWaitKey();
			continue;
		}
		if(plans.empty())
		{
			clearScreen();
			cout<<Z("按当前规则, 没有任何文件会改名。","No file would be renamed by this rule.")<<'\n';
			BrWaitKey();
			continue;
		}

		//--------------- 冲突检查 ---------------
		//(1) 批内不能有两个源文件改成同一个名字(Windows 不区分大小写)
		//(2) 目标文件不能在文件夹里已经存在(大小写互换的情况除外)
		string conflict;
		set<string> seenTargets;
		for(size_t i=0;i<plans.size()&&conflict.empty();i++)
		{
			const string& oldName=plans[i].first;
			const string& newName=plans[i].second;
			string lowNew=BrLower(newName);
			if(seenTargets.count(lowNew))
			{
				conflict=Z("有新文件名重复: ","Duplicate new name: ")+newName;
				break;
			}
			seenTargets.insert(lowNew);
			if(BrExists(folder+"\\"+newName)&&lowNew!=BrLower(oldName))
			{
				conflict=Z("目标文件已存在: ","Target already exists: ")+newName;
				break;
			}
		}
		if(!conflict.empty())
		{
			clearScreen();
			cout<<Z("不能执行: ","Cannot run: ")<<conflict<<'\n';
			cout<<Z("为避免覆盖或冲突, 请调整规则后再试。","Adjust the rule to avoid the conflict.")<<'\n';
			BrWaitKey();
			continue;
		}

		//--------------- 预览 ---------------
		clearScreen();
		cout<<Z("预览(确认后才会改名)","Preview (nothing is renamed yet)")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("共 ","Total ")<<plans.size()<<Z(" 个文件会改名:"," file(s) will be renamed:")<<'\n';
		cout<<'\n';
		size_t shown=plans.size()>15?15:plans.size();
		for(size_t i=0;i<shown;i++)
		{
			cout<<BrCut(plans[i].first,40)<<"  ->  "<<BrCut(plans[i].second,40)<<'\n';
		}
		if(plans.size()>shown)
		{
			cout<<Z("... 其余 ","... and ")<<(plans.size()-shown)<<Z(" 个未显示"," more not shown")<<'\n';
		}
		cout<<'\n';
		cout<<Z("1.执行改名        0.取消","1. Rename now        0. Cancel")<<'\n';
		string go=PressTest("0 1");
		if(go!="1")
		{
			continue;
		}

		//--------------- 执行 ---------------
		int okCount=0;
		int failCount=0;
		vector<string> failed;
		for(size_t i=0;i<plans.size();i++)
		{
			wstring src=BrToWide(folder+"\\"+plans[i].first);
			wstring dst=BrToWide(folder+"\\"+plans[i].second);
			if(MoveFileW(src.c_str(),dst.c_str()))
			{
				okCount++;
			}
			else
			{
				failCount++;
				if(failed.size()<5)
				{
					failed.push_back(plans[i].first);
				}
			}
		}
		clearScreen();
		cout<<Z("改名完成: 成功 ","Done: succeeded ")<<okCount<<Z(" 个, 失败 "," , failed ")<<failCount<<Z(" 个","")<<'\n';
		if(failCount>0)
		{
			cout<<'\n'<<Z("失败的文件(可能被其它程序占用):","Failed files (may be in use):")<<'\n';
			for(size_t i=0;i<failed.size();i++)
			{
				cout<<"  "<<failed[i]<<'\n';
			}
		}
		BrWaitKey();
		files=BrListFiles(folder);
	}
}
