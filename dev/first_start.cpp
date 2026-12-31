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

/**首次启动配置的开关放在 out\settings.ini 的 [general] first_start_done 里。
   1 = 已经走过首次配置, 0 或缺失 = 还没走过。
   (1.1.3 之前是 out\variable\first_start_flag.txt 里写 true/false, 现已并入 settings.ini) */

#include "first_start.h"

//把标记写成指定内容(内部用)
static void WriteFirstStartFlag(bool done)
{
    SetSetting("general","first_start_done",done?"1":"0");
}

//重置标记: 让下次启动重新走首次配置
void ResetFirstStartFlag()
{
    WriteFirstStartFlag(false);
}

//检查并执行首次启动配置
//只有标记明确等于 "1" 才算配置过; 缺失/为空/内容异常 都当作首次启动
bool CheckFirstStart()
{
    if(GetSetting("general","first_start_done","0")=="1")
    {
        //已配置过，无需执行
        return false;
    }
    first_start();
    WriteFirstStartFlag(true);
    return true;
}

void first_start()
{
    cout<<Z("你好！ 欢迎使用SERVICES FOR Windows！","Hello! Welcome to SERVICES FOR Windows!")<<'\n';
    Sleep(1500);
    cout<<Z("接下来，我们将进行首次启动配置。","Next, we will go through the first-start setup.")<<'\n';
    Sleep(1500);
    cout<<Z("请按照提示完成配置。","Please follow the prompts to finish it.")<<'\n';
    Sleep(1500);
    cout<<Z("配置完成后，您将能够使用SERVICES FOR Windows的全部功能。","Once done, all SERVICES FOR Windows features will be available to you.")<<'\n';
    Sleep(3000);
    clearScreen();
    cout<<Z("一、基础设置","1. Basic settings")<<'\n';
    Sleep(1500);
    clearScreen();
    cout<<Z("请选择你最常用的语言  Please select your most commonly used language","Please select your most commonly used language")<<'\n';
    cout<<Z("(如果中文显示错误请选择英文)(If Chinese is displayed incorrectly, please select English)","(If Chinese is displayed incorrectly, please select English)")<<'\n';
    cout<<Z("1. 中文(简体)  2. English","1. Chinese (Simplified)  2. English")<<'\n';
    string test1=PressTest("1 2");
    if(test1=="1")
    {
        SetSetting("general","language","zh_cn");
        g_lang="zh_cn";
    }
    else if(test1=="2")
    {
        SetSetting("general","language","en");
        g_lang="en";
    }
    clearScreen();
    cout<<Z("请选择是否使用内置屏幕键盘(适合鼠标交互/触控屏)","Please select whether to use the built-in on-screen keyboard (suitable for mouse interaction/touch screen)")<<'\n';
    cout<<Z("1. 开启  2. 关闭","1. Enable  2. Disable")<<'\n';
    test1=PressTest("1 2");
    if(test1=="1")
    {
        SetSetting("general","is_vkb","1");
        g_isVKB=1;
    }
    else if(test1=="2")
    {
        SetSetting("general","is_vkb","0");
        g_isVKB=0;
    }
    clearScreen();
    cout<<Z("请选择你喜欢的启动方式","Please choose your favorie staring way")<<'\n';
    cout<<Z("1. cmd窗口启动  2. powershell窗口启动(推荐)  3. powershell+管理员窗口启动","1. Start in cmd window  2. Start in powershell window (recommended)  3. Start in powershell+admin window")<<'\n';
    test1=PressTest("1 2 3");
    if(test1=="1")
    {
        SetSetting("general","start_way","cmd");
    }
    else if(test1=="2")
    {
        SetSetting("general","start_way","powershell");
    }
    else if(test1=="3")
    {
        SetSetting("general","start_way","powershell_admin");
    }
    clearScreen();
    cout<<Z("熟悉操作","Getting used to the controls")<<'\n';
    Sleep(1500);
    clearScreen();
    cout<<Z("在接下来的操作中，您将熟悉SERVICES FOR Windows的基本操作。","In the next steps you will get used to the basic controls of SERVICES FOR Windows.")<<'\n';
    Sleep(1500);
    cout<<Z("1.在SERVICES FOR Windows(以下简称本软件)中，你可以使用键盘按键完成任何操作。通常，您不需要键入回车键。(按下任意键继续)","1. In SERVICES FOR Windows (the app), every action is done with keyboard keys. Usually you do not need to press Enter. (Press any key to continue)")<<'\n';
    string test3=PressTest("ALL");
    /*cout<<'\n'<<Z("[提示: 本软件使用安全输入键盘, 你只可以输入字母或数字, 其它的按键均不能输入!","[Note: this app uses a safe input keyboard. Only letters and digits are accepted; other keys are ignored.")<<'\n';
	cout<<Z("如果您需要查看/隐藏原文本，请键入Ctrl ; 如果您输入完成, 请键入Enter ; \n如果您想删除上一个文本, 请键入Backspace ; 如果您想切换大写输入, 请键入Alt \n功能键(如Ctrl)请单击而非按住!!!!!! \n每个字母输入会有500ms的响应间隔","Press Ctrl to show/hide the original text; press Enter when you are done; \npress Backspace to delete the last character; press Alt to toggle upper case. \nPress function keys (such as Ctrl) once instead of holding them! \nEach key press has a 500 ms response interval.")<<'\n';
	cout<<'\n'<<Z("如果您看完了输入须知，请按任意键，进入沉浸式输入(安全输入)模式","When you have read this, press any key to enter safe input mode.") ;*/
    ereryi:
    clearScreen();
    cout<<Z("2.接下来，你将学习如何使用安全输入键盘。","2. Next, you will learn how to use the safe input keyboard.")<<'\n';
    Sleep(1500);
    cout<<Z("请输入 111 并回车(完成输入按键为 Enter )，以继续...","Type 111 and press Enter to continue...")<<'\n';
    Sleep(3000);
    string test4=CinString("name");
    if(test4!="111")
    {
        cout<<Z("输入错误！尝试更大的键入时间间隔或检查输入内容！","Wrong input! Try a longer interval between keys, or check what you typed.")<<'\n';
        Sleep(2000);
        goto ereryi;
    }
    ererer:
    clearScreen();
    cout<<Z("做的好！","Well done!")<<'\n';
    Sleep(1500);
    cout<<Z("在安全键盘中，你可以通过键盘上的 Alt 按键切换大小写！请不要按住 Shift 键！","In the safe keyboard, press Alt to toggle upper/lower case. Do not hold Shift.")<<'\n';
    Sleep(1500);
    cout<<Z("尝试输入：  abcABC123","Try typing:  abcABC123")<<'\n';
    Sleep(3000);
    string test5=CinString("name");
    if(test5!="abcABC123")
    {
        cout<<Z("输入错误！尝试更大的键入时间间隔或检查输入内容！","Wrong input! Try a longer interval between keys, or check what you typed.")<<'\n';
        Sleep(2000);
        goto ererer;
    }
    erersan:
    clearScreen();
    cout<<Z("做的好！","Well done!")<<'\n';
    Sleep(1500);
    cout<<Z("在安全键盘中，你可以按 Ctrl 键隐藏/显示输入时的密码。试一试按下它","In the safe keyboard, press Ctrl to hide or show what you type. Try it now.")<<'\n';
    Sleep(3000);
    string test6=PressTest("ALL");
    if(test6!="Ctrl"&&test6!="164"&&test6!="165")
    {
        cout<<Z("按键错误！","Wrong key!")<<'\n';
        Sleep(2000);
        goto erersan;
    }
    clearScreen();
    cout<<Z("恭喜你完成了首次启动配置！","Congratulations, you have finished the first-start setup!")<<'\n';
    Sleep(1500);
    cout<<Z("希望您使用愉快！感谢您支持加法工作室！","Enjoy the app, and thanks for supporting Additive Studio!")<<'\n';
    Sleep(3000);
    return ;
}
