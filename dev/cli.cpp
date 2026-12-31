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
模块: cli - 命令行模式
职责: --version / --help / --tool 的参数解析与结果输出
说明:
1. 这一层的工具函数直接调各模块的底层函数(Sha256File / Md5File / Base64Encode 等), 不经过界面。
2. 退出码: 0 成功, 1 参数错或执行失败; 错误信息输出到 stderr。
3. --quiet 只打印结果本身(每行一个值), 方便批处理 / 脚本直接取用。
*/
#include <bits/stdc++.h>
#include <windows.h>
#include <shellapi.h>
#include "cli.h"
#include "sha.h"
#include "md5.h"
#include "base64.h"
#include "randgen.h"
#include "bin_to_dec.h"
using namespace std;

//=================== 小工具 ===================

//取原始命令行参数并转成 UTF-8(不用 main 的 argv: 那个是系统代码页, 中文路径会乱)
static vector<string> CliArgs()
{
	vector<string> out;
	int n=0;
	LPWSTR* w=CommandLineToArgvW(GetCommandLineW(),&n);
	if(w==NULL)
	{
		return out;
	}
	for(int i=0;i<n;i++)
	{
		int need=WideCharToMultiByte(CP_UTF8,0,w[i],-1,NULL,0,NULL,NULL);
		if(need<=1)
		{
			out.push_back("");
			continue;
		}
		string s((size_t)(need-1),'\0');
		WideCharToMultiByte(CP_UTF8,0,w[i],-1,&s[0],need,NULL,NULL);
		out.push_back(s);
	}
	LocalFree(w);
	return out;
}

static bool CliIsDigits(const string& s)
{
	if(s.empty())
	{
		return false;
	}
	for(size_t i=0;i<s.size();i++)
	{
		if(s[i]<'0'||s[i]>'9')
		{
			return false;
		}
	}
	return true;
}

static int CliFail(const string& msg)
{
	cerr<<"错误: "<<msg<<'\n';
	return 1;
}

//=================== 帮助 / 版本 ===================

static void CliPrintVersion()
{
	cout<<"SERVICES FOR Windows "<<APP_VERSION<<'\n';
	cout<<"Copyright (C) 2026-2027 加法工作室 (Additive Studio)"<<'\n';
	cout<<"License: GNU GPLv3 <https://www.gnu.org/licenses/gpl-3.0.html>"<<'\n';
}

static void CliPrintHelp()
{
	cout<<"SERVICES FOR Windows "<<APP_VERSION<<" - 命令行用法\n";
	cout<<'\n';
	cout<<"用法:\n";
	cout<<"  main.exe                                    启动交互界面\n";
	cout<<"  main.exe -v, --version                      显示版本信息\n";
	cout<<"  main.exe -h, --help                         显示本帮助\n";
	cout<<"  main.exe [--quiet] --tool <工具> [参数]     直接运行工具并退出\n";
	cout<<'\n';
	cout<<"工具:\n";
	cout<<"  sha <文件>                                  计算文件的 SHA-256 和 SHA-512\n";
	cout<<"  md5 <文件>                                  计算文件的 MD5\n";
	cout<<"  base64 encode <文本>                        文本编码为 Base64\n";
	cout<<"  base64 decode <文本>                        Base64 解码为文本\n";
	cout<<"  randgen uuid                                生成 UUID (v4)\n";
	cout<<"  randgen password [长度] [--symbols]         生成随机密码 (8~64 位, 默认 16)\n";
	cout<<"  bin_to_dec <进制> <数值> [目标进制]         进制转换 (2~36, 目标默认 10)\n";
	cout<<'\n';
	cout<<"选项:\n";
	cout<<"  -q, --quiet                                 只输出结果本身, 适合脚本使用\n";
	cout<<'\n';
	cout<<"示例:\n";
	cout<<"  main.exe --tool sha 安装包.exe\n";
	cout<<"  main.exe -q --tool md5 安装包.exe\n";
	cout<<"  main.exe --tool base64 encode 你好\n";
	cout<<"  main.exe --tool randgen password 20 --symbols\n";
	cout<<"  main.exe --tool bin_to_dec 16 FF 2\n";
}

//=================== 各工具 ===================

static int CliToolSha(const vector<string>& a,bool quiet)
{
	if(a.empty())
	{
		cerr<<"用法: --tool sha <文件>\n";
		return 1;
	}
	string path=ShaCleanPath(a[0]);
	bool ok1=false,ok2=false;
	string h1=Sha256File(path,ok1);
	string h2=Sha512File(path,ok2);
	if(!ok1||!ok2)
	{
		return CliFail("无法读取文件: "+path);
	}
	if(quiet)
	{
		cout<<h1<<'\n'<<h2<<'\n';
	}
	else
	{
		cout<<"SHA-256: "<<h1<<'\n';
		cout<<"SHA-512: "<<h2<<'\n';
	}
	return 0;
}

static int CliToolMd5(const vector<string>& a,bool quiet)
{
	if(a.empty())
	{
		cerr<<"用法: --tool md5 <文件>\n";
		return 1;
	}
	string path=Md5CleanPath(a[0]);
	bool ok=false;
	string h=Md5File(path,ok);
	if(!ok)
	{
		return CliFail("无法读取文件: "+path);
	}
	if(quiet)
	{
		cout<<h<<'\n';
	}
	else
	{
		cout<<"MD5: "<<h<<'\n';
	}
	return 0;
}

static int CliToolBase64(const vector<string>& a)
{
	if(a.size()<2)
	{
		cerr<<"用法: --tool base64 encode|decode <文本>\n";
		return 1;
	}
	string mode=a[0];
	string text=a[1];
	if(mode=="encode"||mode=="e"||mode=="-e")
	{
		cout<<Base64Encode(text)<<'\n';
		return 0;
	}
	if(mode=="decode"||mode=="d"||mode=="-d")
	{
		bool ok=false;
		string raw=Base64Decode(text,ok);
		if(!ok)
		{
			return CliFail("不是合法的 Base64 文本");
		}
		cout<<raw<<'\n';
		return 0;
	}
	cerr<<"未知的子命令: "<<mode<<" (可用: encode decode)\n";
	return 1;
}

static int CliToolRandGen(const vector<string>& a,bool quiet)
{
	if(a.empty())
	{
		cerr<<"用法: --tool randgen uuid | password [长度] [--symbols]\n";
		return 1;
	}
	string mode=a[0];
	if(mode=="uuid"||mode=="-u")
	{
		string u=RandGenUuid();
		if(u.empty())
		{
			return CliFail("随机数源不可用");
		}
		if(quiet)
		{
			cout<<u<<'\n';
		}
		else
		{
			cout<<"UUID: "<<u<<'\n';
		}
		return 0;
	}
	if(mode=="password"||mode=="-p")
	{
		int len=16;
		bool symbols=false;
		for(size_t i=1;i<a.size();i++)
		{
			if(a[i]=="--symbols"||a[i]=="-s")
			{
				symbols=true;
				continue;
			}
			if(!CliIsDigits(a[i]))
			{
				cerr<<"未知的参数: "<<a[i]<<'\n';
				return 1;
			}
			len=atoi(a[i].c_str());
		}
		if(len<8||len>64)
		{
			return CliFail("密码长度要在 8~64 之间");
		}
		string p=RandGenPassword(len,symbols);
		if(p.empty())
		{
			return CliFail("随机数源不可用");
		}
		if(quiet)
		{
			cout<<p<<'\n';
		}
		else
		{
			cout<<"Password: "<<p<<'\n';
		}
		return 0;
	}
	cerr<<"未知的子命令: "<<mode<<" (可用: uuid password)\n";
	return 1;
}

static int CliToolBinToDec(const vector<string>& a,bool quiet)
{
	if(a.size()<2)
	{
		cerr<<"用法: --tool bin_to_dec <进制> <数值> [目标进制]\n";
		return 1;
	}
	if(!CliIsDigits(a[0]))
	{
		return CliFail("进制必须是数字: "+a[0]);
	}
	int from=atoi(a[0].c_str());
	int to=10;
	if(a.size()>=3)
	{
		if(!CliIsDigits(a[2]))
		{
			return CliFail("目标进制必须是数字: "+a[2]);
		}
		to=atoi(a[2].c_str());
	}
	if(from<2||from>36||to<2||to>36)
	{
		return CliFail("进制要在 2~36 之间");
	}
	string num=a[1];
	if(num.empty())
	{
		return CliFail("数值不能为空");
	}
	//先自己校验每一位都在该进制范围内(pzs 遇到不认识的字符会直接忽略, 校验能防止"12G"被算成 12)
	for(size_t i=0;i<num.size();i++)
	{
		char c=num[i];
		int v=-1;
		if(c>='0'&&c<='9')
		{
			v=c-'0';
		}
		else if(c>='A'&&c<='Z')
		{
			v=c-'A'+10;
		}
		else if(c>='a'&&c<='z')
		{
			v=c-'a'+10;
		}
		if(v<0||v>=from)
		{
			return CliFail("\""+num+"\" 不是合法的 "+to_string(from)+" 进制数");
		}
	}
	long long val=pzs(from,num);
	string out=(to==10)?to_string(val):szp(to,val);
	if(quiet)
	{
		cout<<out<<'\n';
	}
	else
	{
		cout<<"Result: "<<out<<'\n';
	}
	return 0;
}

//=================== 分发 ===================

//args: --tool 之后的全部参数
static int CliRunTool(const vector<string>& args,bool quiet)
{
	if(args.empty())
	{
		cerr<<"缺少工具名 (可用: sha md5 base64 randgen bin_to_dec)\n";
		return 1;
	}
	string tool=args[0];
	vector<string> rest(args.begin()+1,args.end());
	if(tool=="sha")
	{
		return CliToolSha(rest,quiet);
	}
	if(tool=="md5")
	{
		return CliToolMd5(rest,quiet);
	}
	if(tool=="base64")
	{
		return CliToolBase64(rest);
	}
	if(tool=="randgen")
	{
		return CliToolRandGen(rest,quiet);
	}
	if(tool=="bin_to_dec")
	{
		return CliToolBinToDec(rest,quiet);
	}
	cerr<<"未知工具: "<<tool<<" (可用: sha md5 base64 randgen bin_to_dec)\n";
	return 1;
}

bool CliTryRun(int& code)
{
	vector<string> args=CliArgs();
	if(args.size()<=1)
	{
		return false;
	}
	//全局开关先单独挑出来, 放前放后都认
	bool quiet=false;
	vector<string> rest;
	for(size_t i=1;i<args.size();i++)
	{
		if(args[i]=="-q"||args[i]=="--quiet")
		{
			quiet=true;
			continue;
		}
		rest.push_back(args[i]);
	}
	if(rest.empty())
	{
		return false;
	}
	string cmd=rest[0];
	if(cmd=="-h"||cmd=="--help")
	{
		CliPrintHelp();
		code=0;
		return true;
	}
	if(cmd=="-v"||cmd=="--version")
	{
		CliPrintVersion();
		code=0;
		return true;
	}
	if(cmd=="--tool"||cmd=="-t")
	{
		code=CliRunTool(vector<string>(rest.begin()+1,rest.end()),quiet);
		return true;
	}
	cerr<<"未知参数: "<<cmd<<" (用 --help 查看用法)\n";
	code=1;
	return true;
}
