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
模块: bin_to_dec - 进制转换工具
职责: 十进制/任意进制互转(原 bin_to_dec 及其辅助函数)
说明: pzs/szp 为本模块内部辅助函数, 对外只暴露 bin_to_dec()
 */
#include "bin_to_dec.h"

long long pzs(int p,string s) //任意进制转十进制 
{
	long long ans=0;
    int len=s.length();
    for (int i=0;i<len;i++)
    {
        if(s[i]>='0'&&s[i]<='9')
        {
        	ans=ans*p+s[i]-'0';
		}
        else if(s[i]>='A'&&s[i]<='Z')
        {
            ans=ans*p+s[i]-'A'+10;
        }
        else if(s[i]>='a'&&s[i]<='z')
        {
            ans=ans*p+s[i]-'a'+10;   //小写也认, 免得手输 ff 被算成乱七八糟的数
        }
        else
        {
            ;   //既不是数字也不是字母: 直接忽略
        }
    }
    return ans;
}
string szp(int p,long long n)//十进制转任意进制
{
	if(n==0) 
    {
        return "0";
    }
    string ans;
    while(n) 
    {
        if(n%p<10)
        {
        	ans+=(n%p)+'0';
		}
        else
        {
            ans+=(n%p)-10+'A';
        }
        n/=p;
    }
    reverse(ans.begin(),ans.end());
    return ans;
} 
void bin_to_dec() // 进制转换归总函数 
{
	bin_to_dec:
	clearScreen();
	ccb();
	cout<<Z("欢迎使用进制转换工具!","Welcome to the base converter!")<<'\n';
	cout<<"------------------------------------------------"<<'\n';
	cout<<Z("重要提示: 本工具的数值大小限制-9.22x10^18 ~ 9.22x10^18 ,进制范围为2~36 ,\n超过限制可能导致结果错误/乱码!!!","Important: values must stay within -9.22x10^18 to 9.22x10^18, and bases must be 2-36. \nAnything outside these limits may produce wrong results or garbled output!")<<'\n';
	cout<<"------------------------------------------------"<<'\n';
	cout<<Z("a/1.十进制 -> 任意进制","a/1. Decimal -> any base")<<'\n';
	cout<<Z("b/2.任意进制 -> 十进制","b/2. Any base -> decimal")<<'\n';
	cout<<Z("c/3.任意进制 -> 任意进制","c/3. Any base -> any base")<<'\n'; 
	string in=PressTest("A B C 1 2 3");
	ccb();
	if(in=="a"||in=="A"||in=="1")
	{
		clearScreen();
		cout<<Z("请输入转换后的进制: ","Enter the target base: ")<<'\n';
		int p;
		p=ReadInt();
		cout<<Z("请输入一个十进制数: ","Enter a decimal number: ")<<'\n';
		long long n;
		n=ReadLong();
		clearScreen();
		result_zhuanhuan:
		clearScreen();
		cout<<Z("转换后的结果是: (按c复制结果, 按e回到工具菜单, 按b回到进制转换界面)","Result: (press c to copy, e for the tool menu, b to choose another conversion)")<<'\n';
		string result=szp(p,n);
		cout<<result;
		ccb();
		in=PressTest("C E B");
		if(in=="c"||in=="C")
		{
			if (CopyToClipboard(result))
			{
        		cout<<Z("内容成功复制到您的粘贴板!","Copied to your clipboard!")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan;
    		}
			else
			{
        		cout<<Z("因为一个未知的原因, 复制失败了","Copy failed for an unknown reason")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan;
    		}
		}
		else if(in=="e"||in=="E")
		{
			cout<<Z("感谢使用本工具","Thanks for using this tool")<<'\n';
		}
		else if(in=="b"||in=="B")
		{
			goto bin_to_dec;
		}
		else
		{
			goto result_zhuanhuan;
		}
	}
	else if(in=="b"||in=="B"||in=="2")
	{
		clearScreen();
		cout<<Z("请输入转换前的进制: ","Enter the source base: ")<<'\n';
		int p;
		p=ReadInt();
		cout<<Z("请输入一个","Enter a ")<<p<<Z("进制数: ","-base number: ")<<'\n';
		string n;
		n=ReadRadixString();   //逐字符读, 内置屏幕键盘也能输入
		clearScreen();
		result_zhuanhuan2:
		clearScreen();
		cout<<Z("转换后的结果是: (按c复制结果, 按e回到工具菜单, 按b回到进制转换界面)","Result: (press c to copy, e for the tool menu, b to choose another conversion)")<<'\n';
		string result=to_string(pzs(p,n));
		cout<<result;
		ccb();
		in=PressTest("C E B");
		if(in=="c"||in=="C")
		{
			if (CopyToClipboard(result))
			{
        		cout<<Z("内容成功复制到您的粘贴板!","Copied to your clipboard!")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan2;
    		}
			else
			{
        		cout<<Z("因为一个未知的原因, 复制失败了","Copy failed for an unknown reason")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan2;
    		}
		}
		else if(in=="e"||in=="E")
		{
			cout<<Z("感谢使用本工具","Thanks for using this tool")<<'\n';
		}
		else if(in=="b"||in=="B")
		{
			goto bin_to_dec;
		}
		else
		{
			goto result_zhuanhuan2;
		}
	}
	else if(in=="c"||in=="C"||in=="3")
	{
		clearScreen();
		cout<<Z("请输入转换前的进制: ","Enter the source base: ")<<'\n';
		int p1;
		p1=ReadInt();
		cout<<Z("请输入一个","Enter a ")<<p1<<Z("进制数: ","-base number: ")<<'\n';
		string n1;
		n1=ReadRadixString();   //逐字符读, 内置屏幕键盘也能输入
		long long t=pzs(p1,n1);
		cout<<Z("请输入转换后的进制: ","Enter the target base: ")<<'\n';
		int p2;
		p2=ReadInt();
		clearScreen();
		result_zhuanhuan3:
		clearScreen();
		cout<<Z("转换后的结果是: (按c复制结果, 按e回到工具菜单, 按b回到进制转换界面)","Result: (press c to copy, e for the tool menu, b to choose another conversion)")<<'\n';
		string result=szp(p2,t);
		cout<<result;
		ccb();
		in=PressTest("C E B");
		if(in=="c"||in=="C")
		{
			if (CopyToClipboard(result))
			{
        		cout<<Z("内容成功复制到您的粘贴板!","Copied to your clipboard!")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan3;
    		}
			else
			{
        		cout<<Z("因为一个未知的原因, 复制失败了","Copy failed for an unknown reason")<<'\n';
        		Sleep(2000);
        		goto result_zhuanhuan3;
    		}
		}
		else if(in=="e"||in=="E")
		{
			cout<<Z("感谢使用本工具","Thanks for using this tool")<<'\n';
		}
		else if(in=="b"||in=="B")
		{
			goto bin_to_dec;
		}
		else
		{
			goto result_zhuanhuan3;
		}
	}
	else
	{
		goto bin_to_dec;
	}
}
