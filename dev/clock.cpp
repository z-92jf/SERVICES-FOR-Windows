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
模块: clock - 时间工具
职责: 时间校对 / 时钟 / 倒计时 / 正计时 / 时间转换 / 设置
说明: 设置单独存在 <exe目录>\system\clock.ini
 */

#include "clock.h"
#include "vkb.h"       //倒计时/正计时运行时要让内置键盘也能暂停/重置
#include <wininet.h>   //InternetOpenUrl / HttpQueryInfo / InternetGetConnectedState(时间校对要用)

//前置声明: 校对失败时可以直接把用户带到"换网站"那一页, 它的定义在文件后面
void ClockSyncSettings();

//=================== 农历数据表 ===================
//每一项描述某一年的农历安排(1900 ~ 2100):
//  低 4 位        = 闰月是几月, 0 表示这一年没有闰月
//  第 4~15 位     = 正月到十二月的大小, 1=30 天(大月) 0=29 天(小月)
//  第 16 位       = 闰月的天数, 1=30 天 0=29 天
static const int LUNAR_INFO[]={
	0x04bd8,0x04ae0,0x0a570,0x054d5,0x0d260,0x0d950,0x16554,0x056a0,0x09ad0,0x055d2,//1900-1909
	0x04ae0,0x0a5b6,0x0a4d0,0x0d250,0x1d255,0x0b540,0x0d6a0,0x0ada2,0x095b0,0x14977,//1910-1919
	0x04970,0x0a4b0,0x0b4b5,0x06a50,0x06d40,0x1ab54,0x02b60,0x09570,0x052f2,0x04970,//1920-1929
	0x06566,0x0d4a0,0x0ea50,0x06e95,0x05ad0,0x02b60,0x186e3,0x092e0,0x1c8d7,0x0c950,//1930-1939
	0x0d4a0,0x1d8a6,0x0b550,0x056a0,0x1a5b4,0x025d0,0x092d0,0x0d2b2,0x0a950,0x0b557,//1940-1949
	0x06ca0,0x0b550,0x15355,0x04da0,0x0a5b0,0x14573,0x052b0,0x0a9a8,0x0e950,0x06aa0,//1950-1959
	0x0aea6,0x0ab50,0x04b60,0x0aae4,0x0a570,0x05260,0x0f263,0x0d950,0x05b57,0x056a0,//1960-1969
	0x096d0,0x04dd5,0x04ad0,0x0a4d0,0x0d4d4,0x0d250,0x0d558,0x0b540,0x0b6a0,0x195a6,//1970-1979
	0x095b0,0x049b0,0x0a974,0x0a4b0,0x0b27a,0x06a50,0x06d40,0x0af46,0x0ab60,0x09570,//1980-1989
	0x04af5,0x04970,0x064b0,0x074a3,0x0ea50,0x06b58,0x05ac0,0x0ab60,0x096d5,0x092e0,//1990-1999
	0x0c960,0x0d954,0x0d4a0,0x0da50,0x07552,0x056a0,0x0abb7,0x025d0,0x092d0,0x0cab5,//2000-2009
	0x0a950,0x0b4a0,0x0baa4,0x0ad50,0x055d9,0x04ba0,0x0a5b0,0x15176,0x052b0,0x0a930,//2010-2019
	0x07954,0x06aa0,0x0ad50,0x05b52,0x04b60,0x0a6e6,0x0a4e0,0x0d260,0x0ea65,0x0d530,//2020-2029
	0x05aa0,0x076a3,0x096d0,0x04afb,0x04ad0,0x0a4d0,0x1d0b6,0x0d250,0x0d520,0x0dd45,//2030-2039
	0x0b5a0,0x056d0,0x055b2,0x049b0,0x0a577,0x0a4b0,0x0aa50,0x1b255,0x06d20,0x0ada0,//2040-2049
	0x14b63,0x09370,0x049f8,0x04970,0x064b0,0x168a6,0x0ea50,0x06b20,0x1a6c4,0x0aae0,//2050-2059
	0x0a2e0,0x0d2e3,0x0c960,0x0d557,0x0d4a0,0x0da50,0x05d55,0x056a0,0x0a6d0,0x055d4,//2060-2069
	0x052d0,0x0a9b8,0x0a950,0x0b4a0,0x0b6a6,0x0ad50,0x055a0,0x0aba4,0x0a5b0,0x052b0,//2070-2079
	0x0b273,0x06930,0x07337,0x06aa0,0x0ad50,0x14b55,0x04b60,0x0a570,0x054e4,0x0d160,//2080-2089
	0x0e968,0x0d520,0x0daa0,0x16aa6,0x056d0,0x04ae0,0x0a9d4,0x0a2d0,0x0d150,0x0f252,//2090-2099
	0x0d520                                                                           //2100
};

#define LUNAR_MIN_YEAR 1900
#define LUNAR_MAX_YEAR 2100

//农历月份名
static const char* LUNAR_MONTH_NAME[]={"","正","二","三","四","五","六","七","八","九","十","冬","腊"};
//农历日名(1~30)
static const char* LUNAR_DAY_NAME[]={
	"","初一","初二","初三","初四","初五","初六","初七","初八","初九","初十",
	"十一","十二","十三","十四","十五","十六","十七","十八","十九","二十",
	"廿一","廿二","廿三","廿四","廿五","廿六","廿七","廿八","廿九","三十"
};
//天干、地支、生肖、时辰
static const char* GAN[]={"甲","乙","丙","丁","戊","己","庚","辛","壬","癸"};
static const char* ZHI[]={"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
static const char* SHENGXIAO[]={"鼠","牛","虎","兔","龙","蛇","马","羊","猴","鸡","狗","猪"};
static const char* SHICHEN[]={"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
static const char* WEEK_NAME[]={"星期日","星期一","星期二","星期三","星期四","星期五","星期六"};

//=================== 农历基础计算 ===================
static bool IsLeapYear(int y)
{
	return (y%4==0&&y%100!=0)||(y%400==0);
}

//这一年闰几月(0 = 没有闰月)
static int LeapMonth(int y)
{
	if(y<LUNAR_MIN_YEAR||y>LUNAR_MAX_YEAR)
	{
		return 0;
	}
	return LUNAR_INFO[y-LUNAR_MIN_YEAR]&0xf;
}

//闰月有几天(没有闰月返回 0)
static int LeapDays(int y)
{
	if(LeapMonth(y)==0)
	{
		return 0;
	}
	return (LUNAR_INFO[y-LUNAR_MIN_YEAR]&0x10000)?30:29;
}

//农历 y 年 m 月有几天
static int LMonthDays(int y,int m)
{
	if(y<LUNAR_MIN_YEAR||y>LUNAR_MAX_YEAR)
	{
		return 29;
	}
	return (LUNAR_INFO[y-LUNAR_MIN_YEAR]&(0x10000>>m))?30:29;
}

//农历一年共几天
static int LYearDays(int y)
{
	int sum=0;
	for(int m=1;m<=12;m++)
	{
		sum+=LMonthDays(y,m);
	}
	return sum+LeapDays(y);
}

//公历某天是从 1900-01-01 起的第几天(当天算第 0 天)
static int DaysFrom1900(int y,int m,int d)
{
	static const int MD[12]={31,28,31,30,31,30,31,31,30,31,30,31};
	int days=0;
	for(int i=1900;i<y;i++)
	{
		days+=IsLeapYear(i)?366:365;
	}
	for(int i=1;i<m;i++)
	{
		days+=MD[i-1];
		if(i==2&&IsLeapYear(y))
		{
			days++;
		}
	}
	return days+d-1;
}

//公历 -> 农历
//返回 false 表示超出数据表范围(1900-01-31 ~ 2100 年底)
static bool SolarToLunar(int y,int m,int d,int& ly,int& lm,int& ld,bool& isLeapMonth)
{
	if(y<LUNAR_MIN_YEAR||y>LUNAR_MAX_YEAR)
	{
		return false;
	}
	//基准: 1900-01-31 是农历 1900 年正月初一
	int offset=DaysFrom1900(y,m,d)-DaysFrom1900(1900,1,31);
	if(offset<0)
	{
		return false;
	}

	int year=LUNAR_MIN_YEAR;
	while(year<=LUNAR_MAX_YEAR)
	{
		int yd=LYearDays(year);
		if(offset<yd)
		{
			break;
		}
		offset-=yd;
		year++;
	}
	if(year>LUNAR_MAX_YEAR)
	{
		return false;
	}

	int leap=LeapMonth(year);
	bool isLeap=false;
	int month=1;
	int temp=0;
	for(month=1;month<13&&offset>0;month++)
	{
		if(leap>0&&month==(leap+1)&&!isLeap)
		{
			month--;
			isLeap=true;
			temp=LeapDays(year);
		}
		else
		{
			temp=LMonthDays(year,month);
		}
		if(isLeap&&month==(leap+1))
		{
			isLeap=false;
		}
		offset-=temp;
	}
	if(offset==0&&leap>0&&month==leap+1)
	{
		if(isLeap)
		{
			isLeap=false;
		}
		else
		{
			isLeap=true;
			month--;
		}
	}
	if(offset<0)
	{
		offset+=temp;
		month--;
	}
	ly=year;
	lm=month;
	ld=offset+1;
	isLeapMonth=isLeap;
	return true;
}

//农历年的干支(如 "丙午")
static string GanZhiOfYear(int lunarYear)
{
	int g=(lunarYear-4)%10;
	int z=(lunarYear-4)%12;
	if(g<0) g+=10;
	if(z<0) z+=12;
	string s=GAN[g];
	s+=ZHI[z];
	return s;
}

//农历年的生肖
static string ShengXiaoOfYear(int lunarYear)
{
	int z=(lunarYear-4)%12;
	if(z<0) z+=12;
	return SHENGXIAO[z];
}

//当前时辰(子时 / 丑时 ...)
static string ShiChenOfHour(int hour)
{
	int idx=((hour+1)/2)%12;
	string s=SHICHEN[idx];
	s+=Z("时","");
	return s;
}

//把农历日期拼成 "丙午年 十月初七" 这种, 闰月要标出来
static string LunarText(int y,int m,int d,bool isLeap)
{
	string s=GanZhiOfYear(y);
	s+=Z("年 "," year ");
	if(isLeap)
	{
		s+=Z("闰","leap ");
	}
	s+=LUNAR_MONTH_NAME[m];
	s+=Z("月","month ");
	s+=LUNAR_DAY_NAME[d];
	return s;
}

//=================== clock.ini ===================
//本工具的私有设置, 单独一个文件, 不和主配置混在一起
static string clockIniFile=GetExecutableDirWithDoubleSlash()+"\\system\\clock.ini";

static string ClockGet(const char* key,const char* def="")
{
	char buf[1024];
	buf[0]='\0';
	GetPrivateProfileStringA("clock",key,def,buf,sizeof(buf)-1,clockIniFile.c_str());
	return string(buf);
}

static void ClockSet(const char* key,const string& value)
{
	CreateDirectoryA((GetExecutableDirWithDoubleSlash()+"\\system").c_str(),NULL);
	WritePrivateProfileStringA("clock",key,value.c_str(),clockIniFile.c_str());
}

//确保 clock.ini 存在, 缺哪项补哪项
//(默认值为空的不补: 写空串等于删键, 永远补不上, 读的时候默认也是空)
static void EnsureClockIni()
{
	CreateDirectoryA((GetExecutableDirWithDoubleSlash()+"\\system").c_str(),NULL);
	if(GetFileAttributesA(clockIniFile.c_str())==INVALID_FILE_ATTRIBUTES)
	{
		//文件不存在时按默认值建一份, 让用户能看到有哪些项可以改
		WritePrivateProfileStringA("clock","sync_site","0",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","sync_custom","",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_clock","1",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_date","1",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_lunar","1",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_ganzhi","1",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_ampm","1",clockIniFile.c_str());
		WritePrivateProfileStringA("clock","show_week","1",clockIniFile.c_str());
		return;
	}
	//文件已存在: 缺哪项补哪项(以后加新设置项, 老用户也能自动拿到)
	if(ClockGet("sync_site","\x01")=="\x01")
	{
		ClockSet("sync_site","0");
	}
	if(ClockGet("show_clock","\x01")=="\x01")
	{
		ClockSet("show_clock","1");
	}
	if(ClockGet("show_date","\x01")=="\x01")
	{
		ClockSet("show_date","1");
	}
	if(ClockGet("show_lunar","\x01")=="\x01")
	{
		ClockSet("show_lunar","1");
	}
	if(ClockGet("show_ganzhi","\x01")=="\x01")
	{
		ClockSet("show_ganzhi","1");
	}
	if(ClockGet("show_ampm","\x01")=="\x01")
	{
		ClockSet("show_ampm","1");
	}
	if(ClockGet("show_week","\x01")=="\x01")
	{
		ClockSet("show_week","1");
	}
}

//把本工具的设置恢复成出厂状态
//由 main.cpp 的 RunFullInitialize() 调用 —— 以后本工具再加新设置项,
//只要保证它们都在 EnsureClockIni 里写了默认值, 这里就不用改
void ResetClockIni()
{
	DeleteFileA(clockIniFile.c_str());
	EnsureClockIni();
}

//=================== 校对用的网站 ===================
//预设 3 个: 都是响应头里带"实时生成"的标准 GMT 时间、且国内访问快的大站
//注意: 不能随便挑大站。淘宝 / 苹果 / 新浪的 Date 头是 CDN 缓存下来的,
//      实测偏差 -41 ~ -170 秒, 拿来校对等于把时间校错。
//      这里三个实测都稳定在同一个偏差(百度/腾讯/必应), 说明它们返回的是实时时间。
static const char* SYNC_SITES[]={
	"https://www.baidu.com",
	"https://www.qq.com",
	"https://www.bing.com",
};

//按设置取当前要用的网址
static string GetSyncUrl()
{
	string sel=ClockGet("sync_site","0");
	if(sel=="3")
	{
		string custom=ClockGet("sync_custom","");
		if(!custom.empty())
		{
			return custom;
		}
		sel="0";
	}
	int idx=atoi(sel.c_str());
	if(idx<0||idx>2)
	{
		idx=0;
	}
	return SYNC_SITES[idx];
}

//=================== 颜色与文本宽度 ===================
//配色说明:
//  本软件的主题色是蓝色, 这里用"莫兰迪蓝"—— 低饱和、不刺眼的那种灰蓝。
//  优先用 VT 真彩色序列(Windows 10 以后的控制台和 Windows Terminal 都支持),
//  拿不到 VT 就退回 16 色里的"暗青蓝", 保证任何环境都有颜色。
//  高亮色 #7A92B0 (122,146,176), 次要色 #6E747E (110,116,126)
static bool g_vtChecked=false;
static bool g_vtReady=false;

static bool VTEnabled()
{
	if(g_vtChecked)
	{
		return g_vtReady;
	}
	g_vtChecked=true;
	HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD mode=0;
	if(!GetConsoleMode(h,&mode))
	{
		g_vtReady=false;
		return false;
	}
	if((mode&ENABLE_VIRTUAL_TERMINAL_PROCESSING)!=0)
	{
		g_vtReady=true;
		return true;
	}
	g_vtReady=(SetConsoleMode(h,mode|ENABLE_VIRTUAL_TERMINAL_PROCESSING)!=0);
	return g_vtReady;
}

//开高亮色(主题蓝) / 关回到默认
//highlight=true 用莫兰迪蓝, false 用暗一些的灰蓝
static void ColorOn(bool highlight=true)
{
	cout.flush();
	if(VTEnabled())
	{
		if(highlight)
		{
			cout<<"\033[38;2;122;146;176m";   //莫兰迪蓝
		}
		else
		{
			cout<<"\033[38;2;110;116;126m";   //灰蓝
		}
	}
	else
	{
		WORD attr=highlight?(FOREGROUND_BLUE|FOREGROUND_GREEN|FOREGROUND_INTENSITY)
		                   :(FOREGROUND_INTENSITY);
		SetConsoleTextAttribute(hOut,attr);
	}
}

static void ColorOff()
{
	cout.flush();
	if(VTEnabled())
	{
		cout<<"\033[0m";
	}
	else
	{
		SetConsoleTextAttribute(hOut,FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE);
	}
}

//打开红色(倒计时结束提示专用)
//和主题蓝一样, 优先用 VT 真彩色; 拿不到就退 16 色里的亮红
static void ColorRedOn()
{
	cout.flush();
	if(VTEnabled())
	{
		cout<<"\033[38;2;198;86;86m";   //莫兰迪红, 和主题蓝同一档饱和度
	}
	else
	{
		SetConsoleTextAttribute(hOut,FOREGROUND_RED|FOREGROUND_INTENSITY);
	}
}

//算一个 UTF-8 字符串在屏幕上占几列(中文/全角占 2 列)
static int TextWidth(const string& s)
{
	int w=0;
	int i=0;
	int n=(int)s.size();
	while(i<n)
	{
		unsigned char c=(unsigned char)s[i];
		if(c<0x80) { w+=1; i+=1; }
		else if((c&0xE0)==0xC0) { w+=1; i+=2; }
		else if((c&0xF0)==0xE0) { w+=2; i+=3; }
		else if((c&0xF8)==0xF0) { w+=2; i+=4; }
		else { w+=1; i+=1; }
	}
	return w;
}

//把文字放进固定宽度里居中(按显示宽度算, 中文占 2 列)
static string CenterIn(const string& s,int width)
{
	int tw=TextWidth(s);
	if(tw>=width)
	{
		return s;
	}
	int left=(width-tw)/2;
	string out=string(left,' ');
	out+=s;
	out+=string(width-tw-left,' ');
	return out;
}

//把光标移到某一行行首, 写一整行并用空格补齐(不改颜色, 用当前默认色)
//用于提示类文字(比如"按 E 退出"): 这些不需要主题色, 白色最清楚
static void WriteRow(int row,const string& text,int width)
{
	COORD pos={0,(SHORT)row};
	SetConsoleCursorPosition(hOut,pos);
	int w=TextWidth(text);
	cout<<text;
	if(w<width)
	{
		cout<<string(width-w,' ');
	}
	cout.flush();
}

//同上, 但带主题色
static void WriteRowColor(int row,const string& text,int width,bool highlight)
{
	COORD pos={0,(SHORT)row};
	SetConsoleCursorPosition(hOut,pos);
	ColorOn(highlight);
	int w=TextWidth(text);
	cout<<text;
	if(w<width)
	{
		cout<<string(width-w,' ');
	}
	cout.flush();
	ColorOff();
}

//同上, 但用红色
static void WriteRowRed(int row,const string& text,int width)
{
	COORD pos={0,(SHORT)row};
	SetConsoleCursorPosition(hOut,pos);
	ColorRedOn();
	int w=TextWidth(text);
	cout<<text;
	if(w<width)
	{
		cout<<string(width-w,' ');
	}
	cout.flush();
	ColorOff();
}

//取当前窗口宽高
static void GetWinSize(int& w,int& h)
{
	w=80;
	h=25;
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		w=csbi.srWindow.Right-csbi.srWindow.Left+1;
		h=csbi.srWindow.Bottom-csbi.srWindow.Top+1;
	}
	if(w<40) w=40;
	if(h<15) h=15;
}

//=================== 实时按键检测(不阻塞) ===================
//时钟/倒计时这类要一边跑一边看键盘, 不能用 PressTest(它会停下来等)
//这里只做"这一次有没有新按下某个键", 用 static 记录上一轮状态做边沿检测
static bool KeyHitOnce(int vk)
{
	static bool last[256]={false};

	//焦点不在本程序上: 不响应。
	//顺手把队列里积压的按键事件读掉: 时钟界面平时不消费输入队列,
	//留着不但没用, 还会越堆越多 —— 退出到菜单后就被 PressTest 的保险逻辑
	//当成"用户正在按键"的证据(事件本身无法区分新旧)。
	if(!IsProgramFocused())
	{
		INPUT_RECORD probeRec;
		DWORD probeN=0;
		HANDLE hProbe=GetStdHandle(STD_INPUT_HANDLE);
		while(PeekConsoleInputW(hProbe,&probeRec,1,&probeN)&&probeN>0
		      &&probeRec.EventType==KEY_EVENT)
		{
			ReadConsoleInputW(hProbe,&probeRec,1,&probeN);
		}

		//把整张状态表同步成真实状态: 切回来时不会把"切走期间按下的键"
		//当成一次新按键(50ms 同步一次就够)
		static DWORD lastSync=0;
		DWORD tick=GetTickCount();
		if((DWORD)(tick-lastSync)>=50)
		{
			lastSync=tick;
			for(int k=0;k<256;k++)
			{
				last[k]=(GetAsyncKeyState(k)&0x8000)!=0;
			}
		}
		return false;
	}

	bool now=(GetAsyncKeyState(vk)&0x8000)!=0;
	if(now&&!last[vk])
	{
		last[vk]=true;
		return true;
	}
	if(!now)
	{
		last[vk]=false;
	}
	return false;
}

//=================== 一、时间校对 ===================
//从网址的响应头里取 GMT 时间
//为什么用响应头的 Date: 所有 HTTP 服务都会带这个头, 不用解析 JSON, 也不用管网站内容变不变
static bool FetchRemoteTime(const string& url,SYSTEMTIME& out,string& err)
{
	err="";

	//先看有没有网卡连着网(这只是快速判断, 不代表一定能访问)
	DWORD flags=0;
	if(!InternetGetConnectedState(&flags,0))
	{
		err=Z("设备没有联网","This device is offline");
		return false;
	}

	HINTERNET hNet=InternetOpenA("SFW-TimeSync",INTERNET_OPEN_TYPE_PRECONFIG,NULL,NULL,0);
	if(hNet==NULL)
	{
		err=Z("网络组件初始化失败","Failed to initialize the network");
		return false;
	}

	DWORD timeout=8000;
	InternetSetOptionA(hNet,INTERNET_OPTION_CONNECT_TIMEOUT,&timeout,sizeof(timeout));
	InternetSetOptionA(hNet,INTERNET_OPTION_RECEIVE_TIMEOUT,&timeout,sizeof(timeout));

	HINTERNET hUrl=InternetOpenUrlA(hNet,url.c_str(),NULL,0,
	                               INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE|
	                               INTERNET_FLAG_SECURE|INTERNET_FLAG_IGNORE_CERT_CN_INVALID,
	                               0);
	if(hUrl==NULL)
	{
		DWORD e=GetLastError();
		InternetCloseHandle(hNet);
		if(e==ERROR_INTERNET_NAME_NOT_RESOLVED||e==ERROR_INTERNET_CANNOT_CONNECT)
		{
			err=Z("无法连接到该网址, 请检查网址是否正确、网络是否通","Cannot connect. Check the address and your network");
		}
		else
		{
			err=Z("无法访问该网址(错误码 ","Cannot reach the address (code ");
			err+=to_string(e);
			err+=")";
		}
		return false;
	}

	char buf[256];
	ZeroMemory(buf,sizeof(buf));
	DWORD len=sizeof(buf)-1;
	DWORD idx=0;
	BOOL got=HttpQueryInfoA(hUrl,HTTP_QUERY_DATE,buf,&len,&idx);
	InternetCloseHandle(hUrl);
	InternetCloseHandle(hNet);

	if(!got)
	{
		err=Z("该网址没有返回标准时间","The address did not return a standard time");
		return false;
	}

	//响应头长这样: "Sun, 15 Nov 2026 11:24:07 GMT"
	//格式是固定的, 直接按位置取, 不用 strptime
	string s(buf);
	//去掉可能带上的 "Date: " 前缀
	size_t p=s.find("Date:");
	if(p!=string::npos)
	{
		s=s.substr(p+5);
	}
	//跳过 "Sun, "
	size_t comma=s.find(',');
	if(comma==string::npos)
	{
		err=Z("返回的时间格式无法识别","Unrecognized time format");
		return false;
	}
	s=s.substr(comma+1);

	int day=0,mon=0,year=0,hh=0,mm=0,ss=0;
	char monName[8]={0};
	if(sscanf(s.c_str()," %d %3s %d %d:%d:%d",&day,monName,&year,&hh,&mm,&ss)!=6)
	{
		err=Z("返回的时间格式无法识别","Unrecognized time format");
		return false;
	}

	static const char* MON[]={"Jan","Feb","Mar","Apr","May","Jun",
	                          "Jul","Aug","Sep","Oct","Nov","Dec"};
	for(int i=0;i<12;i++)
	{
		if(strcmp(monName,MON[i])==0)
		{
			mon=i+1;
			break;
		}
	}
	if(mon==0)
	{
		err=Z("返回的时间格式无法识别","Unrecognized time format");
		return false;
	}

	//拿到的是 GMT(UTC), 换算成本地时间
	SYSTEMTIME utc;
	ZeroMemory(&utc,sizeof(utc));
	utc.wYear=(WORD)year;
	utc.wMonth=(WORD)mon;
	utc.wDay=(WORD)day;
	utc.wHour=(WORD)hh;
	utc.wMinute=(WORD)mm;
	utc.wSecond=(WORD)ss;

	SYSTEMTIME local;
	ZeroMemory(&local,sizeof(local));
	if(!SystemTimeToTzSpecificLocalTime(NULL,&utc,&local))
	{
		//换算失败就按 UTC 用, 至少不崩
		local=utc;
	}
	out=local;
	return true;
}

void clock_sync()
{
	EnsureClockIni();
	string url=GetSyncUrl();

	while(true)
	{
		clearScreen();
		cout<<Z("时间校对","Time synchronization")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		cout<<Z("正在连接: ","Connecting to: ")<<url<<endl;

		SYSTEMTIME remote;
		string err;
		bool ok=FetchRemoteTime(url,remote,err);

		if(!ok)
		{
			cout<<'\n';
			cout<<Z("校对失败: ","Failed: ")<<err<<'\n';
			cout<<'\n';
			if(err==Z("设备没有联网","This device is offline"))
			{
				cout<<Z("此功能需要联网后才能使用。","This feature requires an internet connection.")<<'\n';
			}
			else
			{
				cout<<Z("可以前往「设置 → 时间校对设置」里切换网站。",
				        "You can change the server in Settings -> Sync settings.")<<'\n';
			}
			cout<<'\n';
			cout<<Z("1. 重试    2. 切换网站    0. 返回","1. Retry    2. Change server    0. Back")<<'\n';
			string c=PressTest("0 1 2");
			if(c=="0")
			{
				return;
			}
			if(c=="2")
			{
				ClockSyncSettings();
				url=GetSyncUrl();
				continue;
			}
			continue;
		}

		//本地时间
		SYSTEMTIME now;
		GetLocalTime(&now);

		//算差值(秒), 用 FILETIME 算最稳
		FILETIME fr,fl;
		SystemTimeToFileTime(&remote,&fr);
		SystemTimeToFileTime(&now,&fl);
		ULARGE_INTEGER ur,ul;
		ur.LowPart=fr.dwLowDateTime;   ur.HighPart=fr.dwHighDateTime;
		ul.LowPart=fl.dwLowDateTime;   ul.HighPart=fl.dwHighDateTime;
		//注意: QuadPart 是 UNSIGNED, 直接相减在"本地比网络快"时会下溢成一个巨大的数。
		//所以两边先转成有符号数再相减。
		long long rTick=(long long)ur.QuadPart;
		long long lTick=(long long)ul.QuadPart;
		long long diff=(rTick-lTick)/10000000LL;

		cout<<'\n';
		cout<<Z("网络时间: ","Network time: ");
		printf("%04d-%02d-%02d %02d:%02d:%02d\n",
		       remote.wYear,remote.wMonth,remote.wDay,
		       remote.wHour,remote.wMinute,remote.wSecond);
		cout<<Z("本机时间: ","Local time:   ");
		printf("%04d-%02d-%02d %02d:%02d:%02d\n",
		       now.wYear,now.wMonth,now.wDay,
		       now.wHour,now.wMinute,now.wSecond);
		cout<<'\n';

		cout<<Z("偏差: ","Difference: ");
		if(diff==0)
		{
			cout<<Z("0 秒, 您的设备时间十分准确！","0 s, perfectly in sync")<<'\n';
		}
		else if(diff>0)
		{
			cout<<Z("本机慢了 ","This PC is behind by ")<<diff<<Z(" 秒"," s")<<'\n';
		}
		else
		{
			cout<<Z("本机快了 ","This PC is ahead by ")<<(-diff)<<Z(" 秒"," s")<<'\n';
		}
		cout<<'\n';
		cout<<Z("本工具只读取时间做对比, 不会修改系统时间",
		        "This tool only compares; it does not change the system clock ")<<'\n';
		cout<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}
}

//=================== 二、时钟 ===================
void clock_display()
{
	EnsureClockIni();
	bool showClock=ClockGet("show_clock","1")=="1";
	bool showDate=ClockGet("show_date","1")=="1";
	bool showLunar=ClockGet("show_lunar","1")=="1";
	bool showGanzhi=ClockGet("show_ganzhi","1")=="1";
	bool showAmpm=ClockGet("show_ampm","1")=="1";
	bool showWeek=ClockGet("show_week","1")=="1";

	//只在这里清一次屏。之后每一帧都是"定位覆盖", 不再清屏 ——
	//清屏是整屏变黑再重画, 每秒来一次就是肉眼可见的闪。
	clearScreen();

	int lastSec=-1;

	while(true)
	{
		SYSTEMTIME now;
		GetLocalTime(&now);

		//E 退出(边沿检测: 按住不会连续触发)
		if(KeyHitOnce('E'))
		{
			ColorOff();
			clearScreen();
			return;
		}

		//没到下一秒就什么都不做, 只是等着
		if(now.wSecond==lastSec)
		{
			Sleep(60);
			continue;
		}
		lastSec=now.wSecond;

		int W=80,H=25;
		GetWinSize(W,H);

		//先把要显示的内容收集成几行
		vector<string> lines;

		if(showClock)
		{
			char b[32];
			sprintf(b,"%02d : %02d : %02d",now.wHour,now.wMinute,now.wSecond);
			lines.push_back(b);
		}
		if(showDate)
		{
			char b[64];
			sprintf(b,"%04d-%02d-%02d",now.wYear,now.wMonth,now.wDay);
			lines.push_back(b);
		}
		if(showWeek)
		{
			int wd=now.wDayOfWeek;
			if(wd<0||wd>6)
			{
				wd=0;
			}
			lines.push_back(WEEK_NAME[wd]);
		}

		int ly=0,lm=0,ld=0;
		bool isLeap=false;
		bool lunarOk=SolarToLunar(now.wYear,now.wMonth,now.wDay,ly,lm,ld,isLeap);

		if(showLunar)
		{
			if(lunarOk)
			{
				//这一行不写干支: 干支在下一行单独显示, 两行都写会看着像重复
				string l=Z("农历 ","Lunar ");
				if(isLeap)
				{
					l+=Z("闰","leap ");
				}
				l+=LUNAR_MONTH_NAME[lm];
				l+=Z("月","");
				l+=LUNAR_DAY_NAME[ld];
				lines.push_back(l);
			}
			else
			{
				lines.push_back(Z("(农历超出数据范围)","(lunar out of range)"));
			}
		}
		if(showGanzhi)
		{
			if(lunarOk)
			{
				string g=GanZhiOfYear(ly);
				g+=Z("年("," year (");
				g+=ShengXiaoOfYear(ly);
				g+=Z(")  ",")  ");
				g+=ShiChenOfHour(now.wHour);
				lines.push_back(g);
			}
			else
			{
				lines.push_back(Z("(干支无法计算)","(n/a)"));
			}
		}
		if(showAmpm)
		{
			string ap;
			if(now.wHour<6)       ap=Z("凌晨","Early morning");
			else if(now.wHour<12) ap=Z("上午","Morning");
			else if(now.wHour<13) ap=Z("中午","Noon");
			else if(now.wHour<18) ap=Z("下午","Afternoon");
			else                  ap=Z("晚上","Evening");
			lines.push_back(ap);
		}

		//框的大小
		int inner=(int)lines.size();
		int boxW=46;
		if(boxW>W-4) boxW=W-4;
		if(boxW<20) boxW=20;
		int boxH=inner+4;          //上下边框 + 上下各空一行
		if(boxH>H-4) boxH=H-4;
		if(boxH<4) boxH=4;
		int boxX=(W-boxW)/2;
		if(boxX<0) boxX=0;
		int boxY=(H-boxH)/2;
		if(boxY<1) boxY=1;

		//标题
		WriteRowColor(0,CenterIn(Z("时间工具 - 时钟","Time tool - Clock"),W),W,true);

		//逐行覆盖整个框(含边框)。边框也一起重写, 这样窗口尺寸变了也能跟着变
		for(int r=0;r<boxH;r++)
		{
			string line=string(boxX,' ');
			if(r==0)
			{
				line+="┌";
				for(int c=0;c<boxW-2;c++)
				{
					line+="─";
				}
				line+="┐";
			}
			else if(r==boxH-1)
			{
				line+="└";
				for(int c=0;c<boxW-2;c++)
				{
					line+="─";
				}
				line+="┘";
			}
			else
			{
				line+="│";
				int idx=r-2;        //内容从框内第 2 行开始
				string content="";
				if(idx>=0&&idx<inner)
				{
					content=lines[idx];
				}
				line+=CenterIn(content,boxW-2);
				line+="│";
			}
			//整圈框(边框 + 框里的字)都套主题蓝, 和上面的标题是同一个色系
			WriteRowColor(boxY+r,line,W,true);
		}

		//底部提示
		int tipRow=boxY+boxH+1;
		if(tipRow<H)
		{
			WriteRow(tipRow,CenterIn(Z("按 E 退出","Press E to exit"),W),W);
		}
	}
}

//等一次"新"的按键(内置键盘的鼠标点击也算)。
//为什么要"新": 用户很可能是按着空格/Enter 让倒计时暂停, 或者一路按着等到结束。
//              如果只看"此刻有没有键按下", 这一屏会一闪而过。
//说明: 只扫常用键, 不去扫 1~255 —— 有些键盘驱动会让保留键码(0xFF)恒为"按下",
//      那样这里也会像旧版 PressTest 一样永远停不下来。
static void WaitAnyKeyForExit()
{
	static const int KEYS[]={
		VK_SPACE,VK_RETURN,VK_ESCAPE,VK_BACK,VK_TAB,VK_SHIFT,VK_CONTROL,VK_MENU,
		VK_LEFT,VK_UP,VK_RIGHT,VK_DOWN,
		'A','B','C','D','E','F','G','H','I','J','K','L','M',
		'N','O','P','Q','R','S','T','U','V','W','X','Y','Z',
		'0','1','2','3','4','5','6','7','8','9'
	};
	const int N=(int)(sizeof(KEYS)/sizeof(KEYS[0]));

	bool wasDown[128];
	for(int i=0;i<N;i++)
	{
		wasDown[i]=(GetAsyncKeyState(KEYS[i])&0x8000)!=0;
	}

	HANDLE hIn=GetStdHandle(STD_INPUT_HANDLE);
	//清掉进入本界面前残留的输入事件。
	//不清的话: 只要队列里躺着一条旧的键盘事件, VKB_PollMouseOnly 就会一直
	//"队头是键盘就让路、不消费", 鼠标点击排在它后面永远读不到 —— 内置键盘等于废了。
	FlushConsoleInputBuffer(hIn);

	while(true)
	{
		//焦点不在本程序上: 不把任何键当输入(但要继续等, 不能直接结束这一屏),
		//顺便把 wasDown 同步一下、把切走期间积压的事件扔掉。
		//保险: 队列里已经有按键事件 = 焦点其实在我们这儿, 就不拦, 交给下面的正常流程。
		if(!IsProgramFocused())
		{
			INPUT_RECORD keyProbe;
			DWORD keyProbeN=0;
			bool keySeen=(PeekConsoleInputW(hIn,&keyProbe,1,&keyProbeN)&&keyProbeN>0
			             &&keyProbe.EventType==KEY_EVENT);

			if(!keySeen)
			{
				for(int i=0;i<N;i++)
				{
					wasDown[i]=(GetAsyncKeyState(KEYS[i])&0x8000)!=0;
				}
				FlushConsoleInputBuffer(hIn);
				Sleep(20);
				continue;
			}
		}


		//---- 队头是键盘事件: 这里本来就接受"任意键", 直接消费掉 ----
		INPUT_RECORD rec;
		DWORD n=0;
		if(PeekConsoleInputW(hIn,&rec,1,&n)&&n>0&&rec.EventType==KEY_EVENT)
		{
			ReadConsoleInputW(hIn,&rec,1,&n);
			if(rec.Event.KeyEvent.bKeyDown)
			{
				return;
			}
			continue;   //这是抬手事件, 不算
		}

		//---- 通道一: 内置键盘(鼠标点击) ----
		string vk;
		if(VKB_PollMouseOnly(vk))
		{
			return;
		}

		//---- 通道二: 实体键盘的物理状态 ----
		for(int i=0;i<N;i++)
		{
			bool now=(GetAsyncKeyState(KEYS[i])&0x8000)!=0;
			if(!now)
			{
				wasDown[i]=false;    //已经松开, 下次按下有效
				continue;
			}
			if(!wasDown[i])
			{
				return;              //松开之后重新按下 = 一次新的按键
			}
		}
		Sleep(20);
	}
}

//倒计时结束的提示界面
//样式: 清屏 -> 红色方框包住居中的"时间到!" -> 下方注明本次计时时长 -> 按任意键结束
//参数 totalSeconds: 本次设置的倒计时总秒数
static void CountdownFinished(int totalSeconds)
{
	clearScreen();
	int W=80,H=25;
	GetWinSize(W,H);

	//框宽 30 列: 放得下标题, 也不至于空得太厉害
	int boxW=30;
	if(boxW>W-4)
	{
		boxW=W-4;
	}
	if(boxW<20)
	{
		boxW=20;
	}
	int boxX=(W-boxW)/2;
	if(boxX<0)
	{
		boxX=0;
	}
	int boxY=5;

	//---- 方框(红线) ----
	for(int r=0;r<5;r++)
	{
		string boxLine(boxX,' ');
		if(r==0)
		{
			boxLine+="┌";
			for(int c=0;c<boxW-2;c++) boxLine+="─";
			boxLine+="┐";
		}
		else if(r==4)
		{
			boxLine+="└";
			for(int c=0;c<boxW-2;c++) boxLine+="─";
			boxLine+="┘";
		}
		else
		{
			boxLine+="│";
			boxLine+=CenterIn("",boxW-2);
			boxLine+="│";
		}
		WriteRowRed(boxY+r,boxLine,W);
	}

	//---- 框里居中的"时间到!"(红) ----
	{
		string titleLine(boxX,' ');
		titleLine+="│";
		titleLine+=CenterIn(Z("时间到!","Times out !"),boxW-2);
		titleLine+="│";
		WriteRowRed(boxY+2,titleLine,W);
	}

	//---- 下方: 本次计时时长(白) ----
	string dur=Z("本次计时: ","Duration: ")
	         +to_string(totalSeconds/3600)+Z(" 时 "," h ")
	         +to_string((totalSeconds%3600)/60)+Z(" 分 "," min ")
	         +to_string(totalSeconds%60)+Z(" 秒"," s");
	WriteRow(boxY+7,CenterIn(dur,W),W);

	//---- 按任意键结束(白) ----
	WriteRow(boxY+9,CenterIn(Z("按任意键结束","Press any key to exit"),W),W);

	//内置键盘: 全部高亮, 点任意位置都算结束
	VKB_Draw("ALL");
	WaitAnyKeyForExit();
}

//=================== 三、倒计时 ===================
//倒计时: 先给主页(默认 10 分钟), 用户自己决定改不改、什么时候开始
void clock_countdown()
{
	EnsureClockIni();

	int setH=0;
	int setM=10;      //默认 10 分钟
	int setS=0;

	while(true)
	{
		//--------------- 主页 ---------------
		clearScreen();
		int W=80,H=25;
		GetWinSize(W,H);

		WriteRowColor(0,CenterIn(Z("时间工具 - 倒计时","Time tool - Countdown"),W),W,true);
		cout<<'\n';

		char buf[64];
		sprintf(buf,"%02d : %02d : %02d",setH,setM,setS);

		int boxW=38;
		if(boxW>W-4) boxW=W-4;
		int boxX=(W-boxW)/2;
		if(boxX<0) boxX=0;

		ColorOn(true);
		cout<<string(boxX,' ')<<"┌";
		for(int c=0;c<boxW-2;c++) cout<<"─";
		cout<<"┐"<<'\n';
		ColorOff();

		cout<<string(boxX,' ')<<"│"<<CenterIn("",boxW-2)<<"│"<<'\n';

		ColorOn(true);
		cout<<string(boxX,' ')<<"│"<<CenterIn(buf,boxW-2)<<"│"<<'\n';
		ColorOff();

		cout<<string(boxX,' ')<<"│"<<CenterIn("",boxW-2)<<"│"<<'\n';

		ColorOn(true);
		cout<<string(boxX,' ')<<"└";
		for(int c=0;c<boxW-2;c++) cout<<"─";
		cout<<"┘"<<'\n';
		ColorOff();

		//下面这些说明和选项都跟框的左边缘对齐, 不要贴在屏幕最左边
		string indent=string(boxX,' ');
		cout<<'\n';
		cout<<indent<<Z("当前时长: ","Current: ")<<setH<<Z(" 时 "," h ")<<setM<<Z(" 分 "," min ")<<setS<<Z(" 秒"," s")<<'\n';
		cout<<'\n';
		cout<<indent<<Z("1. 编辑倒计时时长","1. Edit countdown duration")<<'\n';
		cout<<indent<<Z("2. 开始倒计时","2. Start countdown")<<'\n';
		cout<<indent<<Z("0. 返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<indent<<Z("请选择: ","Select: ");

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			ColorOff();
			clearScreen();
			return;
		}

		//--------------- 编辑时长 ---------------
		if(c=="1")
		{
			while(true)
			{
				clearScreen();
				GetWinSize(W,H);
				WriteRowColor(0,CenterIn(Z("设置倒计时时长","Set countdown duration"),W),W,true);
				cout<<'\n';
				cout<<Z("   当前设定时间: ","   Currently: ")<<setH<<Z(" 时 "," h ")<<setM<<Z(" 分 "," min ")<<setS<<Z(" 秒"," s")<<'\n';
				cout<<'\n';
				cout<<Z("   可填范围: 小时 0-23, 分钟 0-59, 秒 0-59","   Allowed: hours 0-23, minutes 0-59, seconds 0-59")<<'\n';
				cout<<Z("   (总时长不能是 0)","   (total must not be 0)")<<'\n';
				cout<<'\n';
				cout<<Z("   1. 修改小时","   1. Change hours")<<"   ("<<setH<<")"<<'\n';
				cout<<Z("   2. 修改分钟","   2. Change minutes")<<"   ("<<setM<<")"<<'\n';
				cout<<Z("   3. 修改秒  ","   3. Change seconds")<<"   ("<<setS<<")"<<'\n';
				cout<<Z("   0. 完成","   0. Done")<<'\n';
				cout<<'\n';
				cout<<Z("请选择需要更改的数值选项: ","Which one: ");

				string e=PressTest("0 1 2 3");
				if(e=="0")
				{
					break;
				}
				int idx=atoi(e.c_str());
				const char* whatZ="";
				const char* whatE="";
				if(idx==1)
				{
					whatZ="小时(0-23)";
					whatE="hours (0-23)";
				}
				else if(idx==2)
				{
					whatZ="分钟(0-59)";
					whatE="minutes (0-59)";
				}
				else
				{
					whatZ="秒(0-59)";
					whatE="seconds (0-59)";
				}

				clearScreen();
				GetWinSize(W,H);
				WriteRowColor(0,CenterIn(Z("设置倒计时时长","Set countdown duration"),W),W,true);
				cout<<'\n';
				cout<<Z("   请输入","   Enter ")<<Z(whatZ,whatE)<<'\n';
				cout<<Z("   请在输入后回车; Backspace 可用于删除错字。","   Type the number, press Enter to confirm; Backspace deletes.")<<'\n';
				cout<<'\n';
				cout<<Z("   > ","   > ")<<flush;

				int v=ReadInt();
				bool ok=false;
				if(idx==1)
				{
					ok=(v>=0&&v<=23);
					if(ok) setH=v;
				}
				else if(idx==2)
				{
					ok=(v>=0&&v<=59);
					if(ok) setM=v;
				}
				else
				{
					ok=(v>=0&&v<=59);
					if(ok) setS=v;
				}
				if(!ok)
				{
					cout<<'\n'<<Z("   超出范围, 本项没有修改。","   Out of range, nothing was changed.")<<'\n';
					Sleep(1500);
				}
			}
			continue;
		}

		//--------------- 开始倒计时 ---------------
		if(c=="2")
		{
			int total=setH*3600+setM*60+setS;
			if(total<=0)
			{
				clearScreen();
				cout<<Z("总时长为 0, 请先修改时长。","Total is 0. Please change the duration first.")<<'\n';
				Sleep(1600);
				continue;
			}

			clearScreen();
			GetWinSize(W,H);

			//静态版式先画好(含内置键盘), 之后只更新时间那一行
			int boxW=38;
			if(boxW>W-4) boxW=W-4;
			int boxX=(W-boxW)/2;
			if(boxX<0) boxX=0;
			int boxY=4;

			WriteRowColor(0,CenterIn(Z("时间工具 - 倒计时","Time tool - Countdown"),W),W,true);

			for(int r=0;r<5;r++)
			{
				string line=string(boxX,' ');
				if(r==0)
				{
					line+="┌";
					for(int cc=0;cc<boxW-2;cc++) line+="─";
					line+="┐";
				}
				else if(r==4)
				{
					line+="└";
					for(int cc=0;cc<boxW-2;cc++) line+="─";
					line+="┘";
				}
				else
				{
					line+="│";
					line+=CenterIn("",boxW-2);
					line+="│";
				}
				WriteRowColor(boxY+r,line,W,true);
			}

			//让内置键盘也能用: 只高亮 Enter / R / E
			VKB_Draw("Enter R E");

			int remain=total;
			bool paused=false;
			bool done=false;
			bool finished=false;   //true = 时间走完了, 要跳出循环去显示结束提示
			DWORD lastTick=GetTickCount();
			int lastShown=-1;

			while(true)
			{
				//---- 内置键盘(鼠标) ----
				string vk;
				if(VKB_PollMouseOnly(vk))
				{
					if(vk=="Enter")
					{
						if(!done)
						{
							paused=!paused;
							if(!paused) lastTick=GetTickCount();
						}
					}
					else if(vk=="R")
					{
						remain=total;
						paused=false;
						done=false;
						lastTick=GetTickCount();
					}
					else if(vk=="E"||vk=="Esc")
					{
						break;
					}
				}

				//---- 实体键盘 ----
				if(KeyHitOnce(VK_SPACE)||KeyHitOnce(VK_RETURN))
				{
					if(!done)
					{
						paused=!paused;
						if(!paused) lastTick=GetTickCount();
					}
				}
				if(KeyHitOnce('R'))
				{
					remain=total;
					paused=false;
					done=false;
					lastTick=GetTickCount();
				}
				if(KeyHitOnce('E'))
				{
					break;
				}

				//---- 按经过的毫秒推进(不用每次 Sleep(1000) 减一, 避免累计误差) ----
				if(!paused&&remain>0)
				{
					DWORD t=GetTickCount();
					DWORD used=t-lastTick;
					if(used>=1000)
					{
						int sec=(int)(used/1000);
						remain-=sec;
						lastTick+=sec*1000;
						if(remain<0) remain=0;
					}
				}
				if(remain==0)
				{
					//时间到: 标记一下然后跳出循环, 由下面的 CountdownFinished 负责收尾
					done=true;
					finished=true;
					break;
				}

				//---- 只在秒数变了才更新, 平时不动屏幕 ----
				if(remain!=lastShown)
				{
					lastShown=remain;
					char buf2[64];
					sprintf(buf2,"%02d : %02d : %02d",remain/3600,(remain%3600)/60,remain%60);
					string line=string(boxX,' ');
					line+="│";
					line+=CenterIn(buf2,boxW-2);
					line+="│";
					WriteRowColor(boxY+2,line,W,true);

					//状态行
					//(时间到之后会立刻跳出这个循环, 所以这里只会是"暂停中"或"进行中")
					string st;
					if(paused) st=Z("已暂停","Paused");
					else st=Z("进行中","Running");
					WriteRowColor(boxY+6,CenterIn(st,W),W,done);
					WriteRow(boxY+7,CenterIn(Z("空格/Enter:暂停并继续   R:重置   E:结束",
					                           "Space/Enter: pause   R: reset   E: end"),W),W);
				}

				Sleep(50);
			}
			//时间走完了: 弹结束提示, 按任意键后回到倒计时主页
			if(finished)
			{
				CountdownFinished(total);
			}
			clearScreen();
			continue;
		}
	}
}

//=================== 四、正计时 ===================
//正计时: 同样是先主页, 用户点了"开始"才真正跑
void clock_countup()
{
	EnsureClockIni();

	while(true)
	{
		//--------------- 主页 ---------------
		clearScreen();
		int W=80,H=25;
		GetWinSize(W,H);

		WriteRowColor(0,CenterIn(Z("时间工具 - 正计时","Time tool - Count-up"),W),W,true);
		cout<<'\n';

		int boxW=38;
		if(boxW>W-4) boxW=W-4;
		int boxX=(W-boxW)/2;
		if(boxX<0) boxX=0;

		ColorOn(true);
		cout<<string(boxX,' ')<<"┌";
		for(int c=0;c<boxW-2;c++) cout<<"─";
		cout<<"┐"<<'\n';
		ColorOff();
		cout<<string(boxX,' ')<<"│"<<CenterIn("",boxW-2)<<"│"<<'\n';
		ColorOn(true);
		cout<<string(boxX,' ')<<"│"<<CenterIn("00 : 00 : 00",boxW-2)<<"│"<<'\n';
		ColorOff();
		cout<<string(boxX,' ')<<"│"<<CenterIn("",boxW-2)<<"│"<<'\n';
		ColorOn(true);
		cout<<string(boxX,' ')<<"└";
		for(int c=0;c<boxW-2;c++) cout<<"─";
		cout<<"┘"<<'\n';
		ColorOff();

		string indent=string(boxX,' ');
		cout<<'\n';
		cout<<indent<<Z("1. 开始计时","1. Start")<<'\n';
		cout<<indent<<Z("0. 返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<indent<<Z("请选择: ","Select: ");

		string c=PressTest("0 1");
		if(c=="0")
		{
			ColorOff();
			clearScreen();
			return;
		}

		//--------------- 计时 ---------------
		clearScreen();
		GetWinSize(W,H);

		int boxW2=38;
		if(boxW2>W-4) boxW2=W-4;
		int boxX2=(W-boxW2)/2;
		if(boxX2<0) boxX2=0;
		int boxY=4;

		WriteRowColor(0,CenterIn(Z("时间工具 - 正计时","Time tool - Count-up"),W),W,true);

		for(int r=0;r<5;r++)
		{
			string line=string(boxX2,' ');
			if(r==0)
			{
				line+="┌";
				for(int cc=0;cc<boxW2-2;cc++) line+="─";
				line+="┐";
			}
			else if(r==4)
			{
				line+="└";
				for(int cc=0;cc<boxW2-2;cc++) line+="─";
				line+="┘";
			}
			else
			{
				line+="│";
				line+=CenterIn("",boxW2-2);
				line+="│";
			}
			WriteRowColor(boxY+r,line,W,true);
		}

		VKB_Draw("Enter R E");

		DWORD startTick=GetTickCount();
		DWORD elapsedMs=0;
		bool running=true;
		int lastShown=-1;

		while(true)
		{
			//---- 内置键盘 ----
			string vk;
			if(VKB_PollMouseOnly(vk))
			{
				if(vk=="Enter")
				{
					if(running)
					{
						elapsedMs+=(GetTickCount()-startTick);
						running=false;
					}
					else
					{
						startTick=GetTickCount();
						running=true;
					}
				}
				else if(vk=="R")
				{
					elapsedMs=0;
					startTick=GetTickCount();
					running=true;
				}
				else if(vk=="E"||vk=="Esc")
				{
					break;
				}
			}

			//---- 实体键盘 ----
			if(KeyHitOnce(VK_SPACE)||KeyHitOnce(VK_RETURN))
			{
				if(running)
				{
					elapsedMs+=(GetTickCount()-startTick);
					running=false;
				}
				else
				{
					startTick=GetTickCount();
					running=true;
				}
			}
			if(KeyHitOnce('R'))
			{
				elapsedMs=0;
				startTick=GetTickCount();
				running=true;
			}
			if(KeyHitOnce('E'))
			{
				break;
			}

			DWORD totalMs=elapsedMs;
			if(running)
			{
				totalMs+=(GetTickCount()-startTick);
			}
			int totalSec=(int)(totalMs/1000);

			if(totalSec!=lastShown)
			{
				lastShown=totalSec;
				int hh=totalSec/3600;
				int mm=(totalSec%3600)/60;
				int ss=totalSec%60;
				if(hh>99) hh=99;
				char buf[64];
				sprintf(buf,"%02d : %02d : %02d",hh,mm,ss);
				string line=string(boxX2,' ');
				line+="│";
				line+=CenterIn(buf,boxW2-2);
				line+="│";
				WriteRowColor(boxY+2,line,W,true);

				WriteRowColor(boxY+6,CenterIn(running?Z("计时中","Running"):Z("已暂停","Paused"),W),W,true);
				WriteRow(boxY+7,CenterIn(Z("空格/Enter:暂停并继续   R:归零   E:结束",
				                           "Space/Enter: pause   R: reset   E: end"),W),W);
			}

			Sleep(50);
		}
		clearScreen();
		continue;
	}
}

//=================== 五、时间转换 ===================
//把 SYSTEMTIME 打印成 "2026-11-15 19:30:12"
static void PrintSystemTime(const SYSTEMTIME& t)
{
	printf("%04d-%02d-%02d %02d:%02d:%02d\n",
	       t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
}

//打印某个时间点对应的农历(算不出来就不打)
static void PrintLunarFor(const SYSTEMTIME& t)
{
	int ly=0,lm=0,ld=0;
	bool isLeap=false;
	if(SolarToLunar(t.wYear,t.wMonth,t.wDay,ly,lm,ld,isLeap))
	{
		cout<<Z("  农历: ","  Lunar: ")<<LunarText(ly,lm,ld,isLeap)<<'\n';
	}
}

void clock_convert()
{
	while(true)
	{
		clearScreen();
		cout<<Z("时间转换","Time conversion")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		cout<<Z("1. UNIX 时间戳 -> 日期时间","1. UNIX timestamp -> date & time")<<'\n';
		cout<<Z("2. 当前时间 -> UNIX 时间戳","2. Current time -> UNIX timestamp")<<'\n';
		cout<<Z("3. 计时单位互换","3. Convert time units")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2 3");
		if(c=="0")
		{
			return;
		}

		if(c=="1")
		{
			clearScreen();
			cout<<Z("UNIX 时间戳 -> 日期时间","UNIX timestamp -> date & time")<<'\n';
			cout<<"--------------------------------------------------"<<'\n';
			cout<<Z("请输入时间戳(秒, 支持负数表示 1970 年之前): ","Enter a timestamp (seconds, negative allowed): ")<<'\n';
			long long ts=ReadLong();

			//__int64 表示从 1601 年起的 100 纳秒数, 1970-01-01 的偏移是固定值
			const long long EPOCH_DIFF=11644473600LL;   //1970-01-01 到 1601-01-01 的秒数
			long long sec=ts+EPOCH_DIFF;
			if(sec<0)
			{
				cout<<Z("这个时间戳太早, 超出了可表示范围。","That timestamp is too early.")<<'\n';
				Sleep(1500);
				continue;
			}

			ULARGE_INTEGER u;
			u.QuadPart=(ULONGLONG)sec*10000000ULL;
			FILETIME ft;
			ft.dwLowDateTime=u.LowPart;
			ft.dwHighDateTime=u.HighPart;

			SYSTEMTIME utc,local;
			ZeroMemory(&utc,sizeof(utc));
			ZeroMemory(&local,sizeof(local));
			if(!FileTimeToSystemTime(&ft,&utc))
			{
				cout<<Z("这个时间戳无法转换。","Cannot convert that timestamp.")<<'\n';
				Sleep(1500);
				continue;
			}
			if(!SystemTimeToTzSpecificLocalTime(NULL,&utc,&local))
			{
				local=utc;
			}

			cout<<'\n';
			cout<<Z("UTC 时间:   ","UTC time:   ");
			PrintSystemTime(utc);
			cout<<Z("本地时间: ","Local time: ");
			PrintSystemTime(local);
			PrintLunarFor(local);
			cout<<'\n';
			cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
			PressTest("ALL");
			continue;
		}

		if(c=="2")
		{
			clearScreen();
			SYSTEMTIME local;
			GetLocalTime(&local);

			SYSTEMTIME utc;
			ZeroMemory(&utc,sizeof(utc));
			if(!TzSpecificLocalTimeToSystemTime(NULL,&local,&utc))
			{
				utc=local;
			}
			FILETIME ft;
			SystemTimeToFileTime(&utc,&ft);
			ULARGE_INTEGER u;
			u.LowPart=ft.dwLowDateTime;
			u.HighPart=ft.dwHighDateTime;
			const long long EPOCH_DIFF=11644473600LL;
			long long ts=(long long)(u.QuadPart/10000000ULL)-EPOCH_DIFF;

			cout<<Z("当前时间 -> UNIX 时间戳","Current time -> UNIX timestamp")<<'\n';
			cout<<"--------------------------------------------------"<<'\n';
			cout<<'\n';
			cout<<Z("本地时间: ","Local time: ");
			PrintSystemTime(local);
			PrintLunarFor(local);
			cout<<'\n';
			cout<<Z("时间戳(秒):   ","Timestamp (s):   ")<<ts<<'\n';
			cout<<Z("时间戳(毫秒): ","Timestamp (ms):  ")<<ts*1000LL<<'\n';
			cout<<'\n';
			cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
			PressTest("ALL");
			continue;
		}

		if(c=="3")
		{
			clearScreen();
			cout<<Z("计时单位互换","Convert time units")<<'\n';
			cout<<"--------------------------------------------------"<<'\n';
			cout<<Z("选则输入单位:","Pick the input unit:")<<'\n';
			cout<<Z("1.秒  2.分  3.时  4.天  5.周  6.月(按30天)  7.年(按365天)  0.返回",
			        "1.s 2.min 3.h 4.day 5.week 6.month(30d) 7.year(365d) 0.back")<<'\n';
			string u=PressTest("0 1 2 3 4 5 6 7");
			if(u=="0")
			{
				continue;
			}

			cout<<'\n'<<Z("请输入数值(可以是小数, 例如 1.5): ","Enter the value (decimals allowed, e.g. 1.5): ")<<'\n';
			//要读小数: ReadLong 只认整数, CinString 又不接受小数点,
			//所以用 Free 读整行, 下面的解析自己处理小数点
			string sv=PressTest("Free");

			//自己把字符串转成 double(不用 cin, 避免和已有输入流状态打架)
			double v=0;
			{
				bool neg=false;
				size_t i=0;
				if(!sv.empty()&&(sv[0]=='-'||sv[0]=='+'))
				{
					neg=(sv[0]=='-');
					i=1;
				}
				double frac=0;
				double base=1;
				bool dot=false;
				for(;i<sv.size();i++)
				{
					char ch=sv[i];
					if(ch=='.')
					{
						if(dot) break;
						dot=true;
						continue;
					}
					if(ch<'0'||ch>'9') break;
					if(dot)
					{
						base/=10;
						frac+=(ch-'0')*base;
					}
					else
					{
						v=v*10+(ch-'0');
					}
				}
				v+=frac;
				if(neg) v=-v;
			}

			int unit=atoi(u.c_str());
			double seconds=0;
			switch(unit)
			{
				case 1: seconds=v; break;
				case 2: seconds=v*60; break;
				case 3: seconds=v*3600; break;
				case 4: seconds=v*86400; break;
				case 5: seconds=v*604800; break;
				case 6: seconds=v*2592000; break;    //30 天
				case 7: seconds=v*31536000; break;   //365 天
				default: seconds=v; break;
			}

			clearScreen();
			cout<<Z("转换结果","Converting results")<<'\n';
			cout<<"--------------------------------------------------"<<'\n';
			cout<<'\n';
			printf("%.6g\n",v);
			cout<<'\n';
			printf(Z("秒   : %.6g\n","Seconds : %.6g\n"),seconds);
			printf(Z("分   : %.6g\n","Minutes : %.6g\n"),seconds/60);
			printf(Z("时   : %.6g\n","Hours   : %.6g\n"),seconds/3600);
			printf(Z("天   : %.6g\n","Days    : %.6g\n"),seconds/86400);
			printf(Z("周   : %.6g\n","Weeks   : %.6g\n"),seconds/604800);
			printf(Z("月(30天) : %.6g\n","Months (30d) : %.6g\n"),seconds/2592000);
			printf(Z("年(365天): %.6g\n","Years (365d) : %.6g\n"),seconds/31536000);
			cout<<'\n';
			cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
			PressTest("ALL");
			continue;
		}
	}
}

//=================== 六、设置 ===================
//时间校对设置
void ClockSyncSettings()
{
	EnsureClockIni();
	while(true)
	{
		clearScreen();
		cout<<Z("时间校对设置","Sync settings")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		string sel=ClockGet("sync_site","0");
		string custom=ClockGet("sync_custom","");

		cout<<Z("当前使用: ","Currently using: ")<<GetSyncUrl()<<'\n';
		cout<<'\n';
		cout<<Z("可选网站:","Available servers:")<<'\n';
		cout<<"1. "<<SYNC_SITES[0]<<(sel=="0"?Z("   <- 当前","   <- current"):"")<<'\n';
		cout<<"2. "<<SYNC_SITES[1]<<(sel=="1"?Z("   <- 当前","   <- current"):"")<<'\n';
		cout<<"3. "<<SYNC_SITES[2]<<(sel=="2"?Z("   <- 当前","   <- current"):"")<<'\n';
		cout<<"4. "<<Z("自定义: ","Custom: ")<<(custom.empty()?Z("(未设置)","(not set)"):custom)
		    <<(sel=="3"?Z("   <- 当前","   <- current"):"")<<'\n';
		cout<<'\n';
		cout<<Z("1-3.选择预设   4.输入自定义网址   0.返回",
		        "1-3. pick a preset   4. enter a custom URL   0. back")<<'\n';

		string c=PressTest("0 1 2 3 4");
		if(c=="0")
		{
			return;
		}
		if(c=="1"||c=="2"||c=="3")
		{
			ClockSet("sync_site",c);
			cout<<'\n'<<Z("已保存。","Saved.")<<'\n';
			Sleep(800);
			continue;
		}
		if(c=="4")
		{
			clearScreen();
			cout<<Z("输入自定义网址(要以 http:// 或 https:// 开头)","Enter a custom URL (must start with http:// or https://)")<<'\n';
			cout<<'\n';
			string url=PressTest("Free");
			//去掉首尾空白
			while(!url.empty()&&(url[0]==' '||url[0]=='\t'))
			{
				url.erase(0,1);
			}
			while(!url.empty()&&(url[url.size()-1]==' '||url[url.size()-1]=='\t'))
			{
				url.erase(url.size()-1);
			}
			if(url.size()<8||(url.substr(0,7)!="http://"&&url.substr(0,8)!="https://"))
			{
				cout<<'\n'<<Z("网址必须以 http:// 或 https:// 开头。","The URL must start with http:// or https://.")<<'\n';
				Sleep(1800);
				continue;
			}
			ClockSet("sync_custom",url);
			ClockSet("sync_site","3");
			cout<<'\n'<<Z("已保存。","Saved.")<<'\n';
			Sleep(1000);
			continue;
		}
	}
}

//时钟显示项设置
void ClockDisplaySettings()
{
	EnsureClockIni();
	while(true)
	{
		clearScreen();
		cout<<Z("时钟设置","Clock settings")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		cout<<Z("按编号切换显示/隐藏:","Type a number to toggle:")<<'\n';
		cout<<'\n';
		cout<<"1. "<<Z("时间     ","Time     ")<<"["<<(ClockGet("show_clock","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<"2. "<<Z("公历日期 ","Date     ")<<"["<<(ClockGet("show_date","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<"3. "<<Z("星期     ","Weekday  ")<<"["<<(ClockGet("show_week","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<"4. "<<Z("农历     ","Lunar    ")<<"["<<(ClockGet("show_lunar","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<"5. "<<Z("干支纪年 ","Gan-Zhi  ")<<"["<<(ClockGet("show_ganzhi","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<"6. "<<Z("上下午   ","AM/PM    ")<<"["<<(ClockGet("show_ampm","1")=="1"?Z("显示","on"):Z("隐藏","off"))<<"]"<<'\n';
		cout<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2 3 4 5 6");
		if(c=="0")
		{
			return;
		}
		const char* keys[]={"","show_clock","show_date","show_week","show_lunar","show_ganzhi","show_ampm"};
		int idx=atoi(c.c_str());
		if(idx<1||idx>6)
		{
			continue;
		}
		string cur=ClockGet(keys[idx],"1");
		ClockSet(keys[idx],cur=="1"?"0":"1");
	}
}

void clock_settings()
{
	while(true)
	{
		clearScreen();
		cout<<Z("时间工具设置","Time tool settings")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		cout<<Z("1. 时间校对设置(换校对网站)","1. Sync settings (change the server)")<<'\n';
		cout<<Z("2. 时钟设置(选择显示哪些内容)","2. Clock settings (which items to show)")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<Z("配置文件: ","Config file: ")<<clockIniFile<<'\n';

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			return;
		}
		if(c=="1")
		{
			ClockSyncSettings();
			continue;
		}
		if(c=="2")
		{
			ClockDisplaySettings();
			continue;
		}
	}
}

//=================== 主菜单 ===================
void clock_main()
{
	EnsureClockIni();
	while(true)
	{
		clearScreen();
		cout<<Z("时间工具","Time tool")<<'\n';
		cout<<"--------------------------------------------------"<<'\n';
		cout<<Z("1. 时间校对","1. Time synchronization")<<'\n';
		cout<<Z("2. 时钟","2. Clock")<<'\n';
		cout<<Z("3. 倒计时","3. Countdown")<<'\n';
		cout<<Z("4. 正计时","4. Count-up timer")<<'\n';
		cout<<Z("5. 时间转换","5. Time conversion")<<'\n';
		cout<<Z("6. 设置","6. Settings")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2 3 4 5 6");
		if(c=="0")
		{
			clearScreen();
			return;
		}
		if(c=="1") { clock_sync(); continue; }
		if(c=="2") { clock_display(); continue; }
		if(c=="3") { clock_countdown(); continue; }
		if(c=="4") { clock_countup(); continue; }
		if(c=="5") { clock_convert(); continue; }
		if(c=="6") { clock_settings(); continue; }
	}
}
