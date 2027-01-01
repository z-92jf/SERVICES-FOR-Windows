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
模块: crashlog - 崩溃日志
职责: 具体实现见 crashlog.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "crashlog.h"

static const char* CrashExcName(DWORD code)
{
	switch(code)
	{
		case EXCEPTION_ACCESS_VIOLATION: return "访问冲突 (Access Violation)";
		case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "数组越界";
		case EXCEPTION_BREAKPOINT: return "断点 (Breakpoint)";
		case EXCEPTION_DATATYPE_MISALIGNMENT: return "数据类型未对齐";
		case EXCEPTION_ILLEGAL_INSTRUCTION: return "非法指令";
		case EXCEPTION_INT_DIVIDE_BY_ZERO: return "整数除零";
		case EXCEPTION_INT_OVERFLOW: return "整数溢出";
		case EXCEPTION_STACK_OVERFLOW: return "栈溢出";
		case 0xC0000409: return "栈缓冲区溢出 / 快速失败";
		case 0xE06D7363: return "C++ 异常未处理";
		default: return "未知异常";
	}
}

//拼 <exe目录>\out\crash.log
static bool CrashLogPath(wchar_t* buf,int cap)
{
	wchar_t exe[MAX_PATH];
	DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
	if(n==0||n>=MAX_PATH)
	{
		return false;
	}
	wchar_t* slash=wcsrchr(exe,L'\\');
	if(slash==NULL)
	{
		return false;
	}
	*(slash+1)=0;
	int need=_snwprintf(buf,cap,L"%sout\\crash.log",exe);
	return need>0&&need<cap;
}

//未处理异常的回调: 只用 Win32 API + 栈上的缓冲区
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep)
{
	SYSTEMTIME st;
	GetLocalTime(&st);
	DWORD code=0;
	void* addr=NULL;
	if(ep!=NULL&&ep->ExceptionRecord!=NULL)
	{
		code=ep->ExceptionRecord->ExceptionCode;
		addr=ep->ExceptionRecord->ExceptionAddress;
	}
	char modName[128]="(未知)";
	unsigned long long offset=0;
	if(addr!=NULL)
	{
		HMODULE hm=NULL;
		if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)addr,&hm)&&hm!=NULL)
		{
			wchar_t full[MAX_PATH];
			if(GetModuleFileNameW(hm,full,MAX_PATH)>0)
			{
				const wchar_t* base=wcsrchr(full,L'\\');
				base=(base!=NULL)?base+1:full;
				if(WideCharToMultiByte(CP_UTF8,0,base,-1,modName,(int)sizeof(modName),NULL,NULL)<=0)
				{
					strcpy(modName,"(未知)");
				}
				offset=(unsigned long long)((char*)addr-(char*)hm);
			}
		}
	}
	char text[1024];
	int len=sprintf(text,
		"SERVICES FOR Windows %s 崩溃报告\n"
		"时间: %04d-%02d-%02d %02d:%02d:%02d\n"
		"异常代码: 0x%08lX (%s)\n"
		"异常地址: 0x%p\n"
		"所属模块: %s + 0x%llX\n",
		APP_VERSION,
		(int)st.wYear,(int)st.wMonth,(int)st.wDay,(int)st.wHour,(int)st.wMinute,(int)st.wSecond,
		(unsigned long)code,CrashExcName(code),
		addr,modName,offset);
	if(len<=0)
	{
		return EXCEPTION_EXECUTE_HANDLER;
	}
	if(len>(int)sizeof(text)-1)
	{
		len=(int)sizeof(text)-1;
	}
	wchar_t path[MAX_PATH+32];
	if(CrashLogPath(path,(int)(sizeof(path)/sizeof(path[0]))))
	{
		//out 目录正常都在(settings.ini 就在里面); 万一被删了这里补建一次, 已存在会失败, 忽略
		wchar_t dir[MAX_PATH+32];
		wcscpy(dir,path);
		wchar_t* slash2=wcsrchr(dir,L'\\');
		if(slash2!=NULL)
		{
			*slash2=0;
			CreateDirectoryW(dir,NULL);
		}
		HANDLE f=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
		if(f!=INVALID_HANDLE_VALUE)
		{
			DWORD written=0;
			WriteFile(f,text,(DWORD)len,&written,NULL);
			CloseHandle(f);
		}
	}
	//有控制台窗口才弹提示: 管道/脚本里没人点, 弹了会卡住
	if(GetConsoleWindow()!=NULL)
	{
		MessageBoxW(NULL,L"SERVICES FOR Windows 遇到错误, 程序即将退出。\n崩溃信息已写入程序目录下的 out\\crash.log。",
		            L"SERVICES FOR Windows",MB_OK|MB_ICONERROR);
	}
	return EXCEPTION_EXECUTE_HANDLER;
}

void InstallCrashHandler()
{
	SetUnhandledExceptionFilter(CrashFilter);
}
