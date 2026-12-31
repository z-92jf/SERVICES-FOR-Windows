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

/*
模块: setting - 软件设置工具
职责: 设置中心
说明: 本模块负责应用的设置中心相关服务
 */

#include "setting.h"
#include "settingio.h"

//语言选择
//注意: 这里的选项固定用"中文 / English"双语显示, 不跟随 g_lang,
//      否则用户切错语言后会看不懂怎么切回来
void setLanguage()
{
    while(true)
    {
        clearScreen();
        cout<<"Language / 语言:"<<'\n';
        cout<<"-----------------------------"<<'\n';
        cout<<"1. 中文 (Chinese)"<<'\n';
        cout<<"2. English"<<'\n';
        cout<<"0. Back / 返回"<<'\n';
        string choice=PressTest("0 1 2");
        if(choice=="0")
        {
            return ;
        }
        if(choice=="1")
        {
            g_lang="zh_cn";
        }
        else if(choice=="2")
        {
            g_lang="en";
        }
        else
        {
            continue;
        }
        //写进 settings.ini 的 [general] language
        //(out 目录和 ini 文件不存在时, SetSetting 内部会自动建好)
        SetSetting("general","language",g_lang);
        clearScreen();
        //写完之后读回来核对一次: 只有真的存住了(不是磁盘只读/被占用)才报"已保存"
        if(GetSetting("general","language","")==g_lang)
        {
            cout<<Z("语言已切换为中文, 设置已保存。","Language switched to English. Setting saved.")<<'\n';
        }
        else
        {
            cout<<Z("语言已切换, 但保存设置失败, 下次启动会恢复为中文。",
                    "Language switched, but saving the setting failed. It will reset to Chinese on next launch.")<<'\n';
        }
        Sleep(1800);
        return ;
    }
}

//内置屏幕键盘开关
//作用: 打开后, 屏幕底部会画一个可以用鼠标点的键盘。
//      当前页面能用到的键画亮色, 用不到的画暗色而且点不动。
//      没有实体键盘、或者用触摸屏操作的用户需要打开它。
//说明: 这个键盘会占掉窗口底部 6 行; 窗口太矮时不会画出来。
void setVKB()
{
    while(true)
    {
        clearScreen();
        cout<<Z("内置屏幕键盘","On-screen keyboard")<<'\n';
        cout<<"-----------------------------"<<'\n';
        cout<<Z("当前状态: ","Current: ");
        if(g_isVKB==1)
        {
            cout<<Z("已开启","On")<<'\n';
        }
        else
        {
            cout<<Z("已关闭","Off")<<'\n';
        }
        cout<<'\n';
        cout<<Z("开启后, 屏幕底部会出现一个可以用鼠标点击的键盘。",
               "When on, a clickable keyboard appears at the bottom of the screen.")<<'\n';
        cout<<Z("当前页面能用到的键会高亮, 用不到的键变暗而且点不动。",
               "Keys usable on the current page are highlighted; the rest are dimmed and inactive.")<<'\n';
        cout<<Z("没有实体键盘、或用触摸屏操作时, 请开启这一项。",
               "Turn this on if you have no physical keyboard or use a touch screen.")<<'\n';
        cout<<'\n';
        cout<<Z("1.开启  2.关闭  0.返回","1. Turn on   2. Turn off   0. Back")<<'\n';
        string choice=PressTest("0 1 2");
        if(choice=="0")
        {
            return ;
        }
        if(choice=="1")
        {
            g_isVKB=1;
        }
        else if(choice=="2")
        {
            g_isVKB=0;
        }
        else
        {
            continue;
        }
        //写进 settings.ini 的 [general] is_vkb
        SetSetting("general","is_vkb",g_isVKB==1?"1":"0");
        clearScreen();
        //读回来核对一次, 确认真的落盘了
        if(GetSetting("general","is_vkb","0")==(g_isVKB==1?"1":"0"))
        {
            cout<<Z("设置已保存。","Saved.")<<'\n';
        }
        else
        {
            cout<<Z("设置已切换, 但保存失败, 下次启动会恢复。",
                   "Switched, but saving failed. It will reset on next launch.")<<'\n';
        }
        Sleep(1500);
        return ;
    }
}

//启动方式
//作用: 决定程序跑在哪种窗口里。
//      cmd              = 就用当前控制台窗口, 不切换(以前双击启动就是这样)
//      powershell       = 换成 PowerShell 窗口(默认)
//      powershell_admin = 换成管理员身份的 PowerShell 窗口, 会弹权限确认(UAC)
//说明: 这一项改完要下次启动才生效 —— 窗口在进程创建时就定了, 运行中换不了。
void setStartWay()
{
    while(true)
    {
        clearScreen();
        cout<<Z("启动方式","Launch mode")<<'\n';
        cout<<"-----------------------------"<<'\n';
        cout<<Z("当前: ","Current: ");
        string now=GetSetting("general","start_way","powershell");
        if(now=="cmd")
        {
            cout<<Z("cmd 窗口","cmd window")<<'\n';
        }
        else if(now=="powershell_admin")
        {
            cout<<Z("PowerShell 管理员","PowerShell (admin)")<<'\n';
        }
        else
        {
            cout<<"PowerShell"<<'\n';
        }
        cout<<'\n';
        cout<<Z("1. cmd 窗口            直接用当前控制台窗口, 不切换",
               "1. cmd window           stay in the current console window")<<'\n';
        cout<<Z("2. PowerShell          换成 PowerShell 窗口(推荐)",
               "2. PowerShell           switch to a PowerShell window (recommended)")<<'\n';
        cout<<Z("3. PowerShell 管理员   换成管理员身份的 PowerShell, 会弹权限确认",
               "3. PowerShell (admin)   switch to an elevated PowerShell; UAC will prompt")<<'\n';
        cout<<Z("0. 返回","0. Back")<<'\n';
        cout<<'\n';
        cout<<Z("说明: 这一项改完要下次启动才生效。",
               "Note: this takes effect on the next launch.")<<'\n';
        string choice=PressTest("0 1 2 3");
        if(choice=="0")
        {
            return ;
        }
        string value;
        if(choice=="1")
        {
            value="cmd";
        }
        else if(choice=="2")
        {
            value="powershell";
        }
        else if(choice=="3")
        {
            value="powershell_admin";
        }
        else
        {
            continue;
        }
        //写进 settings.ini 的 [general] start_way
        SetSetting("general","start_way",value);
        clearScreen();
        //读回来核对一次, 确认真的落盘了
        if(GetSetting("general","start_way","powershell")==value)
        {
            cout<<Z("设置已保存, 下次启动生效。","Saved. Takes effect on the next launch.")<<'\n';
            if(value=="powershell_admin")
            {
                cout<<Z("提示: 下次启动会弹一次权限确认, 取消的话就按普通方式运行。",
                       "Tip: the next launch will ask for elevation. Cancel it and the program runs normally.")<<'\n';
            }
        }
        else
        {
            cout<<Z("设置已切换, 但保存失败, 下次启动会恢复。",
                   "Switched, but saving failed. It will reset on next launch.")<<'\n';
        }
        Sleep(1800);
        return ;
    }
}

//=================== 账号配置 ===================
//把"记住登录"和"清除登录信息"放到设置里 —— 这两件事原来只能在登录页面上做,
//想改回来还得先退登, 绕一大圈。
static void setAccountConfig()
{
    while(true)
    {
        string now=GetSetting("account","auto_login_flag","0");
        string savedUser=GetSetting("account","auto_login_user","");

        PageFrame pg;
        pg.Add(string(Z("自动登录: ","Auto sign-in: "))+((now=="1")?Z("已开启","on"):Z("已关闭","off")));
        if(savedUser.empty())
        {
            pg.Add(Z("已保存的账号: (无)","Saved account: (none)"));
        }
        else
        {
            pg.Add(string(Z("已保存的账号: ","Saved account: "))+savedUser);
        }
        pg.Blank();
        pg.Add(Z("1.开启 / 关闭自动登录","1. Turn auto sign-in on / off"));
        pg.Add(Z("2.清除已保存的登录信息","2. Clear the saved sign-in data"));
        pg.Blank();
        pg.Add(Z("0.返回","0. Back"));
        pg.Draw(Z("账号配置","Account settings"));

        string c=PressTest("0 1 2");
        if(c=="0")
        {
            return;
        }
        if(c=="1")
        {
            if(now=="1")
            {
                SetSetting("account","auto_login_flag","0");
                SetSetting("account","auto_login_user","");
                SetSetting("account","auto_login_hash","");
                //内存里那两个也要跟着清, 否则这次运行期间还会拿旧的去自动登录
                lastuserflag=false;
                lastusername="";
                lastpasshash="";
                clearScreen();
                cout<<Z("已关闭自动登录, 并清除保存的信息。","Auto sign-in turned off; saved data cleared.")<<'\n';
            }
            else
            {
                if(savedUser.empty())
                {
                    clearScreen();
                    cout<<Z("还没有保存过账号。请在登录时选中\"保存登录记录\", 下次才会自动登录。",
                            "No account saved yet. Tick \"remember me\" when signing in next time.")<<'\n';
                }
                else
                {
                    SetSetting("account","auto_login_flag","1");
                    lastuserflag=true;
                    clearScreen();
                    cout<<Z("已开启自动登录。","Auto sign-in turned on.")<<'\n';
                }
            }
            Sleep(1800);
            continue;
        }
        if(c=="2")
        {
            SetSetting("account","auto_login_flag","0");
            SetSetting("account","auto_login_user","");
            SetSetting("account","auto_login_hash","");
            lastuserflag=false;
            lastusername="";
            lastpasshash="";
            clearScreen();
            cout<<Z("已清除保存的登录信息。账号本身不受影响。",
                    "Saved sign-in data cleared. Your account itself is untouched.")<<'\n';
            Sleep(1800);
            continue;
        }
    }
}

//=================== 断点恢复开关 ===================
//快速启动开关: 开了就跳过启动画面和启动检查
static void setFastStart()
{
    while(true)
    {
        clearScreen();
        cout<<Z("快速启动","Fast start")<<'\n';
        cout<<"-----------------------------"<<'\n';
        cout<<Z("当前: ","Current: ");
        if(GetSetting("general","fast_start","0")=="1")
        {
            cout<<Z("已开启","On")<<'\n';
        }
        else
        {
            cout<<Z("已关闭","Off")<<'\n';
        }
        cout<<'\n';
        cout<<Z("开启后会跳过启动画面和启动检查, 直接进主界面。",
               "When on, the splash screen and startup checks are skipped.")<<'\n';
        cout<<Z("副作用: 配置文件或外部程序缺失时不再提醒, 可能一进功能就报错。",
               "Side effect: missing config or program files are no longer reported up front.")<<'\n';
        cout<<'\n';
        cout<<Z("1. 开启","1. On")<<'\n';
        cout<<Z("2. 关闭","2. Off")<<'\n';
        cout<<Z("0. 返回","0. Back")<<'\n';
        string choice=PressTest("0 1 2");
        if(choice=="0")
        {
            return ;
        }
        string value=(choice=="1")?"1":"0";
        SetSetting("general","fast_start",value);
        clearScreen();
        if(GetSetting("general","fast_start","0")==value)
        {
            cout<<Z("设置已保存, 下次启动生效。","Saved. Takes effect on the next launch.")<<'\n';
        }
        else
        {
            cout<<Z("保存失败, 下次启动会恢复原值。","Saving failed. The old value will be used.")<<'\n';
        }
        Sleep(1500);
        return ;
    }
}

//点窗口右上角 X 时的行为
static void setAfterClose()
{
    while(true)
    {
        clearScreen();
        cout<<Z("关闭窗口时","When closing the window")<<'\n';
        cout<<"-----------------------------"<<'\n';
        cout<<Z("当前: ","Current: ");
        string now=GetSetting("general","after_close","normal");
        if(now=="smallest")
        {
            cout<<Z("最小化","Minimize")<<'\n';
        }
        else if(now=="under")
        {
            cout<<Z("最小化到托盘","Minimize to tray")<<'\n';
        }
        else
        {
            cout<<Z("正常关闭","Close normally")<<'\n';
        }
        cout<<'\n';
        cout<<Z("1. 正常关闭        点 X 直接退出程序",
               "1. Close normally   the X button exits the program")<<'\n';
        cout<<Z("2. 最小化          点 X 后用最小化窗口重新打开",
               "2. Minimize         the X button reopens the program minimized")<<'\n';
        cout<<Z("3. 最小化到托盘    点 X 后留在系统托盘, 双击图标恢复",
               "3. Minimize to tray the X button leaves an icon in the system tray; double-click it to restore")<<'\n';
        cout<<Z("0. 返回","0. Back")<<'\n';
        cout<<'\n';
        cout<<Z("说明: 控制台窗口的关闭按钮由系统直接处理, 程序拦不住。",
               "Note: the console window close button is handled by the system and cannot be intercepted.")<<'\n';
        cout<<Z("      选 2 / 3 时会由 trayhost.exe 接管, 所以它必须和主程序放在一起。",
               "      Options 2 and 3 are handled by trayhost.exe, which must sit next to the main program.")<<'\n';
        string choice=PressTest("0 1 2 3");
        if(choice=="0")
        {
            return ;
        }
        string value;
        if(choice=="1")
        {
            value="normal";
        }
        else if(choice=="2")
        {
            value="smallest";
        }
        else if(choice=="3")
        {
            value="under";
        }
        else
        {
            continue;
        }
        SetSetting("general","after_close",value);
        clearScreen();
        if(GetSetting("general","after_close","normal")==value)
        {
            cout<<Z("设置已保存。","Saved.")<<'\n';
            if(value!="normal")
            {
                //托盘程序不在就直接说清楚, 免得用户以为点 X 能留住窗口
                string host=GetExecutableDirWithDoubleSlash()+"\\trayhost.exe";
                if(GetFileAttributesA(host.c_str())==INVALID_FILE_ATTRIBUTES)
                {
                    cout<<Z("警告: 同目录下找不到 trayhost.exe, 这一项现在不生效。",
                           "Warning: trayhost.exe is missing, so this option has no effect right now.")<<'\n';
                }
            }
        }
        else
        {
            cout<<Z("保存失败, 下次启动会恢复原值。","Saving failed. The old value will be used.")<<'\n';
        }
        Sleep(1800);
        return ;
    }
}

static void setEntryPoint()
{
    while(true)
    {
        bool on=EntryPointEnabled();
        string pos=GetEntryPoint();

        PageFrame pg;
        pg.Add(string(Z("断点恢复: ","Resume position: "))+(on?Z("已开启","on"):Z("已关闭","off")));
        pg.Add(string(Z("当前记录: ",     "Current record: "))+((pos.empty())?Z("(无)","(none)"):pos));
        pg.Blank();
        pg.Add(Z("开启后, 进入每个功能时会记下位置; 下次打开会问你要不要回到那里。",
                 "When on, the app remembers where you were and offers to go back next time."));
        pg.Add(Z("最多记到功能主界面, 不会记到输入到一半的内容。",
                 "Only the tool itself is remembered, not what you were typing."));
        pg.Add(Z("回到主菜单或 Win工具箱 时自动清除记录。",
                 "The record is cleared once you are back at the main menu or the Win toolbox."));
        pg.Blank();
        pg.Add(Z("1.开启 / 关闭","1. Turn on / off"));
        pg.Add(Z("2.清除当前记录","2. Clear the current record"));
        pg.Blank();
        pg.Add(Z("0.返回","0. Back"));
        pg.Draw(Z("断点恢复 (Beta)","Resume position (Beta)"));

        string c=PressTest("0 1 2");
        if(c=="0")
        {
            return;
        }
        if(c=="1")
        {
            SetSetting("general","entry_point_flag",on?"0":"1");
            if(on)
            {
                SetSetting("general","entry_point","");   //关了就别留着旧记录
            }
            clearScreen();
            cout<<(on?Z("断点恢复已关闭。","Resume position turned off.")
                     :Z("断点恢复已开启。","Resume position turned on."))<<'\n';
            Sleep(1500);
            continue;
        }
        if(c=="2")
        {
            SetSetting("general","entry_point","");
            clearScreen();
            cout<<Z("记录已清除。","Record cleared.")<<'\n';
            Sleep(1500);
            continue;
        }
    }
}

//=================== 第一层: 基本信息 / 通用 / 账号与安全性 ===================
static void setBasicInfo()
{
	while(true)
	{
		PageFrame pg;
		pg.Add(Z("1.版本信息","1. Version info"));
		pg.Add(Z("2.关于我们","2. About us"));
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("基本信息","Basic info"));

		string c=PressTest("0 1 2");
		if(c=="1")
		{
			ShowVersionInfo();
			continue;
		}
		if(c=="2")
		{
			ShowAboutUs();
			continue;
		}
		if(c=="0")
		{
			return;
		}
	}
}

static void setGeneral()
{
	while(true)
	{
		PageFrame pg;
		pg.Add(Z("1.语言设置","1. Language"));
		pg.Add(Z("2.屏幕键盘支持","2. On-screen keyboard"));
		pg.Add(Z("3.启动方式","3. Launch mode"));
		pg.Add(Z("4.快速启动","4. Fast start"));
		pg.Add(Z("5.关闭窗口时的行为","5. Close button behaviour"));
		pg.Add(Z("6.断点恢复 (Beta)","6. Resume position (Beta)"));
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("通用","General"));

		string choice=PressTest("0 1 2 3 4 5 6");
		if(choice=="1")
		{
			setLanguage();
			continue;
		}
		if(choice=="2")
		{
			setVKB();
			continue;
		}
		if(choice=="3")
		{
			setStartWay();
			continue;
		}
		if(choice=="4")
		{
			setFastStart();
			continue;
		}
		if(choice=="5")
		{
			setAfterClose();
			continue;
		}
		if(choice=="6")
		{
			setEntryPoint();
			continue;
		}
		if(choice=="0")
		{
			return;
		}
	}
}

static void setAccountSecurity()
{
	while(true)
	{
		PageFrame pg;
		pg.Add(Z("1.账号配置","1. Account settings"));
		if(IsLogFlag==1)
		{
			pg.Add(Z("2.账户管理","2. Account management"));
		}
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("账号与安全性","Account & security"));

		string choice=PressTest(IsLogFlag==1?"0 1 2":"0 1");
		if(choice=="1")
		{
			setAccountConfig();
			continue;
		}
		if(choice=="2"&&IsLogFlag==1)
		{
			//账户管理要用到主菜单那段逻辑(密码校验/改名/改密/删号),
			//这里只留标志, 回到主菜单后自动走原来的分支
			g_afterSettingAccount=true;
			return;
		}
		if(choice=="0")
		{
			return;
		}
	}
}

void setting()
{
	while(true)
	{
		PageFrame pg;
		pg.Add(Z("1.基本信息","1. Basic info"));
		pg.Add(Z("2.通用","2. General"));
		pg.Add(Z("3.账号与安全性","3. Account & security"));
		pg.Add(Z("4.导出 / 导入设置","4. Export / import settings"));
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("设置中心","Settings"));

		string choice=PressTest("0 1 2 3 4");
		if(choice=="1")
		{
			setBasicInfo();
			continue;
		}
		if(choice=="2")
		{
			setGeneral();
			continue;
		}
		if(choice=="3")
		{
			setAccountSecurity();
			continue;
		}
		if(choice=="4")
		{
			settingio_main();
			continue;
		}
		if(choice=="0")
		{
			return;
		}
	}
}
