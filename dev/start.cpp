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
模块: start - 启动画面 + 启动前完整性检查
职责: 程序一启动时先画一个启动画面, 同时把"运行必须的东西"检查一遍
说明: 由 main() 在读完配置、首次配置之前调用; 第一次使用(还没走过首次导向)时跳过
 */

#include "start.h"
#include "system-info.h"   //启动落点可能要直接进入系统信息
#include "bin_to_dec.h"
#include "base64.h"
#include "clock.h"
#include "md5.h"
#include "sha.h"
#include "dupfind.h"
#include "nettools.h"
#include "randgen.h"
#include "batchrename.h"
#include "texttools.h"
#include "textcodec.h"
#include "unitconv.h"
#include "regtest.h"
#include "diffcheck.h"

//=================== 艺术字字模 ===================
//每个字母 5 行 x 5 列, 用空格补满, 这样拼起来才会对齐
//(只放本标题用到的字母, 以后要加字就在 switch 里补一条)
static const char* GlyphRow(char c,int row)
{
	switch(c)
	{
		case 'S':
		{
			static const char* g[5]={" SSS ","S    "," SSS ","    S"," SSS "};
			return g[row];
		}
		case 'E':
		{
			static const char* g[5]={"EEEEE","E    ","EEEE ","E    ","EEEEE"};
			return g[row];
		}
		case 'R':
		{
			static const char* g[5]={"RRRR ","R   R","RRRR ","R R  ","R  R "};
			return g[row];
		}
		case 'V':
		{
			static const char* g[5]={"V   V","V   V","V   V"," V V ","  V  "};
			return g[row];
		}
		case 'I':
		{
			static const char* g[5]={"IIIII","  I  ","  I  ","  I  ","IIIII"};
			return g[row];
		}
		case 'C':
		{
			static const char* g[5]={" CCC ","C    ","C    ","C    "," CCC "};
			return g[row];
		}
		case 'F':
		{
			static const char* g[5]={"FFFFF","F    ","FFFF ","F    ","F    "};
			return g[row];
		}
		case 'O':
		{
			static const char* g[5]={" OOO ","O   O","O   O","O   O"," OOO "};
			return g[row];
		}
		case 'W':
		{
			static const char* g[5]={"W   W","W   W","W W W","W W W"," W W "};
			return g[row];
		}
		case 'N':
		{
			static const char* g[5]={"N   N","NN  N","N N N","N  NN","N   N"};
			return g[row];
		}
		case 'D':
		{
			static const char* g[5]={"DDDD ","D   D","D   D","D   D","DDDD "};
			return g[row];
		}
		default:
		{
			static const char* g[5]={"     ","     ","     ","     ","     "};
			return g[row];
		}
	}
}

//算一个 UTF-8 字符串在屏幕上占几列(中文/全角占 2 列)
//为什么需要: 版权那行里有"加法工作室", 按字节数算居中会偏左
static int DispWidth(const string& s)
{
	int w=0;
	int i=0;
	int n=(int)s.size();
	while(i<n)
	{
		unsigned char c=(unsigned char)s[i];
		if(c<0x80)
		{
			w+=1;
			i+=1;
		}
		else if((c&0xE0)==0xC0)
		{
			w+=1;
			i+=2;
		}
		else if((c&0xF0)==0xE0)
		{
			w+=2;
			i+=3;
		}
		else if((c&0xF8)==0xF0)
		{
			w+=2;
			i+=4;
		}
		else
		{
			w+=1;
			i+=1;
		}
	}
	return w;
}

//把一段单词拼成 5 行艺术字, 追加到 lines 里
//gap: 这段后面留几个空格(单词之间隔开)
static void AppendWord(string lines[5],const string& word,int gap)
{
	for(size_t i=0;i<word.size();i++)
	{
		for(int r=0;r<5;r++)
		{
			if(!lines[r].empty())
			{
				lines[r]+=" ";   //字母之间空一列
			}
			lines[r]+=GlyphRow(word[i],r);
		}
	}
	if(gap>0)
	{
		for(int r=0;r<5;r++)
		{
			lines[r]+=string(gap,' ');
		}
	}
}

//=================== 启动画面 ===================
//先画 "SERVICES FOR WINDOWS" 的艺术字, 再补版权和"正在启动"。
//艺术字不是一下子出现的: 一个向右下倾斜的平行四边形滑块从左往右扫过去,
//扫过的位置才把字露出来, 没扫到的位置还是空白。
//纯控制台实现, 靠逐帧改同一块区域, 不 clearScreen(否则每帧都闪)。
//自适应: 窗口够宽(118列以上)就排成一行, 否则拆成三段各 5 行, 免得在 80 列的窗口里折行变形
static void ShowBanner()
{
	clearScreen();

	CONSOLE_SCREEN_BUFFER_INFO csbi;
	int width=80;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		width=csbi.srWindow.Right-csbi.srWindow.Left+1;
	}
	if(width<40)
	{
		width=40;
	}

	//先把要显示的每一行算出来(不直接输出), 动画要用到它们的宽度和居中位置
	vector<string> rows;
	if(width>=118)
	{
		string lines[5];
		for(int r=0;r<5;r++)
		{
			lines[r]="";
		}
		AppendWord(lines,"SERVICES",5);
		AppendWord(lines,"FOR",5);
		AppendWord(lines,"WINDOWS",0);
		for(int r=0;r<5;r++)
		{
			rows.push_back(lines[r]);
		}
	}
	else
	{
		//窄窗口: 三段各 5 行, 分别居中
		const char* words[3]={"SERVICES","FOR","WINDOWS"};
		for(int w=0;w<3;w++)
		{
			string lines[5];
			for(int r=0;r<5;r++)
			{
				lines[r]="";
			}
			AppendWord(lines,words[w],0);
			for(int r=0;r<5;r++)
			{
				rows.push_back(lines[r]);
			}
		}
	}

	int rowCount=(int)rows.size();
	int maxW=0;
	for(int r=0;r<rowCount;r++)
	{
		if(DispWidth(rows[r])>maxW)
		{
			maxW=DispWidth(rows[r]);
		}
	}

	//---------- 滑块动画 ----------
	//front = 这一行的"前沿"列号; 行号越小(越靠上)越靠右, 于是整体是向右下倒的平行四边形
	const char* block="\xe2\x96\x88";   //█ 实心块, UTF-8 三字节, 显示宽度 1
	int slideW=5;                          //滑块宽度(列)
	int skew=2;                            //每下一行前沿左移的列数

	COORD cur={(SHORT)0,(SHORT)0};
	for(int t=-slideW-skew*rowCount;t<=maxW+slideW;t++)
	{
		for(int r=0;r<rowCount;r++)
		{
			string line=rows[r];
			int w=DispWidth(line);
			int pad=(width-w)/2;
			if(pad<0)
			{
				pad=0;
			}
			int front=t+(rowCount-1-r)*skew;

			string out;
			for(int c=0;c<w;c++)
			{
				if(c<front-slideW)
				{
					out+=line[c];          //已经扫过: 露出原字符
				}
				else if(c<front)
				{
					out+=block;            //正在扫: 实心块
				}
				else
				{
					out+=' ';              //还没扫到: 留白
				}
			}

			cur.X=(SHORT)pad;
			cur.Y=(SHORT)r;
			SetConsoleCursorPosition(hOut,cur);
			cout<<out;
			cout.flush();
		}
		Sleep(10);
	}

	//---------- 收尾: 版权 + 正在启动 ----------
	//动画是定位写的, 光标还停在某一行中间, 这里手动定位到艺术字下面
	auto putLine=[&](int y,const string& text)
	{
		int pad=(width-DispWidth(text))/2;
		if(pad<0)
		{
			pad=0;
		}
		COORD p={(SHORT)pad,(SHORT)y};
		SetConsoleCursorPosition(hOut,p);
		cout<<text;
		cout.flush();
	};

	putLine(rowCount+1,"Copyright (C) 2026-2027 加法工作室 | GNU GPLv3");
	putLine(rowCount+3,Z("正在启动......","Starting......"));
}

//=================== 检查: 配置文件 ===================
//需要存在于 out\settings.ini 里的键(少一项都算不完整)
//注意: 这里**不能**放"默认值就是空字符串"的键(auto_login_user / auto_login_hash / skip_version)。
//      因为 WritePrivateProfileStringA 写空串的实际效果是"删除这个键", 它们永远不存在;
//      而且读的时候 GetSetting 给的默认值也是空串, 缺不缺对功能没有任何影响。
struct IniItem
{
	const char* section;
	const char* key;
	const char* title;   //报错时给人看的说明
};

static const IniItem NEEDED_INI[]={
	{"general","language",        "语言设置"},
	{"general","first_start_done","首次启动标记"},
	{"general","is_vkb",          "内置屏幕键盘开关"},
	{"general","start_way",       "启动方式"},
	{"general","entry_point_flag","断点恢复开关"},
	{"general","fast_start",      "快速启动开关"},
	{"general","after_close",     "关闭窗口时的行为"},
	{"account","auto_login_flag", "自动登录开关"},
	{"update","last_check",       "更新检查时间"},
};

//判断 ini 里有没有这一项
//说明: GetSetting 在"键不存在"时返回我们给的默认值, 在"键存在但值为空"时返回空串。
//      所以拿一个不可能出现的哨兵当默认值, 就能把两种情况区分开。
static bool HasSetting(const char* section,const char* key)
{
	string v=GetSetting(section,key,"\x01");
	return v!="\x01";
}

//把缺失的配置项收集起来
static void CheckSettings(vector<string>& missing)
{
	//文件本身不在, 也算缺失(后面会按默认值重建)
	if(GetFileAttributesA(settingsFile.c_str())==INVALID_FILE_ATTRIBUTES)
	{
		missing.push_back(Z("找不到配置文件 out\\settings.ini","Missing config file out\\settings.ini"));
		return;
	}

	int count=(int)(sizeof(NEEDED_INI)/sizeof(NEEDED_INI[0]));
	for(int i=0;i<count;i++)
	{
		if(!HasSetting(NEEDED_INI[i].section,NEEDED_INI[i].key))
		{
			string item="[";
			item+=NEEDED_INI[i].section;
			item+="] ";
			item+=NEEDED_INI[i].key;
			item+="  (";
			item+=NEEDED_INI[i].title;
			item+=")";
			missing.push_back(item);
		}
	}
}

//=================== 检查: 外部程序 ===================
//本程序真正会用到的那几个外部 exe(不用到的不用管)
//说明: 路径相对"main.exe 所在目录", 和 main.cpp 里启动它们时用的写法一致
static const char* NEEDED_EXE[]={
	"need-exe\\game\\Plane-fight\\Plane-fight.exe",
	"need-exe\\game\\five-stones-go\\five-stones-go.exe",
	"need-exe\\game\\find-TNT\\find TNT.exe",   //注意: 这个 exe 名字里有空格, 不是 find-TNT.exe
	"need-exe\\game\\snake\\snake.exe",
	"need-exe\\game\\PUKE-dizhu\\PUKE-dizhu.exe",
	"need-exe\\game\\eMo-Du\\eMo-Du.exe",
};

static void CheckExternal(vector<string>& missing)
{
	string base=GetExecutableDirWithDoubleSlash();
	//注意: 这个函数返回的路径末尾**不带**分隔符
	//(名字里的 DoubleSlash 指的是"段与段之间"是双反斜杠, 不是结尾),
	//所以拼相对路径之前必须自己补一个, 否则会拼成 "...\1.1.3need-exe\..." 这种必然找不到的路径
	if(!base.empty()&&base[base.size()-1]!='\\')
	{
		base+='\\';
	}
	int count=(int)(sizeof(NEEDED_EXE)/sizeof(NEEDED_EXE[0]));
	for(int i=0;i<count;i++)
	{
		string full=base+NEEDED_EXE[i];
		if(GetFileAttributesA(full.c_str())==INVALID_FILE_ATTRIBUTES)
		{
			missing.push_back(NEEDED_EXE[i]);
		}
	}
}

//=================== 入口 ===================
void start()
{
	//快速启动: 跳过启动画面和启动检查, 直接进主界面。
	//检查本身只是"提示配置/文件缺失", 而且每次启动都查一遍; 老用户嫌慢就可以关掉。
	if(GetSetting("general","fast_start","0")=="1")
	{
		clearScreen();
		return;
	}

	//从托盘(trayhost)拉起时命令自带 --no-splash: 跳过启动画面和 3 秒停留, 检查照常做
	bool noSplash=false;
	{
		const wchar_t* cl=GetCommandLineW();
		if(cl!=NULL&&wcsstr(cl,L"--no-splash")!=NULL)
		{
			noSplash=true;
		}
	}

	DWORD beginTime=GetTickCount();

	//-------- 第一步: 画面先出来, 用户不会对着黑屏等 --------
	if(!noSplash)
	{
		ShowBanner();
	}

	//-------- 第二步: 检查(画面已经在屏幕上了) --------
	vector<string> iniMissing;
	vector<string> exeMissing;
	CheckSettings(iniMissing);
	CheckExternal(exeMissing);

	//-------- 第三步: 画面至少停留 3 秒 --------
	//检查一般都很快, 所以这里把剩下的时间补上; 检查慢了就按实际时间走
	DWORD used=GetTickCount()-beginTime;
	if(!noSplash&&used<3000)
	{
		Sleep(3000-used);
	}

	//-------- 第四步: 没问题就安静地清屏退出 --------
	if(iniMissing.empty()&&exeMissing.empty())
	{
		clearScreen();
		return;
	}

	//-------- 第五步: 有问题就列出来, 让用户决定 --------
	while(true)
	{
		clearScreen();
		cout<<Z("启动检查发现问题:","Startup check found problems:")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';

		for(size_t i=0;i<iniMissing.size();i++)
		{
			cout<<Z("[配置] ","[Config] ")<<iniMissing[i]<<'\n';
		}
		for(size_t i=0;i<exeMissing.size();i++)
		{
			cout<<Z("[程序] 找不到文件: ","[Files] Not found: ")<<exeMissing[i]<<'\n';
		}

		cout<<'\n';

		if(!exeMissing.empty())
		{
			//缺的是压缩包里的 exe, 本程序自己造不出来, 只能建议重装
			cout<<Z("外部程序缺失无法自动补全, 请尝试重新安装 SERVICES FOR Windows。",
			        "Missing external programs cannot be repaired. Please reinstall SERVICES FOR Windows.")<<'\n';
			cout<<'\n';
		}

		if(!iniMissing.empty())
		{
			cout<<Z("1. 补全缺失的配置项","1. Repair missing config items")<<'\n';
		}
		cout<<Z("2. 忽略并继续启动","2. Continue anyway")<<'\n';
		cout<<Z("0. 退出程序","0. Exit")<<'\n';

		string choice;
		if(iniMissing.empty())
		{
			choice=PressTest("0 2");     //没有可补的项, 就不给 1
		}
		else
		{
			choice=PressTest("0 1 2");
		}

		if(choice=="0")
		{
			clearScreen();
			exit(0);
		}
		if(choice=="2")
		{
			clearScreen();
			return;
		}
		if(choice=="1")
		{
			//EnsureSettingsFile 是"缺哪项补哪项", 所以直接调它就能把缺的键补回来
			EnsureSettingsFile();
			ReadVariable();      //补完立刻读回内存, 后面的流程才用得上

			vector<string> again;
			CheckSettings(again);

			if(again.empty())
			{
				iniMissing.clear();
				clearScreen();
				cout<<Z("配置项已补全。","Config items repaired.")<<'\n';
				Sleep(1200);
				if(exeMissing.empty())
				{
					clearScreen();
					return;
				}
				continue;        //外部程序还缺着, 回上面再提示一次
			}
			iniMissing=again;    //没补干净(权限之类), 把还缺的显示出来
		}
	}
}

//=================== 启动落点(system\start) ===================
//为什么需要这东西:
//  有些模块的一部分信息必须要管理员权限才读得到(例如 SMBIOS 里的主板/BIOS/内存条)。
//  用户点了"提权重启"之后程序会以管理员身份重跑, 但那时他还在首页,
//  得重新登录、再点两层菜单才能回到刚才那个分类。
//  所以在重启前把目标模块名写进 system\start, 新进程在启动画面之后读它, 直接跳过去。
//文件约定:
//  不存在 / 内容为空 / 认不出 → 正常启动, 进首页
//  内容 = 模块名(如 system-info) → 启动画面之后直接进入该模块
//为什么读完就删:
//  这个文件要是留着, 用户以后每次启动都会莫名跳进那个模块。
//  所以读一次就删, 保证只生效一次; 而且删在"执行模块之前",
//  这样即使执行模块时程序崩了, 也不会留下一个永久生效的文件。

//拼出 <exe目录>\system\start 的宽字符路径
//为什么用宽字符: 程序编译成 UTF-8, 而 CreateFileA 按系统代码页解释路径,
//               exe 又装在中文目录里(如 D:\我的\...), 传窄字符会找不到文件。
static wstring GetStartFilePathW()
{
	wchar_t self[MAX_PATH*2];
	if(GetModuleFileNameW(NULL,self,MAX_PATH*2)==0)
	{
		return L"";
	}
	wstring p(self);
	size_t slash=p.find_last_of(L"\\/");
	if(slash!=wstring::npos)
	{
		p=p.substr(0,slash);
	}
	p+=L"\\system\\start";
	return p;
}

//读一次落点并立刻把文件删掉
//写一个启动落点(断点恢复要用): 下次启动时 ReadStartTarget 会读到它
bool WriteStartTarget(const string& name)
{
	wstring pathW=GetStartFilePathW();
	if(pathW.empty())
	{
		return false;
	}

	//路径含中文, 必须用 CreateFileW
	HANDLE h=CreateFileW(pathW.c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
	                     FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	DWORD n=0;
	if(!name.empty())
	{
		WriteFile(h,name.data(),(DWORD)name.size(),&n,NULL);
	}
	CloseHandle(h);
	return true;
}

string ReadStartTarget()
{
	wstring pathW=GetStartFilePathW();
	if(pathW.empty())
	{
		return "";
	}

	//先看文件在不在。绝大多数启动都走这条"不在"的短路, 不产生任何 IO 开销
	DWORD attr=GetFileAttributesW(pathW.c_str());
	if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_DIRECTORY))
	{
		return "";
	}

	char buf[256];
	int got=0;
	HANDLE h=CreateFileW(pathW.c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,
	                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h!=INVALID_HANDLE_VALUE)
	{
		DWORD n=0;
		if(ReadFile(h,buf,sizeof(buf)-1,&n,NULL))
		{
			got=(int)n;
		}
		CloseHandle(h);
	}
	buf[got]='\0';

	//读完立刻删。放在执行模块之前, 见上面"为什么读完就删"
	DeleteFileW(pathW.c_str());

	//去掉首尾空白和换行: 用记事本手工存过的文件会带 \r\n
	string target(buf,got);
	size_t b=target.find_first_not_of(" \t\r\n");
	if(b==string::npos)
	{
		return "";
	}
	size_t e=target.find_last_not_of(" \t\r\n");
	return target.substr(b,e-b+1);
}

//启动落点对照表
//以后再有"重启后直接进某个模块"的需求, 在这里加一行就行(记得在文件头 include 对应模块)
struct StartTargetDef
{
	const char* name;    //写进 system\start 的内容
	void (*run)();       //对应的模块入口
};

static const StartTargetDef START_TARGETS[]={
	{"system-info", system_info_main},
	{"bin_to_dec",  bin_to_dec},
	{"base64",      base64_main},
	{"clock",       clock_main},
	{"md5",         md5_main},
	{"sha",         sha_main},
	{"dupfind",     dupfind_main},
	{"nettools",    nettools_main},
	{"randgen",     randgen_main},
	{"batchrename", batchrename_main},
	{"texttools",   texttools_main},
	{"textcodec",   textcodec_main},
	{"unitconv",    unitconv_main},
	{"regtest",     regtest_main},
	{"diffcheck",   diffcheck_main},
};

//执行落点。返回 true 表示确实处理了(调用方不必再做别的)
bool RunStartTarget(const string& target)
{
	if(target.empty())
	{
		return false;
	}
	int count=(int)(sizeof(START_TARGETS)/sizeof(START_TARGETS[0]));
	for(int i=0;i<count;i++)
	{
		if(target==START_TARGETS[i].name)
		{
			START_TARGETS[i].run();
			clearScreen();
			return true;
		}
	}
	//认不出的名字: 当作没有落点, 正常启动。
	//文件已经被 ReadStartTarget 删掉了, 不会影响下次启动。
	return false;
}
