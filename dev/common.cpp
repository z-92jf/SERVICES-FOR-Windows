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
 */
#include "common.h"
#include "crypto.h"
#include <mmsystem.h>   //timeBeginPeriod / timeEndPeriod(需要链接 -lwinmm)
#include <tlhelp32.h>   //进程快照: 判断自己是哪个程序拉起来的
#include "vkb.h"          //内置屏幕键盘

//=================== 定时器精度守卫 ===================
//为什么需要它:
//  Windows 默认的时钟中断是 15.6ms, 所以 Sleep(1) 实际上会睡 15ms 左右。
//  而屏幕键盘(osk.exe)注入的按键只按住几毫秒, 扫描间隔要是 15ms 就必然大量漏检
//  (实测: 10ms 的按键只有 6/10 能抓到)。
//  把精度提到 1ms 之后 Sleep(1) 真的只睡 1~2ms, 几毫秒的按键就能稳定抓到。
//实现: 全局只构造一次, 进程退出时自动还原, 不用在每个函数里手工配对调用。
struct TimerPrecisionGuard
{
	TimerPrecisionGuard()  { timeBeginPeriod(1); }
	~TimerPrecisionGuard() { timeEndPeriod(1); }
};
static TimerPrecisionGuard g_timerPrecisionGuard;

//结构体

//全局变量储存区 - 不需要依靠其他函数 - 结构体 - 结构体不需要 
int cintmp;
bool g_afterSettingAccount=false;
string now_user;
string now_passhash;
int IsLogFlag=0;
string buf;
int acin;
int testuserflag=false;
long long Q,GG;
HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE); //color clean-first

//函数 

void clearScreen() { //代替system("cls")的清屏函数, 该函数不会闪屏
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(h, &csbi)) return;

    DWORD cells = (DWORD)csbi.dwSize.X * csbi.dwSize.Y;
    DWORD written;
    COORD home = {0, 0};

    FillConsoleOutputCharacterA(h, ' ', cells, home, &written);
    FillConsoleOutputAttribute(h, csbi.wAttributes, cells, home, &written);
    SetConsoleCursorPosition(h, home);
}

//把一段 UTF-8 文本重复 n 次
//为什么不能直接 string(n, 单引号框线): 汉字和框线字符是 3 字节, 塞不进 char 字面量,
//写成单引号形式会变成"多字符常量"甚至直接编译不过。
static string RepeatUtf8(const string& unit,int n)
{
	string out;
	for(int i=0;i<n;i++)
	{
		out+=unit;
	}
	return out;
}

//=================== 字符串显示宽度 ===================
//控制台里一个汉字占两列, 一个 ASCII 字符占一列。
//算错的话边框会歪: 左边框用半角算、右边框用全角算, 差一格就是斜的。
int StrWidth(const string& s)
{
	int w=0;
	const unsigned char* p=(const unsigned char*)s.c_str();
	while(*p)
	{
		if(*p<0x80)
		{
			w+=1;          //ASCII
			p+=1;
		}
		else if((*p&0xE0)==0xC0)
		{
			w+=1;          //两字节: 拉丁扩展
			p+=2;
		}
		else if((*p&0xF0)==0xE0)
		{
			w+=2;          //三字节: 汉字、全角符号
			p+=3;
		}
		else
		{
			w+=2;          //四字节: emoji
			p+=4;
		}
	}
	return w;
}

string PadDisplay(const string& s,int width)
{
	int w=StrWidth(s);
	if(w>=width)
	{
		return s;
	}
	return s+string(width-w,' ');
}

//按显示宽度截断(不会切出半个汉字), 超长时末尾放一个省略号
static string ClipDisplay(const string& s,int width)
{
	int w=0;
	string out="";
	const unsigned char* p=(const unsigned char*)s.c_str();
	while(*p)
	{
		int step=1,add=1;
		if(*p<0x80)
		{
			step=1; add=1;
		}
		else if((*p&0xE0)==0xC0)
		{
			step=2; add=1;
		}
		else if((*p&0xF0)==0xE0)
		{
			step=3; add=2;
		}
		else
		{
			step=4; add=2;
		}

		if(w+add>width-1)
		{
			break;         //留一格给省略号
		}
		out.append((const char*)p,step);
		w+=add;
		p+=step;
	}
	return out+"…";
}

void PageFrame::Draw(const string& title)
{
	clearScreen();

	//窗口宽高: 用 srWindow(可见区), 不是 dwSize(缓冲区, 高度有 500 行)
	int screenW=80;
	int screenH=25;
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	ZeroMemory(&csbi,sizeof(csbi));
	csbi.wAttributes=FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		screenW=csbi.srWindow.Right-csbi.srWindow.Left+1;
		screenH=csbi.srWindow.Bottom-csbi.srWindow.Top+1;
	}
	if(screenW<40) screenW=40;
	if(screenH<15) screenH=15;

	//可用高度: 上下各留一行空白
	int maxLines=screenH-4;
	if((int)lines.size()>maxLines)
	{
		lines.resize(maxLines);   //放不下就截断, 绝不滚动(一滚动边框就散架)
	}

	//框内宽度 = 最宽那行; 标题也要塞得下(标题两侧各一个空格 + 各两个 ─)
	int innerW=0;
	for(int i=0;i<(int)lines.size();i++)
	{
		innerW=max(innerW,StrWidth(lines[i]));
	}
	int titleW=StrWidth(title)+4;
	innerW=max(innerW,titleW);

	//总宽 = 两条竖线 + 左右各一个空格 + 内容
	int boxW=innerW+4;
	int limitW=screenW-2;              //不碰最后一列: 写满最后一列控制台会自动换行
	if(boxW>limitW)
	{
		boxW=limitW;
		innerW=boxW-4;
	}
	if(innerW<8)
	{
		innerW=8;
		boxW=12;
	}

	int left=(screenW-boxW)/2;
	if(left<0) left=0;

	//超宽的行截断(中文按显示宽度截, 不会切出半个字)
	for(int i=0;i<(int)lines.size();i++)
	{
		if(StrWidth(lines[i])>innerW)
		{
			lines[i]=ClipDisplay(lines[i],innerW);
		}
	}

	WORD oldAttr=csbi.wAttributes;
	WORD borderAttr=FOREGROUND_BLUE|FOREGROUND_INTENSITY;   //亮蓝: 和时钟界面的边框一致

	//定位写一行, 不靠换行符 —— 让它自己换行的话, 行数一多就滚屏
	auto putAt=[&](int x,int y,const string& text)
	{
		COORD p={(SHORT)x,(SHORT)y};
		SetConsoleCursorPosition(hOut,p);
		cout<<text;
		cout.flush();          //和定位 API 混用时必须立刻落地, 否则顺序会乱
	};

	//顶边: ╭ + ─×n + 空格 + 标题 + 空格 + ─×m + ╮ , 总宽正好 boxW
	int avail=boxW-2;
	int need=StrWidth(title)+2;
	int dashes=avail-need;
	if(dashes<2)
	{
		dashes=2;
	}
	int dashL=dashes/2;
	int dashR=dashes-dashL;
	string top="╭"+RepeatUtf8("─",dashL)+" "+title+" "+RepeatUtf8("─",dashR)+"╮";

	int y=1;
	SetConsoleTextAttribute(hOut,borderAttr);
	putAt(left,y,top);
	SetConsoleTextAttribute(hOut,oldAttr);

	//内容行: 左右各画一条竖线, 中间内容按显示宽度补齐
	for(int i=0;i<(int)lines.size();i++)
	{
		string body=PadDisplay(lines[i],innerW);

		SetConsoleTextAttribute(hOut,borderAttr);
		putAt(left,y+1+i,"│");
		putAt(left+boxW-1,y+1+i,"│");
		SetConsoleTextAttribute(hOut,oldAttr);

		putAt(left+2,y+1+i,body);
	}

	//底边
	SetConsoleTextAttribute(hOut,borderAttr);
	putAt(left,y+1+(int)lines.size(),"╰"+RepeatUtf8("─",boxW-2)+"╯");
	SetConsoleTextAttribute(hOut,oldAttr);

	//光标落到框下面两行, 后续的 cout 不会盖住底边
	COORD endPos={(SHORT)left,(SHORT)(y+3+(int)lines.size())};
	SetConsoleCursorPosition(hOut,endPos);
}

//按显示宽度裁剪: 只有真的超宽才截, 截断时末尾留一个省略号
//(ClipDisplay 是给 PageFrame 每行做截断用的, 不管超没超都会加 …, 双栏里不能用它)
static string ClipExact(const string& s,int width)
{
	if(StrWidth(s)<=width)
	{
		return s;
	}
	int w=0;
	string out;
	const unsigned char* p=(const unsigned char*)s.c_str();
	while(*p)
	{
		int step=1,add=1;
		if(*p<0x80) { step=1; add=1; }
		else if((*p&0xE0)==0xC0) { step=2; add=1; }
		else if((*p&0xF0)==0xE0) { step=3; add=2; }
		else { step=4; add=2; }
		if(w+add>width-1)
		{
			break;
		}
		out.append((const char*)p,step);
		w+=add;
		p+=step;
	}
	return out+"…";
}

//=================== 双栏框 ===================
//结构: ╭── 标题 ──╮
//      │ 左栏内容   │ 右栏内容 │
//      ╰───────────╯
//窄终端(<minWidth 列)或者太矮(<18 行)时自动退化成单栏(左栏 + 空行 + 右栏)。
void TwoPane::Draw(const string& title)
{
	clearScreen();

	int screenW=80;
	int screenH=25;
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	ZeroMemory(&csbi,sizeof(csbi));
	csbi.wAttributes=FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		screenW=csbi.srWindow.Right-csbi.srWindow.Left+1;
		screenH=csbi.srWindow.Bottom-csbi.srWindow.Top+1;
	}
	if(screenW<40) screenW=40;
	if(screenH<15) screenH=15;

	//退化: 单栏 (窄窗口不要让用户看到被挤成两截的界面)
	if(screenW<minWidth||screenH<18)
	{
		PageFrame pg;
		for(size_t i=0;i<left.size();i++)
		{
			pg.Add(left[i]);
		}
		if(!right.empty())
		{
			if(!left.empty())
			{
				pg.Blank();
			}
			for(size_t i=0;i<right.size();i++)
			{
				pg.Add(right[i]);
			}
		}
		pg.Draw(title);
		return;
	}

	int maxLines=screenH-4;
	int totalLines=(int)(left.size()>right.size()?left.size():right.size());
	if(totalLines>maxLines)
	{
		totalLines=maxLines;
	}
	if(totalLines<1)
	{
		totalLines=1;
	}

	int boxW=screenW-2;
	if(boxW>118)
	{
		boxW=118;
	}
	int innerW=boxW-7;                 // │ + 空格 + 左 + 空格 + │ + 空格 + 右 + 空格 + │ 里去掉两条边和三个空格
	int leftW=innerW*leftRatio/100;
	if(leftW<10)
	{
		leftW=10;
	}
	int rightW=innerW-leftW;
	if(rightW<10)
	{
		rightW=10;
	}
	boxW=leftW+rightW+7;

	int x0=(screenW-boxW)/2;
	if(x0<0)
	{
		x0=0;
	}

	WORD oldAttr=csbi.wAttributes;
	WORD borderAttr=FOREGROUND_BLUE|FOREGROUND_INTENSITY;

	auto putAt=[&](int x,int y,const string& text)
	{
		COORD p={(SHORT)x,(SHORT)y};
		SetConsoleCursorPosition(hOut,p);
		cout<<text;
		cout.flush();
	};

	int avail=boxW-2;
	int need=StrWidth(title)+2;
	int dashes=avail-need;
	if(dashes<2)
	{
		dashes=2;
	}
	int dashL=dashes/2;
	int dashR=dashes-dashL;
	string top="╭"+RepeatUtf8("─",dashL)+" "+title+" "+RepeatUtf8("─",dashR)+"╮";

	int y=1;
	SetConsoleTextAttribute(hOut,borderAttr);
	putAt(x0,y,top);
	SetConsoleTextAttribute(hOut,oldAttr);

	for(int i=0;i<totalLines;i++)
	{
		string l=(i<(int)left.size())?left[i]:"";
		string r=(i<(int)right.size())?right[i]:"";

		SetConsoleTextAttribute(hOut,borderAttr);
		putAt(x0,y+1+i,"│");
		SetConsoleTextAttribute(hOut,oldAttr);

		string lb=PadDisplay(ClipExact(l,leftW),leftW);
		string rb=PadDisplay(ClipExact(r,rightW),rightW);
		putAt(x0+2,y+1+i,lb);

		SetConsoleTextAttribute(hOut,borderAttr);
		putAt(x0+2+leftW,y+1+i," │ ");
		SetConsoleTextAttribute(hOut,oldAttr);

		putAt(x0+2+leftW+3,y+1+i,rb);

		SetConsoleTextAttribute(hOut,borderAttr);
		putAt(x0+boxW-1,y+1+i,"│");
		SetConsoleTextAttribute(hOut,oldAttr);
	}

	SetConsoleTextAttribute(hOut,borderAttr);
	putAt(x0,y+1+totalLines,"╰"+RepeatUtf8("─",boxW-2)+"╯");
	SetConsoleTextAttribute(hOut,oldAttr);

	COORD endPos={(SHORT)x0,(SHORT)(y+3+totalLines)};
	SetConsoleCursorPosition(hOut,endPos);
}

//=================== 整数输入(内置屏幕键盘也能用) ===================
//说明: 原来用的是 cin>>, 必须按回车、内置屏幕键盘也点不进去。
//      这里改成用 PressTest 逐位读: 点数字键就有反应, Enter 确认, Backspace 删一位。
//      回显只覆盖"当前这一行", 不 clearScreen, 所以上面已经画好的界面不会被冲掉。
//参数 allowNegative: 是否允许负号(内置屏幕键盘第 5 行有 "-" 键)
static long long ReadNumber(bool allowNegative)
{
	string s="";
	string keys="0 1 2 3 4 5 6 7 8 9 Enter Backspace";
	if(allowNegative)
	{
		keys+=" -";
	}
	while(true)
	{
		//在当前行回显: 先把这一行擦掉再写, 光标始终留在本行
		cout<<'\r'<<string(60,' ')<<'\r'<<"> "<<s<<flush;
		string k=PressTest(keys);
		if(k=="Enter")
		{
			//空输入(或只有负号)不算数, 继续等
			if(s.empty()||s=="-")
			{
				continue;
			}
			break;
		}
		if(k=="Backspace")
		{
			if(!s.empty())
			{
				s.erase(s.size()-1);
			}
			continue;
		}
		if(k=="-"&&allowNegative)
		{
			if(s.empty())
			{
				s="-";   //负号只能放在最前面
			}
			continue;
		}
		if(k.size()==1&&k[0]>='0'&&k[0]<='9')
		{
			if(s.size()<18)   //限制位数, 防止 long long 溢出
			{
				s+=k[0];
			}
		}
	}
	cout<<'\n';
	return atoll(s.c_str());
}

long long ReadLong() //安全的长整数读入(允许负数)
{
	return ReadNumber(true);
}

int ReadInt() //安全的整数读入(不允许负数, 用于菜单选择/进制等)
{
	return (int)ReadNumber(false);
}

//=================== 进制数字串输入 ===================
//用途: 进制转换里要输入"某个进制下的数字", 例如十六进制的 1A3F、三十六进制的 ZZZ
//特点: 1) 走 PressTest, 所以内置屏幕键盘也能一个一个点;
//      2) 只收 0-9 和 A-Z, 小写按下去会自动变成大写(ff 和 FF 等价);
//      3) Enter 确认, Backspace 删一位, 空串不算数。
string ReadRadixString()
{
	string s="";
	string keys="0 1 2 3 4 5 6 7 8 9 Enter Backspace";
	keys+=" A B C D E F G H I J K L M N O P Q R S T U V W X Y Z";
	while(true)
	{
		//只擦当前行回显, 不动上面已经画好的界面
		cout<<'\r'<<string(60,' ')<<'\r'<<"> "<<s<<flush;
		string k=PressTest(keys);
		if(k=="Enter")
		{
			if(s.empty())
			{
				continue;   //空串不接受
			}
			break;
		}
		if(k=="Backspace")
		{
			if(!s.empty())
			{
				s.erase(s.size()-1);
			}
			continue;
		}
		if(k.size()==1)
		{
			char c=k[0];
			if(c>='0'&&c<='9')
			{
				s+=c;
			}
			else if(c>='A'&&c<='Z')
			{
				s+=c;
			}
			else if(c>='a'&&c<='z')
			{
				s+=(char)(c-32);   //小写统一转大写, 免得后面算错
			}
			if(s.size()>32)
			{
				s.erase(s.size()-1);   //太长就不要了, 防溢出
			}
		}
	}
	cout<<'\n';
	return s;
}


//=================== 自由输入用的两个小工具 ===================
//把一个 UTF-16 码元接到 UTF-8 串尾
//说明: emoji 在 UTF-16 里是两个码元(高代理 + 低代理), 控制台会分两次给,
//      所以高代理先存起来, 等低代理到了再合成一个字符转成 4 字节的 UTF-8。
//      汉字在 UTF-16 里就是一个码元, 直接转。
static string& Utf8AppendWide(string& s, wchar_t wc)
{
	static wchar_t pendingHigh=0;   //还没配对的"高代理"

	if(wc>=0xD800&&wc<=0xDBFF)      //高代理: 先存着
	{
		pendingHigh=wc;
		return s;
	}
	if(wc>=0xDC00&&wc<=0xDFFF)      //低代理: 和存着的高代理配对
	{
		if(pendingHigh!=0)
		{
			wchar_t pair[3];
			pair[0]=pendingHigh;
			pair[1]=wc;
			pair[2]=0;
			pendingHigh=0;
			char buf[8];
			int n=WideCharToMultiByte(CP_UTF8,0,pair,2,buf,sizeof(buf),NULL,NULL);
			if(n>0)
			{
				s.append(buf,n);
			}
		}
		return s;
	}

	//普通字符(含 BMP 范围内的汉字、字母、数字、标点)
	pendingHigh=0;
	char buf[8];
	int n=WideCharToMultiByte(CP_UTF8,0,&wc,1,buf,sizeof(buf),NULL,NULL);
	if(n>0)
	{
		s.append(buf,n);
	}
	return s;
}

//删掉 UTF-8 串的最后一个"字符"
//注意: 不能直接删一个字节。汉字占 3 字节、emoji 占 4 字节,
//      从中间删会把字符撕成乱码(下次再编码就全错了)。
//      做法是末尾往回跳过 10xxxxxx 这类"后续字节", 找到字符的起始字节再整段删。
static string& Utf8DropLastChar(string& s)
{
	if(s.empty())
	{
		return s;
	}
	int i=(int)s.size()-1;
	while(i>0&&(((unsigned char)s[i])&0xC0)==0x80)
	{
		i--;
	}
	s.erase(i);
	return s;
}

//画一行"输入>"回显, 并把这一行擦干净再写
//为什么单独抽出来: 之前每轮循环都重画一次, 结果鼠标一动(一堆移动事件)就疯狂重绘,
//看起来就是屏幕在闪。现在改成"内容真的变了才画"。
static void DrawFreeLine(const string& s)
{
	cout<<'\r'<<string(100,' ')<<'\r'<<Z("输入> ","Input> ")<<s<<flush;
}

//=================== 焦点判断 ===================
//为什么需要:
//  GetAsyncKeyState 读的是"整个系统"的按键状态, 跟窗口焦点没有关系。
//  用户切到别的程序里打字, 本程序的菜单/时钟/内置键盘照样跟着响应,
//  表现就是"明明在别的窗口打字, 后台却在乱跳"。
//
//难点(上一版没做成的坑):
//  控制台程序的窗口不一定是它自己的。
//  · 传统 conhost: GetConsoleWindow() 返回真窗口, 比句柄就够了。
//  · Win11 的 Windows Terminal: GetConsoleWindow() 返回的是隐藏的
//    PseudoConsoleWindow, 前台窗口其实属于 WindowsTerminal.exe —— 句柄永远比不相等;
//    而按 IsWindowVisible 判断也不行, 那个伪窗口"可见"恒为真, 等于没判。
//所以分三条判据, 任意一条成立就算焦点在我们这儿:
//  ① 前台窗口就是本控制台窗口(传统 conhost)
//  ② 前台窗口是终端宿主窗口, 且标题与本控制台标题一致(Windows Terminal 单标签页)
//  ③ 前台进程在本进程的父辈链上(被 powershell / cmd 拉起来的情况)

//进程快照里我们关心的一条记录
struct ProcNode
{
	DWORD pid;
	DWORD ppid;
	bool  isExplorer;   //资源管理器(桌面/任务栏), 爬到它就停
	bool  isHost;       //是不是终端宿主/命令行外壳(只有这类祖先才可能显示我们)
};

//取窗口类名(类名都是 ASCII, 直接窄化, 不用走 UTF-8 转换)
static string WndClassName(HWND h)
{
	wchar_t buf[256]={0};
	if(GetClassNameW(h,buf,256)<=0)
	{
		return "";
	}

	string s;
	for(int i=0;buf[i]!=0;i++)
	{
		s+=(char)buf[i];
	}
	return s;
}

//这个类名的窗口是不是"终端宿主"(真正显示控制台的那个窗口)
static bool IsTerminalHostClass(const string& cls)
{
	return cls=="CASCADIA_HOSTING_WINDOW_CLASS"   //Windows Terminal
	    || cls=="ConsoleWindowClass"              //传统 conhost 窗口
	    || cls=="PseudoConsoleWindow";            //ConPTY 里的伪控制台窗口
}

//这些名字的进程是"终端宿主 / 命令行外壳": 控制台要么是它们画的窗口,
//要么是它们用 ConPTY 托起来的。只有这类祖先才可能"前台窗口就是我们"。
static bool IsShellHostName(const wchar_t* name)
{
	static const wchar_t* HOSTS[]={
		L"cmd.exe",L"powershell.exe",L"pwsh.exe",
		L"conhost.exe",L"openconsole.exe",
		L"windowsterminal.exe",L"wt.exe",
		L"mintty.exe",L"wezterm-gui.exe"
	};
	int count=(int)(sizeof(HOSTS)/sizeof(HOSTS[0]));
	for(int i=0;i<count;i++)
	{
		if(_wcsicmp(name,HOSTS[i])==0)
		{
			return true;
		}
	}
	return false;
}

//一次性把全系统进程表抓下来(顺带记进程名, 不用 OpenProcess —— 对高权限进程也读得到)
static void SnapshotProcs(vector<ProcNode>& out)
{
	out.clear();

	HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
	if(snap==INVALID_HANDLE_VALUE)
	{
		return;
	}

	//注意: 本项目没有定义 UNICODE 宏, 不显式写 W 版就会拿到 A 版结构体
	PROCESSENTRY32W pe;
	ZeroMemory(&pe,sizeof(pe));
	pe.dwSize=sizeof(pe);

	if(Process32FirstW(snap,&pe))
	{
		do
		{
			ProcNode node;
			node.pid=pe.th32ProcessID;
			node.ppid=pe.th32ParentProcessID;
			//只关心是不是资源管理器, 直接拿宽字符比(不区分大小写)
			node.isExplorer=(_wcsicmp(pe.szExeFile,L"explorer.exe")==0);
			node.isHost=IsShellHostName(pe.szExeFile);
			out.push_back(node);
		}
		while(Process32NextW(snap,&pe));
	}

	CloseHandle(snap);
}

static const ProcNode* FindProcNode(const vector<ProcNode>& list,DWORD pid)
{
	for(int i=0;i<(int)list.size();i++)
	{
		if(list[i].pid==pid)
		{
			return &list[i];
		}
	}
	return NULL;
}

//真正去问一次系统(比较贵, 由 IsProgramFocused 做缓存)
static bool CheckFocusNow()
{
	//锁屏 / 当前没有前台窗口: 一律算没有焦点
	HWND hFore=GetForegroundWindow();
	if(hFore==NULL)
	{
		return false;
	}

	//① 前台窗口就是控制台窗口(传统 conhost, 以及部分终端)
	HWND hCon=GetConsoleWindow();
	if(hCon!=NULL&&hFore==hCon)
	{
		return true;
	}

	DWORD fpid=0;
	GetWindowThreadProcessId(hFore,&fpid);
	if(fpid==0)
	{
		return false;
	}

	DWORD self=GetCurrentProcessId();
	if(fpid==self)
	{
		return true;   //窗口直接挂在本进程上(保险, 正常不会走到)
	}

	//② 前台窗口是终端宿主窗口, 而且标题和本控制台一样
	//为什么标题能当证据: 终端窗口的标题就是"当前激活标签页里那个控制台"的标题,
	//  没被用户改过名时两者完全相等; 切到别的标签页, 标题立刻变。
	//为什么不靠进程关系: ConPTY 下本程序与 WindowsTerminal.exe 之间没有父子关系
	//  (实测: 父进程是拉起它的脚本/启动器), 下一条在这种情况根本查不到。
	if(IsTerminalHostClass(WndClassName(hFore)))
	{
		wchar_t conTitle[512]={0};
		wchar_t foreTitle[512]={0};
		GetConsoleTitleW(conTitle,512);
		GetWindowTextW(hFore,foreTitle,512);
		if(conTitle[0]!=0&&wcscmp(conTitle,foreTitle)==0)
		{
			return true;
		}
	}

	//③ 前台进程在本进程的父辈链上(控制台宿主 / 拉起我们的那个 shell)
	vector<ProcNode> list;
	SnapshotProcs(list);

	DWORD cur=self;
	for(int depth=0;depth<16;depth++)   //最多爬 16 层, 防止父进程表成环时死循环
	{
		const ProcNode* me=FindProcNode(list,cur);
		if(me==NULL)
		{
			break;
		}

		DWORD ppid=me->ppid;
		if(ppid==0)
		{
			break;
		}

		const ProcNode* par=FindProcNode(list,ppid);
		if(par!=NULL&&par->isExplorer)
		{
			break;   //爬到桌面了: explorer 只是启动者, 不是我们的宿主窗口
		}

		//只认"终端宿主 / shell"这一类祖先。
		//不能放宽成"任意祖先都算": 启动器(脚本、IDE、python)自己也可能有窗口,
		//那样用户切到启动器窗口也会被当成"焦点还在本程序上"。
		if(par!=NULL&&par->isHost&&ppid==fpid)
		{
			return true;
		}

		cur=ppid;
	}

	return false;
}

bool IsProgramFocused()
{
	//环境变量 SFW_NO_FOCUS=1: 关掉焦点判断。
	//自动化测试注入的按键没有真焦点, 需要这个开关(和 SFW_NO_SHELL 一个用途)。
	static int noFocus=-1;
	if(noFocus<0)
	{
		char envBuf[8]={0};
		noFocus=(GetEnvironmentVariableA("SFW_NO_FOCUS",envBuf,sizeof(envBuf))>0
		         &&string(envBuf)=="1")?1:0;
	}
	if(noFocus==1)
	{
		return true;
	}

	//调用方是 2ms 一轮的扫描循环, 每轮都建进程快照太浪费 —— 100ms 复用一次结果。
	//用户从别的窗口切回来总有一点延迟感, 100ms 完全察觉不到。
	static DWORD lastTick=0;
	static bool  lastValue=false;

	DWORD now=GetTickCount();
	if(lastTick!=0&&(DWORD)(now-lastTick)<100)   //无符号差值, 计时器回绕也正确
	{
		return lastValue;
	}

	lastTick=now;
	lastValue=CheckFocusNow();
	return lastValue;
}

//=================== 自由输入(像普通控制台那样打字) ===================
//为什么需要:
//  PressTest 是一个键一个键地读(VK 虚拟键码), 而汉字、emoji 是输入法合成的,
//  不会产生单独的键码事件 —— 那条路永远打不出中文和 emoji。
//传 "Free" 进来就换成"逐字符读控制台输入事件":
//  实体键盘 -> 走输入法, 汉字/emoji/任意 Unicode 都能进来;
//  内置键盘 -> 鼠标点一下就插入对应字符, 和真按了键一样(两个通道同时有效)。
//  回车结束, Ctrl+V 粘贴剪贴板内容。
//注意: 调用方拿到的是"整行内容", 不要再逐键循环。
static string FreeInput()
{
	//把键盘画出来, "ALL" = 全部高亮(这个模式什么键都能按)
	VKB_Draw("ALL");

	HANDLE hIn=GetStdHandle(STD_INPUT_HANDLE);
	DWORD oldMode=0;
	GetConsoleMode(hIn,&oldMode);

	//改成逐字符模式:
	//  关行缓冲 —— 否则字符要等回车才一起交给我们, 没法边打边回显;
	//  关回显   —— 本函数自己画输入行(位置可控, 不能让系统乱写);
	//  关快速编辑 —— 否则鼠标一按就进选文本状态, 点击事件送不进来;
	//  开鼠标   —— 内置键盘要用。
	DWORD newMode=oldMode;
	newMode&=~ENABLE_LINE_INPUT;
	newMode&=~ENABLE_ECHO_INPUT;
	newMode&=~ENABLE_QUICK_EDIT_MODE;
	newMode|=ENABLE_MOUSE_INPUT;
	SetConsoleMode(hIn,newMode);

	//清掉上一界面留下的按键事件。
	//菜单(PressTest)是用 GetAsyncKeyState 读的, 它不消费输入队列,
	//所以刚才按"1"的那些按键事件(按一下会有好几个 autorepeat)还躺在队列里。
	//不清的话, 一进来就会被当成用户输入, 每个事件重画一次 —— 表现就是"还没打字画面先闪五六下"。
	FlushConsoleInputBuffer(hIn);

	string s="";    //已经输入的内容(UTF-8)
	DrawFreeLine(s);

	while(true)
	{
		//--------------- 通道一: 内置键盘(鼠标点击) ---------------
		//用 MouseOnly 版本, 它看到队头是键盘事件就让路, 所以下面的键盘通道不会被打断
		string vk;
		if(VKB_PollMouseOnly(vk))
		{
			if(vk=="Enter")
			{
				break;
			}
			bool changed=false;
			if(vk=="Backspace")
			{
				if(!s.empty())
				{
					Utf8DropLastChar(s);
					changed=true;
				}
			}
			else if(vk.size()==1)
			{
				//字母/数字/减号: 屏幕上显示的是什么就输入什么(内置键盘只画大写)
				s+=vk[0];
				changed=true;
			}
			//Esc / Tab / 方向键在这个模式没有意义, 忽略
			if(changed)
			{
				DrawFreeLine(s);
			}
			continue;
		}

		//--------------- 先看一眼队头是什么, 别乱读 ---------------
		//这里是关键: 以前直接 ReadConsoleInputW, 它会把鼠标事件也取走,
		//然后被下面的"不是键盘就跳过"丢掉 —— 内置键盘就永远收不到点击了。
		INPUT_RECORD rec;
		DWORD n=0;
		if(!PeekConsoleInputW(hIn,&rec,1,&n)||n==0)
		{
			//队列里暂时没东西: 等一小会儿再来, 不要空转烧 CPU
			WaitForSingleObject(hIn,30);
			continue;
		}
		if(rec.EventType!=KEY_EVENT)
		{
			//鼠标点了空处、窗口尺寸变化之类: 取走丢掉, 但绝对不重画
			ReadConsoleInputW(hIn,&rec,1,&n);
			continue;
		}

		//--------------- 通道二: 实体键盘 / 输入法 ---------------
		if(!ReadConsoleInputW(hIn,&rec,1,&n))
		{
			break;
		}
		KEY_EVENT_RECORD& k=rec.Event.KeyEvent;
		if(!k.bKeyDown)
		{
			continue;   //只要按下, 抬起忽略
		}
		if(k.wVirtualKeyCode==VK_RETURN)
		{
			break;      //回车 = 输入完成
		}

		bool changed=false;
		if(k.wVirtualKeyCode==VK_BACK)
		{
			if(!s.empty())
			{
				Utf8DropLastChar(s);
				changed=true;
			}
		}
		else if(k.wVirtualKeyCode=='V'&&(GetAsyncKeyState(VK_CONTROL)&0x8000))
		{
			s+=ReadFromClipboard();   //Ctrl+V: 粘进来(中文/emoji 最省事的办法)
			changed=true;
		}
		else
		{
			wchar_t wc=k.uChar.UnicodeChar;
			if(wc!=0)
			{
				Utf8AppendWide(s,wc);
				changed=true;
			}
		}
		if(changed)
		{
			DrawFreeLine(s);
		}
	}

	SetConsoleMode(hIn,oldMode);   //还原控制台模式, 否则后面的界面收不到正常按键

	//等回车键松开再返回: PressTest 的边沿检测不知道这里按过回车,
	//不等的话下一个 PressTest 会立刻读到"还按着的回车", 界面一闪就过去了
	//最多等 1 秒: 焦点切走时用户在别的窗口一直按着回车, 这里会一直卡住
	for(int wait=0;wait<100&&(GetAsyncKeyState(VK_RETURN)&0x8000);wait++)
	{
		Sleep(10);
	}

	//换一行, 让后面的输出从下一行开始, 不会盖住刚输入的这行
	cout<<'\n';
	return s;
}

string PressTest(const string& validKeys)
{
	//"Free" = 自由输入: 走控制台输入事件, 支持输入法/汉字/emoji, 同时内置键盘也能用
	//(必须放在最前面: 这个模式不需要下面那套虚拟键码扫描)
	if(validKeys=="Free"||validKeys=="free")
	{
		return FreeInput();
	}

	//先把内置屏幕键盘画出来(设置里开了才画)。validKeys 决定哪些键亮。
	VKB_Draw(validKeys);

	//=================== 死区表(只初始化一次) ===================
	//1. MSDN 虚拟键码表里标注 Reserved / 未定义的区间: 某些键盘驱动会让
	//   GetAsyncKeyState(255) 这类保留码恒返回"按下", 不屏蔽的话本函数永远不阻塞,
	//   上层界面就会不停地重绘(表现是"没按按键却一直闪")。
	//2. 鼠标键(左/右/中/侧键)也必须屏蔽:
	//   屏幕键盘(osk.exe)每点一下 = 一次鼠标左键 + 一次 SendInput 注入的键盘事件,
	//   而注入的那个键只按住几毫秒。如果把鼠标键当按键处理, 就会为它睡 200ms
	//   或者回到开头重扫, 那几毫秒的注入事件必然被错过 —— 屏幕键盘就"按了没反应"。
	//   屏蔽之后鼠标点击被彻底忽略, 扫描继续往后走, 才能正常拿到注入的字母键。
	static bool deadKey[256];
	static bool deadReady=false;
	if(!deadReady)
	{
		static const int deadRange[][2]={
			{0x00,0x00},{0x07,0x07},{0x0A,0x0B},{0x0E,0x0F},{0x16,0x1A},{0x1E,0x1F},
			{0x3A,0x3F},{0x40,0x40},{0x5E,0x5F},{0x6A,0x6F},{0x88,0x8F},{0x97,0x9F},
			{0xB0,0xB9},{0xC1,0xDA},{0xE0,0xE0},{0xE8,0xEF},{0xF6,0xFF}
		};
		int rangeCount=(int)(sizeof(deadRange)/sizeof(deadRange[0]));
		for(int r=0;r<rangeCount;r++)
		{
			for(int k=deadRange[r][0];k<=deadRange[r][1];k++)
			{
				deadKey[k]=true;
			}
		}
		deadKey[VK_LBUTTON]=true;    //鼠标左键
		deadKey[VK_RBUTTON]=true;    //鼠标右键
		deadKey[VK_MBUTTON]=true;    //鼠标中键
		deadKey[VK_XBUTTON1]=true;   //鼠标侧键 1
		deadKey[VK_XBUTTON2]=true;   //鼠标侧键 2
		deadReady=true;
	}

	//=================== 边沿检测状态表 ===================
	//keyDown[key] 记录"上一轮扫描时这个键是不是按着"。
	//只有"这一轮按下、上一轮没按"才算一次真实输入。
	//作用: 1) 不再需要 Sleep(200) 去抖, 按键响应更快;
	//      2) 按住不放不会连续触发;
	//      3) 每次调用都能立刻返回, 中间不睡长觉, 不会漏掉屏幕键盘那种短按键。
	//static: 跨多次调用保留, 返回后再进来仍然知道哪些键还按着。
	static bool keyDown[256]={false};

	while (_kbhit()) {//清空缓冲区 
        _getch();
    }
    while (true) {
        //通道 0: 焦点判断。
        //焦点不在本程序上时一概不产出输入(否则用户在别的窗口打字, 这边也跟着跳)。
        //切回来的第一轮先把"按键状态表"同步成当时真正按着的键:
        //不同步的话, 切走期间按住不放的键会被当成"刚按下"而误触发一次;
        //同步之后它已经是"按着"状态, 必须松开重按才算一次新输入。
        //保险: 焦点判断失灵时(用户改了终端标签页标题、换了没见过的终端),
        //      按键事件本身只会送给有焦点的那个控制台 —— 队列里真出现按键,
        //      就说明焦点其实在我们这儿, 这一轮照常往下扫。
        static bool focusSynced=false;   //按键状态表是否已按当前焦点同步过
        bool focused=IsProgramFocused();

        if(!focused)
        {
            HANDLE focusProbe=GetStdHandle(STD_INPUT_HANDLE);
            INPUT_RECORD probeRec;
            DWORD probeN=0;
            while(PeekConsoleInputW(focusProbe,&probeRec,1,&probeN)&&probeN>0
                  &&probeRec.EventType==KEY_EVENT)
            {
                if(probeRec.Event.KeyEvent.bKeyDown)
                {
                    focused=true;
                }
                ReadConsoleInputW(focusProbe,&probeRec,1,&probeN);
            }
        }

        if(focused)
        {
            if(!focusSynced)
            {
                for(int key=1;key<256;key++)
                {
                    if(deadKey[key])
                    {
                        continue;
                    }
                    keyDown[key]=(GetAsyncKeyState(key)&0x8000)!=0;
                }
                focusSynced=true;
            }
        }
        else
        {
            focusSynced=false;
            Sleep(30);   //没有焦点: 不用 2ms 一轮, 省点 CPU
            continue;
        }

        //通道 1: 内置屏幕键盘(鼠标点击)。点中可用的键就直接返回。
        {
            string vkbKey;
            if(VKB_Poll(vkbKey))
            {
                return vkbKey;
            }
        }
        //通道 2: 实体键盘 / Windows 屏幕键盘注入的按键(轮询)
        for (int key = 1; key < 256; key++) {//key=1 起, 跳过保留值0
            if(deadKey[key])
            {
                continue;//死区码 / 鼠标键: 一律不当作键盘输入
            }
            bool now=(GetAsyncKeyState(key)&0x8000)!=0;
            if(!now)
            {
                keyDown[key]=false;//已经松开, 下次按下还能再触发
                continue;
            }
            if(keyDown[key])
            {
                continue;//一直按着, 不算新的一次按键
            }
            keyDown[key]=true;//记下"这次按下了"

            switch (key) {
                case VK_ESCAPE:  return "Esc";
                case VK_SPACE:   return "Space";
                case VK_RETURN:  return "Enter";
                case VK_BACK:    return "Backspace";
                case VK_SHIFT:   return "Shift";
                case VK_CONTROL: return "Ctrl";
                case VK_MENU:    return "Alt";
                case VK_TAB:     return "Tab";
                case VK_CAPITAL: return "Caps Lock";

                default:
                    // 处理字母键 A-Z
                    if (key >= 'A' && key <= 'Z') {
                        return string(1, char(key));
                    }
                    // 处理数字键 0-9
                    else if (key >= '0' && key <= '9') {
                        return string(1, char(key));
                    }
                    // 处理功能键 F1-F12
                    else if (key >= VK_F1 && key <= VK_F12) {
                        int fNum = key - VK_F1 + 1;
                        return "F" + to_string(fNum);
                    }
                    // 处理方向键
                    else if (key == VK_LEFT)  return "左";
                    else if (key == VK_UP)    return "上";
                    else if (key == VK_RIGHT) return "右";
                    else if (key == VK_DOWN)  return "下";
                    //减号: 负数输入要用(主键盘和小键盘两种都认)
                    else if (key == VK_OEM_MINUS)  return "-";
                    else if (key == VK_SUBTRACT)   return "-";
                    else {
                        // 其他未处理的键显示虚拟键码
                        return "VK_Code: " + to_string(key);
                    }
            }
        }
        Sleep(2); // 2ms 扫描间隔: 屏幕键盘注入的按键可能只有几毫秒, 间隔必须比它小
    }
}
void ccb() {//clearConioBuffer
    while (_kbhit()) {
        _getch(); // 读取并丢弃一个字符
    }
}
string CinString(string mode, string title)
{
	if(mode=="password")
	{
		string s="";
		clearScreen();
		int big=0,real=0;
		while(true)
		{
			clearScreen();
			if(title.empty())
			{
				if(real==0)
				{
					cout<<Z("您的密码(已被加密)","Your password (encrypted)")<<'\n';
				}
				else
				{
					cout<<Z("您的密码","Your password")<<'\n';
				}
			}
			else
			{
				cout<<title<<'\n';
			}
			for(int i=0;i<s.size();i++)
			{
				if(real==0)
				{
					cout<<'*';
				}
				else
				{
					cout<<s[i];
				}
			}
			string now=PressTest();
			if(now=="Enter")
			{
				return s;
			}
			
			if(now=="Alt"||now=="164"||now=="165")
			{
				if(big==1)big=0;
				else big=1;
			}
			if(now=="Backspace"&&s.size()>0)
			{
				s.erase(s.size()-1,1);
			}
			if(now=="Ctrl"||now=="162"||now=="163")
			{
				if(real==1)real=0;
				else real=1;
			}
			if(now[0]>='A'&&now[0]<='Z')
			{
				if(now.size()==1)
				{
					if(big==0)
					{
						s=s+char(now[0]+32);
					}
					else
					{
						s=s+now[0];
					} 
				}
				
			}
			if(now[0]>='0'&&now[0]<='9')
			{
				s=s+now[0];
			}
			Sleep(100);
		}
	}
	if(mode=="name")
	{
		/*cout<<'\n'<<Z("[提示: 本软件使用安全输入键盘, 你只可以输入字母/数字, 其它的按键均不能输入!","[Note: this app uses a safe input keyboard. Only letters and digits are accepted; other keys are ignored.")<<'\n';
		cout<<Z("如果您输入完成, 请键入Enter ; \n如果您想删除上一个文本, 请键入Backspace ; \n如果您想切换大写输入, 请键入Alt \n功能键(如Ctrl)请单击而非按住!!!!!! \n每个字母输入会有500ms的响应间隔","Press Enter when you are done; \npress Backspace to delete the last character; \npress Alt to toggle upper case. \nPress function keys (such as Ctrl) once instead of holding them! \nEach key press has a 500 ms response interval.")<<'\n';
		cout<<'\n'<<Z("如果您看完了输入须知，请按任意键，进入沉浸式输入(安全输入)模式","When you have read this, press any key to enter safe input mode.") ;*/
		string s="";
		clearScreen();
		int big=0;
		while(true)
		{
			clearScreen();
			if(title.empty())
			{
				cout<<Z("您的用户名:","Your username:")<<'\n';
			}
			else
			{
				cout<<title<<'\n';
			}
			cout<<s;
			string now=PressTest();
			if(now=="Enter")
			{
				return s;
			}
			if(now=="Alt"||now=="164"||now=="165")
			{
				if(big==1)big=0;
				else big=1;
			}
			if(now=="Backspace"&&s.size()>0)
			{
				s.erase(s.size()-1,1);
			}
			if(now[0]>='A'&&now[0]<='Z')
			{
				if(now.size()==1)
				{
					if(big==0)
					{
						s=s+char(now[0]+32);
					}
					else
					{
						s=s+now[0];
					} 
				}	
			}
			if(now[0]>='0'&&now[0]<='9')
			{
				s=s+now[0];
			}
			Sleep(100);
		}
	}
	if(mode=="text")
	{
		//自定义标题的单行输入: 用于输入确认文字(例如删除账户时的 iwanttodoit)
		//只接受字母/数字, Alt 切换大小写, Backspace 删除, Enter 完成
		string s="";
		clearScreen();
		int big=0;
		while(true)
		{
			clearScreen();
			cout<<title<<'\n';
			cout<<s;
			string now=PressTest();
			if(now=="Enter")
			{
				return s;
			}
			if(now=="Alt"||now=="164"||now=="165")
			{
				if(big==1)big=0;
				else big=1;
			}
			if(now=="Backspace"&&s.size()>0)
			{
				s.erase(s.size()-1,1);
			}
			if(now[0]>='A'&&now[0]<='Z')
			{
				if(now.size()==1)
				{
					if(big==0)
					{
						s=s+char(now[0]+32);
					}
					else
					{
						s=s+now[0];
					}
				}
			}
			if(now[0]>='0'&&now[0]<='9')
			{
				s=s+now[0];
			}
			Sleep(100);
		}
	}
	return "error!!!";
}
string GetExecutableDirWithDoubleSlash() {//获取可执行文件目录 
    char buffer[MAX_PATH];
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    std::string path(buffer);
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos) {
        std::string dir = path.substr(0, pos);
        // 将单斜杠转换为双斜杠
        size_t slashPos = 0;
        while ((slashPos = dir.find('\\', slashPos)) != std::string::npos) {
            dir.replace(slashPos, 1, "\\\\");
            slashPos += 2;
        }
        return dir;
    }
	return "error!!!";
}
bool CopyToClipboard(const std::string& text) {
    // 1. 打开剪贴板，参数 NULL 表示关联到当前任务
    if (!OpenClipboard(nullptr)) {
        return false;
    }

    // 2. 清空剪贴板，这会释放之前可能由其他应用持有的数据
    if (!EmptyClipboard()) {
        CloseClipboard();
        return false;
    }

    // 3. 将 UTF-8 字符串转换为 Windows 广泛使用的 UTF-16 编码
    int wcharCount = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (wcharCount == 0) {
        CloseClipboard();
        return false;
    }

    // 4. 分配可移动的全局内存，用于存放 UTF-16 字符串
    //    大小 = (字符数 + 1个结尾空字符) * 每个宽字符占用的字节数
    HGLOBAL hGlobalMem = GlobalAlloc(GMEM_MOVEABLE, wcharCount * sizeof(wchar_t));
    if (hGlobalMem == nullptr) {
        CloseClipboard();
        return false;
    }

    // 5. 锁定内存，将转换后的 UTF-16 字符串复制进去，然后解锁
    wchar_t* lockedMem = static_cast<wchar_t*>(GlobalLock(hGlobalMem));
    if (lockedMem == nullptr) {
        GlobalFree(hGlobalMem);
        CloseClipboard();
        return false;
    }

    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, lockedMem, wcharCount);
    GlobalUnlock(hGlobalMem);

    // 6. 将数据句柄交给剪贴板。注意：从此刻起，剪贴板拥有该内存，我们不应再操作它
    if (SetClipboardData(CF_UNICODETEXT, hGlobalMem) == nullptr) {
        GlobalFree(hGlobalMem); // SetClipboardData 失败时，需要我们释放内存
        CloseClipboard();
        return false;
    }

    // 7. 关闭剪贴板
    CloseClipboard();
    return true;
}

//从剪贴板读取文本, 返回 UTF-8
//为什么需要:
//  程序自带的输入层(PressTest)是按虚拟键码取键的, 打不出汉字和 emoji;
//  而本程序内部统一按 UTF-8 存字符串, 剪贴板里却是 UTF-16,
//  所以要在这里做一次转换, 外面拿到的就是能直接 cout 的 UTF-8。
//返回: 读到文本就返回内容; 剪贴板为空/没有文本/打不开时返回空字符串
string ReadFromClipboard()
{
	//剪贴板同一时刻只能被一个程序占用, 别的程序可能正开着, 所以试几次
	for(int attempt=0;attempt<5;attempt++)
	{
		if(!OpenClipboard(NULL))
		{
			Sleep(50);
			continue;
		}

		string result="";

		//优先按 Unicode 文本取(能原样保留汉字/emoji)
		HANDLE h=GetClipboardData(CF_UNICODETEXT);
		if(h!=NULL)
		{
			wchar_t* p=(wchar_t*)GlobalLock(h);
			if(p!=NULL)
			{
				//先问需要多少字节(含结尾的 0)
				int need=WideCharToMultiByte(CP_UTF8,0,p,-1,NULL,0,NULL,NULL);
				if(need>1)
				{
					string tmp(need-1,'\0');   //减掉结尾的 0
					WideCharToMultiByte(CP_UTF8,0,p,-1,&tmp[0],need,NULL,NULL);
					result=tmp;
				}
				GlobalUnlock(h);
			}
		}
		else
		{
			//退一步: 有些程序只放了 ANSI 文本, 按系统代码页(GBK)先转 UTF-16 再转 UTF-8
			h=GetClipboardData(CF_TEXT);
			if(h!=NULL)
			{
				char* p=(char*)GlobalLock(h);
				if(p!=NULL)
				{
					int need=MultiByteToWideChar(CP_ACP,0,p,-1,NULL,0);
					if(need>1)
					{
						wstring w(need-1,L'\0');
						MultiByteToWideChar(CP_ACP,0,p,-1,&w[0],need);
						int need2=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,NULL,0,NULL,NULL);
						if(need2>1)
						{
							string tmp(need2-1,'\0');
							WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,&tmp[0],need2,NULL,NULL);
							result=tmp;
						}
					}
					GlobalUnlock(h);
				}
			}
		}

		CloseClipboard();
		return result;
	}
	return "";
}
//全局变量储存区-需要依靠其他函数
std::string usersFile = GetExecutableDirWithDoubleSlash() + "\\system\\users.password";
std::string planeScore = GetExecutableDirWithDoubleSlash() + "\\score-planefight.txt";
string zhaopingposition="\""+GetExecutableDirWithDoubleSlash()+"\\out\\url\\Zhaoping.url"+"\"";
string g_lang="zh_cn";
int g_isVKB=0;//屏幕键盘(osk.exe)支持开关: 1 开 / 0 关, 在设置中心里切换
string settingsFile=GetExecutableDirWithDoubleSlash()+"\\system\\settings.ini";//全部设置集中在这里(和账号库同在 system 目录)
int lastuserflag=0;
string lastusername="";
string lastpasshash="";
//=================== 配置文件(out\settings.ini) ===================
//说明: 1.1.3 起所有设置集中到这一个 ini, 用 Windows 自带的 INI 读写接口处理,
//      不再为每一项新建一个小文件, 也不再自己解析文本。
//      值必须是纯 ASCII(zh_cn / default / 盐$哈希 ...):
//      INI 的 A 版接口按系统代码页(GBK)解释字符串, 写中文进去会乱码。

//读一项设置; 文件不存在、section/key 不存在时都返回 def
string GetSetting(const char* section, const char* key, const char* def)
{
	char buf[4096];
	buf[0]='\0';
	GetPrivateProfileStringA(section,key,def,buf,sizeof(buf)-1,settingsFile.c_str());
	return string(buf);
}

//=================== 断点恢复 ===================
//为什么用 ini 而不是另开文件: 这就是一个两行的配置, 再开个文件反而更难维护。
//⚠️ entry_point 的默认值是空, 而 WritePrivateProfileString 写空串等于删键,
//   所以"没有断点"时这个键根本不存在, GetSetting 读出来就是空串, 正好。
bool EntryPointEnabled()
{
	return GetSetting("general","entry_point_flag","0")=="1";
}

string GetEntryPoint()
{
	return GetSetting("general","entry_point","");
}

void SetEntryPoint(const char* name)
{
	if(!EntryPointEnabled())
	{
		return;
	}
	SetSetting("general","entry_point",name);
}

void ClearEntryPoint()
{
	if(!EntryPointEnabled())
	{
		return;
	}
	SetSetting("general","entry_point","");   //写空串 = 删键
}

//写一项设置; 目录或文件不存在时先建好, 然后再写
void SetSetting(const char* section, const char* key, const string& value)
{
	EnsureSettingsFile();
	WritePrivateProfileStringA(section,key,value.c_str(),settingsFile.c_str());
}

//只在"这一项不存在或为空"时补上默认值; 已经存在的绝不覆盖
//(以后每次加新设置项, 老用户的 settings.ini 会自动补齐, 不用手动删文件)
static void WriteDefaultIfMissing(const char* section, const char* key, const char* def)
{
	char buf[512];
	buf[0]='\0';
	GetPrivateProfileStringA(section,key,"",buf,sizeof(buf)-1,settingsFile.c_str());
	if(buf[0]=='\0')
	{
		WritePrivateProfileStringA(section,key,def,settingsFile.c_str());
	}
}

//确保 system 目录与 settings.ini 存在, 并把缺失的设置项补成默认值
void EnsureSettingsFile()
{
	//system 目录正常由 EnsureUserDir 建好, 这里再确保一次(单独调用本函数时也能工作)
	CreateDirectoryA((GetExecutableDirWithDoubleSlash()+"\\system").c_str(),NULL);

	//1.1.3 早期版本把配置放在 out\settings.ini, 现在统一到 system\settings.ini。
	//新位置还没有文件、老位置却有, 就把老文件搬过来, 免得用户的主题/语言/自动登录全丢。
	string oldFile=GetExecutableDirWithDoubleSlash()+"\\out\\settings.ini";
	if(GetFileAttributesA(settingsFile.c_str())==INVALID_FILE_ATTRIBUTES&&
	   GetFileAttributesA(oldFile.c_str())!=INVALID_FILE_ATTRIBUTES)
	{
		MoveFileA(oldFile.c_str(),settingsFile.c_str());
	}

	//逐项检查, 缺哪项补哪项。注意不能整份重写, 否则会把用户的设置冲掉。
	//默认值为空的项(auto_login_user / hash / skip_version)不用补, 读的时候默认就是空。
	WriteDefaultIfMissing("general","language","zh_cn");
	WriteDefaultIfMissing("general","first_start_done","0");
	WriteDefaultIfMissing("general","is_vkb","0");
	//启动方式: cmd / powershell / powershell_admin。
	//默认 powershell, 保持 1.1.3 之前的行为(双击时自动转到 PowerShell 窗口)。
	WriteDefaultIfMissing("general","start_way","powershell");
	WriteDefaultIfMissing("general","entry_point_flag","0");
	//快速启动: 1 = 跳过启动画面和启动检查, 直接进主界面
	WriteDefaultIfMissing("general","fast_start","0");
	//点窗口右上角 X 时的行为: normal(正常关闭) / smallest(最小化) / under(最小化到托盘)
	WriteDefaultIfMissing("general","after_close","normal");
	WriteDefaultIfMissing("account","trial_flag","0");
	WriteDefaultIfMissing("account","auto_login_flag","0");
	WriteDefaultIfMissing("update","last_check","0");
	//1.1.3 开发期用过的旧键名, 已经改成 is_vkb, 顺手清掉(传 NULL 表示删除这个键)
	//1.1.5 起取消了主题功能, 主题键留着没用, 老用户的 ini 里顺手删掉
	WritePrivateProfileStringA("general","theme",NULL,settingsFile.c_str());
	WritePrivateProfileStringA("general","is_osk",NULL,settingsFile.c_str());
	//1.1.4 开发期首次向导里短暂用过 start_mode 这个名字, 已经统一成 start_way(和设置中心一致),
	//这里把残留的旧键清掉, 免得以后有人看到两个键不知道该信哪个
	WritePrivateProfileStringA("general","start_mode",NULL,settingsFile.c_str());
}

//删掉 1.1.3 之前散落的那几个小配置文件, 内容已经并入 settings.ini
//调用前必须确认 settings.ini 已经存在, 否则会把唯一的数据源删掉
void CleanOldVariableFiles()
{
	const char* oldFiles[]={
		"testusername.txt",
		"lastuser.sfw",
		"lastusername.sfw",
		"lastpassword.sfw",
		"theme.txt",
		"language.txt",
		"first_start_flag.txt",
		"lastupdatecheck.sfw",
		"skipversion.sfw"
	};
	int count=(int)(sizeof(oldFiles)/sizeof(oldFiles[0]));
	string dir=GetExecutableDirWithDoubleSlash()+"\\out\\variable\\";
	for(int i=0;i<count;i++)
	{
		//文件不存在时 DeleteFileA 会失败, 这里不关心结果
		DeleteFileA((dir+oldFiles[i]).c_str());
	}
}

//读取全部设置到内存(启动时调用一次)
void ReadVariable()
{
	//------ 界面相关 ------
	g_lang=GetSetting("general","language","zh_cn");
	if(g_lang!="zh_cn"&&g_lang!="en")//只认这两种, 其他值一律回中文
	{
		g_lang="zh_cn";
	}

	//屏幕键盘支持: 0 关 / 1 开(开启后焦点在屏幕键盘上时本软件也接受按键)
	g_isVKB=(GetSetting("general","is_vkb","0")=="1")?1:0;

	//------ 账号相关 ------
	testuserflag=(GetSetting("account","trial_flag","0")=="1");

	lastuserflag=(GetSetting("account","auto_login_flag","0")=="1");
	lastusername=GetSetting("account","auto_login_user","");
	lastpasshash=GetSetting("account","auto_login_hash","");
	if(lastpasshash=="0")//1.1.2 及更早用 "0" 占位表示"没有"
	{
		lastpasshash="";
	}
}


string test;

//=================== 账号库(system\\users.password) ===================
//说明: 用户名和密码存储串写在同一行, 用 Tab 分隔
//      这样"写一半"最多丢掉一个账号, 不会像原来的双文件那样把后面全部错位

bool EnsureUserDir()
{
    string dir = GetExecutableDirWithDoubleSlash() + "\\system";
    if (CreateDirectoryA(dir.c_str(), NULL))
    {
        return true;
    }
    //目录已存在也算成功
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

//把一行拆成 用户名 / 密码存储串; 格式不对返回 false
static bool SplitUserLine(const string& line, string& name, string& hash)
{
    size_t p = line.find('\t');
    if (p == string::npos)
    {
        return false;
    }
    name = line.substr(0, p);
    hash = line.substr(p + 1);
    //手工编辑文件时可能引入行尾的 \r, 去掉
    if (!hash.empty() && hash[hash.size() - 1] == '\r')
    {
        hash.erase(hash.size() - 1);
    }
    return (!name.empty()) && (!hash.empty());
}

bool LoadUserDb(vector<string>& names, vector<string>& hashes)
{
    names.clear();
    hashes.clear();
    ifstream in;
    in.open(usersFile.c_str(), ios::in);
    if (!in.is_open())
    {
        //文件还不存在: 当作空账号库, 不算错误
        return true;
    }
    string line;
    while (getline(in, line))
    {
        if (line.empty())
        {
            continue;
        }
        string name, hash;
        if (!SplitUserLine(line, name, hash))
        {
            continue;   //格式不对的行直接跳过, 不影响其它账号
        }
        names.push_back(name);
        hashes.push_back(hash);
    }
    in.close();
    return true;
}

bool UserExists(const string& name)
{
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    for (size_t i = 0; i < names.size(); i++)
    {
        if (names[i] == name)
        {
            return true;
        }
    }
    return false;
}

bool FindUserHash(const string& name, string& hash)
{
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    for (size_t i = 0; i < names.size(); i++)
    {
        if (names[i] == name)
        {
            hash = hashes[i];
            return true;
        }
    }
    return false;
}

bool AppendUser(const string& name, const string& hash)
{
    if (!EnsureUserDir())
    {
        return false;
    }
    ofstream out;
    out.open(usersFile.c_str(), ios::app);
    if (!out.is_open())
    {
        return false;
    }
    out << name << '\t' << hash << '\n';
    out.close();
    //close 之后流状态仍然保留, 用它判断是否真的写成功
    return !out.fail();
}

int CountUsers()
{
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    return (int)names.size();
}


//把整个账号库写回文件
//先写 .tmp 再替换原文件: 万一写到一半失败(磁盘满/程序被杀), 原账号库不会被破坏
static bool SaveUserDb(const vector<string>& names, const vector<string>& hashes)
{
    if (!EnsureUserDir())
    {
        return false;
    }
    string tmpFile = usersFile + ".tmp";
    ofstream out;
    out.open(tmpFile.c_str());
    if (!out.is_open())
    {
        return false;
    }
    for (size_t i = 0; i < names.size() && i < hashes.size(); i++)
    {
        out << names[i] << '\t' << hashes[i] << '\n';
    }
    out.close();
    if (out.fail())
    {
        DeleteFileA(tmpFile.c_str());
        return false;
    }
    //MOVEFILE_REPLACE_EXISTING: 目标已存在时直接覆盖
    if (!MoveFileExA(tmpFile.c_str(), usersFile.c_str(), MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileA(tmpFile.c_str());
        return false;
    }
    return true;
}

//查找用户名所在的下标, 找不到返回 -1
static int FindUserIndex(const vector<string>& names, const string& name)
{
    for (size_t i = 0; i < names.size(); i++)
    {
        if (names[i] == name)
        {
            return (int)i;
        }
    }
    return -1;
}

//改用户名: 密码存储串原样保留
bool RenameUser(const string& oldName, const string& newName)
{
    if (oldName == newName)
    {
        return false;
    }
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    if (FindUserIndex(names, newName) >= 0)
    {
        return false;   //新用户名已被占用
    }
    int idx = FindUserIndex(names, oldName);
    if (idx < 0)
    {
        return false;   //原来的用户名不存在
    }
    names[idx] = newName;
    return SaveUserDb(names, hashes);
}

//改密码: 只替换密码存储串, 用户名不动
bool UpdateUserHash(const string& name, const string& hash)
{
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    int idx = FindUserIndex(names, name);
    if (idx < 0)
    {
        return false;
    }
    hashes[idx] = hash;
    return SaveUserDb(names, hashes);
}

//删除账号: 其余账号原样保留
bool DeleteUser(const string& name)
{
    vector<string> names, hashes;
    LoadUserDb(names, hashes);
    int idx = FindUserIndex(names, name);
    if (idx < 0)
    {
        return false;
    }
    names.erase(names.begin() + idx);
    hashes.erase(hashes.begin() + idx);
    return SaveUserDb(names, hashes);
}


//=================== 旧账号数据迁移 ===================
//1.1.1 及更早: 账号在 Users.txt / Password.txt 两个文件里按行对齐
//1.1.2 起:    统一到 system\\users.password (每行 用户名<TAB>密码存储串)
//只在"新账号库为空"时执行一次; 成功后把旧文件改名成 .migrated.bak 留底, 不直接删
bool MigrateOldAccountFiles()
{
    //新账号库已经有数据, 说明不是第一次跑新版, 不迁移
    if (CountUsers() > 0)
    {
        return false;
    }
    string oldUsers = GetExecutableDirWithDoubleSlash() + "\\Users.txt";
    string oldPass  = GetExecutableDirWithDoubleSlash() + "\\Password.txt";
    ifstream fu;
    ifstream fp;
    fu.open(oldUsers.c_str());
    fp.open(oldPass.c_str());
    if (!fu.is_open() || !fp.is_open())
    {
        //没有旧数据(或只缺一个), 不迁移
        if (fu.is_open()) fu.close();
        if (fp.is_open()) fp.close();
        return false;
    }
    vector<string> names, hashes;
    string n, p;
    while (getline(fu, n) && getline(fp, p))
    {
        if (n.empty() || p.empty())
        {
            continue;
        }
        //1.1.1 存的是明文, 1.1.2 早期存的是"盐$哈希", 两种都要兼容
        if (!IsPasswordHash(p))
        {
            p = MakePasswordHash(p);   //旧明文就地加密
        }
        names.push_back(n);
        hashes.push_back(p);
    }
    fu.close();
    fp.close();
    if (names.empty())
    {
        return false;
    }
    if (!EnsureUserDir())
    {
        return false;
    }
    int ok = 0;
    for (size_t i = 0; i < names.size(); i++)
    {
        if (AppendUser(names[i], hashes[i]))
        {
            ok++;
        }
    }
    if (ok != (int)names.size())
    {
        return false;   //写入不完整, 保留旧文件, 下次再试
    }
    //迁移完成: 旧文件改名留底
    MoveFileA(oldUsers.c_str(), (oldUsers + ".migrated.bak").c_str());
    MoveFileA(oldPass.c_str(),  (oldPass + ".migrated.bak").c_str());
    return true;
}

//=================== 多语言 ===================
//按当前界面语言返回对应文案
//extra 预留给第三语种: 加日语时只改需要翻的句子为 Z(中,英,日),
//没写 extra 的句子照旧走中文/英文, 不会编译失败
const char* Z(const char* zh, const char* en, const char* extra)
{
	if(g_lang=="en")
	{
		return en;
	}
	if(g_lang=="ja"&&extra!=NULL)
	{
		return extra;
	}
	return zh;
}

//=================== 启动环境: 换成 PowerShell ===================
//背景:
//  直接双击 main.exe 时, Windows 会给它配一个 cmd 风格的 conhost 窗口。
//  这里在程序内部做一次"自我重启": 发现自己是被资源管理器拉起来的时候,
//  就改用 powershell.exe 把自己再启动一遍, 然后本进程退出。
//  这样换到任何电脑上都一样生效, 不需要改系统的"默认终端"设置。
//两个防呆:
//  1. 环境变量 SFW_SHELL 作为标记传给子进程 —— 子进程看到它就知道"我已经是重启过的了",
//     不会无限套娃;
//  2. 只有父进程是 explorer.exe(也就是双击)时才转 ——
//     从 cmd / PowerShell 里手动敲 main.exe 的用户, 尊重他当前的环境;
//     自动化脚本(父进程是 bash 之类)也不会被强行改环境。
static std::wstring GetParentProcessName()
{
	DWORD pid=GetCurrentProcessId();
	DWORD ppid=0;
	HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
	if(snap==INVALID_HANDLE_VALUE)
	{
		return L"";
	}
	//⚠️ 这里必须显式用 W 版(PROCESSENTRY32W / Process32FirstW)。
	//   不加 W 后缀时它会跟着项目的 UNICODE 宏走, 而本项目没定义那个宏,
	//   于是拿到的是 A 版结构体(szExeFile 是 char[]), 赋给 wstring 直接编译不过。
	PROCESSENTRY32W pe;
	pe.dwSize=sizeof(pe);
	if(Process32FirstW(snap,&pe))
	{
		do
		{
			if(pe.th32ProcessID==pid)
			{
				ppid=pe.th32ParentProcessID;
				break;
			}
		}while(Process32NextW(snap,&pe));
	}
	std::wstring name=L"";
	if(ppid!=0)
	{
		pe.dwSize=sizeof(pe);
		if(Process32FirstW(snap,&pe))
		{
			do
			{
				if(pe.th32ProcessID==ppid)
				{
					name=pe.szExeFile;
					break;
				}
			}while(Process32NextW(snap,&pe));
		}
	}
	CloseHandle(snap);
	return name;
}

//=================== 启动方式 ===================
//判断当前进程是不是以管理员身份在跑。
//用途: 用户选了"PowerShell 管理员"时, 如果本来就是管理员就不用再提一次权,
//      否则会平白弹一次 UAC, 严重的还会来回弹。
bool IsRunAsAdmin()
{
	BOOL isAdmin=FALSE;
	PSID group=NULL;
	SID_IDENTIFIER_AUTHORITY ntAuthority=SECURITY_NT_AUTHORITY;
	if(AllocateAndInitializeSid(&ntAuthority,2,SECURITY_BUILTIN_DOMAIN_RID,
	                            DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&group))
	{
		CheckTokenMembership(NULL,group,&isAdmin);
		FreeSid(group);
	}
	return isAdmin!=FALSE;
}

//按设置项 [general] start_way 决定用什么窗口跑本程序:
//  "cmd"              就用当前控制台窗口, 什么都不做
//  "powershell"       换成 PowerShell 窗口(默认, 也是 1.1.3 早期的行为)
//  "powershell_admin" 换成管理员身份的 PowerShell 窗口(会弹 UAC)
//返回 true 表示新进程已经起来了, 调用方要立刻 return, 否则两个实例会抢同一个窗口。
bool ApplyStartWay()
{
	//带标记 = 这次就是被我们自己拉起来的, 正常跑(防无限套娃)
	char mark[64];
	if(GetEnvironmentVariableA("SFW_SHELL",mark,sizeof(mark))>0)
	{
		return false;
	}
	//外部想关掉这个行为(自动化测试), 设 SFW_NO_SHELL=1 即可
	if(GetEnvironmentVariableA("SFW_NO_SHELL",mark,sizeof(mark))>0)
	{
		return false;
	}

	//读设置。这里必须直接读 ini, 不能用内存里的变量:
	//本函数在 main() 最开头就被调用, 那时 ReadVariable() 还没跑。
	//既不是 powershell 也不是 powershell_admin 的值一律当 cmd(含被手改坏的非法值, 回退最安全)。
	string way=GetSetting("general","start_way","powershell");
	if(way!="powershell"&&way!="powershell_admin")
	{
		return false;
	}

	bool wantAdmin=(way=="powershell_admin");
	bool alreadyAdmin=IsRunAsAdmin();

	//转小写再比, 免得大小写不一致漏判
	std::wstring parent=GetParentProcessName();
	for(size_t i=0;i<parent.size();i++)
	{
		parent[i]=(wchar_t)tolower((unsigned char)parent[i]);
	}
	bool inPowerShell=(parent==L"powershell.exe"||parent==L"pwsh.exe");

	//已经在 PowerShell 里了:
	//  要普通窗口              → 已满足
	//  要管理员窗口且本身已是管理员 → 也满足
	if(inPowerShell&&(!wantAdmin||alreadyAdmin))
	{
		return false;
	}

	//什么时候才转:
	//  explorer.exe(双击) / cmd.exe(命令行里敲 main.exe) → 转
	//  父进程名查不到(空) → 也转。用 start 启动 / 快捷方式时启动器已经退出,
	//    进程快照里找不到那个 PID, 用户看到的同样是 cmd 风格的窗口, 该转。
	//  其它(bash、调试器、CI) → 一律不动, 免得破坏别人的自动化流程
	if(!inPowerShell&&parent!=L"explorer.exe"&&parent!=L"cmd.exe"&&!parent.empty())
	{
		return false;
	}

	//取自身路径与所在目录。
	//⚠️ 不能用 GetModuleFileNameA 再按 UTF-8 转: A 版返回的是"系统代码页(GBK)"编码,
	//   按 CP_UTF8 去转会让中文路径变成乱码, PowerShell 找不到文件、启动后立刻退出,
	//   而且一点报错都看不到。W 版拿到的本来就是 UTF-16, 直接用。
	wchar_t self[MAX_PATH*2];
	if(GetModuleFileNameW(NULL,self,MAX_PATH*2)==0)
	{
		return false;
	}
	wstring selfDir(self);
	size_t slash=selfDir.find_last_of(L"\\/");
	if(slash!=wstring::npos)
	{
		selfDir=selfDir.substr(0,slash);
	}
	else
	{
		selfDir.clear();
	}

	//命令行做三件事:
	//  1) 先设 SFW_SHELL 标记。提权后的进程不一定继承父进程的环境块
	//     (UAC 提权是 AppInfo 服务重新创建进程), 所以在 PowerShell 里设变量最可靠,
	//     这样 main.exe 一定能看到标记, 不会来回套娃;
	//  2) Set-Location 到程序目录。管理员身份下工作目录容易变成 System32,
	//     不纠正的话程序里的相对路径会全都指错地方;
	//  3) & '路径' —— 单引号包住, 空格和中文都没问题。
	wstring cmd=L"-NoLogo -NoProfile -Command \"$env:SFW_SHELL='";
	cmd+=wantAdmin?L"admin":L"powershell";
	cmd+=L"'; Set-Location -LiteralPath '";
	cmd+=selfDir;
	cmd+=L"'; & '";
	cmd+=self;
	cmd+=L"'\"";

	//runas = 要求提权(会弹 UAC) ; open = 普通启动
	const wchar_t* verb=wantAdmin?L"runas":L"open";

	//标记写进本进程环境块(普通启动时子进程会继承; 提权时靠上面 PowerShell 里那句兜底)
	SetEnvironmentVariableA("SFW_SHELL",wantAdmin?"admin":"powershell");

	HINSTANCE r=ShellExecuteW(NULL,verb,L"powershell.exe",cmd.c_str(),
	                          selfDir.empty()?NULL:selfDir.c_str(),SW_SHOWNORMAL);
	if((INT_PTR)r<=32)
	{
		//起不来: 不能把用户卡在这里, 收回标记, 用当前控制台继续跑
		SetEnvironmentVariableA("SFW_SHELL",NULL);
		if(wantAdmin)
		{
			//最常见的原因就是用户在 UAC 弹框上点了"否"
			cout<<Z("已取消管理员启动, 本次按普通方式运行。",
			        "Administrator launch cancelled. Running normally this time.")<<'\n';
			Sleep(1500);
		}
		return false;
	}
	return true;
}

//=================== 提权重启 ===================
//以管理员身份重新启动本程序, 并让新进程启动后直接进入 target 模块。
//为什么和 ApplyStartWay 分开写:
//  ApplyStartWay 是"照设置决定要不要换个窗口壳", 开机时跑一次;
//  本函数是"用户当场点了提权", 由具体模块在运行中调用。
//  两件事的条件完全不同, 混在一起会让 ApplyStartWay 的判断越写越乱。
//返回 true = 新进程已经起来, 调用方要立刻结束本进程;
//返回 false = 本来就是管理员 / 用户拒了 UAC / 起不来, 继续用当前进程跑。
bool RelaunchAsAdmin(const string& target)
{
	if(IsRunAsAdmin())
	{
		return false;   //本来就是管理员, 不用重启
	}

	string dir=GetExecutableDirWithDoubleSlash();
	CreateDirectoryA((dir+"\\system").c_str(),NULL);   //已存在时失败, 忽略即可

	//1. 先把落点写进 system\start。
	//   必须写在起新进程之前: 新进程一开局就会读这个文件, 写晚了就赶不上,
	//   会出现"新进程已经跑起来、文件还是空的"这种竞态。
	string startFile=dir+"\\system\\start";
	HANDLE h=CreateFileA(startFile.c_str(),GENERIC_WRITE,0,NULL,
	                     CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;   //写不进去就别重启了, 否则用户重启后照样到不了目标模块
	}
	DWORD wrote=0;
	WriteFile(h,target.c_str(),(DWORD)target.size(),&wrote,NULL);
	CloseHandle(h);
	if(wrote!=(DWORD)target.size())
	{
		DeleteFileA(startFile.c_str());
		return false;
	}

	//2. 取自身路径。必须用 W 版, 理由和 ApplyStartWay 里那条一样:
	//   A 版返回的是系统代码页(GBK)编码, 按 UTF-8 转会把中文路径变成乱码,
	//   结果就是 PowerShell 找不到文件、窗口一闪就没, 还看不到任何报错。
	wchar_t self[MAX_PATH*2];
	if(GetModuleFileNameW(NULL,self,MAX_PATH*2)==0)
	{
		DeleteFileA(startFile.c_str());
		return false;
	}

	HINSTANCE r;
	string way=GetSetting("general","start_way","powershell");
	if(way=="powershell"||way=="powershell_admin")
	{
		//和平时的窗口风格保持一致, 只是这次强制提权
		wstring selfDir(self);
		size_t slash=selfDir.find_last_of(L"\\/");
		if(slash!=wstring::npos)
		{
			selfDir=selfDir.substr(0,slash);
		}
		else
		{
			selfDir.clear();
		}

		//$env:SFW_SHELL='admin' 有两个作用:
		//  1) 让新进程知道自己已经在管理员 PowerShell 里, ApplyStartWay 不会再套一层;
		//  2) UAC 提权是 AppInfo 服务重新创建进程, 不保证继承父进程环境块,
		//     所以这个标记只能写进 PowerShell 命令行里。
		wstring cmd=L"-NoLogo -NoProfile -Command \"$env:SFW_SHELL='admin'; Set-Location -LiteralPath '";
		cmd+=selfDir;
		cmd+=L"'; & '";
		cmd+=self;
		cmd+=L"'\"";

		r=ShellExecuteW(NULL,L"runas",L"powershell.exe",cmd.c_str(),
		                selfDir.empty()?NULL:selfDir.c_str(),SW_SHOWNORMAL);
	}
	else
	{
		//cmd 风格: 直接以管理员身份跑本程序, 系统会给它分配一个新的控制台窗口
		r=ShellExecuteW(NULL,L"runas",self,NULL,NULL,SW_SHOWNORMAL);
	}

	if((INT_PTR)r<=32)
	{
		//起不来。大概率是用户在 UAC 弹框上点了"否"。
		//务必把落点删掉, 否则用户下次手动启动会莫名其妙直接跳进那个模块。
		DeleteFileA(startFile.c_str());
		return false;
	}
	return true;
}

//=================== 控制台事件: Ctrl+C / 关闭按钮 ===================
//Ctrl+C 直接结束控制台程序, 用户按顺手了就把正在做的事丢了; 这里一律吞掉只提示。
//关闭按钮(CTRL_CLOSE_EVENT)拦不住: 控制台窗口属于 conhost 进程,
//  返回 TRUE 无效, 跨进程子类化被系统拒绝(实测 GetLastError=5)。
//  所以只能"善后" —— 在系统终止本进程之前, 把托盘宿主进程拉起来。
static BOOL WINAPI ConsoleCtrlHandler(DWORD type)
{
	if(type==CTRL_C_EVENT||type==CTRL_BREAK_EVENT)
	{
		return TRUE;   //吞掉, 不退出
	}
	if(type==CTRL_CLOSE_EVENT)
	{
		string mode=GetSetting("general","after_close","normal");
		if(mode=="smallest"||mode=="under")
		{
			//trayhost.exe 和 main.exe 放在同一个目录
			string base=GetExecutableDirWithDoubleSlash();
			string host=base+"\\trayhost.exe";
			string arg="\"" + host + "\" \"" + mode + "\"";
			if(GetFileAttributesA(host.c_str())==INVALID_FILE_ATTRIBUTES)
			{
				//托盘程序不在(用户删了/下载的是精简包): 退回正常关闭, 不要留一个空壳窗口
				return FALSE;
			}
			STARTUPINFOA si;
			PROCESS_INFORMATION pi;
			ZeroMemory(&si,sizeof(si));
			si.cb=sizeof(si);
			ZeroMemory(&pi,sizeof(pi));
			//不要用 system(): 它要等子进程退出, 而这里只有 5 秒窗口
			if(CreateProcessA(NULL,(char*)arg.c_str(),NULL,NULL,FALSE,
			                  0,NULL,NULL,&si,&pi))
			{
				CloseHandle(pi.hProcess);
				CloseHandle(pi.hThread);
			}
		}
		return FALSE;   //进程还是要结束, 托盘已经接上了
	}
	return FALSE;
}

void InstallConsoleCtrlHandler()
{
	SetConsoleCtrlHandler(ConsoleCtrlHandler,TRUE);
}
