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
模块: md5 - MD5 校验工具
职责: 具体实现见 md5.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "md5.h"
using namespace std;

//=================== MD5 核心(RFC 1321) ===================

struct Md5Ctx
{
	unsigned int state[4];      //A/B/C/D 四个寄存器
	unsigned long long total;   //已经吃进去的字节数
	unsigned char buffer[64];   //还没凑满 64 字节的尾巴
	unsigned int buflen;        //buffer 里现在有几个字节
};

//每轮用到的加法常数: floor(abs(sin(i+1)) * 2^32)
static const unsigned int MD5_K[64]=
{
	0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,
	0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
	0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,
	0x6b901122,0xfd987193,0xa679438e,0x49b40821,
	0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,
	0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
	0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,
	0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
	0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,
	0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
	0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,
	0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
	0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,
	0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
	0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,
	0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
};

//每一轮左移的位数
static const unsigned int MD5_S[64]=
{
	7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
	5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
	4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
	6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
};

static void Md5Init(Md5Ctx& c)
{
	c.state[0]=0x67452301;
	c.state[1]=0xefcdab89;
	c.state[2]=0x98badcfe;
	c.state[3]=0x10325476;
	c.total=0;
	c.buflen=0;
}

//把一个 64 字节的分组揉进四个寄存器
static void Md5Transform(unsigned int state[4],const unsigned char block[64])
{
	unsigned int x[16];
	for(int i=0;i<16;i++)
	{
		//小端: 低字节在前
		x[i]=(unsigned int)block[i*4]
			|((unsigned int)block[i*4+1]<<8)
			|((unsigned int)block[i*4+2]<<16)
			|((unsigned int)block[i*4+3]<<24);
	}

	unsigned int a=state[0],b=state[1],c=state[2],d=state[3];

	for(int i=0;i<64;i++)
	{
		unsigned int f,g;
		if(i<16)
		{
			f=(b&c)|((~b)&d);
			g=i;
		}
		else if(i<32)
		{
			f=(d&b)|((~d)&c);
			g=(5*i+1)%16;
		}
		else if(i<48)
		{
			f=b^c^d;
			g=(3*i+5)%16;
		}
		else
		{
			f=c^(b|(~d));
			g=(7*i)%16;
		}

		unsigned int tmp=d;
		d=c;
		c=b;
		//四步: 先加齐, 再循环左移, 最后并回 b
		unsigned int sum=a+f+MD5_K[i]+x[g];
		b=b+((sum<<MD5_S[i])|(sum>>(32-MD5_S[i])));
		a=tmp;
	}

	state[0]+=a;
	state[1]+=b;
	state[2]+=c;
	state[3]+=d;
}

//喂数据。可以反复调, 不用一次性给完(读文件就是一块一块喂的)
static void Md5Update(Md5Ctx& c,const unsigned char* p,size_t n)
{
	c.total+=n;
	size_t i=0;
	while(i<n)
	{
		unsigned int room=64-c.buflen;
		unsigned int take=(unsigned int)((n-i<room)?(n-i):room);
		memcpy(c.buffer+c.buflen,p+i,take);
		c.buflen+=take;
		i+=take;
		if(c.buflen==64)
		{
			Md5Transform(c.state,c.buffer);
			c.buflen=0;
		}
	}
}

//收尾: 补位 + 补上原始长度 + 输出 16 字节摘要
static void Md5Final(Md5Ctx& c,unsigned char out[16])
{
	//长度按"位"算, 所以乘 8
	unsigned long long bits=c.total*8;

	//补一个 0x80, 再补 0 直到总长 ≡ 56 (mod 64)
	unsigned char pad[64];
	memset(pad,0,sizeof(pad));
	pad[0]=0x80;
	unsigned int padLen=(c.buflen<56)?(56-c.buflen):(120-c.buflen);

	//原始长度, 8 字节小端
	unsigned char lenBytes[8];
	for(int i=0;i<8;i++)
	{
		lenBytes[i]=(unsigned char)((bits>>(8*i))&0xFF);
	}

	Md5Update(c,pad,padLen);
	Md5Update(c,lenBytes,8);

	for(int i=0;i<4;i++)
	{
		out[i*4]  =(unsigned char)(c.state[i]&0xFF);
		out[i*4+1]=(unsigned char)((c.state[i]>>8)&0xFF);
		out[i*4+2]=(unsigned char)((c.state[i]>>16)&0xFF);
		out[i*4+3]=(unsigned char)((c.state[i]>>24)&0xFF);
	}

	//算完把中间状态抹掉, 不给别人留痕迹
	memset(&c,0,sizeof(c));
}

//16 字节摘要转 32 位小写十六进制
static string Md5Hex(const unsigned char d[16])
{
	static const char* hexd="0123456789abcdef";
	string s;
	s.reserve(32);
	for(int i=0;i<16;i++)
	{
		s+=hexd[d[i]>>4];
		s+=hexd[d[i]&15];
	}
	return s;
}

//=================== 字符串与路径的小工具 ===================

//UTF-8 转 UTF-16。转不了(空串/编码坏掉)时返回空串
static wstring Utf8ToWide(const string& s)
{
	wstring w;
	if(s.empty())
	{
		return w;
	}
	int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(n<=0)
	{
		return w;
	}
	w.resize(n);
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
	return w;
}

//统一成小写, 并去掉空格 / 连字符 / 冒号, 让各种写法都能对上
static string NormalizeMd5Text(const string& s)
{
	string r;
	r.reserve(s.size());
	for(size_t i=0;i<s.size();i++)
	{
		char ch=s[i];
		if(ch==' '||ch=='\t'||ch=='\r'||ch=='\n'||ch=='-'||ch==':')
		{
			continue;
		}
		if(ch>='A'&&ch<='Z')
		{
			ch=(char)(ch-'A'+'a');
		}
		r+=ch;
	}
	return r;
}

//取文件大小(顺便挡掉文件夹)。path 是 UTF-8
static bool GetFileSizeUtf8(const string& path,unsigned long long& size)
{
	wstring wpath=Utf8ToWide(path);
	if(wpath.empty())
	{
		return false;
	}
	WIN32_FILE_ATTRIBUTE_DATA d;
	if(!GetFileAttributesExW(wpath.c_str(),GetFileExInfoStandard,&d))
	{
		return false;
	}
	if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
	{
		return false;
	}
	size=((unsigned long long)d.nFileSizeHigh<<32)|(unsigned long long)d.nFileSizeLow;
	return true;
}

//文件大小转成人看的形式
static string FormatSize(unsigned long long n)
{
	char buf[64];
	if(n<1024ULL)
	{
		sprintf(buf,"%llu B",n);
	}
	else if(n<1024ULL*1024ULL)
	{
		sprintf(buf,"%.1f KB",(double)n/1024.0);
	}
	else if(n<1024ULL*1024ULL*1024ULL)
	{
		sprintf(buf,"%.1f MB",(double)n/(1024.0*1024.0));
	}
	else
	{
		sprintf(buf,"%.2f GB",(double)n/(1024.0*1024.0*1024.0));
	}
	return string(buf);
}

//=================== 对外接口 ===================

string Md5File(const string& path,bool& ok)
{
	ok=false;
	if(path.empty())
	{
		return "";
	}

	wstring wpath=Utf8ToWide(path);
	if(wpath.empty())
	{
		return "";
	}

	//FILE_SHARE_READ|FILE_SHARE_WRITE: 只读打开, 但不锁死文件,
	//别的程序还照常能读写它(否则算一个大文件时会把人家卡住)
	HANDLE h=CreateFileW(wpath.c_str(),GENERIC_READ,
		FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return "";
	}

	//文件夹也打不开, 先拦掉 —— 否则 ReadFile 直接返回 0 字节,
	//最后会算成"空文件的 MD5", 看着像成功, 其实什么都没算
	DWORD attr=GetFileAttributesW(wpath.c_str());
	if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY))
	{
		CloseHandle(h);
		return "";
	}

	Md5Ctx c;
	Md5Init(c);

	//64KB 一块, 放堆上: 几百 MB 的文件也不会把内存吃满
	static const DWORD BUFSIZE=64*1024;
	vector<unsigned char> buf(BUFSIZE);

	bool readOk=true;
	while(true)
	{
		DWORD got=0;
		if(!ReadFile(h,&buf[0],BUFSIZE,&got,NULL))
		{
			readOk=false;
			break;
		}
		if(got==0)
		{
			break;   //到文件末尾了
		}
		Md5Update(c,&buf[0],(size_t)got);
	}

	CloseHandle(h);

	if(!readOk)
	{
		return "";
	}

	unsigned char digest[16];
	Md5Final(c,digest);
	ok=true;
	return Md5Hex(digest);
}

string Md5Text(const string& text)
{
	Md5Ctx c;
	Md5Init(c);
	if(!text.empty())
	{
		Md5Update(c,(const unsigned char*)text.data(),text.size());
	}
	unsigned char digest[16];
	Md5Final(c,digest);
	return Md5Hex(digest);
}

bool Md5Match(const string& actual,const string& expected)
{
	string a=NormalizeMd5Text(actual);
	string b=NormalizeMd5Text(expected);
	if(a.empty()||b.empty())
	{
		return false;
	}
	return a==b;
}

string Md5CleanPath(const string& raw)
{
	string s=raw;

	//去掉首尾空白(换行/制表符/空格)
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	s=s.substr(a,b-a+1);

	//去掉成对的引号: 从资源管理器拖进来、或者右键"复制为路径"都会带一对
	if(s.size()>=2)
	{
		char f=s[0];
		char l=s[s.size()-1];
		if((f=='"'&&l=='"')||(f=='\''&&l=='\''))
		{
			s=s.substr(1,s.size()-2);
			a=s.find_first_not_of(" \t");
			if(a==string::npos)
			{
				return "";
			}
			b=s.find_last_not_of(" \t");
			s=s.substr(a,b-a+1);
		}
	}

	return s;
}

//=================== 界面 ===================

//读一个文件路径。用户什么都不填直接回车时返回空串(= 放弃)
//用 PressTest("Free") 而不是 CinString: 后者只收字母数字, 路径里的 \ : . _ 都输不进去
static string AskFilePath()
{
	cout<<Z("输入文件路径","Enter the file path")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<Z("可以直接输入路径, 或按 Ctrl+V 粘贴；中文路径可以输入;",
	        "Type it directly, or press Ctrl+V to paste; Chinese paths are fine;")<<'\n';
	cout<<Z("也可直接从文件资源管理器中将文件拖拽到此",
	        "Dragging a file in also works; quotes around the path are removed.")<<'\n';
	cout<<Z("直接回车, 回到上一级","Press Enter with nothing to go back.")<<'\n';
	cout<<'\n';
	cout<<Z("文件路径: ","File path: ");
	string raw=PressTest("Free");
	return Md5CleanPath(raw);
}

void md5_main()
{
	while(true)
	{
		//--------------- 主菜单 ---------------
		clearScreen();
		cout<<Z("MD5 校验工具","MD5 Checksum Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<'\n';
		cout<<Z("1.计算文件 MD5","1. Compute file MD5")<<'\n';
		cout<<Z("2.核对文件 MD5","2. Verify file MD5")<<'\n';
		cout<<Z("3.计算并核对","3. Compute and verify")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string choose=PressTest("0 1 2 3");
		if(choose=="0")
		{
			clearScreen();
			return;
		}
		if(choose!="1"&&choose!="2"&&choose!="3")
		{
			continue;
		}

		//1.计算      -> 显示 MD5
		//2.核对      -> 不给值, 只说一致/不一致
		//3.计算+核对 -> 显示 MD5, 再和用户给的值比
		bool showValue=(choose=="1"||choose=="3");
		bool doVerify=(choose=="2"||choose=="3");

		//--------------- 输入路径 + 计算 ---------------
		string md5;
		bool got=false;

		while(true)
		{
			clearScreen();
			string path=AskFilePath();
			if(path.empty())
			{
				break;   //用户放弃
			}

			unsigned long long fsize=0;
			if(!GetFileSizeUtf8(path,fsize))
			{
				cout<<'\n'<<Z("文件未找到。","File not found.")<<'\n';
				cout<<Z("检查文件路径, 确认其非文件夹。",
				        "Check the path, and make sure it is not a folder.")<<'\n';
				cout<<'\n'<<Z("按任意键重新输入, 按 0 放弃。","Press any key to retry, or 0 to give up.")<<'\n';
				if(PressTest("0")=="0")
				{
					break;
				}
				continue;
			}

			cout<<'\n';
			cout<<Z("文件大小: ","Size: ")<<FormatSize(fsize)<<'\n';
			if(fsize>=256ULL*1024ULL*1024ULL)
			{
				cout<<Z("文件较大, 计算要几秒钟, 请勿关闭界面。",
				        "This file is large; computing takes a few seconds and the screen will not update meanwhile.")<<'\n';
			}
			else
			{
				cout<<Z("正在计算...","Computing...")<<'\n';
			}

			bool ok=false;
			string result=Md5File(path,ok);
			if(!ok)
			{
				cout<<'\n'<<Z("读取失败。","Failed to read the file.")<<'\n';
				cout<<Z("文件可能被其它程序占用, 或当前账户没有读取权限。",
				        "The file may be in use by another program, or this account has no read permission.")<<'\n';
				cout<<'\n'<<Z("按任意键重新输入, 按 0 放弃。","Press any key to retry, or 0 to give up.")<<'\n';
				if(PressTest("0")=="0")
				{
					break;
				}
				continue;
			}

			md5=result;
			got=true;
			break;
		}

		if(!got)
		{
			continue;   //没算成就回主菜单
		}

		//--------------- 显示结果 ---------------
		clearScreen();
		cout<<Z("MD5 校验工具","MD5 Checksum Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		if(showValue)
		{
			cout<<'\n';
			cout<<Z("MD5: ","MD5: ")<<md5<<'\n';

			//一键复制: 32 位十六进制手抄太容易错一位,
			//复制出去直接粘到官网或论坛里对比最省事
			cout<<'\n';
			cout<<Z("C.复制此MD5值        Enter.继续","C. Copy this MD5 value        Enter. Continue")<<'\n';
			string copyKey=PressTest("C Enter");
			if(copyKey=="C"||copyKey=="c")
			{
				if(CopyToClipboard(md5))
				{
					cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
				}
				else
				{
					cout<<Z("复制失败, 剪贴板被其它程序占用, 可稍后重试。",
					        "Copy failed; another program is holding the clipboard. Try again later.")<<'\n';
				}
			}
		}

		//--------------- 核对 ---------------
		if(doVerify)
		{
			cout<<'\n';
			cout<<Z("粘贴或输入要对照的 MD5 值","Paste or type the MD5 value to compare")<<'\n';
			cout<<'\n';
			cout<<Z("对照值: ","Expected: ");
			string expect=PressTest("Free");
			cout<<'\n';

			if(expect.empty())
			{
				cout<<Z("没有输入内容, 跳过核对。","Nothing entered; comparison skipped.")<<'\n';
			}
			else if(Md5Match(md5,expect))
			{
				cout<<Z("一致。文件是完整的, 没有被改动或损坏。",
				        "Match. The file is intact and has not been altered or corrupted.")<<'\n';
			}
			else
			{
				cout<<Z("不一致。文件可能已经损坏。",
				        "Mismatch. The file may be incomplete or corrupted.")<<'\n';
				if(!showValue)
				{
					//"核对"模式下上面没给出实际值, 这里补上, 方便排查
					cout<<'\n';
					cout<<Z("实际的 MD5 是: ","Actual MD5: ")<<md5<<'\n';
				}
				cout<<'\n';
				cout<<Z("建议重新下载一次再试。","We recommend downloading it again.")<<'\n';
			}
		}

		cout<<'\n';
		cout<<Z("按任意键返回。","Press any key to return.")<<'\n';
		PressTest();
	}
}
