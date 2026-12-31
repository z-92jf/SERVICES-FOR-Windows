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
模块: randgen - 随机生成器
职责: 具体实现见 randgen.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include <wincrypt.h>
#include "randgen.h"
using namespace std;

static string RgTrim(const string& s)
{
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	return s.substr(a,b-a+1);
}

//=================== 随机数 ===================

//用系统加密随机数填满 buf
static bool RandGenBytes(unsigned char* buf,size_t n)
{
	if(n==0)
	{
		return true;
	}
	HCRYPTPROV prov=0;
	if(!CryptAcquireContextW(&prov,NULL,NULL,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT))
	{
		return false;
	}
	BOOL ok=CryptGenRandom(prov,(DWORD)n,buf);
	CryptReleaseContext(prov,0);
	return ok!=FALSE;
}

//取 [0,n) 的均匀随机整数(拒绝采样, 避免取模偏差)
static bool RandBelow(int n,int& out)
{
	if(n<=0)
	{
		return false;
	}
	unsigned int limit=(unsigned int)(256-(256%n));
	while(true)
	{
		unsigned char b=0;
		if(!RandGenBytes(&b,1))
		{
			return false;
		}
		if((unsigned int)b<limit)
		{
			out=(int)(b%n);
			return true;
		}
	}
}

//从字符集里随机取一个字符
static bool RandPick(const string& set,char& out)
{
	int idx=0;
	if(set.empty()||!RandBelow((int)set.size(),idx))
	{
		return false;
	}
	out=set[idx];
	return true;
}

//=================== 对外函数 ===================

string RandGenPassword(int len,bool symbols)
{
	if(len<1)
	{
		return "";
	}
	static const char* UPPER="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	static const char* LOWER="abcdefghijklmnopqrstuvwxyz";
	static const char* DIGITS="0123456789";
	//符号不包含引号、反斜杠和空格, 避免复制后某些网站不认
	static const char* SYMBOLS="!@#$%^&*()-_=+[]{}:,.?";

	string upper=UPPER;
	string lower=LOWER;
	string digits=DIGITS;
	string syms=SYMBOLS;
	string all=upper+lower+digits+(symbols?syms:string(""));

	string out;
	//先每种至少放一个
	vector<string> groups;
	groups.push_back(upper);
	groups.push_back(lower);
	groups.push_back(digits);
	if(symbols)
	{
		groups.push_back(syms);
	}
	for(size_t g=0;g<groups.size()&&(int)out.size()<len;g++)
	{
		char ch=0;
		if(!RandPick(groups[g],ch))
		{
			return "";
		}
		out+=ch;
	}
	//剩下的从全字符集里补
	while((int)out.size()<len)
	{
		char ch=0;
		if(!RandPick(all,ch))
		{
			return "";
		}
		out+=ch;
	}
	//打乱顺序(Fisher-Yates)
	for(int i=(int)out.size()-1;i>0;i--)
	{
		int j=0;
		if(!RandBelow(i+1,j))
		{
			return "";
		}
		swap(out[i],out[j]);
	}
	return out;
}

string RandGenUuid()
{
	unsigned char b[16];
	if(!RandGenBytes(b,sizeof(b)))
	{
		return "";
	}
	//UUID v4: 第 7 字节高 4 位是版本号 4, 第 9 字节高 2 位固定为 10
	b[6]=(unsigned char)((b[6]&0x0F)|0x40);
	b[8]=(unsigned char)((b[8]&0x3F)|0x80);

	char buf[40];
	sprintf(buf,"%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
	        b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],
	        b[8],b[9],b[10],b[11],b[12],b[13],b[14],b[15]);
	return string(buf);
}

//=================== 界面 ===================

void randgen_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("随机生成器","Random generator")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<'\n';
		cout<<Z("1.随机密码","1. Random password")<<'\n';
		cout<<Z("2.UUID (v4)","2. UUID (v4)")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string pick=PressTest("0 1 2");
		if(pick=="0")
		{
			clearScreen();
			return;
		}

		if(pick=="1")
		{
			//--------------- 密码长度 ---------------
			int len=16;
			while(true)
			{
				clearScreen();
				cout<<Z("随机密码 - 长度","Random password - length")<<'\n';
				cout<<"-----------------------------"<<'\n';
				cout<<Z("请输入密码长度(8~64, 直接回车用 16): ","Enter password length (8-64, Enter for 16): ");
				string s=RgTrim(PressTest("Free"));
				if(s.empty())
				{
					len=16;
					break;
				}
				int v=atoi(s.c_str());
				if(v<8||v>64)
				{
					cout<<'\n'<<Z("长度要在 8~64 之间。","Length must be between 8 and 64.")<<'\n';
					Sleep(1200);
					continue;
				}
				len=v;
				break;
			}

			//--------------- 字符集 ---------------
			clearScreen();
			cout<<Z("随机密码 - 字符集","Random password - character set")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("1.字母 + 数字","1. Letters + digits")<<'\n';
			cout<<Z("2.字母 + 数字 + 符号","2. Letters + digits + symbols")<<'\n';
			cout<<Z("0.返回","0. Back")<<'\n';
			ccb();
			string cs=PressTest("0 1 2");
			if(cs=="0")
			{
				continue;
			}
			string pwd=RandGenPassword(len,cs=="2");

			clearScreen();
			cout<<Z("随机密码","Random password")<<'\n';
			cout<<"-----------------------------"<<'\n';
			if(pwd.empty())
			{
				cout<<'\n'<<Z("生成失败: 系统随机数不可用。","Generation failed: system RNG unavailable.")<<'\n';
				cout<<Z("按任意键返回","Press any key to return")<<'\n';
				PressTest();
				continue;
			}
			cout<<'\n'<<pwd<<'\n';
			cout<<'\n'<<Z("C.复制结果        Enter.返回","C. Copy result        Enter. Back")<<'\n';
			string ck=PressTest("C Enter");
			if(ck=="C"||ck=="c")
			{
				if(CopyToClipboard(pwd))
				{
					cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
				}
				else
				{
					cout<<Z("复制失败, 剪贴板被其它程序占用。","Copy failed; the clipboard is busy.")<<'\n';
				}
				Sleep(900);
			}
		}
		else if(pick=="2")
		{
			string uuid=RandGenUuid();
			clearScreen();
			cout<<Z("UUID (v4)","UUID (v4)")<<'\n';
			cout<<"-----------------------------"<<'\n';
			if(uuid.empty())
			{
				cout<<'\n'<<Z("生成失败: 系统随机数不可用。","Generation failed: system RNG unavailable.")<<'\n';
				cout<<Z("按任意键返回","Press any key to return")<<'\n';
				PressTest();
				continue;
			}
			cout<<'\n'<<uuid<<'\n';
			cout<<'\n'<<Z("C.复制结果        Enter.返回","C. Copy result        Enter. Back")<<'\n';
			string ck=PressTest("C Enter");
			if(ck=="C"||ck=="c")
			{
				if(CopyToClipboard(uuid))
				{
					cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
				}
				else
				{
					cout<<Z("复制失败, 剪贴板被其它程序占用。","Copy failed; the clipboard is busy.")<<'\n';
				}
				Sleep(900);
			}
		}
	}
}
