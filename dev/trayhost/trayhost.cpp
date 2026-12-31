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
模块: trayhost - 托盘宿主(独立小程序)
职责: 主程序点窗口右上角 X 之后, 由它善后
说明: 控制台窗口的关闭按钮属于 conhost 进程, 主程序拦不住(实测 SetConsoleCtrlHandler
      返回 TRUE 无效, 跨进程 SetWindowLongPtr 被拒绝)。所以主程序只能在收到关闭事件时
      先把本程序拉起来, 再由本程序负责"重新打开"或"留在托盘"。
      本程序必须和 main.exe 放在同一个目录。
用法: trayhost.exe smallest   -> 立刻以最小化方式重新打开主程序, 然后自己退出
      trayhost.exe under      -> 留在系统托盘, 双击图标重新打开主程序
*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>

using namespace std;

#define WM_TRAYMSG (WM_USER+1)
#define ID_TRAY    1001

#define MENU_SHOW  1
#define MENU_QUIT  2

static NOTIFYICONDATAW gNid;
static bool gTrayAdded=false;

//取本程序所在目录(不带结尾反斜杠)
static wstring ExeDir()
{
	wchar_t self[MAX_PATH*2];
	if(GetModuleFileNameW(NULL,self,MAX_PATH*2)==0)
	{
		return L".";
	}
	wstring dir=self;
	size_t p=dir.find_last_of(L'\\');
	if(p!=wstring::npos)
	{
		dir=dir.substr(0,p);
	}
	return dir;
}

//拉起主程序
//show: SW_SHOWNORMAL 正常窗口 / SW_SHOWMINNOACTIVE 最小化(不抢焦点)
//说明: 设 SFW_NO_SHELL=1, 让主程序不要自己再切去 PowerShell 窗口 ——
//      否则窗口会先最小化再被新窗口顶出来, 看起来像没最小化。
static bool LaunchMain(int show)
{
	wstring dir=ExeDir();
	wstring exe=dir+L"\\main.exe";
	if(GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES)
	{
		MessageBoxW(NULL,L"找不到 main.exe。\n请把 trayhost.exe 和 main.exe 放在同一个目录。",
		            L"Win工具箱",MB_OK|MB_ICONERROR);
		return false;
	}

	SetEnvironmentVariableW(L"SFW_NO_SHELL",L"1");

	STARTUPINFOW si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si,sizeof(si));
	si.cb=sizeof(si);
	si.dwFlags=STARTF_USESHOWWINDOW;
	si.wShowWindow=(WORD)show;
	ZeroMemory(&pi,sizeof(pi));

	//带 --no-splash: 从托盘拉起的窗口不再放启动画面(检查照做)
	wstring cmd=L"\""+exe+L"\" --no-splash";
	BOOL ok=CreateProcessW(exe.c_str(),(LPWSTR)cmd.c_str(),NULL,NULL,FALSE,
	                       CREATE_NEW_CONSOLE,NULL,dir.c_str(),&si,&pi);
	if(!ok)
	{
		MessageBoxW(NULL,L"启动主程序失败。",L"Win工具箱",MB_OK|MB_ICONERROR);
		return false;
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return true;
}

static void AddTray(HWND hwnd)
{
	if(gTrayAdded)
	{
		return;
	}
	ZeroMemory(&gNid,sizeof(gNid));
	gNid.cbSize=sizeof(gNid);
	gNid.hWnd=hwnd;
	gNid.uID=ID_TRAY;
	gNid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
	gNid.uCallbackMessage=WM_TRAYMSG;
	//图标资源 ID=1(见 trayhost.rc, 内容就是 LOGO.ico); 缺资源时退回系统默认图标
	gNid.hIcon=LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1));
	if(gNid.hIcon==NULL)
	{
		gNid.hIcon=LoadIconW(NULL,MAKEINTRESOURCEW(32512));
	}
	//托盘提示宽度有限, 超长会被截断
	lstrcpynW(gNid.szTip,L"Win工具箱 - 双击打开",64);
	if(Shell_NotifyIconW(NIM_ADD,&gNid))
	{
		gTrayAdded=true;
	}
}

static void RemoveTray()
{
	if(!gTrayAdded)
	{
		return;
	}
	Shell_NotifyIconW(NIM_DELETE,&gNid);
	gTrayAdded=false;
}

static void ShowMenu(HWND hwnd)
{
	POINT pt;
	GetCursorPos(&pt);
	HMENU menu=CreatePopupMenu();
	if(menu==NULL)
	{
		return;
	}
	AppendMenuW(menu,MF_STRING,MENU_SHOW,L"打开 Win工具箱");
	AppendMenuW(menu,MF_SEPARATOR,0,NULL);
	AppendMenuW(menu,MF_STRING,MENU_QUIT,L"退出托盘");
	//不先 SetForegroundWindow 的话, 点别处菜单不会消失
	SetForegroundWindow(hwnd);
	int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,NULL);
	DestroyMenu(menu);

	if(cmd==MENU_SHOW)
	{
		RemoveTray();
		LaunchMain(SW_SHOWNORMAL);
		PostMessageW(hwnd,WM_CLOSE,0,0);
	}
	else if(cmd==MENU_QUIT)
	{
		RemoveTray();
		PostMessageW(hwnd,WM_CLOSE,0,0);
	}
}

static LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
	if(msg==WM_TRAYMSG)
	{
		if(LOWORD(lParam)==WM_LBUTTONDBLCLK)
		{
			RemoveTray();
			LaunchMain(SW_SHOWNORMAL);
			PostMessageW(hwnd,WM_CLOSE,0,0);
		}
		else if(LOWORD(lParam)==WM_RBUTTONUP)
		{
			ShowMenu(hwnd);
		}
		return 0;
	}
	if(msg==WM_CLOSE)
	{
		DestroyWindow(hwnd);
		return 0;
	}
	if(msg==WM_DESTROY)
	{
		RemoveTray();
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(hwnd,msg,wParam,lParam);
}

int WINAPI WinMain(HINSTANCE hInst,HINSTANCE hPrev,LPSTR cmdLine,int nShow)
{
	//只留一个托盘: 已经有实例在跑就直接退出, 免得托盘里堆出一排图标
	HANDLE once=CreateMutexW(NULL,TRUE,L"SFW_TrayHost_SingleInstance");
	if(once!=NULL&&GetLastError()==ERROR_ALREADY_EXISTS)
	{
		return 0;
	}

	string mode=(cmdLine!=NULL)?cmdLine:"under";

	//smallest: 只负责"用最小化的窗口重新打开", 不需要常驻托盘
	if(mode=="smallest")
	{
		LaunchMain(SW_SHOWMINNOACTIVE);
		return 0;
	}

	WNDCLASSEXW wc;
	ZeroMemory(&wc,sizeof(wc));
	wc.cbSize=sizeof(wc);
	wc.lpfnWndProc=WndProc;
	wc.hInstance=hInst;
	wc.lpszClassName=L"SFW_TrayHost";
	if(!RegisterClassExW(&wc))
	{
		return 1;
	}

	//一个不可见的窗口, 只为收托盘消息(托盘图标必须有宿主窗口)
	HWND hwnd=CreateWindowExW(0,L"SFW_TrayHost",L"SFW_TrayHost",0,0,0,0,0,
	                          HWND_MESSAGE,NULL,hInst,NULL);
	if(hwnd==NULL)
	{
		return 1;
	}

	AddTray(hwnd);

	MSG msg;
	while(GetMessageW(&msg,NULL,0,0)>0)
	{
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	//托盘图标不加 NIM_DELETE 的话, 鼠标扫过去才会消失 —— 一定要清
	RemoveTray();
	(void)hPrev;
	(void)nShow;
	return 0;
}
