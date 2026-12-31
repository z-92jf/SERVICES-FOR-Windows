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
模块: system-info - 系统信息
职责: 采集并展示本机软硬件信息, 每一项都能单独复制
说明: 全部走 Win32 API + 注册表, 不用 WMI —— WMI 要 COM 初始化, 第一次查询往往要等好几秒,
      而这个工具的定位是"点开马上看", 慢一步就没意义了。
      数据分 8 个分类, 每个分类进去是一张"名称 → 值"的列表, 每页 9 项。
      需要管理员才能读的部分(SMBIOS 固件表、物理磁盘)会明确标出来, 并允许用户当场提权重启。
*/

//⚠️ 这个宏只能定义在本编译单元里(每个 .cpp 独立编译, 不影响别的文件)。
//作用: 让 windows.h 不要自动拉进老的 winsock.h。
//原因: 下面要用 iphlpapi.h 取网卡信息, 它依赖 winsock2.h。
//      而 Windows.h 会先引入 winsock.h, 之后再引 winsock2.h 就是一堆重定义错误。
#define WIN32_LEAN_AND_MEAN

//⚠️ include 顺序在这里是硬要求, 不能随手挪:
//1) winsock2.h 必须排在 windows.h 前面, 否则 Windows.h 会先拉进老的 winsock.h,
//   后面再引 iphlpapi.h 就是一堆重定义;
//2) 所有 SDK 头必须排在 common.h 之前。因为 common.h 里有 "using namespace std;",
//   一旦它在前面生效, SDK 头里的 "byte" 就会和 std::byte 撞成 "ambiguous"(这个坑项目里踩过)。
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>       //inet_ntop
#include <iphlpapi.h>       //GetAdaptersAddresses(编译要加 -liphlpapi)
#include <psapi.h>          //GetPerformanceInfo / GetProcessMemoryInfo(编译要加 -lpsapi)
#include <wininet.h>        //InternetGetConnectedState
#include <winioctl.h>       //物理磁盘相关: IOCTL_STORAGE_QUERY_PROPERTY / DISK_GEOMETRY_EX
#include <sddl.h>           //ConvertSidToStringSidW

#include "system-info.h"    //→ bits/stdc++.h + using namespace std

//ARM64 的架构常量在老 SDK 里没有, 补一个, 免得编译不过
#ifndef PROCESSOR_ARCHITECTURE_ARM64
#define PROCESSOR_ARCHITECTURE_ARM64 12
#endif

//=================== 颜色与布局 ===================
//配色沿用全项目的规矩: 蓝色 = 标题和边框, 白色 = 其余文字
#define COL_TITLE  (FOREGROUND_BLUE|FOREGROUND_GREEN|FOREGROUND_INTENSITY)              //亮青蓝
#define COL_TEXT   (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE)                    //白
#define COL_DIM    (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define COL_SEL    (BACKGROUND_BLUE|BACKGROUND_INTENSITY|FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define COL_WARN   (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_INTENSITY)               //黄

#define PAGE_SIZE_ITEMS 9     //每页条目数: 正好对应 1-9 九个数字键

//=================== 编码转换 ===================
//把 UTF-16 转成 UTF-8。控制台输出代码页是 65001, 所有显示文本都必须是 UTF-8。
static string WideToUtf8(const wchar_t* w)
{
	if(w==NULL||w[0]==0)
	{
		return "";
	}
	int need=WideCharToMultiByte(CP_UTF8,0,w,-1,NULL,0,NULL,NULL);
	if(need<=1)
	{
		return "";
	}
	string out((size_t)(need-1),'\0');   //need 含结尾的 0, 不要它
	WideCharToMultiByte(CP_UTF8,0,w,-1,&out[0],need,NULL,NULL);
	return out;
}

static string WideToUtf8(const wstring& w)
{
	return WideToUtf8(w.c_str());
}

//把系统代码页(ANSI)的文本转成 UTF-8。
//用途: 注册表里某些值、网卡描述, 都是 ANSI 编码, 不能直接当 UTF-8 显示。
static string AnsiToUtf8(const string& a)
{
	if(a.empty())
	{
		return "";
	}
	int need=MultiByteToWideChar(CP_ACP,0,a.c_str(),(int)a.size(),NULL,0);
	if(need<=0)
	{
		return a;
	}
	wstring w((size_t)need,L'\0');
	MultiByteToWideChar(CP_ACP,0,a.c_str(),(int)a.size(),&w[0],need);
	return WideToUtf8(w);
}

//把 OEM 代码页的文本转成 UTF-8(SMBIOS 里的字符串用的就是 OEM 代码页)
static string OemToUtf8(const string& a)
{
	if(a.empty())
	{
		return "";
	}
	int need=MultiByteToWideChar(CP_OEMCP,0,a.c_str(),(int)a.size(),NULL,0);
	if(need<=0)
	{
		return AnsiToUtf8(a);   //OEM 转不了就退回 ANSI 试试
	}
	wstring w((size_t)need,L'\0');
	MultiByteToWideChar(CP_OEMCP,0,a.c_str(),(int)a.size(),&w[0],need);
	return WideToUtf8(w);
}

//去掉首尾空白。SMBIOS 里的字符串经常用空格补齐到固定长度(比如内存条型号),
//不 trim 的话界面上会拖出一长串看不见的空格。
static string TrimStr(const string& s)
{
	size_t b=s.find_first_not_of(" \t\r\n");
	if(b==string::npos)
	{
		return "";
	}
	size_t e=s.find_last_not_of(" \t\r\n");
	return s.substr(b,e-b+1);
}

//=================== 格式化 ===================
//字节数 → 人看得懂的单位。字节本身不带小数(4096 B 比 4.00 KB 直观)。
static string FormatBytes(unsigned long long bytes)
{
	static const char* unit[]={"B","KB","MB","GB","TB","PB"};
	double v=(double)bytes;
	int i=0;
	while(v>=1024.0&&i<5)
	{
		v/=1024.0;
		i++;
	}
	char buf[64];
	if(i==0)
	{
		sprintf(buf,"%llu %s",bytes,unit[0]);
	}
	else
	{
		sprintf(buf,"%.2f %s",v,unit[i]);
	}
	return buf;
}

//秒数 → "3 天 4 小时 12 分"
static string FormatDuration(unsigned long long sec)
{
	unsigned long long d=sec/86400;
	sec%=86400;
	unsigned long long h=sec/3600;
	sec%=3600;
	unsigned long long m=sec/60;
	unsigned long long s=sec%60;

	char buf[160];
	if(d>0)
	{
		sprintf(buf,"%llu %s %llu %s %llu %s",d,Z("天","d"),h,Z("小时","h"),m,Z("分","min"));
	}
	else if(h>0)
	{
		sprintf(buf,"%llu %s %llu %s %llu %s",h,Z("小时","h"),m,Z("分","min"),s,Z("秒","s"));
	}
	else
	{
		sprintf(buf,"%llu %s %llu %s",m,Z("分","min"),s,Z("秒","s"));
	}
	return buf;
}

//SYSTEMTIME → "2026-11-17 10:35:47"
static string FormatSysTime(const SYSTEMTIME& st)
{
	char buf[64];
	sprintf(buf,"%04d-%02d-%02d %02d:%02d:%02d",
	        (int)st.wYear,(int)st.wMonth,(int)st.wDay,
	        (int)st.wHour,(int)st.wMinute,(int)st.wSecond);
	return buf;
}

//unix 时间戳 → 本地时间字符串。时间戳无效时返回 "-"。
static string FormatUnixTime(unsigned long long ts)
{
	if(ts==0)
	{
		return "-";
	}
	//FILETIME 起点是 1601-01-01, unix 起点是 1970-01-01, 差 11644473600 秒
	unsigned long long t=ts*10000000ULL+116444736000000000ULL;
	FILETIME ft;
	ft.dwLowDateTime=(DWORD)(t&0xFFFFFFFFULL);
	ft.dwHighDateTime=(DWORD)(t>>32);
	SYSTEMTIME utc,local;
	if(!FileTimeToSystemTime(&ft,&utc))
	{
		return "-";
	}
	if(!SystemTimeToTzSpecificLocalTime(NULL,&utc,&local))
	{
		return FormatSysTime(utc);
	}
	return FormatSysTime(local);
}

//百分比。整数时不带小数点。
static string FormatPercent(double v)
{
	char buf[32];
	if(v==(double)(long long)v)
	{
		sprintf(buf,"%.0f %%",v);
	}
	else
	{
		sprintf(buf,"%.1f %%",v);
	}
	return buf;
}

//=================== 显示宽度 ===================
//UTF-8 首字节 → 这个字符占几个字节
static int Utf8CharLen(unsigned char c)
{
	if(c<0x80)         return 1;
	if((c&0xE0)==0xC0) return 2;
	if((c&0xF0)==0xE0) return 3;
	if((c&0xF8)==0xF0) return 4;
	return 1;   //非法字节按 1 处理, 免得死循环
}

//一个 UTF-8 字符在控制台上占几列。
//ASCII 占 1 列, 中文/emoji 占 2 列。粗略判断: 3 字节以上算 2 列。
static int CharWidth(const string& ch)
{
	if(ch.size()==1)
	{
		return 1;
	}
	if(ch.size()>=3)
	{
		return 2;
	}
	return 1;
}

static int TextWidth(const string& s)
{
	int w=0;
	size_t i=0;
	while(i<s.size())
	{
		int len=Utf8CharLen((unsigned char)s[i]);
		if(i+(size_t)len>s.size())
		{
			len=1;
		}
		w+=CharWidth(s.substr(i,(size_t)len));
		i+=(size_t)len;
	}
	return w;
}

//按显示宽度截断/补空格: 保证写进那一行时既不会超宽换行, 也不会留下上次画的残影
static string FitWidth(const string& s,int width)
{
	if(width<=0)
	{
		return "";
	}
	string r;
	int w=0;
	size_t i=0;
	while(i<s.size())
	{
		int len=Utf8CharLen((unsigned char)s[i]);
		if(i+(size_t)len>s.size())
		{
			len=1;
		}
		string ch=s.substr(i,(size_t)len);
		int cw=CharWidth(ch);
		if(w+cw>width)
		{
			break;
		}
		r+=ch;
		w+=cw;
		i+=(size_t)len;
	}
	while(w<width)
	{
		r+=' ';
		w++;
	}
	return r;
}

//取窗口大小。拿不到时给一个保守值, 免得后面算出负数。
static void GetWinSize(int& w,int& h)
{
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		w=80;
		h=25;
		return;
	}
	w=csbi.srWindow.Right-csbi.srWindow.Left+1;
	h=csbi.srWindow.Bottom-csbi.srWindow.Top+1;
}

//把一行写到窗口内的第 row 行(0 = 窗口最上面一行), 自动截断/补齐
static void RowAt(int row,const string& text,WORD attr)
{
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		return;
	}
	int w=csbi.srWindow.Right-csbi.srWindow.Left+1;
	SHORT y=(SHORT)(csbi.srWindow.Top+row);
	if(y>csbi.srWindow.Bottom||row<0)
	{
		return;
	}
	//⚠️ 只用到 w-1 列: 控制台在写满最后一列时会自动换行, 光标跑到下一行,
	//   同时把这一行最后一个字挤掉。留一列空白最省事。
	int fitW=(w>1)?(w-1):1;
	SetConsoleTextAttribute(hOut,attr);
	SetConsoleCursorPosition(hOut,{(SHORT)csbi.srWindow.Left,y});
	cout<<FitWidth(text,fitW)<<flush;
}

//画一条横线(用制表符, 看起来像边框)
static void RowLine(int row)
{
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		return;
	}
	int w=csbi.srWindow.Right-csbi.srWindow.Left+1;
	string line;
	for(int i=0;i<w;i++)
	{
		line+="─";   //"─" 在 UTF-8 里 3 字节、占 1 列
	}
	RowAt(row,line,COL_TITLE);
}

//=================== 注册表 ===================
//读字符串值。注册表里的值本身是 Unicode, 所以必须走 W 版, 用 A 版会丢中文。
static bool RegStrRaw(HKEY root,const wchar_t* sub,const wchar_t* name,string& out)
{
	HKEY k=NULL;
	//先按 64 位视图打开; 32 位系统上这个标志会被忽略, 不会报错
	if(RegOpenKeyExW(root,sub,0,KEY_READ|KEY_WOW64_64KEY,&k)!=ERROR_SUCCESS)
	{
		if(RegOpenKeyExW(root,sub,0,KEY_READ,&k)!=ERROR_SUCCESS)
		{
			return false;
		}
	}
	DWORD type=0,size=0;
	LONG rc=RegQueryValueExW(k,name,NULL,&type,NULL,&size);
	if(rc!=ERROR_SUCCESS||size==0||(type!=REG_SZ&&type!=REG_EXPAND_SZ))
	{
		RegCloseKey(k);
		return false;
	}
	vector<wchar_t> buf(size/sizeof(wchar_t)+2,0);
	rc=RegQueryValueExW(k,name,NULL,&type,(LPBYTE)&buf[0],&size);
	RegCloseKey(k);
	if(rc!=ERROR_SUCCESS)
	{
		return false;
	}
	out=WideToUtf8(&buf[0]);
	return true;
}

static string RegStr(HKEY root,const wchar_t* sub,const wchar_t* name,const char* def="")
{
	string v;
	if(RegStrRaw(root,sub,name,v)&&!v.empty())
	{
		return v;
	}
	return def;
}

static bool RegDword(HKEY root,const wchar_t* sub,const wchar_t* name,DWORD& out)
{
	HKEY k=NULL;
	if(RegOpenKeyExW(root,sub,0,KEY_READ|KEY_WOW64_64KEY,&k)!=ERROR_SUCCESS)
	{
		if(RegOpenKeyExW(root,sub,0,KEY_READ,&k)!=ERROR_SUCCESS)
		{
			return false;
		}
	}
	DWORD type=0,size=sizeof(DWORD),val=0;
	LONG rc=RegQueryValueExW(k,name,NULL,&type,(LPBYTE)&val,&size);
	RegCloseKey(k);
	if(rc!=ERROR_SUCCESS||type!=REG_DWORD)
	{
		return false;
	}
	out=val;
	return true;
}

static bool RegQword(HKEY root,const wchar_t* sub,const wchar_t* name,unsigned long long& out)
{
	HKEY k=NULL;
	if(RegOpenKeyExW(root,sub,0,KEY_READ|KEY_WOW64_64KEY,&k)!=ERROR_SUCCESS)
	{
		if(RegOpenKeyExW(root,sub,0,KEY_READ,&k)!=ERROR_SUCCESS)
		{
			return false;
		}
	}
	DWORD type=0;
	unsigned long long val=0;
	DWORD size=sizeof(val);
	LONG rc=RegQueryValueExW(k,name,NULL,&type,(LPBYTE)&val,&size);
	RegCloseKey(k);
	if(rc!=ERROR_SUCCESS||type!=REG_QWORD)
	{
		return false;
	}
	out=val;
	return true;
}

//统计某个注册表键下"带指定值"的子键数量(用来数装了多少个程序)
static int CountSubKeysWithValue(HKEY root,const wchar_t* sub,const wchar_t* valueName)
{
	HKEY k=NULL;
	if(RegOpenKeyExW(root,sub,0,KEY_READ|KEY_WOW64_64KEY,&k)!=ERROR_SUCCESS)
	{
		if(RegOpenKeyExW(root,sub,0,KEY_READ,&k)!=ERROR_SUCCESS)
		{
			return 0;
		}
	}
	int count=0;
	wchar_t name[512];
	DWORD idx=0;
	while(true)
	{
		DWORD len=511;
		LONG rc=RegEnumKeyExW(k,idx,name,&len,NULL,NULL,NULL,NULL);
		if(rc!=ERROR_SUCCESS)
		{
			break;   //没有更多子键了
		}
		idx++;

		HKEY sub2=NULL;
		if(RegOpenKeyExW(k,name,0,KEY_READ|KEY_WOW64_64KEY,&sub2)==ERROR_SUCCESS)
		{
			DWORD type=0,size=0;
			if(RegQueryValueExW(sub2,valueName,NULL,&type,NULL,&size)==ERROR_SUCCESS&&size>0)
			{
				count++;
			}
			RegCloseKey(sub2);
		}
	}
	RegCloseKey(k);
	return count;
}

//=================== SMBIOS 固件表 ===================
//SMBIOS 是主板固件提供的一张"硬件自述表", 里面写着主板型号、BIOS 版本、每根内存条的规格。
//这些东西注册表里没有, 只能读固件表。
//⚠️ 读它需要管理员权限, 普通用户会拿到 ERROR_ACCESS_DENIED。
//
//表结构分两层:
//  外层 RawSMBIOSData: 4 字节版本信息 + DWORD 长度 + 真正的数据
//  内层是若干"结构体": 每个 = 4 字节头(Type/Length/Handle) + 正文 + 字符串区
//  字符串区是若干以 \0 结尾的字符串, 最后一个额外的 \0 表示结束;
//  正文里用"第几个字符串"来引用(索引从 1 开始, 0 = 没有)

#define SMBIOS_PROVIDER_RSMB 0x52534D42   //'RSMB', 即 Raw SMBIOS

struct SmbiosStruct
{
	unsigned char type;
	unsigned char length;
	WORD handle;
	const unsigned char* data;      //结构体起点(含 4 字节头)
	const unsigned char* strArea;   //字符串区起点
	int strBytes;                   //字符串区字节数(不含结束的双 0)
};

//从结构体第 offset 字节处取出它引用的字符串
static string SmbiosStr(const SmbiosStruct& s,int offset)
{
	if(offset<0||offset>=(int)s.length)
	{
		return "";
	}
	unsigned char idx=s.data[offset];
	if(idx==0)
	{
		return "";
	}
	const unsigned char* p=s.strArea;
	const unsigned char* end=s.strArea+s.strBytes;
	for(int cur=1;cur<(int)idx&&p<end;cur++)
	{
		while(p<end&&*p!=0)
		{
			p++;
		}
		if(p<end)
		{
			p++;   //跳过这个字符串结尾的 0
		}
	}
	if(p>=end)
	{
		return "";
	}
	string raw;
	while(p<end&&*p!=0)
	{
		raw+=(char)(*p);
		p++;
	}
	return TrimStr(OemToUtf8(raw));   //SMBIOS 字符串常带尾部空格, 顺手去掉
}

//机箱类型码 → 文字(SMBIOS 规范 Table 15)
static string ChassisTypeText(int t)
{
	struct Item{ int code; const char* zh; const char* en; };
	static const Item tbl[]={
		{0x01,"其他","Other"},{0x02,"未知","Unknown"},{0x03,"台式机","Desktop"},
		{0x04,"薄型台式机","Low Profile Desktop"},{0x05,"一体式小机箱","Pizza Box"},
		{0x06,"迷你塔式","Mini Tower"},{0x07,"塔式","Tower"},{0x08,"便携式","Portable"},
		{0x09,"笔记本","Laptop"},{0x0A,"笔记本","Notebook"},{0x0B,"掌上设备","Hand Held"},
		{0x0C,"扩展坞","Docking Station"},{0x0D,"一体机","All in One"},
		{0x0E,"小型笔记本","Sub Notebook"},{0x0F,"紧凑型","Space-saving"},
		{0x10,"便携式机箱","Lunch Box"},{0x11,"主服务器机箱","Main Server Chassis"},
		{0x12,"扩展机箱","Expansion Chassis"},{0x13,"子机箱","Sub Chassis"},
		{0x14,"总线扩展机箱","Bus Expansion Chassis"},{0x15,"外设机箱","Peripheral Chassis"},
		{0x16,"RAID 机箱","RAID Chassis"},{0x17,"机架式","Rack Mount Chassis"},
		{0x18,"密封式 PC","Sealed-case PC"},{0x19,"多系统机箱","Multi-system Chassis"},
		{0x1A,"CompactPCI","CompactPCI"},{0x1B,"AdvancedTCA","AdvancedTCA"},
		{0x1C,"刀片","Blade"},{0x1D,"刀片机箱","Blade Enclosure"},
		{0x1E,"平板","Tablet"},{0x1F,"可翻转本","Convertible"},{0x20,"可拆卸本","Detachable"},
		{0x21,"IoT 网关","IoT Gateway"},{0x22,"嵌入式 PC","Embedded PC"},
		{0x23,"迷你 PC","Mini PC"},{0x24,"电视棒","Stick PC"},
	};
	for(size_t i=0;i<sizeof(tbl)/sizeof(tbl[0]);i++)
	{
		if(tbl[i].code==t)
		{
			return Z(tbl[i].zh,tbl[i].en);
		}
	}
	char buf[32];
	sprintf(buf,"0x%02X",t);
	return buf;
}

//内存条类型码 → 文字(SMBIOS Type 17 的 Memory Type)
static string MemTypeText(int t)
{
	switch(t)
	{
		case 0x01: return "Other";
		case 0x02: return "Unknown";
		case 0x03: return "DRAM";
		case 0x0F: return "SDRAM";
		case 0x12: return "DDR";
		case 0x13: return "DDR2";
		case 0x18: return "DDR3";
		case 0x1A: return "DDR4";
		case 0x1B: return "LPDDR";
		case 0x1C: return "LPDDR2";
		case 0x1D: return "LPDDR3";
		case 0x1E: return "LPDDR4";
		case 0x22: return "DDR5";
		case 0x23: return "LPDDR5";
	}
	char buf[32];
	sprintf(buf,"0x%02X",t);
	return buf;
}

//解析出来的全部 SMBIOS 信息。只解析一次, 之后都用缓存 —— 固件表运行时不会变。
struct SmbiosInfo
{
	bool tried=false;
	bool ok=false;
	bool denied=false;          //读失败的原因是权限不足

	string biosVendor,biosVersion,biosDate;
	string sysManufacturer,sysProduct,sysVersion,sysSerial;
	string boardManufacturer,boardProduct,boardVersion,boardSerial;
	int chassisType=-1;

	struct MemDev
	{
		string locator,manufacturer,partNumber;
		unsigned long long bytes;
		int speed;
		int type;
	};
	vector<MemDev> memDevs;
};

static SmbiosInfo& GetSmbiosInfo()
{
	static SmbiosInfo info;
	if(info.tried)
	{
		return info;
	}
	info.tried=true;

	DWORD size=GetSystemFirmwareTable(SMBIOS_PROVIDER_RSMB,0,NULL,0);
	if(size==0)
	{
		info.denied=(GetLastError()==ERROR_ACCESS_DENIED);
		return info;
	}
	vector<unsigned char> buf(size,0);
	DWORD got=GetSystemFirmwareTable(SMBIOS_PROVIDER_RSMB,0,&buf[0],size);
	if(got==0)
	{
		info.denied=(GetLastError()==ERROR_ACCESS_DENIED);
		return info;
	}
	buf.resize(got);
	if(buf.size()<12)
	{
		return info;
	}

	//RawSMBIOSData: [0]调用方式 [1]主版本 [2]次版本 [3]DMI 版本 [4..7]长度 [8..]数据
	DWORD tableLen=*(DWORD*)(&buf[4]);
	if(tableLen==0||8+tableLen>buf.size())
	{
		tableLen=(DWORD)(buf.size()-8);
	}
	const unsigned char* p=&buf[8];
	const unsigned char* end=p+tableLen;

	while(p+4<=end)
	{
		SmbiosStruct s;
		s.type=p[0];
		s.length=p[1];
		s.handle=*(WORD*)(p+2);
		s.data=p;
		if(s.type==127||s.length<4||p+s.length>end)
		{
			break;   //End-of-Table 或者表本身不完整
		}

		//字符串区紧跟在正文后面, 一直到"连续两个 0"为止
		const unsigned char* q=p+s.length;
		const unsigned char* strStart=q;
		while(q+1<end&&!(q[0]==0&&q[1]==0))
		{
			q++;
		}
		s.strArea=strStart;
		s.strBytes=(int)(q-strStart);

		switch(s.type)
		{
			case 0:   //BIOS Information
			{
				info.biosVendor =SmbiosStr(s,0x04);
				info.biosVersion=SmbiosStr(s,0x05);
				info.biosDate   =SmbiosStr(s,0x08);
				break;
			}
			case 1:   //System Information
			{
				info.sysManufacturer=SmbiosStr(s,0x04);
				info.sysProduct     =SmbiosStr(s,0x05);
				info.sysVersion     =SmbiosStr(s,0x06);
				info.sysSerial      =SmbiosStr(s,0x07);
				break;
			}
			case 2:   //Baseboard
			{
				info.boardManufacturer=SmbiosStr(s,0x04);
				info.boardProduct     =SmbiosStr(s,0x05);
				info.boardVersion     =SmbiosStr(s,0x06);
				info.boardSerial      =SmbiosStr(s,0x07);
				break;
			}
			case 3:   //System Enclosure
			{
				if(s.length>0x05)
				{
					info.chassisType=s.data[0x05]&0x7F;   //最高位是"带锁"标志, 类型在低 7 位
				}
				break;
			}
			case 17:  //Memory Device
			{
				if(s.length<=0x15)
				{
					break;
				}
				SmbiosInfo::MemDev m;
				m.locator     =SmbiosStr(s,0x10);
				m.manufacturer=SmbiosStr(s,0x17);
				m.partNumber  =SmbiosStr(s,0x1A);
				m.type=s.data[0x12];
				m.speed=(int)(*(WORD*)(s.data+0x14));
				m.bytes=0;

				WORD sz=*(WORD*)(s.data+0x0C);
				if(sz==0)
				{
					break;   //0 = 这个插槽没插内存
				}
				if(sz==0x7FFF&&s.length>=0x20)
				{
					DWORD ext=*(DWORD*)(s.data+0x1C);        //扩展容量, 单位 MB
					m.bytes=(unsigned long long)ext*1024ULL*1024ULL;
				}
				else if(sz&0x8000)
				{
					m.bytes=(unsigned long long)(sz&0x7FFF)*1024ULL;   //单位 KB
				}
				else
				{
					m.bytes=(unsigned long long)sz*1024ULL*1024ULL;    //单位 MB
				}
				if(m.bytes>0)
				{
					info.memDevs.push_back(m);
				}
				break;
			}
			default:
				break;
		}

		p=q+2;   //跳过字符串区结束的双 0
	}
	info.ok=true;
	return info;
}

//=================== 一行数据 ===================
struct InfoRow
{
	string name;    //项目名(已按语言取好)
	string value;   //值
	bool locked;    //true = 没权限读, 显示成"需要管理员权限"
};

static void AddRow(vector<InfoRow>& rows,const string& name,const string& value)
{
	InfoRow r;
	r.name=name;
	r.value=(value.empty()?"-":value);
	r.locked=false;
	rows.push_back(r);
}

static void AddLocked(vector<InfoRow>& rows,const string& name)
{
	InfoRow r;
	r.name=name;
	r.value=Z("[需要管理员权限]","[administrator required]");
	r.locked=true;
	rows.push_back(r);
}

//=================== 采集: 操作系统 ===================
static void CollectOS(vector<InfoRow>& rows)
{
	static const wchar_t* VERKEY=L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";

	//产品名称。⚠️ Win11 上这个键里仍然写着 "Windows 10", 是微软自己的历史包袱,
	//必须按 build 号自己纠正, 否则用户会以为程序认错了系统。
	string product=RegStr(HKEY_LOCAL_MACHINE,VERKEY,L"ProductName",Z("未知","Unknown"));
	//⚠️ CurrentBuild 在注册表里是 REG_SZ("26200"), 不是 REG_DWORD。
	//   用 RegDword 去读会失败并返回 0 —— 之前就是这么把版本号显示成 "10.0.0" 的。
	DWORD build=(DWORD)atoi(RegStr(HKEY_LOCAL_MACHINE,VERKEY,L"CurrentBuild","0").c_str());
	if(build==0)
	{
		//个别老系统上键名是 CurrentBuildNumber, 同样是字符串
		build=(DWORD)atoi(RegStr(HKEY_LOCAL_MACHINE,VERKEY,L"CurrentBuildNumber","0").c_str());
	}
	if(build>=22000)
	{
		size_t p=product.find("Windows 10");
		if(p!=string::npos)
		{
			product.replace(p,10,"Windows 11");
		}
	}
	AddRow(rows,Z("产品名称","Product name"),product);

	//版本号: 10.0.26200
	DWORD major=0,minor=0,ubr=0;
	RegDword(HKEY_LOCAL_MACHINE,VERKEY,L"CurrentMajorVersionNumber",major);
	RegDword(HKEY_LOCAL_MACHINE,VERKEY,L"CurrentMinorVersionNumber",minor);
	RegDword(HKEY_LOCAL_MACHINE,VERKEY,L"UBR",ubr);
	char verBuf[64];
	if(major==0)
	{
		//Win10 之前没有这两个值, 退回 CurrentVersion 字符串
		string cv=RegStr(HKEY_LOCAL_MACHINE,VERKEY,L"CurrentVersion","");
		sprintf(verBuf,"%s.%lu",cv.empty()?"?":cv.c_str(),(unsigned long)build);
	}
	else
	{
		sprintf(verBuf,"%lu.%lu.%lu",(unsigned long)major,(unsigned long)minor,(unsigned long)build);
	}
	AddRow(rows,Z("版本号","Version"),verBuf);

	char buf[128];
	sprintf(buf,"%lu.%lu",(unsigned long)build,(unsigned long)ubr);
	AddRow(rows,Z("内部版本","Build"),buf);

	string dispVer=RegStr(HKEY_LOCAL_MACHINE,VERKEY,L"DisplayVersion","");
	if(!dispVer.empty())
	{
		AddRow(rows,Z("功能更新","Display version"),dispVer);
	}

	//安装日期
	DWORD install=0;
	if(RegDword(HKEY_LOCAL_MACHINE,VERKEY,L"InstallDate",install)&&install>0)
	{
		AddRow(rows,Z("安装日期","Install date"),FormatUnixTime(install));
	}
	else
	{
		AddRow(rows,Z("安装日期","Install date"),"-");
	}

	//系统架构
	SYSTEM_INFO si;
	GetNativeSystemInfo(&si);
	const char* arch="Unknown";
	switch(si.wProcessorArchitecture)
	{
		case PROCESSOR_ARCHITECTURE_AMD64: arch="x64 (AMD64)"; break;
		case PROCESSOR_ARCHITECTURE_INTEL: arch="x86 (32-bit)"; break;
		case PROCESSOR_ARCHITECTURE_ARM64: arch="ARM64"; break;
		case PROCESSOR_ARCHITECTURE_ARM:   arch="ARM"; break;
	}
	AddRow(rows,Z("系统架构","Architecture"),arch);

	//开机时间 = 现在 - 已运行时长
	unsigned long long uptimeMs=GetTickCount64();
	FILETIME nowFt;
	GetSystemTimeAsFileTime(&nowFt);
	ULARGE_INTEGER nowU;
	nowU.LowPart=nowFt.dwLowDateTime;
	nowU.HighPart=nowFt.dwHighDateTime;
	unsigned long long bootTick=nowU.QuadPart-uptimeMs*10000ULL;   //毫秒 → 100ns
	FILETIME bootFt;
	bootFt.dwLowDateTime=(DWORD)(bootTick&0xFFFFFFFFULL);
	bootFt.dwHighDateTime=(DWORD)(bootTick>>32);
	SYSTEMTIME bootUtc,bootLocal;
	if(FileTimeToSystemTime(&bootFt,&bootUtc)&&SystemTimeToTzSpecificLocalTime(NULL,&bootUtc,&bootLocal))
	{
		AddRow(rows,Z("开机时间","Boot time"),FormatSysTime(bootLocal));
	}
	else
	{
		AddRow(rows,Z("开机时间","Boot time"),"-");
	}
	AddRow(rows,Z("已运行","Uptime"),FormatDuration(uptimeMs/1000ULL));

	wchar_t wbuf[MAX_PATH*2];
	if(GetWindowsDirectoryW(wbuf,MAX_PATH*2)>0)
	{
		AddRow(rows,Z("系统目录","Windows folder"),WideToUtf8(wbuf));
	}

	//计算机名 / 用户名都用 W 版取。
	//用 A 版的话返回的是系统代码页(GBK)编码, 而控制台按 UTF-8 显示, 中文名会变成乱码。
	wchar_t cnameBuf[MAX_COMPUTERNAME_LENGTH+2]={0};
	DWORD cnameLen=MAX_COMPUTERNAME_LENGTH+1;
	if(GetComputerNameW(cnameBuf,&cnameLen))
	{
		AddRow(rows,Z("计算机名","Computer name"),WideToUtf8(cnameBuf));
	}

	wchar_t unameBuf[256]={0};
	DWORD unameLen=256;
	if(GetUserNameW(unameBuf,&unameLen))
	{
		AddRow(rows,Z("当前用户","Current user"),WideToUtf8(unameBuf));
	}

	//用户 SID。取不到就不显示这一行, 比显示一个问号好
	{
		HANDLE token=NULL;
		if(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))
		{
			DWORD need=0;
			GetTokenInformation(token,TokenUser,NULL,0,&need);
			if(need>0)
			{
				vector<unsigned char> tbuf(need,0);
				if(GetTokenInformation(token,TokenUser,&tbuf[0],need,&need))
				{
					TOKEN_USER* tu=(TOKEN_USER*)&tbuf[0];
					LPWSTR sidStr=NULL;
					if(ConvertSidToStringSidW(tu->User.Sid,&sidStr))
					{
						AddRow(rows,Z("用户 SID","User SID"),WideToUtf8(sidStr));
						LocalFree(sidStr);
					}
				}
			}
			CloseHandle(token);
		}
	}

	AddRow(rows,Z("当前权限","Privilege"),
	       IsRunAsAdmin()?Z("管理员","Administrator"):Z("普通用户","Standard user"));

	//域 / 工作组 (拿不到域名就退回机器名所在的 NetBIOS 域)
	{
		wchar_t domBuf[256]={0};
		DWORD domLen=256;
		if(!GetComputerNameExW(ComputerNameDnsDomain,domBuf,&domLen)||domBuf[0]==0)
		{
			domLen=256;
			ZeroMemory(domBuf,sizeof(domBuf));
			GetComputerNameExW(ComputerNameNetBIOS,domBuf,&domLen);
		}
		if(domBuf[0]!=0)
		{
			AddRow(rows,Z("域 / 工作组","Domain / Workgroup"),WideToUtf8(domBuf));
		}
	}

	//系统语言
	{
		wchar_t langBuf[128]={0};
		if(GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT,LOCALE_SLANGUAGE,langBuf,128)>0)
		{
			AddRow(rows,Z("系统语言","System language"),WideToUtf8(langBuf));
		}
	}

	//时区
	{
		TIME_ZONE_INFORMATION tzi;
		ZeroMemory(&tzi,sizeof(tzi));
		if(GetTimeZoneInformation(&tzi)!=TIME_ZONE_ID_INVALID)
		{
			string tz=WideToUtf8(tzi.StandardName);
			int biasMinutes=-(int)(tzi.Bias+tzi.StandardBias);
			char tzbuf[64];
			sprintf(tzbuf," (UTC%+d:%02d)",biasMinutes/60,abs(biasMinutes%60));
			AddRow(rows,Z("时区","Time zone"),tz+tzbuf);
		}
	}

	//代码页
	sprintf(buf,"%u",(unsigned)GetACP());
	AddRow(rows,Z("ANSI 代码页","ANSI code page"),buf);
	sprintf(buf,"%u",(unsigned)GetOEMCP());
	AddRow(rows,Z("OEM 代码页","OEM code page"),buf);

	//固件类型(UEFI / 传统 BIOS)。GetFirmwareType 是 Win8 才有的, 动态取一下,
	//免得在更老的系统上直接加载失败。
	{
		typedef BOOL (WINAPI *PFN_GFT)(int*);
		HMODULE hk=GetModuleHandleA("kernel32.dll");
		PFN_GFT pfn=NULL;
		if(hk!=NULL)
		{
			pfn=(PFN_GFT)GetProcAddress(hk,"GetFirmwareType");
		}
		int ft=0;
		if(pfn!=NULL&&pfn(&ft))
		{
			const char* t=Z("未知","Unknown");
			if(ft==1)      t=Z("传统 BIOS","Legacy BIOS");
			else if(ft==2) t=Z("UEFI","UEFI");
			AddRow(rows,Z("固件类型","Firmware type"),t);
		}
	}
}

//=================== 采集: 处理器 ===================
//CPU 当前负载。要算负载就得采两次样再比, 所以这里会阻塞约 0.3 秒。
//只采一次, 不给界面每一帧都采 —— 那样界面会一顿一顿的。
static double GetCpuUsage()
{
	FILETIME idle1,kernel1,user1,idle2,kernel2,user2;
	if(!GetSystemTimes(&idle1,&kernel1,&user1))
	{
		return -1.0;
	}
	Sleep(300);
	if(!GetSystemTimes(&idle2,&kernel2,&user2))
	{
		return -1.0;
	}

	auto toUll=[](const FILETIME& ft)->unsigned long long
	{
		ULARGE_INTEGER u;
		u.LowPart=ft.dwLowDateTime;
		u.HighPart=ft.dwHighDateTime;
		return u.QuadPart;
	};

	unsigned long long idleDelta  =toUll(idle2)-toUll(idle1);
	unsigned long long kernelDelta=toUll(kernel2)-toUll(kernel1);
	unsigned long long userDelta  =toUll(user2)-toUll(user1);
	//注意: GetSystemTimes 给出的 kernel 时间里已经包含 idle, 所以总量 = kernel + user
	unsigned long long total=kernelDelta+userDelta;
	if(total==0)
	{
		return 0.0;
	}
	double usage=(double)(total-idleDelta)*100.0/(double)total;
	if(usage<0.0) usage=0.0;
	if(usage>100.0) usage=100.0;
	return usage;
}

static void CollectCPU(vector<InfoRow>& rows)
{
	static const wchar_t* CPUKEY=L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";

	AddRow(rows,Z("型号","Model"),
	       RegStr(HKEY_LOCAL_MACHINE,CPUKEY,L"ProcessorNameString",Z("未知","Unknown")));

	string vendor=RegStr(HKEY_LOCAL_MACHINE,CPUKEY,L"VendorIdentifier","");
	if(!vendor.empty())
	{
		AddRow(rows,Z("厂商","Vendor"),vendor);
	}

	string ident=RegStr(HKEY_LOCAL_MACHINE,CPUKEY,L"Identifier","");
	if(!ident.empty())
	{
		AddRow(rows,Z("标识符","Identifier"),ident);
	}

	//核心数 / 缓存: 用 GetLogicalProcessorInformation 一次拿全
	int cores=0;
	int packages=0;
	unsigned long long l2=0,l3=0;
	{
		DWORD len=0;
		GetLogicalProcessorInformation(NULL,&len);
		if(len>0)
		{
			vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> buf(len/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION)+1);
			if(GetLogicalProcessorInformation(&buf[0],&len))
			{
				int n=(int)(len/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
				for(int i=0;i<n;i++)
				{
					const SYSTEM_LOGICAL_PROCESSOR_INFORMATION& e=buf[i];
					if(e.Relationship==RelationProcessorCore)
					{
						cores++;
					}
					else if(e.Relationship==RelationProcessorPackage)
					{
						packages++;
					}
					else if(e.Relationship==RelationCache)
					{
						if(e.Cache.Level==2)
						{
							l2+=e.Cache.Size;
						}
						else if(e.Cache.Level==3)
						{
							l3+=e.Cache.Size;
						}
					}
				}
			}
		}
	}

	SYSTEM_INFO si;
	GetNativeSystemInfo(&si);
	char buf[128];
	if(cores>0)
	{
		sprintf(buf,"%d",cores);
		AddRow(rows,Z("物理核心","Physical cores"),buf);
	}
	sprintf(buf,"%u",(unsigned)si.dwNumberOfProcessors);
	AddRow(rows,Z("逻辑处理器","Logical processors"),buf);
	if(packages>0)
	{
		sprintf(buf,"%d",packages);
		AddRow(rows,Z("处理器插槽","Processor sockets"),buf);
	}

	DWORD mhz=0;
	if(RegDword(HKEY_LOCAL_MACHINE,CPUKEY,L"~MHz",mhz)&&mhz>0)
	{
		sprintf(buf,"%lu MHz (%.2f GHz)",(unsigned long)mhz,(double)mhz/1000.0);
		AddRow(rows,Z("基准频率","Base clock"),buf);
	}

	if(l2>0)
	{
		AddRow(rows,Z("二级缓存合计","L2 cache total"),FormatBytes(l2));
	}
	if(l3>0)
	{
		AddRow(rows,Z("三级缓存合计","L3 cache total"),FormatBytes(l3));
	}

	double usage=GetCpuUsage();
	AddRow(rows,Z("当前负载","Current load"),(usage<0.0)?string("-"):FormatPercent(usage));
}

//=================== 采集: 内存 ===================
static void CollectMem(vector<InfoRow>& rows,bool admin)
{
	MEMORYSTATUSEX ms;
	ZeroMemory(&ms,sizeof(ms));
	ms.dwLength=sizeof(ms);
	if(!GlobalMemoryStatusEx(&ms))
	{
		AddRow(rows,Z("内存状态","Memory status"),Z("读取失败","failed"));
		return;
	}

	AddRow(rows,Z("总物理内存","Total physical"),FormatBytes(ms.ullTotalPhys));
	AddRow(rows,Z("可用物理内存","Available physical"),FormatBytes(ms.ullAvailPhys));
	AddRow(rows,Z("已用物理内存","Used physical"),FormatBytes(ms.ullTotalPhys-ms.ullAvailPhys));
	AddRow(rows,Z("内存使用率","Usage"),FormatPercent((double)ms.dwMemoryLoad));

	//"提交"= 物理内存 + 页面文件的总承诺量, 比"已用物理"更能反映真实压力
	AddRow(rows,Z("已提交","Committed"),FormatBytes(ms.ullTotalPageFile-ms.ullAvailPageFile));
	AddRow(rows,Z("提交上限","Commit limit"),FormatBytes(ms.ullTotalPageFile));

	//虚拟内存(当前进程可见的地址空间, 不等于页面文件)
	AddRow(rows,Z("虚拟内存可用","Virtual memory available"),FormatBytes(ms.ullAvailVirtual));
	AddRow(rows,Z("虚拟内存总量","Virtual memory total"),FormatBytes(ms.ullTotalVirtual));

	//系统缓存 / 内核池
	PERFORMANCE_INFORMATION pi;
	ZeroMemory(&pi,sizeof(pi));
	pi.cb=sizeof(pi);
	if(GetPerformanceInfo(&pi,sizeof(pi)))
	{
		unsigned long long page=pi.PageSize;
		if(page>0)
		{
			AddRow(rows,Z("系统缓存","System cache"),FormatBytes((unsigned long long)pi.SystemCache*page));
			AddRow(rows,Z("内核分页池","Kernel paged pool"),FormatBytes((unsigned long long)pi.KernelPaged*page));
			AddRow(rows,Z("内核非分页池","Kernel nonpaged pool"),FormatBytes((unsigned long long)pi.KernelNonpaged*page));
		}
	}

	//内存条: 只能从 SMBIOS 拿, 需要管理员权限
	SmbiosInfo& sm=GetSmbiosInfo();
	if(!admin||!sm.ok)
	{
		AddLocked(rows,Z("内存条数量","Memory modules"));
		AddLocked(rows,Z("内存条规格","Module details"));
		return;
	}

	char buf[64];
	sprintf(buf,"%d",(int)sm.memDevs.size());
	AddRow(rows,Z("内存条数量","Memory modules"),buf);

	for(size_t i=0;i<sm.memDevs.size();i++)
	{
		const SmbiosInfo::MemDev& m=sm.memDevs[i];
		string detail;
		if(!m.locator.empty())
		{
			detail+=m.locator;
			detail+="  ";
		}
		detail+=FormatBytes(m.bytes);
		if(m.speed>0)
		{
			char sp[48];
			sprintf(sp,"  %d MHz",m.speed);
			detail+=sp;
		}
		detail+="  ";
		detail+=MemTypeText(m.type);
		if(!m.manufacturer.empty())
		{
			detail+="  ";
			detail+=m.manufacturer;
		}
		if(!m.partNumber.empty())
		{
			detail+="  ";
			detail+=m.partNumber;
		}
		char label[64];
		sprintf(label,"%s %d",Z("内存条","Module"),(int)(i+1));
		AddRow(rows,label,detail);
	}
}

//=================== 采集: 存储 ===================
static void CollectDisk(vector<InfoRow>& rows,bool admin)
{
	//------ 逻辑盘 ------
	//先把盘符行收集起来, 循环结束后统一插入 —— 这样"逻辑磁盘数量"能排在盘符前面,
	//比"C: D: 数量"这种顺序读着顺。
	DWORD mask=GetLogicalDrives();
	vector<InfoRow> driveRows;
	char label[32];

	for(char c='A';c<='Z';c++)
	{
		if((mask&(1UL<<(c-'A')))==0)
		{
			continue;
		}
		char root[8];
		sprintf(root,"%c:\\",c);
		UINT type=GetDriveTypeA(root);
		if(type!=DRIVE_FIXED&&type!=DRIVE_REMOVABLE)
		{
			continue;   //光驱、网络盘、虚拟盘不列, 免得一屏全是没用的
		}

		//卷标和文件系统名用 W 版取: 中文卷标用 A 版会变成乱码
		wchar_t volName[MAX_PATH+1]={0};
		wchar_t fsName[MAX_PATH+1]={0};
		wchar_t rootW[8];
		swprintf(rootW,8,L"%c:\\",c);   //拼成 "C:\" 这种宽字符形式
		DWORD serial=0,maxComp=0,fsFlags=0;
		GetVolumeInformationW(rootW,volName,MAX_PATH,&serial,&maxComp,&fsFlags,fsName,MAX_PATH);

		unsigned long long freeBytes=0,totalBytes=0,totalFree=0;
		GetDiskFreeSpaceExA(root,(PULARGE_INTEGER)&freeBytes,
		                    (PULARGE_INTEGER)&totalBytes,(PULARGE_INTEGER)&totalFree);

		string value;
		if(volName[0]!=0)
		{
			value+=WideToUtf8(volName);
			value+="  ";
		}
		value+=(fsName[0]!=0?WideToUtf8(fsName):string(Z("未知文件系统","unknown fs")));
		value+="  ";
		value+=FormatBytes(totalBytes);
		value+="  ";
		value+=Z("可用 ","free ");
		value+=FormatBytes(freeBytes);
		if(totalBytes>0)
		{
			char pct[32];
			sprintf(pct," (%.1f%%)",(double)freeBytes*100.0/(double)totalBytes);
			value+=pct;
		}
		if(type==DRIVE_REMOVABLE)
		{
			value+="  ";
			value+=Z("[可移动]","[removable]");
		}

		sprintf(label,"%c:",c);
		InfoRow r;
		r.name=label;
		r.value=value;
		r.locked=false;
		driveRows.push_back(r);
	}

	if(driveRows.empty())
	{
		AddRow(rows,Z("逻辑磁盘","Logical drives"),Z("没有找到","none found"));
	}
	else
	{
		char buf[32];
		sprintf(buf,"%d",(int)driveRows.size());
		AddRow(rows,Z("逻辑磁盘数量","Logical drive count"),buf);
		for(size_t i=0;i<driveRows.size();i++)
		{
			rows.push_back(driveRows[i]);
		}
	}

	//------ 物理磁盘 ------
	//⚠️ 打开 \\.\PhysicalDriveN 需要管理员权限, 普通用户会拿到 ERROR_ACCESS_DENIED
	if(!admin)
	{
		AddLocked(rows,Z("物理磁盘","Physical disks"));
		return;
	}

	int physCount=0;
	for(int i=0;i<16;i++)
	{
		char path[64];
		sprintf(path,"\\\\.\\PhysicalDrive%d",i);
		HANDLE h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
		                     OPEN_EXISTING,0,NULL);
		if(h==INVALID_HANDLE_VALUE)
		{
			continue;   //这块盘不存在(或没权限), 跳过
		}

		string value;
		DWORD returned=0;

		//型号: IOCTL_STORAGE_QUERY_PROPERTY + StorageDeviceProperty
		STORAGE_PROPERTY_QUERY query;
		ZeroMemory(&query,sizeof(query));
		query.PropertyId=StorageDeviceProperty;
		query.QueryType=PropertyStandardQuery;

		BYTE outBuf[1024];
		ZeroMemory(outBuf,sizeof(outBuf));
		if(DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),
		                   outBuf,sizeof(outBuf),&returned,NULL))
		{
			STORAGE_DEVICE_DESCRIPTOR* desc=(STORAGE_DEVICE_DESCRIPTOR*)outBuf;
			if(desc->ProductIdOffset!=0)
			{
				string pid=AnsiToUtf8((char*)outBuf+desc->ProductIdOffset);
				while(!pid.empty()&&(pid[pid.size()-1]==' '||pid[pid.size()-1]=='\0'))
				{
					pid.erase(pid.size()-1);
				}
				value+=pid;
			}
			if(desc->VendorIdOffset!=0)
			{
				string vid=AnsiToUtf8((char*)outBuf+desc->VendorIdOffset);
				while(!vid.empty()&&(vid[vid.size()-1]==' '||vid[vid.size()-1]=='\0'))
				{
					vid.erase(vid.size()-1);
				}
				if(!vid.empty())
				{
					if(!value.empty())
					{
						value+=" / ";
					}
					value+=vid;
				}
			}
		}
		if(value.empty())
		{
			value=Z("未知型号","unknown model");
		}

		//容量
		GET_LENGTH_INFORMATION lenInfo;
		ZeroMemory(&lenInfo,sizeof(lenInfo));
		if(DeviceIoControl(h,IOCTL_DISK_GET_LENGTH_INFO,NULL,0,
		                   &lenInfo,sizeof(lenInfo),&returned,NULL))
		{
			value+="  ";
			value+=FormatBytes((unsigned long long)lenInfo.Length.QuadPart);
		}

		//介质类型: StorageDeviceSeekPenaltyProperty, 没有寻道代价 = 固态
		{
			DEVICE_SEEK_PENALTY_DESCRIPTOR spd;
			ZeroMemory(&spd,sizeof(spd));
			STORAGE_PROPERTY_QUERY q2;
			ZeroMemory(&q2,sizeof(q2));
			q2.PropertyId=StorageDeviceSeekPenaltyProperty;
			q2.QueryType=PropertyStandardQuery;
			if(DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q2,sizeof(q2),
			                   &spd,sizeof(spd),&returned,NULL))
			{
				value+="  ";
				value+=(spd.IncursSeekPenalty?Z("机械硬盘","HDD"):Z("固态硬盘","SSD"));
			}
		}

		//扇区大小: 装系统/分区的时候有用
		DISK_GEOMETRY_EX geo;
		ZeroMemory(&geo,sizeof(geo));
		if(DeviceIoControl(h,IOCTL_DISK_GET_DRIVE_GEOMETRY_EX,NULL,0,
		                   &geo,sizeof(geo),&returned,NULL))
		{
			char sec[64];
			sprintf(sec,"  %lu B/sector",(unsigned long)geo.Geometry.BytesPerSector);
			value+=sec;
		}

		CloseHandle(h);

		char label2[64];
		sprintf(label2,"%s %d",Z("物理磁盘","Disk"),i);
		AddRow(rows,label2,value);
		physCount++;
	}

	if(physCount==0)
	{
		AddRow(rows,Z("物理磁盘","Physical disks"),Z("没有读取到","none"));
	}
}

//=================== 采集: 显示 ===================
static void CollectDisplay(vector<InfoRow>& rows)
{
	//显卡: EnumDisplayDevices 第 0 层给的是适配器名称
	int gpuCount=0;
	char label[64];
	for(DWORD i=0;i<8;i++)
	{
		DISPLAY_DEVICEA dd;
		ZeroMemory(&dd,sizeof(dd));
		dd.cb=sizeof(dd);
		if(!EnumDisplayDevicesA(NULL,i,&dd,0))
		{
			break;
		}
		//ATTACHED_TO_DESKTOP 说明这块卡真的在输出
		if((dd.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)==0)
		{
			continue;
		}
		gpuCount++;
		sprintf(label,"GPU %d",gpuCount);
		AddRow(rows,label,AnsiToUtf8(dd.DeviceString));
	}

	if(gpuCount==0)
	{
		AddRow(rows,Z("显卡","GPU"),Z("没有读取到","none"));
	}

	//显存: 注册表里每块显卡一个 0000/0001 子键, 显存大小在 HardwareInformation.qwMemorySize
	{
		static const wchar_t* CLASSKEY=L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
		unsigned long long vram=0;
		for(int i=0;i<8;i++)
		{
			wchar_t sub[256];
			swprintf(sub,256,L"%s\\%04d",CLASSKEY,i);
			unsigned long long v=0;
			if(RegQword(HKEY_LOCAL_MACHINE,sub,L"HardwareInformation.qwMemorySize",v)&&v>0)
			{
				if(v>vram)
				{
					vram=v;   //多卡时取最大的一块, 只占一行
				}
			}
		}
		if(vram>0)
		{
			AddRow(rows,Z("显存(最大一块)","VRAM (largest)"),FormatBytes(vram));
		}
	}

	//驱动版本。DISPLAY_DEVICE 结构里没有版本字段(别记错), 得从显卡类键的 DriverVersion 读。
	{
		static const wchar_t* CLASSKEY=L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
		for(int i=0;i<8;i++)
		{
			wchar_t sub[256];
			swprintf(sub,256,L"%s\\%04d",CLASSKEY,i);
			string dv=RegStr(HKEY_LOCAL_MACHINE,sub,L"DriverVersion","");
			if(!dv.empty())
			{
				AddRow(rows,Z("驱动版本","Driver version"),dv);
				break;   //取第一块有版本号的卡就够, 多卡时版本通常一致
			}
		}
	}

	//当前显示模式
	{
		DEVMODEA dm;
		ZeroMemory(&dm,sizeof(dm));
		dm.dmSize=sizeof(dm);
		if(EnumDisplaySettingsA(NULL,ENUM_CURRENT_SETTINGS,&dm))
		{
			char buf[64];
			sprintf(buf,"%lu x %lu",(unsigned long)dm.dmPelsWidth,(unsigned long)dm.dmPelsHeight);
			AddRow(rows,Z("屏幕分辨率","Resolution"),buf);

			sprintf(buf,"%lu Hz",(unsigned long)dm.dmDisplayFrequency);
			AddRow(rows,Z("刷新率","Refresh rate"),buf);

			sprintf(buf,"%lu bit",(unsigned long)dm.dmBitsPerPel);
			AddRow(rows,Z("颜色深度","Color depth"),buf);
		}
	}

	//DPI 缩放。GetDpiForSystem 是 Win10 1607 才有的, 动态取一下
	{
		typedef UINT (WINAPI *PFN_GDPI)(void);
		HMODULE hu=LoadLibraryA("user32.dll");
		if(hu!=NULL)
		{
			PFN_GDPI pfn=(PFN_GDPI)GetProcAddress(hu,"GetDpiForSystem");
			if(pfn!=NULL)
			{
				UINT dpi=pfn();
				if(dpi>0)
				{
					char buf[64];
					sprintf(buf,"%u DPI (%u%%)",(unsigned)dpi,(unsigned)(dpi*100/96));
					AddRow(rows,Z("DPI 缩放","DPI scaling"),buf);
				}
			}
			FreeLibrary(hu);
		}
	}

	//屏幕物理尺寸(毫米)。由 GDI 按 EDID 推算, 虚拟显示器可能给不出来
	{
		HDC dc=GetDC(NULL);
		if(dc!=NULL)
		{
			int mmW=GetDeviceCaps(dc,HORZSIZE);
			int mmH=GetDeviceCaps(dc,VERTSIZE);
			ReleaseDC(NULL,dc);
			if(mmW>0&&mmH>0)
			{
				char buf[64];
				sprintf(buf,"%d x %d mm",mmW,mmH);
				AddRow(rows,Z("屏幕尺寸(物理)","Screen size (physical)"),buf);
			}
		}
	}

	//显示器数量
	{
		int monCount=0;
		for(DWORD i=0;i<8;i++)
		{
			DISPLAY_DEVICEA dd;
			ZeroMemory(&dd,sizeof(dd));
			dd.cb=sizeof(dd);
			if(!EnumDisplayDevicesA(NULL,i,&dd,EDD_GET_DEVICE_INTERFACE_NAME))
			{
				break;
			}
			if(dd.StateFlags&DISPLAY_DEVICE_ACTIVE)
			{
				monCount++;
			}
		}
		char buf[32];
		sprintf(buf,"%d",monCount);
		AddRow(rows,Z("显示器数量","Monitor count"),buf);
	}
}

//=================== 采集: 网络 ===================
//把 sockaddr 转成可读的 IP 字符串。
//不用 getnameinfo: 那个要做反向解析, 断网时会卡住好几秒; inet_ntop 是纯格式转换, 瞬时完成。
static string SockAddrToText(const SOCKET_ADDRESS& sa)
{
	if(sa.lpSockaddr==NULL)
	{
		return "";
	}
	char buf[128]={0};
	if(sa.lpSockaddr->sa_family==AF_INET)
	{
		sockaddr_in* a=(sockaddr_in*)sa.lpSockaddr;
		inet_ntop(AF_INET,&a->sin_addr,buf,sizeof(buf));
	}
	else if(sa.lpSockaddr->sa_family==AF_INET6)
	{
		sockaddr_in6* a=(sockaddr_in6*)sa.lpSockaddr;
		inet_ntop(AF_INET6,&a->sin6_addr,buf,sizeof(buf));
	}
	return buf;
}

static void CollectNet(vector<InfoRow>& rows)
{
	//主机名(W 版, 理由同操作系统里的计算机名)
	{
		wchar_t buf[256]={0};
		DWORD len=256;
		if(GetComputerNameW(buf,&len))
		{
			AddRow(rows,Z("主机名","Host name"),WideToUtf8(buf));
		}
	}

	//联网状态: 只说明"有没有可用的连接", 不代表一定能上网
	{
		DWORD flags=0;
		bool online=InternetGetConnectedState(&flags,0)!=FALSE;
		AddRow(rows,Z("联网状态","Connectivity"),
		       online?Z("已连接","connected"):Z("未连接","not connected"));
	}

	//枚举所有网卡。GetAdaptersAddresses 一次给全 IPv4 + IPv6, 比老的 GetAdaptersInfo 强。
	//⚠️ GAA_FLAG_INCLUDE_GATEWAYS 不能省: 从 Windows 10 2004 开始, 不带这个标志时
	//   FirstGatewayAddress 一律返回 NULL —— 表现就是"网关永远是空的",
	//   而且不会报错, 很容易被误判成"这台机器没配网关"。
	ULONG size=32*1024;
	vector<unsigned char> buf(size);
	ULONG flags=GAA_FLAG_INCLUDE_PREFIX|GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST
	           |GAA_FLAG_INCLUDE_GATEWAYS;
	ULONG rc=GetAdaptersAddresses(AF_UNSPEC,flags,NULL,
	                              (PIP_ADAPTER_ADDRESSES)&buf[0],&size);
	if(rc==ERROR_BUFFER_OVERFLOW)
	{
		buf.resize(size);
		rc=GetAdaptersAddresses(AF_UNSPEC,flags,NULL,
		                        (PIP_ADAPTER_ADDRESSES)&buf[0],&size);
	}
	if(rc!=NO_ERROR)
	{
		AddRow(rows,Z("网卡","Adapters"),Z("读取失败","failed to read"));
		return;
	}

	int adapterNo=0;
	char label[64];

	for(PIP_ADAPTER_ADDRESSES p=(PIP_ADAPTER_ADDRESSES)&buf[0];p!=NULL;p=p->Next)
	{
		//跳过回环, 那个对所有机器都一样, 没有信息量
		if(p->IfType==IF_TYPE_SOFTWARE_LOOPBACK)
		{
			continue;
		}
		adapterNo++;

		sprintf(label,"%s %d",Z("网卡","Adapter"),adapterNo);
		string name=WideToUtf8(p->FriendlyName);
		if(name.empty())
		{
			name=AnsiToUtf8(p->AdapterName);
		}
		AddRow(rows,label,name);

		//描述(芯片型号)
		if(p->Description!=NULL)
		{
			string desc=WideToUtf8(p->Description);
			if(!desc.empty()&&desc!=name)
			{
				sprintf(label,"%s %d %s",Z("网卡","Adapter"),adapterNo,Z("描述","desc"));
				AddRow(rows,label,desc);
			}
		}

		//MAC
		if(p->PhysicalAddressLength>0)
		{
			char mac[64]={0};
			int pos=0;
			for(UINT i=0;i<p->PhysicalAddressLength&&pos<60;i++)
			{
				pos+=sprintf(mac+pos,"%02X%s",p->PhysicalAddress[i],
				             (i+1<p->PhysicalAddressLength)?"-":"");
			}
			sprintf(label,"%s %d MAC",Z("网卡","Adapter"),adapterNo);
			AddRow(rows,label,mac);
		}

		//IP 地址: 一块网卡可能同时有 IPv4 和 IPv6, 各拼一段
		{
			string v4,v6;
			for(PIP_ADAPTER_UNICAST_ADDRESS ua=p->FirstUnicastAddress;ua!=NULL;ua=ua->Next)
			{
				string ip=SockAddrToText(ua->Address);
				if(ip.empty())
				{
					continue;
				}
				if(ua->Address.lpSockaddr->sa_family==AF_INET)
				{
					if(!v4.empty()) v4+="  ";
					v4+=ip;
				}
				else if(ua->Address.lpSockaddr->sa_family==AF_INET6)
				{
					if(!v6.empty()) v6+="  ";
					v6+=ip;
				}
			}
			if(!v4.empty())
			{
				sprintf(label,"%s %d IPv4",Z("网卡","Adapter"),adapterNo);
				AddRow(rows,label,v4);
			}
			if(!v6.empty())
			{
				sprintf(label,"%s %d IPv6",Z("网卡","Adapter"),adapterNo);
				AddRow(rows,label,v6);
			}
		}

		//默认网关
		{
			string gw;
			for(PIP_ADAPTER_GATEWAY_ADDRESS ga=p->FirstGatewayAddress;ga!=NULL;ga=ga->Next)
			{
				string ip=SockAddrToText(ga->Address);
				if(ip.empty())
				{
					continue;
				}
				if(!gw.empty()) gw+="  ";
				gw+=ip;
			}
			sprintf(label,"%s %d %s",Z("网卡","Adapter"),adapterNo,Z("网关","gateway"));
			AddRow(rows,label,gw);
		}

		//DNS
		{
			string dns;
			for(PIP_ADAPTER_DNS_SERVER_ADDRESS da=p->FirstDnsServerAddress;da!=NULL;da=da->Next)
			{
				string ip=SockAddrToText(da->Address);
				if(ip.empty())
				{
					continue;
				}
				//跳过 fec0:0:0:ffff::1/2/3 —— 这几个是 Windows 给 DNS 接口占位用的
				//"站点本地"地址(早已废弃), 既连不通也没意义, 显示出来只会让人以为配错了 DNS
				if(ip.find("fec0:0:0:ffff:")==0)
				{
					continue;
				}
				if(!dns.empty()) dns+="  ";
				dns+=ip;
			}
			sprintf(label,"%s %d DNS",Z("网卡","Adapter"),adapterNo);
			AddRow(rows,label,dns);
		}

		//链路速度 + 状态。
		//⚠️ 虚拟网卡(VMware / Hyper-V / Wi-Fi Direct)常把 TransmitLinkSpeed 填成 (ULONG64)-1
		//   表示"未知", 直接换算会得到一个 18446744073710 Mbps 这种天文数字。
		//   这里按上限过滤: 真实链路不会超过 100 Gbps。
		if(p->TransmitLinkSpeed>0&&p->TransmitLinkSpeed<100000000000ULL)
		{
			char sp[64];
			double mbps=(double)p->TransmitLinkSpeed/1000000.0;
			if(mbps>=1000.0)
			{
				sprintf(sp,"%.1f Gbps",mbps/1000.0);
			}
			else
			{
				sprintf(sp,"%.0f Mbps",mbps);
			}
			sprintf(label,"%s %d %s",Z("网卡","Adapter"),adapterNo,Z("速率","speed"));
			AddRow(rows,label,sp);
		}
		sprintf(label,"%s %d %s",Z("网卡","Adapter"),adapterNo,Z("状态","status"));
		AddRow(rows,label,(p->OperStatus==IfOperStatusUp)?Z("已连接","up"):Z("未连接","down"));
	}

	if(adapterNo==0)
	{
		AddRow(rows,Z("网卡","Adapters"),Z("没有找到","none found"));
	}
	else
	{
		char buf2[32];
		sprintf(buf2,"%d",adapterNo);
		AddRow(rows,Z("网卡数量","Adapter count"),buf2);
	}
}

//=================== 采集: 主板与 BIOS ===================
static void CollectBoard(vector<InfoRow>& rows,bool admin)
{
	SmbiosInfo& sm=GetSmbiosInfo();

	if(!admin)
	{
		AddLocked(rows,Z("系统厂商","System vendor"));
		AddLocked(rows,Z("系统型号","System model"));
		AddLocked(rows,Z("系统序列号","System serial"));
		AddLocked(rows,Z("主板厂商","Board vendor"));
		AddLocked(rows,Z("主板型号","Board model"));
		AddLocked(rows,Z("主板版本","Board version"));
		AddLocked(rows,Z("主板序列号","Board serial"));
		AddLocked(rows,Z("BIOS 厂商","BIOS vendor"));
		AddLocked(rows,Z("BIOS 版本","BIOS version"));
		AddLocked(rows,Z("BIOS 日期","BIOS date"));
		AddLocked(rows,Z("机箱类型","Chassis type"));
		return;
	}

	if(!sm.ok)
	{
		AddRow(rows,Z("固件表","Firmware table"),
		       sm.denied?Z("读取被拒绝(需要管理员)","access denied (administrator required)")
		                :Z("读取失败","failed to read"));
		return;
	}

	AddRow(rows,Z("系统厂商","System vendor"),sm.sysManufacturer);
	AddRow(rows,Z("系统型号","System model"),sm.sysProduct);
	if(!sm.sysVersion.empty())
	{
		AddRow(rows,Z("系统版本","System version"),sm.sysVersion);
	}
	AddRow(rows,Z("系统序列号","System serial"),sm.sysSerial);

	AddRow(rows,Z("主板厂商","Board vendor"),sm.boardManufacturer);
	AddRow(rows,Z("主板型号","Board model"),sm.boardProduct);
	if(!sm.boardVersion.empty())
	{
		AddRow(rows,Z("主板版本","Board version"),sm.boardVersion);
	}
	AddRow(rows,Z("主板序列号","Board serial"),sm.boardSerial);

	AddRow(rows,Z("BIOS 厂商","BIOS vendor"),sm.biosVendor);
	AddRow(rows,Z("BIOS 版本","BIOS version"),sm.biosVersion);
	AddRow(rows,Z("BIOS 日期","BIOS date"),sm.biosDate);

	if(sm.chassisType>=0)
	{
		AddRow(rows,Z("机箱类型","Chassis type"),ChassisTypeText(sm.chassisType));
	}
}

//=================== 采集: 运行时环境 ===================
static void CollectEnv(vector<InfoRow>& rows)
{
	int winW=0,winH=0;
	GetWinSize(winW,winH);
	char buf[128];
	sprintf(buf,"%d x %d",winW,winH);
	AddRow(rows,Z("窗口尺寸","Window size"),buf);

	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		sprintf(buf,"%d x %d",(int)csbi.dwSize.X,(int)csbi.dwSize.Y);
		AddRow(rows,Z("缓冲区尺寸","Buffer size"),buf);
	}

	//系统级计数
	PERFORMANCE_INFORMATION pi;
	ZeroMemory(&pi,sizeof(pi));
	pi.cb=sizeof(pi);
	if(GetPerformanceInfo(&pi,sizeof(pi)))
	{
		sprintf(buf,"%lu",(unsigned long)pi.ProcessCount);
		AddRow(rows,Z("进程总数","Process count"),buf);
		sprintf(buf,"%lu",(unsigned long)pi.ThreadCount);
		AddRow(rows,Z("线程总数","Thread count"),buf);
		sprintf(buf,"%lu",(unsigned long)pi.HandleCount);
		AddRow(rows,Z("句柄总数","Handle count"),buf);
	}

	//本进程
	sprintf(buf,"%lu",(unsigned long)GetCurrentProcessId());
	AddRow(rows,Z("本程序 PID","This process PID"),buf);
	{
		PROCESS_MEMORY_COUNTERS_EX pmc;
		ZeroMemory(&pmc,sizeof(pmc));
		if(GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&pmc,sizeof(pmc)))
		{
			AddRow(rows,Z("本程序内存","This process memory"),FormatBytes(pmc.WorkingSetSize));
		}
	}
	{
		DWORD handles=0;
		if(GetProcessHandleCount(GetCurrentProcess(),&handles))
		{
			sprintf(buf,"%lu",(unsigned long)handles);
			AddRow(rows,Z("本程序句柄","This process handles"),buf);
		}
	}

	//电源状态
	{
		SYSTEM_POWER_STATUS ps;
		ZeroMemory(&ps,sizeof(ps));
		if(GetSystemPowerStatus(&ps))
		{
			const char* src=Z("未知","unknown");
			if(ps.ACLineStatus==1)      src=Z("交流电源","AC power");
			else if(ps.ACLineStatus==0) src=Z("电池","battery");
			AddRow(rows,Z("供电方式","Power source"),src);

			if(ps.BatteryLifePercent!=255)
			{
				char pb[32];
				sprintf(pb,"%u %%",(unsigned)ps.BatteryLifePercent);
				string v=pb;
				if(ps.BatteryFlag!=128&&ps.BatteryFlag!=255)
				{
					if(ps.BatteryFlag&8)       v+=Z("  (充电中)","  (charging)");
					else if(ps.BatteryFlag&1)  v+=Z("  (放电中)","  (discharging)");
				}
				AddRow(rows,Z("电池电量","Battery level"),v);
			}
		}
	}

	//常用目录
	{
		char tmp[MAX_PATH*2]={0};
		DWORD n=GetTempPathA(MAX_PATH*2,tmp);
		if(n>0)
		{
			while(n>0&&(tmp[n-1]=='\\'||tmp[n-1]=='/'))
			{
				tmp[n-1]='\0';
				n--;
			}
			AddRow(rows,Z("临时目录","Temp folder"),AnsiToUtf8(tmp));
		}
	}
	{
		char prof[MAX_PATH*2]={0};
		DWORD n=GetEnvironmentVariableA("USERPROFILE",prof,MAX_PATH*2);
		if(n>0)
		{
			AddRow(rows,Z("用户目录","User profile"),AnsiToUtf8(prof));
		}
	}

	//.NET Framework 版本: 注册表的 Release 值 → 版本号
	{
		static const wchar_t* NDPKEY=L"SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Full";
		DWORD rel=0;
		if(RegDword(HKEY_LOCAL_MACHINE,NDPKEY,L"Release",rel)&&rel>0)
		{
			const char* ver="4.x";
			if(rel>=533320)      ver="4.8.1";
			else if(rel>=528040) ver="4.8";
			else if(rel>=461808) ver="4.7.2";
			else if(rel>=461308) ver="4.7.1";
			else if(rel>=460798) ver="4.7";
			else if(rel>=394802) ver="4.6.2";
			else if(rel>=394254) ver="4.6.1";
			else if(rel>=393295) ver="4.6";
			else if(rel>=379893) ver="4.5.2";
			else if(rel>=378675) ver="4.5.1";
			else if(rel>=378389) ver="4.5";
			AddRow(rows,".NET Framework",ver);
		}
		else
		{
			string legacy=RegStr(HKEY_LOCAL_MACHINE,
			                     L"SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v3.5",
			                     L"Version","");
			if(!legacy.empty())
			{
				AddRow(rows,".NET Framework",legacy);
			}
		}
	}

	//DirectX 版本
	{
		string dx=RegStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\DirectX",L"Version","");
		if(!dx.empty())
		{
			AddRow(rows,"DirectX",dx);
		}
	}

	//已安装程序数量(统计"有显示名"的卸载项, 32/64 位两处注册表都要数)
	{
		int n64=CountSubKeysWithValue(HKEY_LOCAL_MACHINE,
		                              L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
		                              L"DisplayName");
		int n32=CountSubKeysWithValue(HKEY_LOCAL_MACHINE,
		                              L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
		                              L"DisplayName");
		sprintf(buf,"%d",n64+n32);
		AddRow(rows,Z("已安装程序数","Installed programs"),buf);
	}

	//字体文件数(直接数 Fonts 目录里的文件, 比调 GDI 枚举省事)
	{
		char fontsDir[MAX_PATH*2]={0};
		if(GetWindowsDirectoryA(fontsDir,MAX_PATH*2)>0)
		{
			strcat(fontsDir,"\\Fonts\\*.*");
			WIN32_FIND_DATAA fd;
			HANDLE hf=FindFirstFileA(fontsDir,&fd);
			int count=0;
			if(hf!=INVALID_HANDLE_VALUE)
			{
				do
				{
					if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0)
					{
						count++;
					}
				} while(FindNextFileA(hf,&fd));
				FindClose(hf);
			}
			if(count>0)
			{
				sprintf(buf,"%d",count);
				AddRow(rows,Z("字体文件数","Font files"),buf);
			}
		}
	}

	//环境变量个数
	{
		wchar_t* envBlock=GetEnvironmentStringsW();
		if(envBlock!=NULL)
		{
			int count=0;
			wchar_t* p=envBlock;
			while(*p!=0)
			{
				if(*p!='=')
				{
					count++;   //跳过 "=C:=C:\..." 这种盘符隐藏变量
				}
				p+=wcslen(p)+1;
			}
			FreeEnvironmentStringsW(envBlock);
			sprintf(buf,"%d",count);
			AddRow(rows,Z("环境变量数","Environment variables"),buf);
		}
	}
}

//=================== 分类定义 ===================
//权限档位: 这个分类里的信息对管理员权限的依赖程度
enum
{
	PERM_NONE=0,     //全都不需要
	PERM_PARTIAL,    //一部分需要(其余照常可看)
	PERM_ALL         //全都需要
};

struct CatDef
{
	const char* zh;
	const char* en;
	const char* descZh;
	const char* descEn;
	int perm;
	void (*collect)(vector<InfoRow>&,bool);   //第二个参数 = 有没有管理员权限
};

//用无捕获 lambda 把"只吃一个参数"的采集函数包成统一签名。
//为什么不给每个函数都加一个用不上的 bool 参数: 那样每个函数签名都得改, 而且会让人以为
//CollectOS 也跟权限有关 —— 实际上它一点关系都没有。
static const CatDef CATS[]={
	{"操作系统","Operating System",
	 "版本 / 安装日期 / 运行时长 / 用户 / 时区",
	 "version / install date / uptime / user / time zone",
	 PERM_NONE, [](vector<InfoRow>& r,bool){ CollectOS(r); }},

	{"处理器","Processor",
	 "型号 / 核心数 / 主频 / 缓存 / 当前负载",
	 "model / cores / clock / cache / load",
	 PERM_NONE, [](vector<InfoRow>& r,bool){ CollectCPU(r); }},

	{"内存","Memory",
	 "容量 / 使用率 / 提交量 / 内存条规格",
	 "capacity / usage / commit / memory modules",
	 PERM_PARTIAL, CollectMem},

	{"存储","Storage",
	 "逻辑盘 / 物理磁盘型号与介质类型",
	 "logical drives / physical disks",
	 PERM_PARTIAL, CollectDisk},

	{"显示","Display",
	 "显卡 / 显存 / 驱动 / 分辨率 / 刷新率",
	 "GPU / VRAM / driver / resolution / refresh",
	 PERM_NONE, [](vector<InfoRow>& r,bool){ CollectDisplay(r); }},

	{"网络","Network",
	 "主机名 / 网卡 / MAC / IP / 网关 / DNS",
	 "host / adapters / MAC / IP / gateway / DNS",
	 PERM_NONE, [](vector<InfoRow>& r,bool){ CollectNet(r); }},

	{"主板与 BIOS","Board & BIOS",
	 "厂商 / 型号 / 序列号 / BIOS 版本 / 机箱",
	 "vendor / model / serial / BIOS / chassis",
	 PERM_ALL, CollectBoard},

	{"运行时环境","Runtime",
	 "进程 / 句柄 / 电源 / 运行库版本 / 尺寸",
	 "processes / handles / power / runtimes / sizes",
	 PERM_NONE, [](vector<InfoRow>& r,bool){ CollectEnv(r); }},
};

#define CAT_COUNT ((int)(sizeof(CATS)/sizeof(CATS[0])))

//权限档位 → 一句话说明
static const char* PermText(int perm)
{
	if(perm==PERM_ALL)
	{
		return Z("需要管理员","needs administrator");
	}
	if(perm==PERM_PARTIAL)
	{
		return Z("部分需要管理员","partly needs administrator");
	}
	return Z("无需管理员","no administrator needed");
}

//=================== 界面: 条目列表 ===================
static void ShowCatList(int cat,bool admin)
{
	vector<InfoRow> rows;
	CATS[cat].collect(rows,admin);

	int total=(int)rows.size();
	if(total==0)
	{
		clearScreen();
		cout<<Z("这一类没有采集到任何信息。","Nothing was collected for this category.")<<'\n';
		PressTest("ALL");
		return;
	}
	int pageCount=(total+PAGE_SIZE_ITEMS-1)/PAGE_SIZE_ITEMS;
	int sel=0;

	//键位集合: 数字选号 + 上下移动 + 复制 + 翻页
	string keys="上 下 u d U D c C a A n N p P Esc";
	for(int i=1;i<=PAGE_SIZE_ITEMS;i++)
	{
		char k[8];
		sprintf(k," %d",i);
		keys+=k;
	}

	while(true)
	{
		//⚠️ 整屏重画, 不要用"只覆盖自己那几行"的局部重绘。
		//原因: 进列表页之前那一屏是分类菜单(20 多行), 列表页只有 12 行左右,
		//     局部重绘会在下面留下分类菜单的残影, 新旧两屏混在一起。
		//     clearScreen 是整屏填空格, 不重启进程, 不会闪。
		clearScreen();

		int page=sel/PAGE_SIZE_ITEMS;
		int first=page*PAGE_SIZE_ITEMS;
		int last=first+PAGE_SIZE_ITEMS;
		if(last>total)
		{
			last=total;
		}

		//------ 重绘(定位覆盖, 不清屏, 所以不闪) ------
		int winW=0,winH=0;
		GetWinSize(winW,winH);

		//标题行: 左边分类名, 右边权限状态。
		//宽度按 winW-1 算, 和 RowAt 里的留白保持一致, 否则右边最后一个字会被挤掉。
		string title=string(Z(CATS[cat].zh,CATS[cat].en));
		string right=string(PermText(CATS[cat].perm))+" · "+
		             (admin?string(Z("管理员","admin")):string(Z("普通用户","user")));
		int gap=(winW-1)-TextWidth(title)-TextWidth(right);
		if(gap<1)
		{
			gap=1;
		}
		RowAt(0,title+string((size_t)gap,' ')+right,COL_TITLE);
		RowLine(1);

		//列表: 每行 "> 1. 名称        值"
		const int NAME_COL=30;
		for(int i=first;i<last;i++)
		{
			int row=2+(i-first);
			char num[16];
			sprintf(num,"%d. ",i-first+1);

			string prefix=(i==sel)?"> ":"  ";
			prefix+=num;

			//名称列固定占 NAME_COL 显示列, 值从那儿开始, 这样整列是齐的
			string left=FitWidth(prefix+rows[i].name,NAME_COL);
			string value=FitWidth(rows[i].value,(winW-1)-NAME_COL);
			RowAt(row,left+value,(i==sel)?COL_SEL:COL_TEXT);
		}

		//------ 分隔线 + 提示 ------
		int lineRow=2+PAGE_SIZE_ITEMS;
		RowLine(lineRow);

		char pageBuf[32];
		sprintf(pageBuf,"%d/%d",page+1,pageCount);
		string hint=string(Z("第 ","Page "))+pageBuf+
		            Z("  ↑↓/u d:切换  1-9:直选  N/P:翻页  C:复制  A:复制本类  Esc:返回",
		              "  up/down:move  1-9:pick  N/P:page  C:copy  A:copy all  Esc:back");
		RowAt(lineRow+1,hint,COL_DIM);

		//------ 读键 ------
		string k=PressTest(keys);

		if(k=="Esc")
		{
			return;
		}
		if(k=="上"||k=="U")
		{
			if(sel>0) sel--;
			continue;
		}
		if(k=="下"||k=="D")
		{
			if(sel<total-1) sel++;
			continue;
		}
		if(k=="N")
		{
			if(page<pageCount-1) sel=(page+1)*PAGE_SIZE_ITEMS;
			continue;
		}
		if(k=="P")
		{
			if(page>0) sel=(page-1)*PAGE_SIZE_ITEMS;
			continue;
		}

		//数字 1-9: 直接选本页第几个
		if(k.size()==1&&k[0]>='1'&&k[0]<='9')
		{
			int n=k[0]-'1';
			if(first+n<total)
			{
				sel=first+n;
			}
			continue;
		}

		//C: 复制当前项
		if(k=="C")
		{
			string text=rows[sel].name+": "+rows[sel].value;
			bool ok=CopyToClipboard(text);
			RowAt(lineRow+1,
			      string("  ")+(ok?Z("已复制到剪贴板: ","Copied: "):Z("复制失败: ","Copy failed: "))+text,
			      ok?COL_WARN:COL_SEL);
			Sleep(1300);
			continue;
		}

		//A: 复制本类全部
		if(k=="A")
		{
			string text=string(Z(CATS[cat].zh,CATS[cat].en))+"\n";
			text+=string(28,'-')+"\n";
			for(int i=0;i<total;i++)
			{
				text+=rows[i].name+": "+rows[i].value+"\n";
			}
			bool ok=CopyToClipboard(text);
			char msg[128];
			sprintf(msg,"%s%d %s",Z("已复制整类 ","Copied "),total,Z("项到剪贴板","items to clipboard"));
			RowAt(lineRow+1,string("  ")+(ok?string(msg):string(Z("复制失败","Copy failed"))),
			      ok?COL_WARN:COL_SEL);
			Sleep(1300);
			continue;
		}
	}
}

//=================== 界面: 分类菜单 ===================
static void ShowCatMenu(bool admin)
{
	while(true)
	{
		clearScreen();
		SetConsoleTextAttribute(hOut,COL_TITLE);
		cout<<Z("系统信息查询","System Info")<<'\n';
		SetConsoleTextAttribute(hOut,COL_TEXT);
		cout<<Z("本机软硬件信息的集中查看处, 每一项均可单独复制。",
		       "Everything about this machine in one place. Every item can be copied.")<<'\n';
		cout<<'\n';

		for(int i=0;i<CAT_COUNT;i++)
		{
			char num[8];
			sprintf(num,"%d. ",i+1);
			cout<<num;
			cout<<Z(CATS[i].zh,CATS[i].en);
			cout<<'\n';

			//第二行: 简介 + 权限档位
			SetConsoleTextAttribute(hOut,COL_DIM);
			cout<<"     ";
			cout<<Z(CATS[i].descZh,CATS[i].descEn);
			cout<<"   [";
			cout<<PermText(CATS[i].perm);
			cout<<"]";
			SetConsoleTextAttribute(hOut,COL_TEXT);
			cout<<'\n';
		}

		cout<<'\n';
		//身份行: 用户要求"明确告诉用户有没有管理员"
		SetConsoleTextAttribute(hOut,COL_WARN);
		cout<<Z("当前身份: ","Your privilege: ");
		SetConsoleTextAttribute(hOut,COL_TEXT);
		cout<<(admin?Z("管理员","administrator"):Z("普通用户","standard user"))<<'\n';

		cout<<Z("0.返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<Z("请选择分类: ","Pick a category: ");

		string keys="0";
		for(int i=1;i<=CAT_COUNT;i++)
		{
			char k[8];
			sprintf(k," %d",i);
			keys+=k;
		}
		keys+=" Esc";
		string choice=PressTest(keys);

		if(choice=="0"||choice=="Esc")
		{
			return;
		}

		int idx=atoi(choice.c_str());
		if(idx<1||idx>CAT_COUNT)
		{
			continue;
		}
		idx--;   //转成数组下标

		//权限拦截: 只有"这个分类需要权限、而当前不是管理员"时才问用户
		if(CATS[idx].perm!=PERM_NONE&&!admin)
		{
			clearScreen();
			SetConsoleTextAttribute(hOut,COL_TITLE);
			cout<<Z("权限检查","Permission check")<<" - ";
			cout<<Z(CATS[idx].zh,CATS[idx].en)<<'\n';
			SetConsoleTextAttribute(hOut,COL_TEXT);
			cout<<"────────────────────────────────────────"<<'\n';
			cout<<Z("本模块的权限要求: ","This module requires: ");
			cout<<PermText(CATS[idx].perm)<<'\n';
			cout<<Z("当前身份:     ","Your privilege:   ");
			cout<<Z("普通用户","standard user")<<'\n';
			cout<<'\n';

			if(CATS[idx].perm==PERM_ALL)
			{
				cout<<Z("这个分类的信息来自 SMBIOS 固件表, 需要管理员权限。",
				       "Everything here comes from the SMBIOS firmware table; only administrators can read it.")<<'\n';
			}
			else
			{
				cout<<Z("其中一部分信息在 SMBIOS 固件表 / 物理磁盘里, 需要管理员权限;",
				       "Part of the data sits in the SMBIOS table or on the physical disks and needs administrator rights;")<<'\n';
				cout<<Z("其余信息不受影响, 仍然可见。",
				       "the rest is unaffected and still visible.")<<'\n';
			}
			cout<<'\n';
			cout<<Z("1.提权重启",
			       "1. Restart as administrator (UAC prompt; the app reopens right here)")<<'\n';
			cout<<Z("0.继续查看 (仅可显示无需管理员的项)",
			       "0. Continue anyway (locked items show \"administrator required\")")<<'\n';
			cout<<Z("Esc.返回分类","Esc. Back to categories")<<'\n';
			cout<<'\n';
			cout<<Z("请选择: ","Your choice: ");

			string pc=PressTest("0 1 Esc");
			if(pc=="Esc")
			{
				continue;
			}
			if(pc=="1")
			{
				clearScreen();
				cout<<Z("正在申请管理员权限...","Requesting administrator rights...")<<'\n';
				if(RelaunchAsAdmin("system-info"))
				{
					//新进程已经起来了。本进程必须立刻结束, 否则两个窗口会抢同一个控制台。
					exit(0);
				}
				//走到这里 = 用户拒了 UAC / 起不来
				cout<<Z("提权未成功, 继续用普通权限查看。",
				       "Elevation failed (maybe the UAC prompt was cancelled). Continuing with standard rights.")<<'\n';
				Sleep(1800);
			}
			//选 0 就直接往下走, 进列表(锁定项会标出来)
		}

		ShowCatList(idx,admin);
	}
}

//=================== 入口 ===================
void system_info_main()
{
	//Winsock 初始化: inet_ntop 之类要用。失败了也不影响主体功能, 只是 IP 显示不出来。
	WSADATA wsa;
	bool wsaOk=(WSAStartup(MAKEWORD(2,2),&wsa)==0);

	bool admin=IsRunAsAdmin();
	ShowCatMenu(admin);

	if(wsaOk)
	{
		WSACleanup();
	}
}
