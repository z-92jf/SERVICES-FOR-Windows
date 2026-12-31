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
模块: WinManager - Windows多功能管理器
职责: 100个Windows系统/网络/磁盘/账户等功能入口(原"外部程序-Windows管理")
说明: 菜单/危险操作判定/功能执行为本模块内部实现, 对外只暴露 WinManager()
 */
#include "WinManager.h"

//外部程序-Windows管理
vector<int> dangerousFunctions = {1, 2, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100};

bool isDangerous(int choice) {
    for(int func : dangerousFunctions) {
        if(func == choice) return true;
    }
    return false;
}

bool confirmAction(const string& actionName) {
    cout << Z("(._.)  警告: 您将要执行危险操作 - ","(._.)  Warning: you are about to perform a dangerous action - ") << actionName << endl;
    cout << Z("确定要继续吗?(y/n): ","Continue? (y/n): ");
    string confirm;
    confirm=PressTest("Y N");   //确认框只认 y/n, 键盘也只高亮这两个键
    return (confirm == "y" || confirm == "Y");
}

//按分类把 100 个功能分成 5 页, 每页 2 个分类。
//为什么要分页: 一次输出 60 行会远超窗口高度(通常 25~30 行), 光标被顶到可视区之外,
//内置屏幕键盘的输入回显就看不见了, 用户会以为"点了没反应"。
//版面控制在 17 行以内: 窗口 25 行时键盘占底部 6 行, 光标必须停在它上面。
void displayMenuPage(PageFrame& pg,int page)
{
    switch(page)
    {
        case 0:
            pg.Blank();
            pg.Add(Z("【系统控制功能】","【System control】"));
            pg.Add(Z("1. 立即关机                2. 立即重启","1. Shut down             2. Restart"));
            pg.Add(Z("3. 打开控制面板          4. 打开任务管理器","3. Control Panel          4. Task Manager"));
            pg.Add(Z("5. 打开注册表编辑器      6. 打开设备管理器","5. Registry Editor        6. Device Manager"));
            pg.Add(Z("7. 打开系统信息          8. 打开磁盘清理","7. System Info            8. Disk Cleanup"));
            pg.Add(Z("9. 打开计算器            10. 打开记事本","9. Calculator             10. Notepad"));

            pg.Blank();
            pg.Add(Z("【网络相关功能】","【Network】"));
            pg.Add(Z("11. 显示网络配置         12. 刷新DNS缓存","11. Network config        12. Flush DNS cache"));
            pg.Add(Z("13. 重置网络适配器       14. 显示网络连接","13. Reset adapter         14. Network connections"));
            pg.Add(Z("15. 打开网络和共享中心   16. 显示路由表","15. Network center        16. Routing table"));
            pg.Add(Z("17. 测试网络连接         18. 显示网络统计","17. Test connection       18. Network statistics"));
            pg.Add(Z("19. 释放IP地址           20. 续订IP地址","19. Release IP            20. Renew IP"));
            pg.Add(Z("21. 显示防火墙状态       22. 打开防火墙设置","21. Firewall status       22. Firewall settings"));

            break;

        case 1:
            pg.Blank();
            pg.Add(Z("【磁盘管理功能】","【Disk management】"));
            pg.Add(Z("23. 打开磁盘管理         24. 打开磁盘碎片整理","23. Disk Management       24. Defragment"));
            pg.Add(Z("25. 检查磁盘错误         26. 显示磁盘信息","25. Check disk            26. Disk info"));
            pg.Add(Z("27. 打开资源管理器       28. 显示驱动器列表","27. File Explorer         28. Drive list"));
            pg.Add(Z("29. 打开命令提示符       30. 打开PowerShell [输入 exit 退出]","29. Command Prompt        30. PowerShell [exit]"));

            pg.Blank();
            pg.Add(Z("【系统管理功能】","【System management】"));
            pg.Add(Z("31. 打开服务管理器       32. 打开事件查看器","31. Services              32. Event Viewer"));
            pg.Add(Z("33. 打开组策略编辑器     34. 打开本地安全策略","33. Group Policy          34. Security Policy"));
            pg.Add(Z("35. 打开性能监视器       36. 打开资源监视器","35. Performance Monitor   36. Resource Monitor"));
            pg.Add(Z("37. 打开系统配置         38. 打开Windows功能","37. System Config         38. Windows Features"));
            pg.Add(Z("39. 打开程序和功能       40. 打开Windows更新","39. Programs/Features     40. Windows Update"));

            break;

        case 2:
            pg.Blank();
            pg.Add(Z("【用户账户功能】","【User accounts】"));
            pg.Add(Z("41. 打开用户账户          42. 打开家长控制","41. User Accounts         42. Parental Controls"));
            pg.Add(Z("43. 更改用户账户控制设置  44. 打开凭据管理器","43. UAC settings          44. Credential Manager"));
            pg.Add(Z("45. 打开轻松使用设置      46. 打开个性化设置","45. Ease of Access        46. Personalization"));
            pg.Add(Z("47. 打开显示设置          48. 打开声音设置","47. Display settings      48. Sound settings"));
            pg.Add(Z("49. 打开电源选项          50. 打开鼠标设置","49. Power Options         50. Mouse settings"));

            pg.Blank();
            pg.Add(Z("【应用程序功能】","【Applications】"));
            pg.Add(Z("51. 打开画图工具          52. 打开WordPad","51. Paint                 52. WordPad"));
            pg.Add(Z("53. 打开截图工具          54. 打开录音机","53. Snipping Tool         54. Voice Recorder"));
            pg.Add(Z("55. 打开媒体播放器        56. 打开相机","55. Media Player          56. Camera"));
            pg.Add(Z("57. 打开邮件             58. 打开地图","57. Mail                  58. Maps"));
            pg.Add(Z("59. 打开商店             60. 打开Xbox","59. Microsoft Store       60. Xbox"));

            break;

        case 3:
            pg.Blank();
            pg.Add(Z("【开发工具功能】","【Developer tools】"));
            pg.Add(Z("61. 打开命令提示符(管理员) 62. 打开PowerShell(管理员)","61. CMD (admin)           62. PowerShell (admin)"));
            pg.Add(Z("63. 打开系统属性          64. 打开环境变量","63. System Properties     64. Env Variables"));
            pg.Add(Z("65. 打开ODBC数据源        66. 打开组件服务","65. ODBC Sources          66. Component Services"));
            pg.Add(Z("67. 打开打印管理          68. 打开字体设置","67. Print Management      68. Fonts"));
            pg.Add(Z("69. 打开默认程序          70. 打开区域设置","69. Default Programs      70. Region settings"));

            pg.Blank();
            pg.Add(Z("【系统信息功能】","【System information】"));
            pg.Add(Z("71. 显示系统版本          72. 显示计算机名","71. Windows version       72. Computer name"));
            pg.Add(Z("73. 显示用户名            74. 显示IP地址","73. Username              74. IP address"));
            pg.Add(Z("75. 显示MAC地址           76. 显示系统时间","75. MAC address           76. System time"));
            pg.Add(Z("77. 显示已安装更新        78. 显示启动项","77. Installed updates     78. Startup items"));
            pg.Add(Z("79. 显示进程列表          80. 显示服务列表","79. Process list          80. Service list"));

            break;

        case 4:
            pg.Blank();
            pg.Add(Z("【实用工具功能】","【Utilities】"));
            pg.Add(Z("81. 打开字符映射表        82. 打开数学输入面板","81. Character Map         82. Math Input Panel"));
            pg.Add(Z("83. 打开步骤记录器        84. 打开放大镜","83. Steps Recorder        84. Magnifier"));
            pg.Add(Z("85. 打开讲述人            86. 打开屏幕键盘","85. Narrator              86. On-Screen Keyboard"));
            pg.Add(Z("87. 打开粘滞键设置        88. 打开筛选键设置","87. Sticky Keys           88. Filter Keys"));
            pg.Add(Z("89. 打开高对比度设置      90. 打开颜色管理","89. High Contrast         90. Color Management"));

            pg.Blank();
            pg.Add(Z("【高级功能】","【Advanced】"));
            pg.Add(Z("91. 打开DirectX诊断工具   92. 打开Windows内存诊断","91. DirectX Diagnostic    92. Memory diagnostic"));
            pg.Add(Z("93. 打开系统还原          94. 打开备份和还原","93. System Restore        94. Backup and Restore"));
            pg.Add(Z("95. 打开BitLocker驱动器加密 96. 打开Windows Defender","95. BitLocker             96. Windows Defender"));
            pg.Add(Z("97. 打开远程桌面连接      98. 打开Windows功能启用/禁用","97. Remote Desktop        98. Win features on/off"));
            pg.Add(Z("99. 打开Windows激活       100. 打开Windows疑难解答","99. Windows Activation    100. Troubleshooter"));

            break;
        default:
            break;
    }

    pg.Blank();
    pg.Add(Z("第 ","Page ")+to_string(page+1)+Z(" / 5 页"," / 5"));
    pg.Add(Z("输入编号执行功能    N:下一页    P:上一页    0:离开",
             "Enter a number    N: next    P: previous    0: leave"));
}

//=================== 命令执行(不等子进程退出) ===================
//为什么需要这两个函数:
//  原来所有命令都直接 system(...), 而 system 会一直等到子进程结束。
//  打开记事本时, 只要不关掉它, 主程序就卡在那一行, 菜单也回不去。
//  改成用 start 启动之后, "启动"这个动作是瞬时的, 主程序立刻能刷新回菜单。

//打开程序 / 控制面板页面 / 系统工具 —— 不等待它被关闭
//例: notepad / taskmgr / services.msc / ms-settings:windowsupdate
//
//这里用 ShellExecute 而不是 system("start ..."):
//  system 要先起一个 cmd.exe, 再让 cmd 去 start, 实测光这一圈就要 300ms;
//  ShellExecute 直接把"打开这个文件/程序"交给系统外壳, 只要几十毫秒。
//  而且 .msc / .cpl / 协议(ms-settings:) 这些都不是 exe, 只有走外壳才认得。
static void RunProgram(const char* cmd)
{
	//ShellExecute 要求"程序"和"参数"分开传, 所以先按第一个空格拆开
	string s(cmd);
	size_t sp=s.find(' ');
	string file=(sp==string::npos)?s:s.substr(0,sp);
	string args=(sp==string::npos)?string(""):s.substr(sp+1);

	HINSTANCE r=ShellExecuteA(NULL,"open",file.c_str(),
	                           args.empty()?NULL:args.c_str(),
	                           NULL,SW_SHOWNORMAL);
	if((INT_PTR)r<=32)
	{
		//外壳认不出来(个别控制面板项会这样), 退回最原始的方式, 保证功能不丢
		string line=string("start \"\" ") + cmd;
		system(line.c_str());
	}
}

//执行会往控制台打文字的命令(ipconfig / netstat / ping 这类)
//说明: 这类命令的输出必须让人看得见, 所以给它单独开一个窗口跑;
//      输出完会停住等按键(pause), 用户看一眼再点掉。
//      主程序同样不等它 —— 那个窗口自己处理自己。
static void RunConsole(const char* cmd)
{
	string line = string("start \"\" cmd /c \"") + cmd + " & echo. & pause\"";
	system(line.c_str());
}

//关机 / 重启。restart=true 是重启。
//先给当前进程令牌打开 SE_SHUTDOWN_NAME 特权(本地登录的普通用户默认也有这个权限),
//再用 ExitWindowsEx 发出请求; 返回 false 表示系统拒绝了。
static bool DoShutdown(bool restart)
{
    HANDLE tok=NULL;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY,&tok))
    {
        return false;
    }
    TOKEN_PRIVILEGES tp;
    memset(&tp,0,sizeof(tp));
    tp.PrivilegeCount=1;
    LookupPrivilegeValueW(NULL,L"SeShutdownPrivilege",&tp.Privileges[0].Luid);
    tp.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED;
    AdjustTokenPrivileges(tok,FALSE,&tp,0,NULL,NULL);
    DWORD err=GetLastError();
    CloseHandle(tok);
    if(err!=ERROR_SUCCESS)
    {
        return false;
    }
    //EWX_FORCEIFHUNG: 只强行结束卡死的程序, 不丢正常程序的数据;
    //关机用 EWX_POWEROFF 才会真的断电(EWX_SHUTDOWN 只关系统不断电)
    DWORD flags=EWX_FORCEIFHUNG|(restart?EWX_REBOOT:EWX_POWEROFF);
    return ExitWindowsEx(flags,SHTDN_REASON_MAJOR_APPLICATION|SHTDN_REASON_MINOR_OTHER|SHTDN_REASON_FLAG_PLANNED)!=FALSE;
}

//返回值: true = 屏幕上有需要用户看清的提示(例如"暂不支持"), 主循环会停一下;
//        false = 命令已经交给系统去跑了, 直接刷新回菜单, 不等它
bool executeFunction(int choice) {
    bool needPause=false;   //默认不停, 执行完立刻回菜单
    switch(choice) {
        case 0:
            cout << Z("程序退出,再见!","Program exited. Goodbye!") << endl;
            Sleep(3000);
            exit(0);

        case 1: // 关机
            if(confirmAction(Z("立即关机","Shut down")))
            {
                if(!DoShutdown(false))
                {
                    cout<<Z("关机失败: 系统拒绝了请求 (可以试试以管理员身份运行本程序)。","Shutdown failed: the request was refused (try running as administrator).")<<endl;
                }
                needPause=true;
            }
            break;

        case 2: // 重启
            if(confirmAction(Z("立即重启","Restart")))
            {
                if(!DoShutdown(true))
                {
                    cout<<Z("重启失败: 系统拒绝了请求 (可以试试以管理员身份运行本程序)。","Restart failed: the request was refused (try running as administrator).")<<endl;
                }
                needPause=true;
            }
            break;

        case 3: RunProgram("control"); break;
        case 4: RunProgram("taskmgr"); break;
        case 5: RunProgram("regedit"); break;
        case 6: RunProgram("devmgmt.msc"); break;
        case 7: RunProgram("msinfo32"); break;
        case 8: RunProgram("cleanmgr"); break;
        case 9: RunProgram("calc"); break;
        case 10: RunProgram("notepad"); break;

        case 11: RunConsole("ipconfig /all"); break;
        case 12:
            if(confirmAction(Z("刷新DNS缓存","Flush DNS cache"))) RunConsole("ipconfig /flushdns");
            break;

        case 13:
            if(confirmAction(Z("重置网络适配器","Reset network adapter"))) RunConsole("netsh winsock reset");
            break;

        case 14: RunConsole("netstat -an"); break;
        case 15: RunProgram("control netconnections"); break;
        case 16: RunConsole("route print"); break;
        case 17: RunConsole("ping 8.8.8.8"); break;
        case 18: RunConsole("netstat -s"); break;
        case 19:
            if(confirmAction(Z("释放IP地址","Release IP address"))) RunConsole("ipconfig /release");
            break;

        case 20:
            if(confirmAction(Z("续订IP地址","Renew IP address"))) RunConsole("ipconfig /renew");
            break;

        case 21: RunConsole("netsh advfirewall show allprofiles"); break;
        case 22: RunProgram("WF.msc"); break;
        case 23: RunProgram("diskmgmt.msc"); break;
        case 24: RunProgram("dfrgui"); break;
        case 25: RunConsole("chkdsk"); break;
        case 26: RunConsole("wmic diskdrive list brief"); break;
        case 27: RunProgram("explorer"); break;
        case 28: RunConsole("wmic logicaldisk list brief"); break;
        case 29: RunProgram("cmd"); break;
        case 30: RunProgram("powershell"); break;

        case 31: RunProgram("services.msc"); break;
        case 32: RunProgram("eventvwr"); break;
        case 33: RunProgram("gpedit.msc"); break;
        case 34: RunProgram("secpol.msc"); break;
        case 35: RunProgram("perfmon"); break;
        case 36: RunProgram("resmon"); break;
        case 37: RunProgram("msconfig"); break;
        case 38: RunProgram("optionalfeatures"); break;
        case 39: RunProgram("appwiz.cpl"); break;
        case 40: RunProgram("ms-settings:windowsupdate"); break;

        case 41: RunProgram("netplwiz"); break;
        case 42: RunProgram("control parentalcontrols"); break;
        case 43: RunProgram("UserAccountControlSettings"); break;
        case 44: RunProgram("control keymgr.dll"); break;
        case 45: RunProgram("control easeofaccess"); break;
        case 46: RunProgram("control desktop"); break;
        case 47: RunProgram("control color"); break;
        case 48: RunProgram("mmsys.cpl"); break;
        case 49: RunProgram("powercfg.cpl"); break;
        case 50: RunProgram("main.cpl"); break;

        case 51: RunProgram("mspaint"); break;
        case 52: RunProgram("write"); break;
        case 53: RunProgram("snippingtool"); break;
        case 54: RunProgram("soundrecorder"); break;
        case 55: RunProgram("wmplayer"); break;
        case 56: RunProgram("microsoft.windows.camera:"); break;
        case 57: RunProgram("outlookmail:"); break;
        case 58: RunProgram("bingmaps:"); break;
        case 59: RunProgram("ms-windows-store:"); break;
        case 60: RunProgram("xbox:"); break;

        case 61: RunProgram("cmd /k"); break;
        case 62: RunProgram("powershell -NoExit"); break;
        case 63: RunProgram("sysdm.cpl"); break;
        case 64: RunProgram("rundll32 sysdm.cpl,EditEnvironmentVariables"); break;
        case 65: RunProgram("odbcad32"); break;
        case 66: RunProgram("dcomcnfg"); break;
        case 67: RunProgram("printmanagement.msc"); break;
        case 68: RunProgram("control fonts"); break;
        case 69: RunProgram("control /name Microsoft.DefaultPrograms"); break;
        case 70: RunProgram("intl.cpl"); break;

        case 71: RunProgram("winver"); break;
        case 72: RunConsole("hostname"); break;
        case 73: RunConsole("echo %username%"); break;
        case 74: RunConsole("ipconfig | findstr IPv4"); break;
        case 75: RunConsole("getmac"); break;
        case 76: RunConsole("time /t"); break;
        case 77: RunConsole("wmic qfe list brief"); break;
        case 78: RunConsole("wmic startup list brief"); break;
        case 79: RunConsole("tasklist"); break;
        case 80: RunConsole("sc query"); break;

        case 81: RunProgram("charmap"); break;
        case 82: RunProgram("mip"); break;
        case 83: RunProgram("psr"); break;
        case 84: RunProgram("magnify"); break;
        case 85: RunProgram("narrator"); break;
        case 86: RunProgram("osk"); break;
        case 87: RunProgram("control keyboard"); break;
        case 88: RunProgram("control access.cpl"); break;
        case 89: RunProgram("control color"); break;
        case 90: RunProgram("colorcpl"); break;

        case 91: RunProgram("dxdiag"); break;
        case 92: RunProgram("mdsched"); break;
        case 93: RunProgram("rstrui"); break;
        case 94: RunProgram("sdclt"); break;
        case 95: RunConsole("manage-bde"); break;
        case 96: RunProgram("windowsdefender:"); break;
        case 97: RunProgram("mstsc"); break;
        case 98: RunProgram("optionalfeatures"); break;
        case 99: RunProgram("slui 3"); break;
        case 100: RunProgram("msdt"); break;

        default:
            cout << Z("无效选择,请重新输入!","Invalid choice. Please try again.") << endl;
            needPause=true;
            break;
    }
    return needPause;
}

void WinManager()
{
	const int pageCount=5;   //每页 2 个分类, 100 项共 5 页
	int page=0;

    cout << Z("欢迎使用 Windows快捷方式","Welcome to Windows shortcuts") << endl;
    cout << Z("危险操作会有确认提示,请谨慎使用!","Dangerous actions ask for confirmation. Use with care!") << endl << endl;

    while(true) {
        PageFrame pg;
        displayMenuPage(pg,page);
        pg.Draw(Z("Windows 多功能管理器","Windows Multi-tool Manager"));

        ccb();
        cout << Z("请输入序号选择功能: ","Enter the function number: ");
        //这里用 ReadRadixString 而不是 ReadInt:
        //它同时接受数字和字母, 这样"输编号"和"N/P 翻页"能共用一个输入框;
        //内置屏幕键盘也一样能一位一位点出来。
        string input=ReadRadixString();

        if(input=="0") {
            cout << Z("正在离开...","Leaving...") << endl;
            break;
        }
        if(input=="N") {
            if(page<pageCount-1) {
                page++;
            }
            continue;
        }
        if(input=="P") {
            if(page>0) {
                page--;
            }
            continue;
        }

        int choice=atoi(input.c_str());
        if(choice<1||choice>100) {
            cout << Z("无效选择,请重新输入!","Invalid choice. Please try again.") << endl;
            Sleep(1500);
            continue;
        }

        //危险操作自己的确认提示在 executeFunction 内部, 这里不用再问一遍
        //执行完立刻刷新回菜单: 启动类命令不会等子进程退出(见 RunProgram),
        //所以打开记事本之后不用关掉它, 也能接着输下一个编号。
        //只有"暂不支持"这类纯文字提示才需要停下来让人看一眼。
        if(executeFunction(choice))
        {
            cout << endl << Z("按任意键继续...","Press any key to continue...") << endl;
            PressTest("ALL");
        }
        clearScreen();
    }

}
