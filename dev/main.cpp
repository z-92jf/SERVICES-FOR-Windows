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
模块: main - 主流程
职责: 首页/登录/注册/主菜单/游戏大厅/Win工具箱/初始化(goto状态机)
说明: 具体功能已拆分至各模块, 本文件只保留主流程
     common.h          - 全局变量 + 通用输入/系统函数
     five_stones_go.h  - 五子棋
     WinManager.h      - Windows多功能管理器
     bin_to_dec.h      - 进制转换工具
     base64.h          - Base64 编解码工具
     clock.h           - 时间工具
     md5.h             - MD5 校验工具
     sha.h             - SHA-256 / SHA-512 校验工具
     dupfind.h         - 重复文件查找
     nettools.h        - 网络小工具
     cli.h             - 命令行模式
     crashlog.h        - 崩溃日志
     randgen.h         - 随机生成器
     batchrename.h     - 批量重命名
     texttools.h       - 文本处理套件
     textcodec.h       - 文本编码 / 换行符转换
     unitconv.h        - 单位换算
     system-info.h     - 系统信息
     regtest.h         - 正则表达式测试
 */
#include "common.h"
#include "start.h"
#include "vkb.h"
#include "five_stones_go.h"
#include "WinManager.h"
#include "bin_to_dec.h"
#include "base64.h"
#include "clock.h"
#include "md5.h"
#include "sha.h"
#include "dupfind.h"
#include "nettools.h"
#include "cli.h"
#include "crashlog.h"
#include "randgen.h"
#include "batchrename.h"
#include "texttools.h"
#include "textcodec.h"
#include "unitconv.h"
#include "system-info.h"
#include "regtest.h"
#include "diffcheck.h"
#include "mc/mc.h"
#include "first_start.h"
#include "setting.h"
#include "update.h"
#include "crypto.h"

//=================== 初始化用的小工具 ===================

//删除一个数据文件并说明结果; 文件本来就不存在不算错误
static void RemoveDataFile(const string& path, const string& label)
{
	cout<<Z("删除","Delete")<<label<<"...";
	if(DeleteFileA(path.c_str()))
	{
		cout<<Z("已删除","Deleted")<<endl;
		return;
	}
	DWORD error=GetLastError();
	if(error==ERROR_FILE_NOT_FOUND)
	{
		cout<<Z("原本不存在","Not found")<<endl;
		return;
	}
	cout<<Z("失败, 内部错误代码: ","Failed. Internal error code: ")<<error<<endl;
}

//创建(或清空)一个数据文件; content 为空时只建空文件
static void CreateDataFile(const string& path, const string& label, const string& content="")
{
	cout<<Z("创建","Create")<<label<<"...";
	ofstream out;
	out.open(path.c_str());
	if(!out.is_open())
	{
		cout<<Z("失败!","Failed!")<<endl;
		return;
	}
	if(!content.empty())
	{
		out<<content;
	}
	out.close();
	cout<<Z("完成","Done")<<endl;
}


//=================== 初始化主体 ===================
//清空所有本地数据, 再重建干净的初始文件(初始化/快速修复功能调用)
static void RunFullInitialize()
{
	cout<<Z("初始化...","Initializing...")<<endl;
	//------------------------ 清掉所有本地数据 ------------------------
	//账号库和飞机大战成绩仍各自独立(一个是"一行一个账号"的表格, 一个是游戏数据)
	RemoveDataFile(usersFile,  Z("账号库","account database"));
	RemoveDataFile(planeScore, Z("飞机大战成绩","plane fight score"));
	//主题/语言/自动登录/更新缓存/各种标记都在这一个文件里, 删掉它就等于全部复位
	RemoveDataFile(settingsFile, Z("配置文件","settings file"));
	ResetClockIni();     //时间工具的私有设置(system\clock.ini)也一起复位
	RemoveDataFile(GetExecutableDirWithDoubleSlash()+"\\Users.txt",    Z("旧版用户文件","legacy user file"));
	RemoveDataFile(GetExecutableDirWithDoubleSlash()+"\\Password.txt", Z("旧版密码文件","legacy password file"));
	CleanOldVariableFiles();//1.1.3 之前散落在 out\\variable\\ 下的那批小文件, 顺手清掉
	
	//------------------------ 重建干净的初始文件 ------------------------
	EnsureUserDir();
	CreateDataFile(usersFile,  Z("账号库","account database"));
	CreateDataFile(planeScore, Z("飞机大战成绩","plane fight score"));
	EnsureSettingsFile();//按出厂默认值重建 settings.ini
	//内存里的设置也要跟着复位, 否则本次会话还显示旧主题/旧语言
	g_lang="zh_cn";
	lastuserflag=0;
	lastusername="";
	lastpasshash="";
	ResetFirstStartFlag();//下次启动重新走首次配置
}


//=================== 弹窗提示(替代 out\\vbs 下的脚本) ===================

//程序内部字符串是 UTF-8(编译参数 -fexec-charset=UTF-8), 而 MessageBoxA 按系统
//代码页解释, 所以这里先用 MultiByteToWideChar 转成 UTF-16, 再交给 MessageBoxW,
//否则中文会变成乱码。
//返回值与原来的 MsgBox 一致: 点确定返回 IDOK(1)。
static int ShowMsg(const string& text, const string& title="SERVICES FOR Windows")
{
	int wlen=MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,NULL,0);
	if(wlen<=0)
	{
		return 0;
	}
	wstring wtext(wlen,0);
	MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,&wtext[0],wlen);

	int tlen=MultiByteToWideChar(CP_UTF8,0,title.c_str(),-1,NULL,0);
	if(tlen<=0)
	{
		return 0;
	}
	wstring wtitle(tlen,0);
	MultiByteToWideChar(CP_UTF8,0,title.c_str(),-1,&wtitle[0],tlen);

	//MB_ICONINFORMATION = 原来 MsgBox 里的 64,  MB_OK = 原来的 0
	return MessageBoxW(NULL,wtext.c_str(),wtitle.c_str(),MB_OK|MB_ICONINFORMATION);
}


//=================== 账户管理用的小工具 ===================

//操作前的二次密码验证: 通过返回 true, 键入0取消返回 false
static bool ConfirmByPassword()
{
	string yanzheng;
	while(true)
	{
		yanzheng=CinString("password",Z("请再次输入当前账户的密码 (键入0取消)","Enter the current account password again (type 0 to cancel)"));
		ccb();
		if(yanzheng=="0")
		{
			return false;
		}
		if(VerifyPassword(yanzheng,now_passhash))
		{
			return true;
		}
		clearScreen();
		cout<<Z("密码错误!","Wrong password!")<<'\n';
		Sleep(2000);
	}
}

//改了用户名或密码以后, 同步自动登录记录里存的内容
static void UpdateAutoLogin()
{
	if(lastuserflag!=1)
	{
		return;
	}
	//自动登录信息存进 settings.ini: 用户名 + 密码存储串(盐$哈希, 不是明文)
	SetSetting("account","auto_login_user",now_user);
	SetSetting("account","auto_login_hash",now_passhash);
	lastusername=now_user;
	lastpasshash=now_passhash;
}

//清空自动登录记录(删除账户后必须调用, 否则下次启动还能Z("自动登录","Auto-login")进已删掉的账号)
static void ClearAutoLogin()
{
	//三个键一起清: 开关关掉, 用户名和密码存储串置空
	SetSetting("account","auto_login_flag","0");
	SetSetting("account","auto_login_user","");
	SetSetting("account","auto_login_hash","");
	lastuserflag=0;
	lastusername="";
	lastpasshash="";
}


//=================== 用户名显示 ===================
//未登录(直接进入模式)时 now_user 是空串。直接拼进界面会变成"用户  你好!"这种中间空一档,
//或者左边只剩一个"用户"。统一走这个函数: 空的时候给出"未登录"。
static string DisplayUser()
{
	if(now_user.empty())
	{
		return Z("未登录","Not signed in");
	}
	return now_user;
}

//断点恢复时给用户看的名字: 内部键名(unitconv)人是认不出来的
static string EntryPointTitle(const string& key)
{
	if(key=="winmanager")  return Z("Windows 多功能管理器","Windows Multi-tool Manager");
	if(key=="bin_to_dec")  return Z("进制转换工具","Base converter");
	if(key=="base64")      return Z("Base64 编解码工具","Base64 encoder/decoder");
	if(key=="clock")       return Z("时间工具","Time tool");
	if(key=="md5")         return Z("MD5 校验工具","MD5 checksum tool");
	if(key=="sha")         return Z("SHA 校验工具","SHA checksum tool");
	if(key=="dupfind")     return Z("重复文件查找","Duplicate file finder");
	if(key=="nettools")    return Z("网络小工具","Network tools");
	if(key=="randgen")     return Z("随机生成器","Random generator");
	if(key=="batchrename") return Z("批量重命名","Batch rename");
	if(key=="texttools")   return Z("文本处理套件","Text toolkit");
	if(key=="textcodec")   return Z("文本编码 / 换行符转换","Text encoding / newline converter");
	if(key=="unitconv")    return Z("单位换算","Unit converter");
	if(key=="system-info") return Z("系统信息查询","System info");
	if(key=="regtest")     return Z("正则表达式测试","Regex tester");
	if(key=="diffcheck")   return Z("文本差异比对","Text diff");
	if(key=="mc")          return Z("SFWL启动器（MC）","SFWL Launcher (MC)");
	return key;
}
//启动 need-exe\game 下的外部游戏。
//先查文件在不在: 直接 system 一个不存在的 exe 只会闪一下黑框, 用户看不出发生了什么。
static void RunExternalGame(const string& folder,const string& exe)
{
	string path=GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\"+folder+"\\"+exe;
	if(GetFileAttributesA(path.c_str())==INVALID_FILE_ATTRIBUTES)
	{
		clearScreen();
		cout<<Z("找不到游戏文件: ","Game file not found: ")<<path<<'\n';
		cout<<Z("请重新安装, 或把游戏放回 need-exe\\game 目录。",
		        "Please reinstall, or put the game back under need-exe\\game.")<<'\n';
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		string dummy=PressTest("ALL");
		return;
	}
	string cmd="\""+path+"\"";
	system(cmd.c_str());
	clearScreen();
}

//关于我们 (从主菜单移到 设置 -> 基本信息)
void ShowAboutUs()
{
	while(true)
	{
		clearScreen();
		cout<<Z("关于我们","About us")<<'\n';
		Sleep(100);
		cout<<Z("加法工作室创立于2025年, 其成员包含张涵钦(z_92jf)(团长)等人","Additive Studio was founded in 2025. Members include Zhang Hanqin (z_92jf, lead) and others.")<<'\n';
		Sleep(100);
		cout<<Z("加入我们","Join us")<<'\n';
		Sleep(100);
		cout<<Z("发送邮件至z_92jf@hotmail.com","Send an email to z_92jf@hotmail.com")<<'\n';
		Sleep(100);
		cout<<Z("招聘信息见https://x.7e.ink/d/1580或键入F/f查看","Job openings: https://x.7e.ink/d/1580 or press F/f")<<'\n';
		Sleep(100);
		cout<<Z("更多信息详见https://sfw.us.ci","More info: https://sfw.us.ci")<<'\n';
		Sleep(100);
		cout<<Z("键入1返回\n","Press 1 to return\n");
		string c=PressTest("1 F");
		if(c=="1")
		{
			return;
		}
		if(c=="F"||c=="f")
		{
			string cmd="start \"\" "+zhaopingposition;
			system(cmd.c_str());
			continue;
		}
	}
}

//版本信息 (从主菜单移到 设置 -> 基本信息)
void ShowVersionInfo()
{
	clearScreen();
	cout<<Z("版本信息","Version info")<<'\n';
	Sleep(100);
	cout<<Z("软件名称: SERVICES FOR Windows","Software: SERVICES FOR Windows")<<'\n';
	Sleep(100);
	cout<<Z("版本号: ","Version: ")<<APP_VERSION<<'\n';
	Sleep(100);
	cout<<Z("开发人员: 加法工作室","Developer: Additive Studio")<<'\n';
	Sleep(100);
	cout<<Z("版权声明: Copyright (C) 2026-2027 加法工作室","Copyright (C) 2026-2027 Additive Studio")<<'\n';
	Sleep(100);
	cout<<Z("开源许可: GNU GPLv3 (全文见 LICENSE 文件)","License: GNU GPLv3 (see LICENSE)")<<'\n';
	Sleep(100);
	cout<<Z("技术支持: Zhq_jf@outlook.com","Support: Zhq_jf@outlook.com")<<'\n';
	Sleep(100);
	cout<<Z("键入1返回\n","Press 1 to return\n");
	PressTest("1");
}

//小游戏来源声明: 每个游戏选择子界面底部都要有
static void PrintGameCredit()
{
	cout<<Z("注: 部分游戏来源于网络, 因无法找到原作者而未能署名,","Note: some games come from the internet; original authors unknown, credit not given.")<<'\n';
	cout<<Z("如有侵权请联系我们立即撤下。(收录游戏均为网上公开代码或加法工作室原创)","Contact us for removal if this infringes your rights. (Games are public code or Additive Studio originals.)")<<'\n';
}

	int main()
{ 
	//其他指令
	SetConsoleOutputCP(65001);

	//崩溃日志: 未处理异常时写到 out\crash.log(见 crashlog.cpp)
	InstallCrashHandler();

	//命令行模式: --version / --help / --tool ... 处理完直接退出。
	//放在最前面: 不经过启动方式切换(不会重开窗口), 也不读配置 / 进向导 / 查更新。
	{
		int cliCode=0;
		if(CliTryRun(cliCode))
		{
			return cliCode;
		}
	}

	//按设置里的"启动方式"处理窗口: cmd / powershell / powershell_admin(见 common.cpp)。
	//这是"程序内实现"的, 换到任何电脑都生效, 不依赖系统的默认终端设置。
	//返回 true 说明新进程已经起来了, 本进程直接退出, 避免两个实例抢同一个控制台。
	if(ApplyStartWay())
	{
		return 0;
	}

	//接管 Ctrl+C(只提示不退出)和关闭按钮(after-close 由 trayhost.exe 善后)
	InstallConsoleCtrlHandler();

	atexit(VKB_Release);//退出时把控制台输入模式还原(内置屏幕键盘会关掉快速编辑)
	EnsureUserDir();//确保 system 目录存在(账号库放在那里)
	if(MigrateOldAccountFiles())
	{
		cout<<Z("已将旧版账号数据迁移到 system\\users.password","Old account data has been migrated to system\\users.password")<<'\n';
		Sleep(1500);
	}
	EnsureSettingsFile();     //确保 out\settings.ini 存在(缺了就按默认值建一份)
	CleanOldVariableFiles();  //清掉旧版散落的配置小文件(内容已并入 settings.ini)
	ReadVariable();//读取变量 

	//启动画面 + 启动前自检(见 start.cpp)。
	//第一次使用(还没走过首次配置向导)时跳过: 那时用户还没见过任何界面,
	//先弹一个启动画面再进向导很突兀, 而且向导本身就会重建配置, 检查也没意义。
	if(GetSetting("general","first_start_done","0")=="1")
	{
		start();
	}

	CheckFirstStart();//首次启动配置(只在第一次启动时执行, 由标记文件控制)

	//启动落点: 有些操作需要"重启程序并直接回到某个模块"(例如系统信息里选了提权重启)。
	//它们会在 <exe目录>\system\start 里留一个模块名, 这里读到就直接进那个模块。
	//读一次就删掉, 所以只对本次启动生效, 不会影响以后的正常启动。
	//------ 断点恢复: 上次退出时停在某个功能里, 问一句要不要回去 -----
	//为什么在 ReadStartTarget 之前: 用户同意的话, 直接写一个落点,
	//下面那行 ReadStartTarget 就会读到它并跳过去, 不用另写一套跳转逻辑。
	if(EntryPointEnabled())
	{
		string ep=GetEntryPoint();
		if(!ep.empty())
		{
			clearScreen();
			cout<<Z("检测到上次退出时停留在: ","You left off in: ")<<EntryPointTitle(ep)<<'\n';
			cout<<Z("要直接回到那里吗? (Y/N): ","Go back there? (Y/N): ");
			string yn=PressTest("Y N y n");
			if(yn=="y"||yn=="Y")
			{
				WriteStartTarget(ep);
			}
			else
			{
				ClearEntryPoint();
			}
		}
	}

	RunStartTarget(ReadStartTarget());

	checkUpdate();//检查更新(24小时内不重复检查, 网络失败静默跳过)

	//------ 开机自动登录 ------
	//设置里保存过登录记录(用户名 + 密码存储串), 且账号还在, 就直接已登录,
	//不用用户再点"登录"再按 A。记录对不上(账号被删/密码改过/配置被改坏)就顺手清掉。
	if(lastuserflag==1&&!lastusername.empty()&&!lastpasshash.empty())
	{
		vector<string> anames,ahashes;
		LoadUserDb(anames,ahashes);
		bool autoOk=false;
		for(size_t ai=0;ai<anames.size();ai++)
		{
			if(anames[ai]==lastusername&&ahashes[ai]==lastpasshash)
			{
				autoOk=true;
				break;
			}
		}
		if(autoOk)
		{
			now_user=lastusername;
			now_passhash=lastpasshash;
			IsLogFlag=1;
			clearScreen();
			cout<<Z("已自动登录: ","Auto signed in as ")<<now_user<<'\n';
			Sleep(1200);
		}
		else
		{
			ClearAutoLogin();
		}
	}

	//进入主页菜单。
	//⚠️ 必须显式跳一次: main 标号在下面那个恒假的 if(2==1) 块里(只是给 goto 目标一个合法位置),
	//   以前是靠上面"桌面"那段末尾的 goto main 进去的, 合并之后没有那段了,
	//   不写这一句的话执行流会顺着往下走, 直接滑出函数。
	goto main;

	if(2==1)//登录流程: 唯一入口是下面的 login 标号(主页菜单里的 C 键)
	{
		login:
	    clearScreen();
	    string username;
	    vector<string> users;  // 存储用户列表
	    vector<string> userHashes;  // 与 users 一一对应的密码存储串
	    login_choose:
	    clearScreen();
    // 每次进这个界面都重新读一遍账号库, goto 回来时也能刷新
    LoadUserDb(users, userHashes);

	    //注意: CinString 会自己清屏再显示标题, 所以提示必须写进标题里, 单独 cout 会被擦掉
	    string loginTitle=string(Z("请输入用户名登录 (输入 0 返回主菜单; 没有账号请返回主菜单选择“注册新账号”)",
	                             "Enter your username to sign in (0 = back; no account? Go back and register)"));
	    if(lastuserflag==1&&!lastusername.empty())
	    {
	    	loginTitle+="\n";
	    	loginTitle+=string(Z("上次保存的账号: ","Last saved account: "))+lastusername+Z(", 开机时会自动登录"," (auto-login on start)");
	    }
	    ccb();
	    username=CinString("name",loginTitle);
	    username=Trim(username);
	    if(username=="0"||username.empty())
	    {
	    	goto main;
	    }
	    int sel=-1;
	    for(size_t ui=0;ui<users.size();ui++)
	    {
	    	if(users[ui]==username)
	    	{
	    		sel=(int)ui;
	    		break;
	    	}
	    }
	    if(sel<0)
	    {
	    	clearScreen();
	    	cout<<Z("没有找到这个用户(注意大小写), 请重新输入。","No such user (check letter case). Please try again.")<<'\n';
	    	Sleep(1800);
	    	goto login_choose;
	    }
    // 用户名和密码存储串在同一行, 直接按下标取, 不用再读第二个文件
    now_user = users[sel];
    string pass = userHashes[sel];
    if(pass.empty())
    {
        cout << Z("该账号的密码记录已损坏!","The password record of this account is damaged!") << endl;
        Sleep(2000);
        goto main;
    }
	    ccb();
	    string passcin;
	    passcin=CinString("password");

	    if(VerifyPassword(passcin,pass))
	    {
	    	clearScreen();
	        cout << Z("认证通过!","Authenticated!") << endl;
	        Sleep(2000);
	        now_passhash=pass;
	        IsLogFlag=1;
	        clearScreen();
	        createnowuser:
	        cout<<Z("是否为您保存当前帐号登录记录?下次免登录!","Save this login for next time? You will skip the password next time!")<<'\n';
	        cout<<Z("1.Yes|好的           2.NO|不了,谢谢","1. Yes, save           2. No, thanks")<<'\n';
	        ccb();
	        //这里原来用的是 ReadInt()(cin 那套), 要按回车, 内置屏幕键盘也够不着;
	        //改成 PressTest 之后和全程序其它界面一致, 单项选择也不用回车。
	        //传 "1 2" 是让内置屏幕键盘只高亮这两个键。
	        string saveChoice=PressTest("1 2");
	        if(saveChoice=="2")//No
	        {
	        	clearScreen();
	        	goto main;
			}
	        else if(saveChoice=="1")
	        {
	        	clearScreen();
	        	//记住这次登录的账号(下次启动可以 A 键直接登录)
			    SetSetting("account","auto_login_user",now_user);
			    SetSetting("account","auto_login_flag","1");
			    SetSetting("account","auto_login_hash",now_passhash);
			    ReadVariable();
	        	goto main;
			}
			else
			{
				clearScreen();
				goto createnowuser;
			}
	    }
	    else
	    {
	    	clearScreen();
	    	cout<<Z("密码错误!","Wrong password!")<<'\n';
	    	Sleep(2000);
	    	goto login_choose;
	    }
	}
	if(2==3)//注册流程: 唯一入口是下面的 newuser 标号(主页菜单里的 G 键)
	//⚠️ 条件必须是"恒假"。这里只是给 goto 目标一个合法的代码块, 从来不靠它成立来进入。
	//   写成 if(2==2) 就恒为真了 —— 表现是每次启动都直接跳进注册流程。
	{
	    newuser:
	    clearScreen();
	    cout<<Z("我们将为您注册新用户!","Let's create a new account for you!")<<'\n';
	    cout<<Z("2秒后进入注册界面...","Entering the registration screen in 2 seconds...")<<'\n';
		Sleep(2000); 
		clearScreen();
		checkusername:
		clearScreen();
	    cout<<Z("请输入用户名: ","Enter a username: ")<<'\n';
	    cout<<Z("用户名规则: 一行, 不含空格, 连续的字符/数字/(不能输入特殊字符, 不能输入中文), 不超过15个字符, 不低于1个字符","Username rules: one line, no spaces, letters and digits only (no symbols, no Chinese), 1 to 15 characters")<<'\n';
	    cout<<Z("(用户名为0视为退出至首页,取消注册)","(Enter 0 to cancel registration and return home)")<<'\n';
	    string username;
	    username=CinString("name");
    // 检查用户名是否已存在
    if(UserExists(username))
    {
        cout<<Z("用户名 '","Username '") << username << Z("' 已存在!请重新输入。","' already exists. Please try again.")<<'\n';
        Sleep(2000);
        goto checkusername;
    }
	    if(username=="test"||username=="admin"||username.find("admin")!=username.npos)
	    {
	    	cout<<Z("用户名 ","Username ") << username << Z(" 仅供内部使用, 不可用!"," is reserved for internal use and cannot be used!")<<'\n';
	        Sleep(2000);
	        goto checkusername;
		}
	    if(username=="0")
	    {
	    	goto main;
		}
		clearScreen();
		int whywrongflag1=0;
	    if(username.size()<1||username.size()>15)//长度检测 
	    {
	    	wrongname:
	    	clearScreen();
	    	cout<<Z("您的用户名有误!!","Invalid username!")<<'\n';
	    	cout<<"========================"<<'\n';
	    	cout<<Z("1.继续","1. Continue")<<'\n';
	    	cout<<Z("2.取消注册","2. Cancel registration")<<'\n';
	    	ccb();
	    	::acin=ReadInt();
	    	if(acin==1)
	    	{
	    		goto checkusername;
			}
			else if(acin==2)
			{
				goto main;
			}
			else
			{
				goto checkusername;
			}
		}
	    for(int i=0;i<username.size();i++)//内容检测 
	    {
	    	if(isdigit(username[i])||isalpha(username[i]))
	    	{
	    		continue;
			}
			else
			{
				goto wrongname;
			}
		}
		
	    // 输入密码
	    checkpassword:
	    clearScreen(); 
	    cout<<Z("请输入密码: (密码6~15位字符和数字)","Enter a password: (6-15 letters or digits)")<<'\n';
	    cout<<Z("注意: 注册后可以在账户管理中更改密码","Note: the password can be changed later in Account management")<<'\n';
	    string password1;
	    Sleep(2000);
	    password1=CinString("password");
	    ccb();
	    clearScreen();
	    if(password1.size()<6||password1.size()>15)//长度检测 
	    {
	    	wrongpassword:
	    	clearScreen();
	    	cout<<Z("您的密码不符合!!","Invalid password!")<<'\n';
	    	whywrongflag1=1;
	    	if(whywrongflag1==1)
	    	{
	    		cout<<Z("错误原因: 您的密码长度不符!","Reason: the password length is invalid!")<<'\n';
			}
	    	else
	    	{
	    		cout<<Z("错误原因: 您的密码含有非法内容!","Reason: the password contains invalid characters!")<<'\n';
			}
	    	cout<<"====================="<<'\n';
	    	cout<<Z("1.继续","1. Continue")<<'\n';
	    	cout<<Z("2.取消注册","2. Cancel registration")<<'\n';
	    	::acin=ReadInt();
	    	if(acin==1)
	    	{
	    		goto checkpassword;
			}
			else if(acin==2)
			{
				goto main;
			}
			else
			{
				goto checkpassword;
			}
		}
	    for(int i=0;i<password1.size();i++)//内容检测 
	    {
	    	if(isdigit(password1[i])||isalpha(password1[i]))
	    	{
	    		continue;
			}
			else
			{
				goto wrongpassword;
			}
		}
	    
	    // 清空界面,确认密码
	    againpassword:
	    clearScreen();
	    cout<<Z("请再次输入密码以确认: ","Enter the password again to confirm: ")<<'\n';
	    string password2;
	    password2=CinString("password");
	    
	    // 验证密码是否一致
	    if(password1 != password2)
	    {
	    	notsamepassword:
	        clearScreen();
	    	cout<<Z("您的密码不一致!!","The passwords do not match!")<<'\n';
	    	cout<<"====================="<<'\n';
	    	cout<<Z("1.继续","1. Continue")<<'\n';
	    	cout<<Z("2.取消注册","2. Cancel registration")<<'\n';
	    	ccb();
			::acin=ReadInt();
	    	if(acin==1)
	    	{
	    		goto againpassword;
			}
			else if(acin==2)
			{
				goto main;
			}
			else
			{
				goto notsamepassword;
			}
	    }
	    
    // 保存账号(用户名 + 密码存储串, 同一行)
    if(!AppendUser(username, MakePasswordHash(password1)))
    {
        cout<<Z("无法保存账号!请检查数据目录是否可写、磁盘是否已满, 或杀毒软件是否拦截。","Cannot save the account! Check whether the data folder is writable and the disk is not full, or whether antivirus is blocking it.")<<'\n';
        Sleep(3000);
        goto main;
    }
	    
	    
	    // 显示注册成功信息
	    clearScreen();
	    cout<<Z("=== 注册成功! ===","=== Registration successful! ===")<<'\n';
	    cout<<Z("用户名: ","Username: ")<< username <<'\n';
	    cout<<Z("密码: ","Password: ")<< password1 <<'\n';
	    cout<<Z("请妥善保管您的登录信息。","Keep your login details safe.")<<'\n';
	    cout<<Z("3秒后跳转到登录界面...","Returning to the sign-in screen in 3 seconds...")<<'\n';
	    Sleep(3000);
	    //弹出感谢注册窗口 
	    //弹出感谢注册窗口(原 001_vbs.vbs)
	    ShowMsg(Z("感谢注册SERVICES FOR Windows离线账号!","Thanks for registering an offline SERVICES FOR Windows account!"));
	    // 跳转到登录界面
	    goto login;
    }
	else
	{
		clearScreen();
		goto main; 
	}
	
	if(2==1)//main
	{
		main:
		{
			//回到主菜单就说明用户已经走出来了, 断点记录不再有意义(下次启动不该再问)
			ClearEntryPoint();

			//主菜单不再分页: 一屏放得下, 编号 1~7 连续, 0 固定退出
			PageFrame pg;

			if(IsLogFlag==1)
			{
				pg.Add(Z("用户","User ")+now_user+Z(" 你好!",", hello!"));
				pg.Blank();
			}

			pg.Add(Z("欢迎使用SERVICES FOR Windows!","Welcome to SERVICES FOR Windows!"));

			pg.Blank();
			pg.Add(Z("1.Win工具箱","1. Win toolbox"));
			pg.Add(Z("2.SFWL启动器（MC）","2. SFWL Launcher (MC)"));
			pg.Blank();
			if(IsLogFlag==1)
			{
				pg.Add(Z("3.小游戏","3. Mini games"));
				pg.Add(Z("4.账户管理","4. Account management"));
			}
			else
			{
				pg.Add(Z("3.登录","3. Sign in"));
				pg.Add(Z("4.注册新账号","4. Create an account"));
			}

			pg.Blank();
			pg.Add(Z("5.设置","5. Settings"));
			pg.Add(Z("6.初始化","6. Initialize"));

			pg.Blank();
			if(IsLogFlag==1)
			{
				pg.Add(Z("0.退出登录","0. Sign out"));
			}
			else
			{
				pg.Add(Z("0.退出程序","0. Exit"));
			}

			pg.Draw(Z("主菜单","Main menu"));
		}
		string acin;
		if(g_afterSettingAccount&&IsLogFlag==1)
		{
			//从设置里的"账户管理"过来: 直接按 I 处理, 不用用户再按一次
			g_afterSettingAccount=false;
			acin="I";
		}
		else
		{
			g_afterSettingAccount=false;
			ccb();
			Sleep(100);
			acin=PressTest("0 1 2 3 4 5 6");
		}
		//把连续编号翻译回前面那套语义键, 下面的分支一行都不用改
		{
			string act=acin;
			if(IsLogFlag==1)
			{
				if(acin=="1")
				{
					act="2";        //Win工具箱
				}
				else if(acin=="2")
				{
					act="M";        //SFWL
				}
				else if(acin=="3")
				{
					act="1";        //小游戏
				}
				else if(acin=="4")
				{
					act="I";        //账户管理
				}
				else if(acin=="5")
				{
					act="S";        //设置
				}
				else if(acin=="6")
				{
					act="R";        //初始化
				}
			}
			else
			{
				if(acin=="1")
				{
					act="2";        //Win工具箱
				}
				else if(acin=="2")
				{
					act="M";        //SFWL
				}
				else if(acin=="3")
				{
					act="C";        //登录
				}
				else if(acin=="4")
				{
					act="G";        //注册
				}
				else if(acin=="5")
				{
					act="S";        //设置
				}
				else if(acin=="6")
				{
					act="R";        //初始化
				}
			}
			acin=act;
		}
		if(IsLogFlag!=1&&acin=="C")
		{
			goto login;
		}
		else if(IsLogFlag!=1&&(acin=="G"||acin=="g"))
		{
			goto newuser;
		}
		else if(acin=="S"||acin=="s")
		{
			setting();
			goto main;
		}
		else if(acin=="I"||acin=="i")
		{
			if(IsLogFlag==1)
			{
				zhanghuguanliyanzheng:
				clearScreen();
				cout<<Z("该部分内容受密码保护, 5秒钟后跳转至密码验证! (验证时输入0视为退出)","This section is password protected. Password verification starts in 5 seconds. (Type 0 to cancel)")<<'\n';
				Sleep(5000);
				string yanzheng=CinString("password");
				if(yanzheng=="0")
				{
					goto main;
				}
				else if(!VerifyPassword(yanzheng,now_passhash))
				{
					clearScreen();
					cout<<Z("密码错误!","Wrong password!")<<'\n';
					Sleep(2000);
					goto zhanghuguanliyanzheng;
				}
				else
				{
					cout<<Z("验证通过!","Verified!")<<'\n';
					Sleep(2000);
				}
				zhanghuguanli:
				clearScreen();
				cout<<Z("账户管理:","Account management:")<<'\n';
				cout<<Z("0.返回","0. Back")<<'\n';
				cout<<Z("1.账户信息","1. Account info")<<'\n';
				cout<<Z("2.更改用户名","2. Change username")<<'\n';
				cout<<Z("3.更改密码","3. Change password")<<'\n';
				cout<<Z("D/d.删除该账户","D/d. Delete this account")<<'\n';
				test=PressTest("0 1 2 3 D");
				if(test=="0")
				{
					goto main;
				}
				else if(test=="1")
				{
					clearScreen();
					cout<<Z("账户信息: ","Account info: ")<<'\n';
					cout<<Z("用户名 ","Username ")<<now_user<<'\n';
					cout<<Z("密码 (已加密存储, 无法查看)","Password (stored encrypted, cannot be viewed)")<<'\n';
					cout<<Z("键入任意返回","Press any key to return")<<'\n';
					test=PressTest("ALL");
					goto zhanghuguanli;
				}
				else if(test=="2")
				{
					// 更改用户名: 需要密码认证
					if(!ConfirmByPassword())
					{
						goto zhanghuguanli;
					}
					string newname;
					renameuser:
					clearScreen();
					cout<<Z("更改用户名","Change username")<<'\n';
					cout<<Z("当前用户名: ","Current username: ")<<now_user<<'\n';
					cout<<Z("用户名规则: 1~15个字符, 只含英文字母和数字","Username rules: 1-15 letters or digits")<<'\n';
					cout<<Z("(键入0取消并返回)","(Type 0 to cancel and go back)")<<'\n';
					newname=CinString("name",Z("请输入新的用户名 (1~15位字母或数字, 键入0取消)","Enter a new username (1-15 letters or digits, type 0 to cancel)"));
					ccb();
					if(newname=="0")
					{
						goto zhanghuguanli;
					}
					if(newname.size()<1||newname.size()>15)
					{
						clearScreen();
						cout<<Z("用户名长度必须是 1~15 个字符!","The username must be 1-15 characters long!")<<'\n';
						Sleep(2000);
						goto renameuser;
					}
					for(int i=0;i<(int)newname.size();i++)
					{
						if(!isalnum((unsigned char)newname[i]))
						{
							clearScreen();
							cout<<Z("用户名只能包含英文字母和数字!","The username can only contain letters and digits!")<<'\n';
							Sleep(2000);
							goto renameuser;
						}
					}
					if(newname=="test"||newname.find("admin")!=newname.npos)
					{
						clearScreen();
						cout<<Z("该用户名仅供内部使用, 不可用!","This username is reserved for internal use and cannot be used!")<<'\n';
						Sleep(2000);
						goto renameuser;
					}
					if(newname==now_user)
					{
						clearScreen();
						cout<<Z("新旧用户名相同, 无需更改。","The new username is the same as the current one. Nothing to change.")<<'\n';
						Sleep(2000);
						goto zhanghuguanli;
					}
					if(UserExists(newname))
					{
						clearScreen();
						cout<<Z("用户名 ","Username ")<<newname<<Z(" 已被占用!"," is already taken!")<<'\n';
						Sleep(2000);
						goto renameuser;
					}
					if(!RenameUser(now_user,newname))
					{
						clearScreen();
						cout<<Z("更改失败! 请检查数据目录是否可写、磁盘是否已满。","Change failed! Check whether the data folder is writable and the disk is not full.")<<'\n';
						Sleep(3000);
						goto zhanghuguanli;
					}
					now_user=newname;
					UpdateAutoLogin();
					clearScreen();
					cout<<Z("用户名已更改为 ","Username changed to ")<<now_user<<"。"<<'\n';
					cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
					test=PressTest("ALL");
					goto zhanghuguanli;
				}
				else if(test=="3")
				{
					// 更改密码: 需要密码认证
					if(!ConfirmByPassword())
					{
						goto zhanghuguanli;
					}
					string newpass1;
					string newpass2;
					string newhash;
					newpassword:
					clearScreen();
					cout<<Z("更改密码","Change password")<<'\n';
					cout<<Z("密码规则: 6~15个字符, 只含英文字母和数字","Password rules: 6-15 letters or digits")<<'\n';
					cout<<Z("(键入0取消并返回)","(Type 0 to cancel and go back)")<<'\n';
					newpass1=CinString("password",Z("请输入新的密码 (6~15位字母或数字, 键入0取消)","Enter a new password (6-15 letters or digits, type 0 to cancel)"));
					ccb();
					if(newpass1=="0")
					{
						goto zhanghuguanli;
					}
					if(newpass1.size()<6||newpass1.size()>15)
					{
						clearScreen();
						cout<<Z("密码长度必须是 6~15 个字符!","The password must be 6-15 characters long!")<<'\n';
						Sleep(2000);
						goto newpassword;
					}
					for(int i=0;i<(int)newpass1.size();i++)
					{
						if(!isalnum((unsigned char)newpass1[i]))
						{
							clearScreen();
							cout<<Z("密码只能包含英文字母和数字!","The password can only contain letters and digits!")<<'\n';
							Sleep(2000);
							goto newpassword;
						}
					}
					newpass2=CinString("password",Z("请再次输入新密码以确认","Enter the new password again to confirm"));
					ccb();
					if(newpass1!=newpass2)
					{
						clearScreen();
						cout<<Z("两次输入的密码不一致! 请重新设置。","The two passwords do not match. Please try again.")<<'\n';
						Sleep(2000);
						goto newpassword;
					}
					newhash=MakePasswordHash(newpass1);
					if(!UpdateUserHash(now_user,newhash))
					{
						clearScreen();
						cout<<Z("更改失败! 请检查数据目录是否可写、磁盘是否已满。","Change failed! Check whether the data folder is writable and the disk is not full.")<<'\n';
						Sleep(3000);
						goto zhanghuguanli;
					}
					now_passhash=newhash;
					UpdateAutoLogin();
					clearScreen();
					cout<<Z("密码已更改, 请妥善保管。","Password changed. Keep it safe.")<<'\n';
					cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
					test=PressTest("ALL");
					goto zhanghuguanli;
				}
				else if(test=="D"||test=="d")
				{
					// 删除账户: 密码认证 + 输入确认文字
					if(!ConfirmByPassword())
					{
						goto zhanghuguanli;
					}
					string surecin;
					clearScreen();
					cout<<Z("删除账户","Delete account")<<'\n';
					cout<<Z("此操作不可撤销!","This cannot be undone!")<<'\n';
					cout<<Z("账号 ","Account ")<<now_user<<Z(" 及其密码将被永久删除。"," and its password will be permanently deleted.")<<'\n';
					cout<<Z("如需继续, 请键入 iwanttodoit ; 键入其它内容即放弃。","To continue, type iwanttodoit. Anything else cancels.")<<'\n';
					Sleep(3000);
					surecin=CinString("text",Z("请输入 iwanttodoit 以确认删除","Type iwanttodoit to confirm deletion"));
					ccb();
					if(surecin!="iwanttodoit")
					{
						clearScreen();
						cout<<Z("已放弃删除, 返回账户管理。","Deletion cancelled. Back to account management.")<<'\n';
						Sleep(2000);
						goto zhanghuguanli;
					}
					if(!DeleteUser(now_user))
					{
						clearScreen();
						cout<<Z("删除失败! 请检查数据目录是否可写、磁盘是否已满。","Deletion failed! Check whether the data folder is writable and the disk is not full.")<<'\n';
						Sleep(3000);
						goto zhanghuguanli;
					}
					ClearAutoLogin();
					now_user="";
					now_passhash="";
					IsLogFlag=0;
					clearScreen();
					cout<<Z("账户已删除, 即将返回首页。","Account deleted. Returning home.")<<'\n';
					Sleep(2000);
					goto main;
				}
				else
				{
					goto zhanghuguanli;
				}
			}
			else
			{
				goto main;
			}
		}
		else if(acin=="B"||acin=="b")
		{
			ShowAboutUs();
			goto main;
		}
		else if(acin=="A"||acin=="a")
		{
			ShowVersionInfo();
			goto main;
		}
		else if(acin=="2")
		{
			//进入 Win工具箱 的加载动画: "加载." -> "加载.." -> "加载..." 循环, 约 2 秒
			clearScreen();
			{
				DWORD t0=GetTickCount();
				int dots=1;
				while((DWORD)(GetTickCount()-t0)<2000)
				{
					string line=string("    ")+Z("加载","Loading")+string(dots,'.');
					while(StrWidth(line)<18)
					{
						line+=' ';
					}
					cout<<"\r"<<line;
					cout.flush();
					Sleep(120);
					dots=dots%3+1;
				}
				cout<<"\n";
			}
			goto SERVICES;
		}
		else if(acin=="M"||acin=="m")
		{
			SetEntryPoint("mc");
			mc_main();
			ClearEntryPoint();
			clearScreen();
			goto main;
		}
		else if(acin=="R"||acin=="r")
		{
			goto help_kuaisuxiufu;
		}
		else if(acin=="0"&&IsLogFlag==1)
		{
			sure_outputuser:
			clearScreen();
			cout<<Z("您确定要退登吗?(1.yes 2.no)","Sign out? (1. yes  2. no)")<<'\n';
			acin=PressTest("1 2");
			if(acin=="1")
			{
				now_user="";
				now_passhash=""; 
				IsLogFlag=0;
				goto main;//返回登录界面 
			} 
			else if(acin=="2")
			{
				goto main;
			}
			else
			{
				goto sure_outputuser;
			}
		} 

		else if(acin=="0"&&IsLogFlag!=1)
		{
			//未登录时按 0 = 退出整个程序(原来这个分支只处理"退出登录")
			clearScreen();
			cout<<Z("您真的要退出吗?","Are you sure you want to exit?")<<'\n';
			cout<<Z("1/任意键.我误触了   2.我要退出","1/any key. I misclicked   2. Exit")<<'\n';
			string quitChoice=PressTest("1 2");
			if(quitChoice=="2")
			{
				cout<<Z("感谢您的使用,再见!","Thanks for using. Goodbye!")<<'\n';
				return 0;
			}
			goto main;
		}
		else if(acin=="1"&&IsLogFlag==1)
		{
			goto small_game_first;
		}
		else
		{
			goto main;
		}
	}
if(3==4)//small_games
	{
		small_game_first:
		clearScreen();
		cout<<Z("抵制不良游戏,拒绝盗版游戏。","Say no to harmful games and piracy.")<<'\n';
		cout<<Z("注意自我保护,谨防上当受骗。","Protect yourself from scams.")<<'\n';
		cout<<Z("适度游戏益脑,沉迷游戏伤身。","Gaming in moderation is healthy; addiction harms you.")<<'\n';
		cout<<Z("合理安排时间,享受健康生活!","Manage your time and enjoy a healthy life!")<<'\n';
		Sleep(5000);
		clearScreen();
		small_games:
		clearScreen();
		cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
		cout<<Z("游戏大厅: ","Game hall: ")<<'\n';
		cout<<Z("12345.恢复颜色","12345. Restore colors")<<'\n';
		cout<<Z("1.经典贪吃蛇","1. Snake")<<'\n';
		cout<<Z("2.恶魔轮盘","2. Demon roulette")<<'\n';
		cout<<Z("3.斗地主","3. Dou Dizhu")<<'\n';
		cout<<Z("4.飞机大战","4. Plane fight")<<'\n';
		cout<<Z("5.经典扫雷","5. Minesweeper")<<'\n';
		cout<<Z("6.五子棋","6. Gomoku")<<'\n';
		cout<<Z("7.俄罗斯方块","7. Tetris")<<'\n';
		cout<<Z("8.我们得出去","8. We need to go out")<<'\n';
		cout<<Z("9.找TNT","9. Find TNT")<<'\n';
		cout<<Z("10.猜数字","10. Guess the number")<<'\n';
		cout<<Z("11.石头剪刀布","11. Rock paper scissors")<<'\n';
		cout<<Z("0.返回主菜单","0. Back to the main menu")<<'\n';
		PrintGameCredit();
		//以上是界面 
		ccb();
		Sleep(100);
		int tmp;
		tmp=ReadInt();
		if(tmp==12345)
		{
			cout<<Z("颜色调配中","Adjusting colors")<<'\n';
			//SetConsoleTextAttribute(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
			clearScreen();
			cout<<"All Complete!"<<'\n';
			Sleep(2000);
			goto small_games;
			
		}
		else if(tmp==4)//飞机大战 
		{
			Plane_fight_game:
			clearScreen();
			cout<<Z("飞机大战: ","Plane fight: ")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("2.查看您的游戏记录(数据管理)-beta测试版","2. View your records (data management) - beta")<<'\n';
		PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				//aaa
				clearScreen();
				string Plane_fight="";
				Plane_fight="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\Plane-fight\\Plane-fight.exe"+"\"";
			    system(Plane_fight.c_str());
			    goto Plane_fight_game;
			}
			else if(tmp2==2)
			{
				duqu_planefight:
				clearScreen();
				cout<<Z("----------读取数据----------","----------Read data----------")<<'\n';
				cout<<Z("0.退回上一级","0. Back")<<'\n';
				cout<<Z("1.读取数据","1. Read data")<<'\n';
				cout<<Z("2.清空数据","2. Clear data")<<'\n';
				int tmp222;
				tmp222=ReadInt();
				if(tmp222==0)
				{
					goto Plane_fight_game;
				}
				else if(tmp222==1)
				{
					ifstream planeduqu;
					planeduqu.open(planeScore,ios::in);
					clearScreen();
					cout<<Z("--------------------数据信息--------------------","--------------------Data info--------------------")<<'\n';
					while(getline(planeduqu,buf))
					{
						cout<<buf<<'\n';
					}
					buf="";
					cout<<Z("--------------------信息结束--------------------","--------------------End of info--------------------")<<'\n';
				    cout<<Z("输入任意内容退出...","Enter anything to exit...")<<'\n';
				    string ccc;
				    cin>>ccc;
				    goto duqu_planefight;
				}
				else if(tmp222==2)
				{
					clearScreen();
					cout<<Z("您是否继续,本次任务将会清空“飞机大战”的有关数据!!!","Continue? This will erase all Plane fight data!!!")<<'\n';
					cout<<Z("1.继续 / yes         2.我要退出!/ exit","1. Continue / yes         2. Exit / exit")<<'\n';
					tmp222=ReadInt();
					if(tmp222==1)
					{
						clearScreen();
						cout<<Z("清理中...","Cleaning...");
						clearScreen();
						for(int i=1;i<=5;i++)
						{
							cout<<Z("清理中","Cleaning")<<'\n';
							Sleep(400);
							clearScreen();
							cout<<Z("清理中.","Cleaning.")<<'\n';
							Sleep(400);
							clearScreen();
							cout<<Z("清理中..","Cleaning..")<<'\n';
							Sleep(400);
							clearScreen();
							cout<<Z("清理中...","Cleaning...")<<'\n';
							Sleep(400);
							clearScreen();
						}
						// 删除score-planefight.txt文件
					    if (DeleteFileA(planeScore.c_str())) {
					        std::cout << Z("成功删除 ","Deleted successfully: ") << planeScore << std::endl;
					    } else {
					        DWORD error = GetLastError();
					        if (error == ERROR_FILE_NOT_FOUND) {
					            std::cout << Z("文件 ","File ") << planeScore << Z(" 不存在"," not found") << std::endl;
					        } else {
					            std::cout << Z("删除 ","Delete ") << planeScore << Z(" 失败,内部错误代码: "," failed. Internal error code: ") << error << std::endl;
					        }
					    }
					    ofstream planeScore1;
					    planeScore1.open(planeScore, ios::out);
						if (planeScore1.is_open()) 
						{
							planeScore1.close();
							cout << Z("score.txt 文件创建并初始化成功。","score.txt created and initialized.") << endl;
						} else 
						{
							cout << Z("score.txt 文件创建失败!","Failed to create score.txt!") << endl;
						}
						cout<<Z("清理完成!2秒后回到数据管理界面!","Cleanup complete. Back to data management in 2 seconds.")<<'\n';
						Sleep(2000);
						goto duqu_planefight;
					}
				}
				else
				{
					clearScreen();
					goto Plane_fight_game;
				}
			}
		}
		else if(tmp==6)//五子棋
		{
			five_stones_go:
			clearScreen();
			cout<<Z("五子棋: ","Gomoku: ")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("本游戏没有记录保存功能!","This game does not save records!")<<'\n';
			PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				clearScreen();
				five_stones_go();
				
				/*string weizhi_snake="";
				weizhi_snake="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\five-stones-go\\five-stones-go.exe"+"\"";
			    system(weizhi_snake.c_str());*/
			    goto five_stones_go;
			}
			else
			{
				clearScreen();
				goto small_games;
			}
		} 
		else if(tmp==5)//进入扫雷
		{
			find_TXT:
			clearScreen();
			cout<<Z("经典扫雷: ","Minesweeper: ")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("本游戏没有记录保存功能!","This game does not save records!")<<'\n';
			PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				clearScreen();
				string weizhi_snake="";
				weizhi_snake="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\find-TNT\\find TNT.exe"+"\"";
			    system(weizhi_snake.c_str());
			    goto find_TXT;
			}
			else
			{
				clearScreen();
				goto small_games;
			}
		} 
		else if(tmp==1)//进入贪吃蛇 
		{
			tanchisnake_game:
			clearScreen();
			cout<<Z("经典贪吃蛇: ","Snake: ")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("本游戏没有记录保存功能!","This game does not save records!")<<'\n';
			PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				clearScreen();
				string weizhi_snake="";
				weizhi_snake="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\snake\\snake.exe"+"\"";
			    system(weizhi_snake.c_str());
			    goto tanchisnake_game;
			}
			else
			{
				clearScreen();
				goto tanchisnake_game;
			}
		}
		else if(tmp==3)//斗地主
		{
			PUKE_dizhu_game:
			clearScreen();
			cout<<Z("斗地主","Dou Dizhu")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("本游戏没有记录保存功能!","This game does not save records!")<<'\n';
			cout<<Z("提示: 由于技术问题,本游戏运行结束后会直接闪退,而看不到游戏结果。","Note: due to a technical issue, this game may close right after it ends, before you can see the result.")<<'\n';
			cout<<Z("您可以根据前一次出牌推测结果!","You can infer the result from your previous play!")<<'\n';
			cout<<Z("望您谅解","Sorry for the inconvenience.")<<'\n';
			
			PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				clearScreen();
				string weizhi_snake="";
				weizhi_snake="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\PUKE-dizhu\\PUKE-dizhu.exe"+"\"";
			    system(weizhi_snake.c_str());
			    goto PUKE_dizhu_game;
			}
			else
			{
				clearScreen();
				goto PUKE_dizhu_game;
			}
		} 
		else if(tmp==2)//恶魔轮盘
		{
			emolunpan_game:
			clearScreen();
			cout<<Z("恶魔轮盘","Demon roulette")<<'\n';
			cout<<Z("用户 ","User ")<<DisplayUser()<<Z("  欢迎您!",", welcome!")<<'\n';
			cout<<Z("0.返回游戏大厅","0. Back to the game hall")<<'\n';
			cout<<Z("1.新游戏","1. New game")<<'\n';
			cout<<Z("本游戏没有记录保存功能!","This game does not save records!")<<'\n';
			PrintGameCredit();
			int tmp2;
			tmp2=ReadInt();
			if(tmp2==0)//返回至游戏大厅 
			{
				clearScreen();
				goto small_games; 
			}
			else if(tmp2==1)
			{
				clearScreen();
				string weizhi_snake="";
				weizhi_snake="\""+GetExecutableDirWithDoubleSlash()+"\\need-exe\\game\\eMo-Du\\eMo-Du.exe"+"\"";
			    system(weizhi_snake.c_str());
			    goto emolunpan_game;
			}
			else
			{
				clearScreen();
				goto emolunpan_game;
			} 
		} 
		else if(tmp==7)//俄罗斯方块
		{
			clearScreen();
			RunExternalGame("Tetris","Tetris.exe");
			goto small_games;
		}
		else if(tmp==8)//我们得出去
		{
			clearScreen();
			RunExternalGame("We-need-to-go-out","We need to go out.exe");
			goto small_games;
		}
		else if(tmp==9)//找TNT
		{
			clearScreen();
			RunExternalGame("find-TNT","find TNT.exe");
			goto small_games;
		}
		else if(tmp==10)//猜数字
		{
			clearScreen();
			RunExternalGame("guess-number","guess number.exe");
			goto small_games;
		}
		else if(tmp==11)//石头剪刀布
		{
			clearScreen();
			RunExternalGame("rock-paper-scissors","rock paper scissors.exe");
			goto small_games;
		}
		else if(tmp==0)//游戏大厅相关命令 
		{
			clearScreen();
			goto main;
		}
		else
		{
			goto small_games; 
		}
	}
	
	if(3==4)
	{
		//Win工具箱分四页: 选项超过 10 个以后, 一屏塞不下也没法一眼扫完
		static int svcPage=0;   //0/1/2/3 = 第1/2/3/4页; 从工具返回时停在原页
		SERVICES:
		{
			//回到工具箱这一层就算"走出来了", 断点记录清掉
			ClearEntryPoint();

			PageFrame pg;

			pg.Add(Z("当前用户: ","User: ")+DisplayUser());
			pg.Add(string("SERVICES FOR Windows ")+APP_VERSION);
			pg.Blank();

			if(svcPage==0)
			{
				pg.Add(Z("0.离开","0. Leave"));
				pg.Blank();
				pg.Add(Z("1.Windows多功能管理器 V2.0(部分功能受Windows版本限制)","1. Windows Multi-tool Manager V2.0 (some features depend on the Windows version)"));
				pg.Add(Z("2.Base64 编解码工具","2. Base64 encoder/decoder"));
				pg.Add(Z("3.时间工具","3. Time tool"));
				pg.Add(Z("4.MD5 校验工具","4. MD5 checksum tool"));
				pg.Add(Z("5.SHA-256 / SHA-512 校验","5. SHA-256 / SHA-512 checksum"));
			}
			else if(svcPage==1)
			{
				pg.Add(Z("1.文本编码 / 换行符转换","1. Text encoding / newline converter"));
				pg.Add(Z("2.单位换算","2. Unit converter"));
				pg.Add(Z("3.系统信息查询","3. System info"));
				pg.Add(Z("4.正则表达式测试","4. Regex tester"));
				pg.Add(Z("5.文本差异比对","5. Text diff"));
			}
			else if(svcPage==2)
			{
				pg.Add(Z("1.进制转换工具","1. Base converter"));
				pg.Add(Z("2.随机生成器","2. Random generator"));
				pg.Add(Z("3.批量重命名","3. Batch rename"));
				pg.Add(Z("4.文本处理套件","4. Text toolkit"));
			}
			else
			{
				pg.Add(Z("1.重复文件查找","1. Duplicate file finder"));
				pg.Add(Z("2.网络小工具","2. Network tools"));
			}

			pg.Blank();
			pg.Add(Z("第 ","Page ")+to_string(svcPage+1)+Z(" / 4 页    N:下一页    P:上一页",
			                                               " / 4    N: next    P: previous"));
			pg.Draw(Z("Win工具箱","Win toolbox"));
		}
		ccb();
		string tmppp=PressTest("0 1 2 3 4 5 N P");
		if(tmppp=="N")
		{
			if(svcPage<3) svcPage++;
			goto SERVICES;
		}
		if(tmppp=="P")
		{
			if(svcPage>0) svcPage--;
			goto SERVICES;
		}
		if(svcPage==0)
		{
			//第一页: 1 管理器, 2 Base64, 3 时间, 4 MD5, 5 SHA
			if(tmppp=="2") tmppp="3";
			else if(tmppp=="3") tmppp="4";
			else if(tmppp=="4") tmppp="5";
			else if(tmppp=="5") tmppp="B";
		}
		if(svcPage==1)
		{
			//第二页的编号也是 1~5, 映射回原来的语义键
			if(tmppp=="1") tmppp="6";
			else if(tmppp=="2") tmppp="7";
			else if(tmppp=="3") tmppp="8";
			else if(tmppp=="4") tmppp="9";
			else if(tmppp=="5") tmppp="A";
		}
		if(svcPage==2)
		{
			//第三页: 1 进制转换, 2 随机生成器, 3 批量重命名, 4 文本处理套件
			if(tmppp=="1") tmppp="2";
			else if(tmppp=="2") tmppp="C";
			else if(tmppp=="3") tmppp="D";
			else if(tmppp=="4") tmppp="E";
		}
		if(svcPage==3)
		{
			//第四页: 1 重复文件查找, 2 网络小工具
			if(tmppp=="1") tmppp="F";
			else if(tmppp=="2") tmppp="G";
		}
		if(tmppp=="0")
		{
			ClearEntryPoint();   //已经回到菜单层, 没有"断点"可言了
			clearScreen();
			goto main;
		}
		else if(tmppp=="1")
		{
			SetEntryPoint("winmanager");
			WinManager();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="2")
		{
			SetEntryPoint("bin_to_dec");
			bin_to_dec();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="3")
		{
			SetEntryPoint("base64");
			base64_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="4")
		{
			SetEntryPoint("clock");
			clock_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="5")
		{
			SetEntryPoint("md5");
			md5_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="6")
		{
			SetEntryPoint("textcodec");
			textcodec_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="7")
		{
			SetEntryPoint("unitconv");
			unitconv_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="8")
		{
			SetEntryPoint("system-info");
			system_info_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="9")
		{
			SetEntryPoint("regtest");
			regtest_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="A"||tmppp=="a")
		{
			SetEntryPoint("diffcheck");
			diffcheck_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="B"||tmppp=="b")
		{
			SetEntryPoint("sha");
			sha_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="C"||tmppp=="c")
		{
			SetEntryPoint("randgen");
			randgen_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="D"||tmppp=="d")
		{
			SetEntryPoint("batchrename");
			batchrename_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="E"||tmppp=="e")
		{
			SetEntryPoint("texttools");
			texttools_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="F"||tmppp=="f")
		{
			SetEntryPoint("dupfind");
			dupfind_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}
		else if(tmppp=="G"||tmppp=="g")
		{
			SetEntryPoint("nettools");
			nettools_main();
			ClearEntryPoint();
			clearScreen();
			goto SERVICES;
		}

		else
		{
			goto SERVICES;
		}
	}
	if(1==2)
	{
		help_kuaisuxiufu:
		clearScreen();
		cout<<Z("初始化功能已经准备就绪了!","The initialization is ready.")<<'\n';
		cout<<Z("重要提示: ","Important: ")<<'\n';
		cout<<Z("是否继续?如果继续, 你的离线账号信息和储存历史记录都将被清除!","Continue? Your offline account and stored history will be erased!")<<'\n';
		cout<<"1.yes"<<'\n';
		cout<<"2.no"<<'\n';
		string tmp1;
		tmp1=PressTest("1 2");
		if(tmp1!="1")
		{
			clearScreen();
			goto main;
		}
		clearScreen();
		cout<<Z("为了防止误操作, 如果您真的要初始化，请输入如下文字: ","To prevent mistakes, type the following text if you really want to initialize: ")<<'\n';
		cout<<"iwanttodoit" <<'\n';
		string surecin;
		ccb();
		cin>>surecin;
		if(surecin!="iwanttodoit")
		{
			clearScreen();
			cout<<Z("您没有正确输入! 正在返回...","Incorrect input. Going back...");
			Sleep(2000);
			goto help_kuaisuxiufu;
		}
		clearScreen();
		RunFullInitialize();
		//读取新变量
		ReadVariable(); 
	    cout<<Z("初始化完成!即将返回首页...","Initialization complete. Returning home...")<<'\n';
	    Sleep(2000);
	    goto main;
	}
}
