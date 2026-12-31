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
模块: common - 公共基础
职责: 全局变量 + 通用输入/系统辅助函数
说明: 本文件只放"声明"(函数头加 ; ), 具体实现见 common.cpp
注意事项: 
1.文件路径不要包含空格xxx
1.创建文件路径是,使用这个公式
"\""+Get.....()+"(剩下的)文件地址"+"\"" ;
 */
#pragma once
#include<bits/stdc++.h>
#include<Windows.h>
#include <conio.h>
using namespace std;

//=================== 全局变量储存区 - 不需要依靠其他函数 ===================
const int N=1e5+10;
extern int cintmp;
extern string now_user;
extern string now_passhash;    //当前用户密码的存储串("盐$哈希"), 不是明文
extern int IsLogFlag;
extern string buf;
extern int acin;
extern int testuserflag;
extern long long Q,GG;
extern string g_lang;          //界面语言: "zh_cn"(中文) / "en"(英文)
extern int g_isVKB;            //是否启用"屏幕键盘(osk.exe)也能输入": 1 开 / 0 关
extern bool g_afterSettingAccount;  //设置里选了"账户管理": 回到主菜单后自动进入

//=================== 全局变量储存区 - 需要依靠其他函数 ===================
extern std::string usersFile;   //账号库: 根目录\system\users.password (用户名<TAB>密码存储串)
extern std::string planeScore;
extern string zhaopingposition;
extern int lastuserflag;
extern string lastusername;
extern string lastpasshash;    //自动登录保存的密码存储串("盐$哈希")
extern string test;
extern HANDLE hOut;

//=================== 版本 ===================
//全程序唯一的版本号, 改版本只改这一处
#define APP_VERSION "1.2.1"

//=================== 通用函数 ===================
long long ReadLong();                          //安全的长整数读入
int ReadInt();                                 //安全的整数读入
string PressTest(const string& validKeys=""); //读取一个按键; validKeys 是"当前页面能按的键"(空格分隔), 供内置屏幕键盘高亮
bool IsProgramFocused();                      //焦点是否在本程序上(不在就别响应按键); 结果缓存 100ms

//=================== 断点恢复(entry_point) ===================
//开启后, 进入每个功能模块时把模块名记下来; 下次启动问用户要不要回到那里
bool   EntryPointEnabled();                   //设置里是否开启了断点恢复
string GetEntryPoint();                       //上次记录的模块名(可能为空)
void   SetEntryPoint(const char* name);       //进入模块时记录; 没开启就不写
void ClearEntryPoint();						//清掉断点记录(回到菜单层时调用)
void InstallConsoleCtrlHandler();		//接管 Ctrl+C / 关闭按钮(见 common.cpp)                     //回到菜单层时清空
int StrWidth(const string& s);                //字符串占几列(中文/全角算 2 列)
string PadDisplay(const string& s,int width); //右侧补空格, 让显示宽度正好等于 width

//=================== 页面边框 ===================
//用法: 先把要显示的行 Add 进来, 最后 Draw(标题) 一次性画出来。
//为什么先收集再画: 控制台只能按顺序往下打, 边打边画右边线的话,
//一旦某行中文个数变化就会错位; 先量出整页宽度, 再算居中的框, 才不会歪。
struct PageFrame
{
	vector<string> lines;          //框内每一行(不含竖线)
	void Add(const string& s) { lines.push_back(s); }
	void Blank()              { lines.push_back(""); }
	void Draw(const string& title);   //清屏 + 居中画框 + 输出内容
};
//双栏框(仿 PCL 的自适应布局): 终端足够宽时左右两栏, 窄了就合并成单栏
struct TwoPane
{
	vector<string> left;
	vector<string> right;
	int leftRatio;   //左栏占内宽百分比
	int minWidth;    //低于这个终端列数就退化成单栏
	TwoPane():leftRatio(45),minWidth(96) {}
	//标题放在外框顶边中间; 左右栏内容各自裁剪到栏宽, 超高截断
	void Draw(const string& title);
};
void ccb();                                    //clearConioBuffer-清空键盘缓冲区
string CinString(string mode, string title="");  //安全输入(mode: password/name/text; title 为空时用默认标题)
string ReadRadixString();                        //读一个"某进制的数字串"(只收 0-9 / A-Z, 小写自动转大写)
string GetExecutableDirWithDoubleSlash();      //获取可执行文件目录(双斜杠)
bool CopyToClipboard(const std::string& text); //复制文本到剪贴板
std::string ReadFromClipboard();               //从剪贴板读文本(UTF-16 转 UTF-8); 没有文本返回空串
//按设置项 [general] start_way 决定用什么窗口跑本程序:
//  "cmd"              = 就用当前控制台窗口, 什么都不做
//  "powershell"       = 用 PowerShell 重新拉起自己(默认)
//  "powershell_admin" = 用管理员身份的 PowerShell 重新拉起自己
//返回 true 表示新进程已经起来了, 调用方应当立刻 return, 避免两个实例抢同一个窗口。
bool ApplyStartWay();
                                               //返回 true = 已经拉起了新进程, 调用方应立即 return
bool IsRunAsAdmin();                           //当前进程是不是以管理员身份在跑
//以管理员身份重启本程序, 并让新进程启动后直接进入 target 指定的模块。
//用途: 某些模块的部分信息必须管理员权限才读得到(例如 SMBIOS 里的主板/BIOS/内存条),
//      用户在这些模块里选择"提权重启"时调用。
//target 会写进 <exe目录>\system\start, 新进程在启动画面之后读它(见 start.cpp)。
//返回 true = 新进程已经起来了, 调用方应立即结束本进程;
//返回 false = 本来就是管理员, 或者用户拒了 UAC / 起不来, 继续用当前进程跑。
bool RelaunchAsAdmin(const string& target);
void ReadVariable();                           //读取存储的变量
void ShowAboutUs();                                  //关于我们(设置->基本信息)
void ShowVersionInfo();                               //版本信息(设置->基本信息)
const char* Z(const char* zh, const char* en, const char* extra=NULL);
                                               //按当前语言取文案(extra 预留给第三语种)

//=================== 配置文件(out\\settings.ini) ===================
//设计说明:
//1. 1.1.3 之前, 主题/语言/自动登录/更新缓存/各种标记散落在 out\variable\ 下的
//   9 个独立小文件里, 读一次要开 9 个 ifstream, 初始化时要一个个删。
//2. 现在统一收进一个 settings.ini, 用 Windows 自带的 INI 读写接口,
//   加一项设置只要多写一行 GetSetting/SetSetting, 不用再新建文件。
//3. 值必须是纯 ASCII(zh_cn / default / 盐$哈希 等), 不要往里塞中文:
//   INI 接口的 A 版是按系统代码页(GBK)解释的, 存中文会乱码。
//4. 账号库 system\users.password 是"一行一个账号"的表格, 不适合 ini, 保持独立文件。
extern string settingsFile;                          //配置文件完整路径: <exe目录>\out\settings.ini
string GetSetting(const char* section, const char* key, const char* def="");
                                                     //读一项; 文件/键不存在时返回 def
void SetSetting(const char* section, const char* key, const string& value);
                                                     //写一项; 目录或文件不存在时会自动建好
void EnsureSettingsFile();                           //确保 out 目录与 settings.ini 存在(缺则按默认值建)
void CleanOldVariableFiles();                        //删掉旧版散落的小配置文件(内容已并入 settings.ini)

//=================== 账号库(system\\users.password) ===================
//文件格式: 每行 "用户名<TAB>密码存储串", 用户名与密码在同一行, 不会错位
bool EnsureUserDir();                                          //确保 system 目录存在
bool LoadUserDb(vector<string>& names, vector<string>& hashes);//读出全部账号(两个数组一一对应)
bool UserExists(const string& name);                           //用户名是否已存在
bool FindUserHash(const string& name, string& hash);           //按用户名取密码存储串
bool AppendUser(const string& name, const string& hash);       //追加一个账号
int  CountUsers();                                             //账号数量
bool MigrateOldAccountFiles();                                 //把1.1.1的双文件账号迁移到新账号库(只做一次)
bool RenameUser(const string& oldName, const string& newName); //改用户名(密码存储串保持不变)
bool UpdateUserHash(const string& name, const string& hash);   //改某个账号的密码存储串
bool DeleteUser(const string& name);                           //删除一个账号
void clearScreen();                             //清屏