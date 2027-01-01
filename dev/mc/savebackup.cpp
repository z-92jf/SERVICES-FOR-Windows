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
模块: savebackup - 存档备份 / 恢复 (SFWL)
职责: 具体实现见 savebackup.h 的说明
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <zlib.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include "savebackup.h"
#include "mc.h"
#include "mcbase.h"

//=================== 小工具 ===================

static void SbPutU16(string& out,unsigned int v)
{
	out+=(char)(v&0xFF);
	out+=(char)((v>>8)&0xFF);
}

static void SbPutU32(string& out,unsigned long v)
{
	out+=(char)(v&0xFF);
	out+=(char)((v>>8)&0xFF);
	out+=(char)((v>>16)&0xFF);
	out+=(char)((v>>24)&0xFF);
}

static unsigned int SbGetU16(const unsigned char* p)
{
	return (unsigned int)p[0]|((unsigned int)p[1]<<8);
}

static unsigned long SbGetU32(const unsigned char* p)
{
	return (unsigned long)p[0]|((unsigned long)p[1]<<8)|((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);
}

static string SbSizeStr(long long bytes)
{
	char buf[64];
	if(bytes>=1024LL*1024LL*1024LL)
	{
		sprintf(buf,"%.2f GB",(double)bytes/(1024.0*1024.0*1024.0));
	}
	else if(bytes>=1024LL*1024LL)
	{
		sprintf(buf,"%.2f MB",(double)bytes/(1024.0*1024.0));
	}
	else if(bytes>=1024)
	{
		sprintf(buf,"%.1f KB",(double)bytes/1024.0);
	}
	else
	{
		sprintf(buf,"%lld B",bytes);
	}
	return string(buf);
}

static string SbTimeStamp()
{
	SYSTEMTIME st;
	GetLocalTime(&st);
	char buf[32];
	sprintf(buf,"%04d%02d%02d-%02d%02d%02d",
	        (int)st.wYear,(int)st.wMonth,(int)st.wDay,
	        (int)st.wHour,(int)st.wMinute,(int)st.wSecond);
	return string(buf);
}

//版本名里不能当文件名的字符替换成下划线
static string SbSafeName(const string& name)
{
	string out;
	for(size_t i=0;i<name.size();i++)
	{
		char c=name[i];
		if(c=='\\'||c=='/'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')
		{
			out+='_';
		}
		else
		{
			out+=c;
		}
	}
	return out;
}

//=================== 备份: 写 zip ===================

struct SbZipEntry
{
	string zipName;
	unsigned long crc;
	unsigned long long size;
	unsigned long long offset;
};

//递归收集目录下所有文件, rel 用反斜杠分隔
static void SbCollectFiles(const wstring& dir,const wstring& rel,vector<string>& out)
{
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
		if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
		{
			continue;
		}
		wstring wrel=rel;
		if(!wrel.empty())
		{
			wrel+=L'\\';
		}
		wrel+=fd.cFileName;
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
			{
				continue;
			}
			wstring sub=dir;
			if(!sub.empty()&&sub[sub.size()-1]!=L'\\')
			{
				sub+=L'\\';
			}
			sub+=fd.cFileName;
			SbCollectFiles(sub,wrel,out);
		}
		else
		{
			out.push_back(U(wrel));
		}
	}while(FindNextFileW(h,&fd));
	FindClose(h);
}

bool BackupZipDir(const string& srcDir,const string& zipPath,int& fileCount,long long& totalBytes,string& err)
{
	err="";
	fileCount=0;
	totalBytes=0;
	if(!DirExists(srcDir))
	{
		err="存档目录不存在: "+srcDir;
		return false;
	}
	vector<string> rels;
	SbCollectFiles(W(srcDir),L"",rels);
	if(rels.empty())
	{
		err="saves 目录里没有文件";
		return false;
	}
	size_t cut=zipPath.find_last_of("\\/");
	if(cut!=string::npos)
	{
		EnsureDirTree(zipPath.substr(0,cut));
	}
	HANDLE zf=CreateFileW(W(zipPath).c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(zf==INVALID_HANDLE_VALUE)
	{
		err="无法创建备份文件(目录只读或磁盘满)";
		return false;
	}

	SYSTEMTIME st;
	GetLocalTime(&st);
	unsigned int dosTime=(unsigned int)((st.wHour<<11)|(st.wMinute<<5)|(st.wSecond/2));
	unsigned int dosDate=(unsigned int)(((st.wYear-1980)<<9)|(st.wMonth<<5)|st.wDay);

	vector<SbZipEntry> entries;
	unsigned long long offset=0;
	bool fail=false;
	char buf[32768];
	for(size_t i=0;i<rels.size();i++)
	{
		string rel=rels[i];
		HANDLE hf=CreateFileW(W(srcDir+"\\"+rel).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
		if(hf==INVALID_HANDLE_VALUE)
		{
			continue;   //读不了的跳过
		}
		LARGE_INTEGER sz;
		if(!GetFileSizeEx(hf,&sz)||sz.QuadPart<0||sz.QuadPart>0xFFFFFFFFLL)
		{
			CloseHandle(hf);
			continue;   //单个文件超过 4GB 放不进标准 zip(不做 ZIP64)
		}
		unsigned long long size=(unsigned long long)sz.QuadPart;

		//第一遍: 算 CRC32
		unsigned long crc=(unsigned long)crc32(0L,Z_NULL,0);
		DWORD got=0;
		for(;;)
		{
			if(!ReadFile(hf,buf,sizeof(buf),&got,NULL)||got==0)
			{
				break;
			}
			crc=(unsigned long)crc32(crc,(const Bytef*)buf,got);
		}
		SetFilePointer(hf,0,NULL,FILE_BEGIN);

		//zip 里的路径: saves/<相对路径>, 用 / 分隔
		string zipName="saves/"+rel;
		for(size_t k=0;k<zipName.size();k++)
		{
			if(zipName[k]=='\\')
			{
				zipName[k]='/';
			}
		}
		string lh;
		SbPutU32(lh,0x04034B50);
		SbPutU16(lh,20);                 //version needed
		SbPutU16(lh,0x0800);             //flags: 文件名是 UTF-8
		SbPutU16(lh,0);                  //method: 存储(不压缩)
		SbPutU16(lh,dosTime);
		SbPutU16(lh,dosDate);
		SbPutU32(lh,crc);
		SbPutU32(lh,(unsigned long)size);
		SbPutU32(lh,(unsigned long)size);
		SbPutU16(lh,(unsigned int)zipName.size());
		SbPutU16(lh,0);                  //extra len
		lh+=zipName;
		DWORD wr=0;
		if(!WriteFile(zf,lh.data(),(DWORD)lh.size(),&wr,NULL)||wr!=(DWORD)lh.size())
		{
			fail=true;
			CloseHandle(hf);
			break;
		}
		//第二遍: 写文件数据
		unsigned long long written=0;
		for(;;)
		{
			if(!ReadFile(hf,buf,sizeof(buf),&got,NULL)||got==0)
			{
				break;
			}
			if(!WriteFile(zf,buf,got,&wr,NULL)||wr!=got)
			{
				fail=true;
				break;
			}
			written+=got;
		}
		CloseHandle(hf);
		if(fail||written!=size)
		{
			fail=true;
			break;
		}
		SbZipEntry e;
		e.zipName=zipName;
		e.crc=crc;
		e.size=size;
		e.offset=offset;
		entries.push_back(e);
		offset+=(unsigned long long)lh.size()+size;
		fileCount++;
		totalBytes+=(long long)size;
	}

	//central directory + EOCD
	if(!fail)
	{
		unsigned long long cdStart=offset;
		string cd;
		for(size_t i=0;i<entries.size();i++)
		{
			const SbZipEntry& e=entries[i];
			SbPutU32(cd,0x02014B50);
			SbPutU16(cd,20);              //version made by
			SbPutU16(cd,20);              //version needed
			SbPutU16(cd,0x0800);          //flags
			SbPutU16(cd,0);               //method
			SbPutU16(cd,dosTime);
			SbPutU16(cd,dosDate);
			SbPutU32(cd,e.crc);
			SbPutU32(cd,(unsigned long)e.size);
			SbPutU32(cd,(unsigned long)e.size);
			SbPutU16(cd,(unsigned int)e.zipName.size());
			SbPutU16(cd,0);               //extra
			SbPutU16(cd,0);               //comment
			SbPutU16(cd,0);               //disk start
			SbPutU16(cd,0);               //internal attr
			SbPutU32(cd,0);               //external attr
			SbPutU32(cd,(unsigned long)e.offset);
			cd+=e.zipName;
		}
		string eocd;
		SbPutU32(eocd,0x06054B50);
		SbPutU16(eocd,0);
		SbPutU16(eocd,0);
		SbPutU16(eocd,(unsigned int)entries.size());
		SbPutU16(eocd,(unsigned int)entries.size());
		SbPutU32(eocd,(unsigned long)cd.size());
		SbPutU32(eocd,(unsigned long)cdStart);
		SbPutU16(eocd,0);
		DWORD wr2=0;
		if(!WriteFile(zf,cd.data(),(DWORD)cd.size(),&wr2,NULL)||wr2!=(DWORD)cd.size()||
		   !WriteFile(zf,eocd.data(),(DWORD)eocd.size(),&wr2,NULL)||wr2!=(DWORD)eocd.size())
		{
			fail=true;
		}
	}
	CloseHandle(zf);
	if(fail||fileCount==0)
	{
		DeleteFileW(W(zipPath).c_str());
		err="写入备份失败(磁盘可能已满)";
		return false;
	}
	return true;
}

//=================== 恢复: 读 zip ===================

static bool SbInflateRaw(const unsigned char* src,size_t srcLen,string& out)
{
	z_stream zs;
	memset(&zs,0,sizeof(zs));
	if(inflateInit2(&zs,-MAX_WBITS)!=Z_OK)
	{
		return false;
	}
	zs.next_in=(Bytef*)src;
	zs.avail_in=(uInt)srcLen;
	unsigned char buf[16384];
	int ret=Z_OK;
	out.clear();
	while(ret!=Z_STREAM_END)
	{
		zs.next_out=buf;
		zs.avail_out=sizeof(buf);
		ret=inflate(&zs,Z_NO_FLUSH);
		if(ret!=Z_OK&&ret!=Z_STREAM_END)
		{
			inflateEnd(&zs);
			return false;
		}
		out.append((const char*)buf,(sizeof(buf)-zs.avail_out));
		if(ret==Z_OK&&zs.avail_out==sizeof(buf))
		{
			break;
		}
	}
	inflateEnd(&zs);
	return true;
}

//解压时检查相对路径: 不能是绝对路径, 不能含 .. 段/盘符
static bool SbIsSafeRel(string& rel)
{
	if(rel.empty()||rel[0]=='\\'||rel[0]==':')
	{
		return false;
	}
	if(rel.find(':')!=string::npos)
	{
		return false;
	}
	size_t start=0;
	for(;;)
	{
		size_t p=rel.find('\\',start);
		string seg=(p==string::npos)?rel.substr(start):rel.substr(start,p-start);
		if(seg=="..")
		{
			return false;
		}
		if(p==string::npos)
		{
			break;
		}
		start=p+1;
	}
	return true;
}

int RestoreBackupZip(const string& zipPath,const string& savesDir,string& err)
{
	err="";
	HANDLE zf=CreateFileW(W(zipPath).c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
	if(zf==INVALID_HANDLE_VALUE)
	{
		err="打不开备份文件: "+zipPath;
		return -1;
	}
	EnsureDirTree(savesDir);
	int restored=0;
	unsigned char hdr[30];
	for(;;)
	{
		DWORD rd=0;
		if(!ReadFile(zf,hdr,30,&rd,NULL)||rd<30)
		{
			break;
		}
		if(!(hdr[0]==0x50&&hdr[1]==0x4B&&hdr[2]==0x03&&hdr[3]==0x04))
		{
			break;   //到了 central directory
		}
		unsigned int flags=SbGetU16(hdr+6);
		unsigned int method=SbGetU16(hdr+8);
		unsigned long csize=SbGetU32(hdr+18);
		unsigned int nameLen=SbGetU16(hdr+26);
		unsigned int extraLen=SbGetU16(hdr+28);
		if(flags&0x0008)
		{
			break;   //data descriptor 形式的 zip 不支持(本工具写的备份不是这种)
		}
		string name;
		if(nameLen>0)
		{
			name.resize(nameLen);
			if(!ReadFile(zf,&name[0],nameLen,&rd,NULL)||rd!=nameLen)
			{
				break;
			}
		}
		if(extraLen>0)
		{
			LARGE_INTEGER mv;
			mv.QuadPart=(LONGLONG)extraLen;
			SetFilePointerEx(zf,mv,NULL,FILE_CURRENT);
		}
		bool want=(name.size()>6&&name.compare(0,6,"saves/")==0);
		if(!want||(method!=0&&method!=8))
		{
			LARGE_INTEGER mv;
			mv.QuadPart=(LONGLONG)csize;
			SetFilePointerEx(zf,mv,NULL,FILE_CURRENT);
			continue;
		}
		string data;
		if(csize>0)
		{
			data.resize(csize);
			if(!ReadFile(zf,&data[0],csize,&rd,NULL)||rd!=csize)
			{
				break;
			}
		}
		string out;
		if(method==0)
		{
			out.swap(data);
		}
		else
		{
			if(!SbInflateRaw((const unsigned char*)data.data(),data.size(),out))
			{
				continue;
			}
		}
		string rel=name.substr(6);
		for(size_t k=0;k<rel.size();k++)
		{
			if(rel[k]=='/')
			{
				rel[k]='\\';
			}
		}
		if(!SbIsSafeRel(rel))
		{
			continue;
		}
		string full=savesDir+"\\"+rel;
		size_t cut=full.find_last_of('\\');
		if(cut!=string::npos)
		{
			EnsureDirTree(full.substr(0,cut));
		}
		HANDLE of=CreateFileW(W(full).c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
		if(of==INVALID_HANDLE_VALUE)
		{
			continue;
		}
		DWORD wr=0;
		bool ok=(out.empty())||(WriteFile(of,out.data(),(DWORD)out.size(),&wr,NULL)&&wr==(DWORD)out.size());
		CloseHandle(of);
		if(ok)
		{
			restored++;
		}
	}
	CloseHandle(zf);
	if(restored==0)
	{
		err="备份里没有可还原的存档文件";
		return 0;
	}
	return restored;
}

//=================== 界面 ===================

//备份目录: <exe>\out\mc\backups
static string SbBackupDir()
{
	return ExeDir()+"out\\mc\\backups";
}

//列出备份文件(只有文件名), 按名字降序(时间戳命名, 新的在前)
static void SbListBackups(vector<string>& out)
{
	out.clear();
	wstring pattern=W(SbBackupDir())+L"\\*.zip";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			continue;
		}
		out.push_back(U(fd.cFileName));
	}while(FindNextFileW(h,&fd));
	FindClose(h);
	sort(out.begin(),out.end());
	reverse(out.begin(),out.end());
}

//saves 下有多少个存档(一级子目录)
static int SbCountSaves(const string& savesDir)
{
	wstring pattern=W(savesDir)+L"\\*";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return 0;
	}
	int n=0;
	do
	{
		if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
		{
			continue;
		}
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			n++;
		}
	}while(FindNextFileW(h,&fd));
	FindClose(h);
	return n;
}

//恢复页面: 列出备份并选一个还原
static void SbRestorePage(const McVersion& v)
{
	string saves=McGameDirFor(v)+"\\saves";
	int page=0;
	const int perPage=9;
	while(true)
	{
		vector<string> backups;
		SbListBackups(backups);
		int total=(int)backups.size();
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
		pane.leftRatio=60;
		for(int i=begin;i<end;i++)
		{
			pane.left.push_back(to_string(i-begin+1)+". "+backups[i]);
		}
		if(total==0)
		{
			pane.left.push_back(Z("(还没有备份, 先做一次备份)","(no backups yet; create one first)"));
		}
		pane.right.push_back(Z("还原到: ","Restore to: ")+saves);
		pane.right.push_back(Z("共 ","Total ")+to_string(total)+Z(" 个备份"," backup(s)"));
		if(pages>1)
		{
			pane.right.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+"  N/P");
		}
		pane.right.push_back("");
		pane.right.push_back(Z("输入编号还原; 0.返回","Number to restore; 0. Back"));
		pane.Draw(Z("还原存档备份","Restore save backup"));

		string keys="0 1 2 3 4 5 6 7 8 9";
		if(pages>1)
		{
			keys+=" N P";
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
		if(c.size()!=1||c[0]<'1'||c[0]>'9')
		{
			continue;
		}
		int idx=begin+(c[0]-'1');
		if(idx<0||idx>=total)
		{
			continue;
		}
		string name=backups[idx];
		clearScreen();
		cout<<Z("即将从备份恢复: ","About to restore from: ")<<name<<'\n';
		cout<<Z("还原到: ","Restore to: ")<<saves<<'\n';
		cout<<Z("同名文件会被覆盖, 不会删除其它存档。","Same-name files will be overwritten; other saves are kept.")<<'\n';
		cout<<Z("确定要继续吗? (Y/N): ","Continue? (Y/N): ");
		string yn=PressTest("Y N");
		if(yn!="Y"&&yn!="y")
		{
			continue;
		}
		clearScreen();
		cout<<Z("正在还原...","Restoring...")<<'\n';
		string err;
		int n=RestoreBackupZip(SbBackupDir()+"\\"+name,saves,err);
		clearScreen();
		if(n>0)
		{
			cout<<Z("还原完成, 共写入 ","Restored ")<<n<<Z(" 个文件。"," file(s).")<<'\n';
		}
		else
		{
			cout<<Z("还原失败: ","Restore failed: ")<<err<<'\n';
		}
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		PressTest("ALL");
	}
}

void savebackup_main(const McVersion& v)
{
	while(true)
	{
		string saves=McGameDirFor(v)+"\\saves";
		vector<string> backups;
		SbListBackups(backups);

		TwoPane pane;
		pane.leftRatio=55;
		pane.left.push_back(Z("目标版本: ","Target: ")+v.name);
		pane.left.push_back(Z("saves 目录: ","saves folder: ")+saves);
		pane.left.push_back(Z("现有存档: ","Saves: ")+to_string(SbCountSaves(saves))+Z(" 个",""));
		pane.left.push_back(Z("备份目录: ","Backups folder: ")+SbBackupDir());
		pane.left.push_back(Z("备份数量: ","Backups: ")+to_string(backups.size())+Z(" 个",""));
		pane.right.push_back(Z("1.备份当前存档 (打包成 zip)","1. Back up saves (zip)"));
		pane.right.push_back(Z("2.从备份还原 (覆盖同名文件)","2. Restore from a backup"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("存档备份 / 恢复","Save backup / restore"));

		string c=PressTest("0 1 2");
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="1")
		{
			clearScreen();
			cout<<Z("正在备份存档, 请稍候...","Backing up saves, please wait...")<<'\n';
			string zipPath=SbBackupDir()+"\\"+SbSafeName(v.name)+"-saves-"+SbTimeStamp()+".zip";
			int fc=0;
			long long bytes=0;
			string err;
			if(BackupZipDir(saves,zipPath,fc,bytes,err))
			{
				clearScreen();
				cout<<Z("备份成功: ","Backup created: ")<<zipPath<<'\n';
				cout<<Z("文件数: ","Files: ")<<fc<<Z(", 原始大小: ",", size: ")<<SbSizeStr(bytes)<<'\n';
			}
			else
			{
				clearScreen();
				cout<<Z("备份失败: ","Backup failed: ")<<err<<'\n';
			}
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c=="2")
		{
			SbRestorePage(v);
			continue;
		}
	}
}
