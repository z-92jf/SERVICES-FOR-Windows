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
模块: download - 带进度条的 HTTP 下载
职责: 见 download.h
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <wininet.h>
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include "download.h"

//UTF-8 -> UTF-16(中文路径要用 W 版文件 API)
static wstring DlW(const string& s)
{
	if(s.empty())
	{
		return L"";
	}
	int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(n<=0)
	{
		return L"";
	}
	wstring w(n,L'\0');
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
	return w;
}

//逐级建目录(下载目标可能在多层不存在的目录里)
static void DlEnsureDir(const string& dir)
{
	if(dir.empty())
	{
		return;
	}
	string acc;
	for(size_t i=0;i<dir.size();i++)
	{
		acc+=dir[i];
		bool last=(i+1==dir.size());
		if(dir[i]=='\\'||dir[i]=='/'||last)
		{
			if(acc.find(':')!=string::npos||!acc.empty())
			{
				CreateDirectoryW(DlW(acc).c_str(),NULL);
			}
		}
	}
}

//=================== 进度显示 ===================
//下载过程中直接定位重写固定几行, 不整屏刷新(整屏会闪)
void ProgLine(int row,const string& text)
{
	COORD p={(SHORT)0,(SHORT)row};
	SetConsoleCursorPosition(hOut,p);
	//先擦掉这一行再写, 否则旧内容比新内容长时会留尾巴
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	int width=80;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		width=csbi.srWindow.Right-csbi.srWindow.Left+1;
	}
	cout<<PadDisplay(text,width<4?4:width-1);
	cout.flush();
}

string HumanSize(long long bytes)
{
	char buf[64];
	if(bytes>=1024LL*1024LL*1024LL)
	{
		sprintf(buf,"%.2f GB",(double)bytes/(1024.0*1024.0*1024.0));
	}
	else if(bytes>=1024LL*1024LL)
	{
		sprintf(buf,"%.1f MB",(double)bytes/(1024.0*1024.0));
	}
	else if(bytes>=1024)
	{
		sprintf(buf,"%.0f KB",(double)bytes/1024.0);
	}
	else
	{
		sprintf(buf,"%lld B",bytes);
	}
	return buf;
}

//总体进度用全局变量记: 下载是"一个文件一个文件"下的,
//如果每个文件各自算百分比, 屏幕上的数字会在 0~100% 之间反复横跳。
long long g_bytesDone=0;
long long g_bytesTotal=0;
int g_filesDone=0;
int g_filesTotal=0;

void ShowProgress(const string& stage,const string& cur)
{
	static DWORD last=0;
	DWORD now=GetTickCount();
	if(g_bytesDone<g_bytesTotal&&(DWORD)(now-last)<90)
	{
		return;
	}
	last=now;

	ProgLine(1,stage);

	int percent=0;
	if(g_bytesTotal>0)
	{
		percent=(int)(g_bytesDone*100/g_bytesTotal);
		if(percent>100)
		{
			percent=100;
		}
	}
	char buf[192];
	//显示"正在下第几个", 而不是"已完成几个": 一个大文件下面几分钟, 后者会一直停在 0
	int showNo=g_filesDone+1;
	if(showNo>g_filesTotal)
	{
		showNo=g_filesTotal;
	}
	sprintf(buf,"%d%%   %s / %s   文件 %d/%d",
	        percent,HumanSize(g_bytesDone).c_str(),HumanSize(g_bytesTotal).c_str(),
	        showNo,g_filesTotal);
	string bar="[";
	int fill=percent*40/100;
	for(int i=0;i<40;i++)
	{
		bar+=(i<fill)?'#':'-';
	}
	bar+="]";
	ProgLine(2,string(buf)+"   "+bar);

	string show=cur;
	if(show.size()>58)
	{
		show="..."+show.substr(show.size()-55);
	}
	ProgLine(3,"当前: "+show);
}

//=================== HTTP ===================
bool HttpOpen(const string& url,HINTERNET& session,HINTERNET& handle,string& err,
              const string& extraHeaders)
{
	//UA 用浏览器式的: Adoptium 那边对不像浏览器的客户端会直接卡在 TLS 握手
	session=InternetOpenA("Mozilla/5.0 (Windows NT 10.0; Win64; x64) SFW",INTERNET_OPEN_TYPE_PRECONFIG,NULL,NULL,0);
	if(session==NULL)
	{
		err="无法初始化网络(WinINet)";
		return false;
	}
	DWORD to=20000;
	InternetSetOptionA(session,INTERNET_OPTION_CONNECT_TIMEOUT,&to,sizeof(to));
	InternetSetOptionA(session,INTERNET_OPTION_RECEIVE_TIMEOUT,&to,sizeof(to));
	handle=InternetOpenUrlA(session,url.c_str(),
	                        extraHeaders.empty()?NULL:(LPCSTR)extraHeaders.c_str(),
	                        (DWORD)extraHeaders.size(),
	                        INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE,0);
	if(handle==NULL)
	{
		char tmp[160];
		sprintf(tmp,"打不开地址(错误 %lu): ",GetLastError());
		err=tmp;
		err+=url;
		InternetCloseHandle(session);
		session=NULL;
		return false;
	}
	return true;
}

bool HttpGetText(const string& url,string& out,string& err)
{
	out="";
	HINTERNET s=NULL,h=NULL;
	if(!HttpOpen(url,s,h,err))
	{
		return false;
	}
	char buf[8192];
	DWORD read=0;
	while(InternetReadFile(h,buf,sizeof(buf),&read)&&read>0)
	{
		out.append(buf,read);
	}
	InternetCloseHandle(h);
	InternetCloseHandle(s);
	if(out.empty())
	{
		err="服务器返回了空内容: "+url;
		return false;
	}
	return true;
}

//下载到文件; expectSize>0 时用来算进度(不知道总长就传 0)
//失败会在函数内部自动重试(最多 3 次); 重试时用 Range 从已下载的位置续传
#define DL_MAX_ATTEMPTS 3
bool HttpDownload(const string& url,const string& path,long long expectSize,
                  const string& stage,string& err)
{
	err="";
	//写文件: 路径目录可能还不存在, 先建
	size_t cut=path.find_last_of("\\/");
	if(cut!=string::npos)
	{
		DlEnsureDir(path.substr(0,cut));
	}
	wstring wpath=DlW(path);
	long long gBefore=g_bytesDone;   //进入本函数前已计入的字节(批量下载的前面文件)

	for(int attempt=1;attempt<=DL_MAX_ATTEMPTS;attempt++)
	{
		//只有重试时才续传: 第一次进来不管有没有同名文件都从头写, 免得把别的文件接在后面
		unsigned long long have=0;
		if(attempt>1)
		{
			WIN32_FILE_ATTRIBUTE_DATA fad;
			if(GetFileAttributesExW(wpath.c_str(),GetFileExInfoStandard,&fad)&&
			   !(fad.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))
			{
				have=((unsigned long long)fad.nFileSizeHigh<<32)|(unsigned long long)fad.nFileSizeLow;
			}
		}
		string rangeHdr;
		if(have>0)
		{
			rangeHdr="Range: bytes="+to_string((long long)have)+"-\r\n";
		}

		HINTERNET s=NULL,h=NULL;
		string openErr;
		if(!HttpOpen(url,s,h,openErr,rangeHdr))
		{
			err=openErr;
			if(attempt<DL_MAX_ATTEMPTS)
			{
				Sleep(600);
			}
			continue;
		}

		//状态码: 200=完整内容, 206=只给了 Range 的一段(续传), 416=Range 超出文件末尾(已下完)
		DWORD status=0;
		DWORD stLen=sizeof(status);
		if(!HttpQueryInfoA(h,HTTP_QUERY_STATUS_CODE|HTTP_QUERY_FLAG_NUMBER,&status,&stLen,NULL))
		{
			status=0;
		}
		if(have>0&&status==416)
		{
			InternetCloseHandle(h);
			InternetCloseHandle(s);
			g_bytesDone=gBefore+(long long)have;
			err="";
			return true;
		}
		if(status!=0&&(status<200||status>=300))
		{
			InternetCloseHandle(h);
			InternetCloseHandle(s);
			err="服务器返回错误(HTTP "+to_string((long)status)+"): "+url;
			if(status==404||status==403)
			{
				break;   //这类错误重试也没用
			}
			if(attempt<DL_MAX_ATTEMPTS)
			{
				Sleep(600);
			}
			continue;
		}

		//只有 206 才追加; 服务器忽略 Range 回了 200 只能从头重写
		bool resume=(have>0&&status==206);

		//响应头里的长度: 续传时是剩余字节数, 首次就是总长
		long long remain=-1;
		char lenBuf[64];
		DWORD lenSize=sizeof(lenBuf);
		if(HttpQueryInfoA(h,HTTP_QUERY_CONTENT_LENGTH,lenBuf,&lenSize,NULL))
		{
			long long n=_atoi64(lenBuf);
			if(n>0)
			{
				remain=n;
			}
		}
		long long total=-1;
		if(remain>0)
		{
			total=remain+(resume?(long long)have:0);
		}
		//单文件下载(模组/更新包)时调用方没有预先统计总量(g_bytesTotal=0),
		//这里用响应头的长度补上, 否则进度会显示成 "0 B / 0 B"、百分比永远 0%
		if(g_bytesTotal<=0&&total>0)
		{
			g_bytesTotal=total;
		}

		HANDLE f=INVALID_HANDLE_VALUE;
		if(resume)
		{
			f=CreateFileW(wpath.c_str(),GENERIC_WRITE,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
			if(f!=INVALID_HANDLE_VALUE)
			{
				LARGE_INTEGER pos;
				pos.QuadPart=(LONGLONG)have;
				SetFilePointerEx(f,pos,NULL,FILE_BEGIN);
			}
		}
		else
		{
			f=CreateFileW(wpath.c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
			have=0;
		}
		if(f==INVALID_HANDLE_VALUE)
		{
			InternetCloseHandle(h);
			InternetCloseHandle(s);
			err="写不了文件(目录只读或磁盘满): "+path;
			break;
		}

		//进度: 前面的文件 + 本次已续上的部分
		g_bytesDone=gBefore+(long long)have;

		char buf[32768];
		DWORD read=0;
		long long done=0;
		bool ok=true;
		bool diskErr=false;
		for(;;)
		{
			BOOL rr=InternetReadFile(h,buf,sizeof(buf),&read);
			if(!rr)
			{
				ok=false;
				err="网络读取中断";
				break;
			}
			if(read==0)
			{
				break;   //读完
			}
			DWORD wrote=0;
			if(!WriteFile(f,buf,read,&wrote,NULL)||wrote!=read)
			{
				ok=false;
				diskErr=true;
				err="写入失败(磁盘可能已满): "+path;
				break;
			}
			done+=read;
			g_bytesDone+=read;
			ShowProgress(stage,path);
		}
		CloseHandle(f);
		InternetCloseHandle(h);
		InternetCloseHandle(s);

		if(ok)
		{
			if(total>0&&(long long)have+done!=total)
			{
				//服务器提前断开时 InternetReadFile 不报错, 只是提前返回 0; 拿 Content-Length 对一下
				err="连接提前结束, 已下载 "+to_string((long long)have+done)+" / "+to_string(total)+" 字节";
				ok=false;
			}
			else if(done==0&&have==0)
			{
				err="下载到 0 字节: "+url;
				break;
			}
			else
			{
				err="";
				return true;
			}
		}
		if(diskErr)
		{
			break;   //写盘出错重试也没用
		}
		if(attempt<DL_MAX_ATTEMPTS)
		{
			Sleep(600);
		}
	}

	//最终失败: 删掉半截文件, 不留坏文件
	DeleteFileW(wpath.c_str());
	return false;
}

//单个文件下载: 清零进度 -> 清屏 -> 下载 -> 收尾
bool DlDownloadFile(const string& url,const string& path,string& err)
{
	g_bytesDone=0;
	g_bytesTotal=0;
	g_filesDone=0;
	g_filesTotal=1;
	clearScreen();
	bool ok=HttpDownload(url,path,0,Z("下载","Download"),err);
	if(g_bytesTotal<=0)
	{
		g_bytesTotal=g_bytesDone;   //没有 Content-Length 时就按已下载量显示 100%
	}
	g_bytesDone=g_bytesTotal;
	ShowProgress(Z("下载","Download"),"");
	if(ok)
	{
		//取文件名做通知内容
		string name=path;
		size_t cut=name.find_last_of("\\/");
		if(cut!=string::npos)
		{
			name=name.substr(cut+1);
		}
		NotifyTaskDone(Z("下载已完成","Download complete"),name);
	}
	return ok;
}

//=================== 桌面通知 ===================
static wstring NotifyToWide(const string& s)
{
	if(s.empty())
	{
		return L"";
	}
	int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(n<=0)
	{
		return L"";
	}
	wstring w(n,L'\0');
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
	return w;
}

#define SFW_NOTIFY_ICON_ID 0x5F57

static DWORD WINAPI NotifyCleanupThread(LPVOID param)
{
	HWND hwnd=(HWND)param;
	//气泡一般显示 5~8 秒, 留一点余量再把托盘里的临时图标删掉
	Sleep(9000);
	NOTIFYICONDATAW nid;
	ZeroMemory(&nid,sizeof(nid));
	nid.cbSize=sizeof(nid);
	nid.hWnd=hwnd;
	nid.uID=SFW_NOTIFY_ICON_ID;
	Shell_NotifyIconW(NIM_DELETE,&nid);
	return 0;
}

void NotifyTaskDone(const string& title,const string& text)
{
	//用户正在看本程序时, 屏幕上已经有结果了, 不必再弹
	if(IsProgramFocused())
	{
		return;
	}

	HINSTANCE hi=GetModuleHandleW(NULL);
	static bool clsOk=false;
	if(!clsOk)
	{
		WNDCLASSEXW wc;
		ZeroMemory(&wc,sizeof(wc));
		wc.cbSize=sizeof(wc);
		wc.lpfnWndProc=DefWindowProcW;
		wc.hInstance=hi;
		wc.lpszClassName=L"SFW_NotifyHost";
		if(RegisterClassExW(&wc)!=0||GetLastError()==ERROR_CLASS_ALREADY_EXISTS)
		{
			clsOk=true;
		}
	}
	//一个不在屏幕上的宿主窗口, 只为了收托盘图标
	HWND hwnd=CreateWindowExW(0,L"SFW_NotifyHost",L"",0,0,0,0,0,NULL,NULL,hi,NULL);
	if(hwnd==NULL)
	{
		return;
	}

	NOTIFYICONDATAW nid;
	ZeroMemory(&nid,sizeof(nid));
	nid.cbSize=sizeof(nid);
	nid.hWnd=hwnd;
	nid.uID=SFW_NOTIFY_ICON_ID;
	nid.uFlags=NIF_ICON|NIF_TIP|NIF_INFO;
	nid.hIcon=LoadIconW(NULL,MAKEINTRESOURCEW(32512));
	wstring wt=NotifyToWide(title);
	wstring wx=NotifyToWide(text);
	lstrcpynW(nid.szTip,L"SERVICES FOR Windows",64);
	lstrcpynW(nid.szInfoTitle,wt.c_str(),64);
	lstrcpynW(nid.szInfo,wx.c_str(),256);
	nid.dwInfoFlags=NIIF_INFO;

	if(Shell_NotifyIconW(NIM_ADD,&nid))
	{
		HANDLE th=CreateThread(NULL,0,NotifyCleanupThread,hwnd,0,NULL);
		if(th!=NULL)
		{
			CloseHandle(th);
		}
	}
}
