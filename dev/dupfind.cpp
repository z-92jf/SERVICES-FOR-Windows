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
模块: dupfind - 重复文件查找
职责: 具体实现见 dupfind.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "dupfind.h"
#include "md5.h"
using namespace std;

//一次最多扫描多少个文件。再大内存和等待时间都不划算, 超了就提示结果可能不完整
#define DUP_MAX_FILES 200000

//=================== 字符串 / 路径小工具 ===================

static string DfTrim(const string& s)
{
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	return s.substr(a,b-a+1);
}

//去掉首尾空白和成对的引号(资源管理器拖进来的路径通常带引号)
static string DfCleanPath(const string& raw)
{
	string s=DfTrim(raw);
	if(s.size()>=2)
	{
		char f=s[0];
		char l=s[s.size()-1];
		if((f=='"'&&l=='"')||(f=='\''&&l=='\''))
		{
			s=DfTrim(s.substr(1,s.size()-2));
		}
	}
	return s;
}

static wstring DfToWide(const string& s)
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

static string DfToUtf8(const wstring& w)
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

//按 UTF-8 字符数截断, 避免切出半个汉字
static string DfCut(const string& s,size_t maxChars)
{
	size_t i=0;
	size_t chars=0;
	while(i<s.size()&&chars<maxChars)
	{
		unsigned char c=(unsigned char)s[i];
		size_t len=1;
		if(c>=0x80)
		{
			if((c&0xE0)==0xC0)
			{
				len=2;
			}
			else if((c&0xF0)==0xE0)
			{
				len=3;
			}
			else if((c&0xF8)==0xF0)
			{
				len=4;
			}
		}
		if(i+len>s.size())
		{
			break;
		}
		i+=len;
		chars++;
	}
	if(i<s.size())
	{
		return s.substr(0,i)+"...";
	}
	return s;
}

static string DfBaseName(const string& p)
{
	size_t a=p.find_last_of("\\/");
	if(a==string::npos)
	{
		return p;
	}
	return p.substr(a+1);
}

static string DfSizeStr(unsigned long long bytes)
{
	char buf[64];
	if(bytes<1024)
	{
		sprintf(buf,"%llu B",bytes);
	}
	else if(bytes<1024ULL*1024ULL)
	{
		sprintf(buf,"%.2f KB",(double)bytes/1024.0);
	}
	else if(bytes<1024ULL*1024ULL*1024ULL)
	{
		sprintf(buf,"%.2f MB",(double)bytes/(1024.0*1024.0));
	}
	else
	{
		sprintf(buf,"%.2f GB",(double)bytes/(1024.0*1024.0*1024.0));
	}
	return string(buf);
}

//=================== 扫描 ===================

struct DfFileInfo
{
	string path;                  //UTF-8 完整路径
	unsigned long long size;
};

static bool DfIsDir(const wstring& path)
{
	DWORD a=GetFileAttributesW(path.c_str());
	return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);
}

//递归收集目录里的非空文件; 目录打不开(没权限/已删)就跳过
static void DfScanDir(const wstring& dir,vector<DfFileInfo>& out,size_t maxFiles,bool& truncated)
{
	if(truncated)
	{
		return;
	}
	wstring pattern=dir;
	if(!pattern.empty()&&pattern[pattern.size()-1]!=L'\\')
	{
		pattern+=L'\\';
	}
	pattern+=L"*";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if(truncated)
		{
			break;
		}
		if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
		{
			continue;
		}
		wstring full=dir;
		if(!full.empty()&&full[full.size()-1]!=L'\\')
		{
			full+=L'\\';
		}
		full+=fd.cFileName;
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
			{
				continue;   //junction / 符号链接: 不跟进去, 防止目录循环
			}
			DfScanDir(full,out,maxFiles,truncated);
			continue;
		}
		unsigned long long sz=((unsigned long long)fd.nFileSizeHigh<<32)|(unsigned long long)fd.nFileSizeLow;
		if(sz==0)
		{
			continue;   //空文件全都一样, 不参与比对
		}
		if(out.size()>=maxFiles)
		{
			truncated=true;
			break;
		}
		DfFileInfo info;
		info.path=DfToUtf8(full);
		info.size=sz;
		out.push_back(info);
	}while(FindNextFileW(h,&fd));
	FindClose(h);
}

//组排序: 可回收空间大的在前
static bool DfGroupMoreReclaim(const DupFileGroup& a,const DupFileGroup& b)
{
	unsigned long long ra=a.size*(unsigned long long)(a.files.size()-1);
	unsigned long long rb=b.size*(unsigned long long)(b.files.size()-1);
	if(ra!=rb)
	{
		return ra>rb;
	}
	return a.size>b.size;
}

bool DupFindInDir(const string& dir,vector<DupFileGroup>& groups,
                  size_t& fileCount,size_t& hashCount,bool& truncated)
{
	groups.clear();
	fileCount=0;
	hashCount=0;
	truncated=false;
	if(DfCleanPath(dir).empty())
	{
		return false;
	}
	wstring wdir=DfToWide(DfCleanPath(dir));
	if(wdir.empty()||!DfIsDir(wdir))
	{
		return false;
	}
	//去掉末尾多余的反斜杠(保留盘符后的 C:\ 这种)
	while(wdir.size()>3&&wdir[wdir.size()-1]==L'\\')
	{
		wdir.erase(wdir.size()-1);
	}

	vector<DfFileInfo> files;
	DfScanDir(wdir,files,DUP_MAX_FILES,truncated);
	fileCount=files.size();

	//第一步: 按大小分组, 只有同大小的才值得算 MD5
	map<unsigned long long,vector<size_t>> bySize;
	for(size_t i=0;i<files.size();i++)
	{
		bySize[files[i].size].push_back(i);
	}
	//第二步: 同大小组里算 MD5, 再按 MD5 细分
	for(map<unsigned long long,vector<size_t>>::iterator it=bySize.begin();it!=bySize.end();++it)
	{
		vector<size_t>& idxs=it->second;
		if(idxs.size()<2)
		{
			continue;
		}
		map<string,vector<string>> byHash;
		for(size_t k=0;k<idxs.size();k++)
		{
			bool ok=false;
			string h=Md5File(files[idxs[k]].path,ok);
			hashCount++;
			if(!ok)
			{
				continue;   //打不开(被占用/没权限)就跳过这个文件
			}
			byHash[h].push_back(files[idxs[k]].path);
		}
		for(map<string,vector<string>>::iterator hit=byHash.begin();hit!=byHash.end();++hit)
		{
			if(hit->second.size()<2)
			{
				continue;
			}
			DupFileGroup g;
			g.md5=hit->first;
			g.size=it->first;
			g.files=hit->second;
			sort(g.files.begin(),g.files.end());
			groups.push_back(g);
		}
	}
	sort(groups.begin(),groups.end(),DfGroupMoreReclaim);
	return true;
}

//=================== 界面: 一组里的全部文件 ===================

static void DfShowGroup(const DupFileGroup& g)
{
	size_t page=0;
	const size_t perPage=10;
	size_t pages=(g.files.size()+perPage-1)/perPage;
	while(true)
	{
		clearScreen();
		cout<<Z("重复文件组","Duplicate group")<<'\n';
		cout<<"----------------------------------------"<<'\n';
		cout<<Z("大小: ","Size: ")<<DfSizeStr(g.size)
		    <<Z("    数量: ","    Count: ")<<g.files.size()<<'\n';
		cout<<Z("MD5: ","MD5: ")<<g.md5<<'\n';
		cout<<"----------------------------------------"<<'\n';
		size_t start=page*perPage;
		size_t end=min(start+perPage,g.files.size());
		for(size_t i=start;i<end;i++)
		{
			cout<<g.files[i]<<'\n';
		}
		cout<<'\n';
		cout<<Z("第 ","Page ")<<(page+1)<<Z(" / "," / ")<<pages<<Z(" 页    N:下一页    P:上一页    0:返回",
		                                                    "    N: next    P: previous    0: back")<<'\n';
		string c=PressTest("0 N P");
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if((c=="N"||c=="n")&&page+1<pages)
		{
			page++;
		}
		if((c=="P"||c=="p")&&page>0)
		{
			page--;
		}
	}
}

//=================== 界面: 入口 ===================

void dupfind_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("重复文件查找","Duplicate file finder")<<'\n';
		cout<<"----------------------------------------"<<'\n';
		cout<<Z("说明: 按文件大小 + MD5 找出内容完全相同的文件; 只读不删, 不会改动任何文件。",
		        "Note: finds files with identical content by size + MD5. Read-only, nothing is changed.")<<'\n';
		cout<<Z("输入文件夹路径(可以把文件夹拖进窗口; 直接回车返回): ","Enter a folder path (drag a folder in; Enter to go back): ")<<'\n';
		string raw=PressTest("Free");
		string folder=DfCleanPath(raw);
		if(folder.empty())
		{
			return;
		}

		cout<<'\n'<<Z("正在扫描, 请稍候...","Scanning, please wait...")<<'\n';
		vector<DupFileGroup> groups;
		size_t fileCount=0;
		size_t hashCount=0;
		bool truncated=false;
		if(!DupFindInDir(folder,groups,fileCount,hashCount,truncated))
		{
			cout<<Z("找不到这个文件夹: ","Folder not found: ")<<folder<<'\n';
			cout<<Z("按任意键继续","Press any key to continue")<<'\n';
			PressTest();
			continue;
		}
		if(fileCount==0)
		{
			cout<<Z("这个文件夹里没有可比较的文件(空文件不参与比对)。","No comparable files in this folder (empty files are skipped).")<<'\n';
			cout<<Z("按任意键继续","Press any key to continue")<<'\n';
			PressTest();
			continue;
		}
		if(groups.empty())
		{
			cout<<Z("共扫描 ","Scanned ")<<fileCount<<Z(" 个文件, 没有发现重复文件。"," file(s), no duplicate files found.")<<'\n';
			cout<<Z("按任意键继续","Press any key to continue")<<'\n';
			PressTest();
			continue;
		}

		//统计可回收空间
		unsigned long long reclaim=0;
		for(size_t i=0;i<groups.size();i++)
		{
			reclaim+=groups[i].size*(unsigned long long)(groups[i].files.size()-1);
		}
		//把选中的组内文件页也记下来, 这里只是列表页循环
		size_t page=0;
		const size_t perPage=6;
		size_t pages=(groups.size()+perPage-1)/perPage;
		while(true)
		{
			clearScreen();
			cout<<Z("重复文件查找","Duplicate file finder")<<'\n';
			cout<<"----------------------------------------"<<'\n';
			cout<<Z("扫描 ","Scanned ")<<fileCount<<Z(" 个文件, 发现 "," file(s), found ")<<groups.size()
			    <<Z(" 组重复, 可回收 "," duplicate group(s), reclaimable ")<<DfSizeStr(reclaim)<<'\n';
			if(truncated)
			{
				cout<<Z("注意: 文件数达到上限, 结果可能不完整。","Note: file limit reached; results may be incomplete.")<<'\n';
			}
			cout<<'\n';
			size_t start=page*perPage;
			size_t end=min(start+perPage,groups.size());
			for(size_t i=start;i<end;i++)
			{
				const DupFileGroup& g=groups[i];
				cout<<(i-start+1)<<". "<<DfSizeStr(g.size)<<Z(" x "," x ")<<g.files.size()
				    <<Z(" 个  "," file(s)  ")<<DfCut(DfBaseName(g.files[0]),28)<<'\n';
			}
			cout<<'\n';
			cout<<Z("第 ","Page ")<<(page+1)<<Z(" / "," / ")<<pages
			    <<Z(" 页    N:下一页    P:上一页   0:返回","    N: next    P: previous    0: back")<<'\n';
			cout<<Z("输入编号查看这一组的全部文件","Enter a number to see all files in that group")<<'\n';

			string c=PressTest("0 N P 1 2 3 4 5 6");
			if(c=="0"||c=="Esc")
			{
				break;   //回到路径输入页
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
			if(c.size()==1&&c[0]>='1'&&c[0]<='6')
			{
				size_t idx=start+(size_t)(c[0]-'1');
				if(idx<groups.size())
				{
					DfShowGroup(groups[idx]);
				}
			}
		}
	}
}
