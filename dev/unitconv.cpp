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
模块: unitconv - 单位换算
职责: 长度 / 面积 / 体积 / 容积 四类单位的互相换算
说明: 设计取舍见 unitconv.h 的文件头注释, 这里只写实现。
 */

#include "unitconv.h"

//=================== 单位定义 ===================
//factor = "1 个该单位等于多少个基准单位"
//基准: 长度=米, 面积=平方米, 体积=立方米, 容积=升
//换算方式: 结果 = 值 x 源单位系数 / 目标单位系数
struct UnitDef
{
	const char* zh;      //中文名
	const char* en;      //英文名
	const char* sym;     //国际符号
	double factor;       //换算系数
};

#define UNIT_COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))

//------ 长度(基准: 米) ------
//英制几个是定义值, 不是四舍五入: 1 in = 0.0254 m 是国际协议定的, ft/yd/mi 都由它推出
static const UnitDef LEN[]={
	{"纳米",    "nanometer",    "nm",       1e-9},
	{"微米",    "micrometer",   "μm",       1e-6},
	{"毫米",    "millimeter",   "mm",       1e-3},
	{"厘米",    "centimeter",   "cm",       1e-2},
	{"分米",    "decimeter",    "dm",       1e-1},
	{"米",      "meter",        "m",        1.0},
	{"十米",    "decameter",    "dam",      10.0},
	{"百米",    "hectometer",   "hm",       100.0},
	{"千米",    "kilometer",    "km",       1000.0},
	{"英寸",    "inch",         "in",       0.0254},
	{"英尺",    "foot",         "ft",       0.3048},
	{"码",      "yard",         "yd",       0.9144},
	{"英里",    "mile",         "mi",       1609.344},
	{"海里",    "nautical mile","nmi",      1852.0},
	{"弗隆",    "furlong",      "fur",      201.168},
	{"市寸",    "cun",          "",         1.0/30.0},
	{"市尺",    "chi",          "",         1.0/3.0},
	{"市丈",    "zhang",        "",         10.0/3.0},
	{"市里",    "li",           "",         500.0},
	{"光年",    "light year",   "ly",       9460730472580800.0},
};

//------ 面积(基准: 平方米) ------
static const UnitDef AREA[]={
	{"平方毫米","square millimeter","mm²",   1e-6},
	{"平方厘米","square centimeter","cm²",   1e-4},
	{"平方分米","square decimeter", "dm²",   1e-2},
	{"平方米",  "square meter",     "m²",    1.0},
	{"平方千米","square kilometer", "km²",   1e6},
	{"公顷",    "hectare",          "ha",    10000.0},
	{"公亩",    "are",              "a",     100.0},
	{"平方英寸","square inch",      "in²",   0.00064516},
	{"平方英尺","square foot",      "ft²",   0.09290304},
	{"平方码",  "square yard",      "yd²",   0.83612736},
	{"英亩",    "acre",             "ac",    4046.8564224},
	{"平方英里","square mile",      "mi²",   2589988.110336},
	{"市亩",    "mu",               "",      2000.0/3.0},
	{"市分",    "fen",              "",      200.0/3.0},
	{"市厘",    "li(area)",         "",      20.0/3.0},
	{"坪",      "tsubo",            "",      400.0/121.0},
};

//------ 体积(基准: 立方米) ------
//体积用"立方"描述物体占多大; "能装多少"那种习惯用升/加仑的, 见下面的容积表
static const UnitDef VOLUME[]={
	{"立方毫米","cubic millimeter","mm³",   1e-9},
	{"立方厘米","cubic centimeter","cm³",   1e-6},
	{"立方分米","cubic decimeter", "dm³",   1e-3},
	{"立方米",  "cubic meter",     "m³",    1.0},
	{"立方千米","cubic kilometer", "km³",   1e9},
	{"立方英寸","cubic inch",      "in³",   1.6387064e-5},
	{"立方英尺","cubic foot",      "ft³",   0.028316846592},
	{"立方码",  "cubic yard",      "yd³",   0.764554857984},
	{"立方英里","cubic mile",      "mi³",   4168181825.440579584},
	{"立方市尺","cubic chi",       "市尺³", 1.0/27.0},
	{"立方市寸","cubic cun",       "市寸³", 1.0/27000.0},
	{"板英尺",  "board foot",      "FBM",   0.002359737216},
};

//------ 容积(基准: 升) ------
//美制和英制同名不同量: 1 美制加仑 3.785 L, 1 英制加仑 4.546 L, 差了两成, 必须分开列
static const UnitDef CAPACITY[]={
	{"微升",        "microliter",        "μL",   1e-6},
	{"毫升",        "milliliter",        "mL",   1e-3},
	{"厘升",        "centiliter",        "cL",   1e-2},
	{"分升",        "deciliter",         "dL",   1e-1},
	{"升",          "liter",             "L",    1.0},
	{"十升",        "decaliter",         "daL",  10.0},
	{"百升",        "hectoliter",        "hL",   100.0},
	{"千升",        "kiloliter",         "kL",   1000.0},
	{"美制液量盎司","US fluid ounce",    "fl oz",0.0295735295625},
	{"美制杯",      "US cup",            "cup",  0.2365882365},
	{"美制品脱",    "US pint",           "pt",   0.473176473},
	{"美制夸脱",    "US quart",          "qt",   0.946352946},
	{"美制加仑",    "US gallon",         "gal",  3.785411784},
	{"美制汤匙",    "US tablespoon",     "tbsp", 0.01478676478125},
	{"美制茶匙",    "US teaspoon",       "tsp",  0.00492892159375},
	{"英制液量盎司","imperial fluid ounce","fl oz",0.0284130625},
	{"英制品脱",    "imperial pint",     "pt",   0.56826125},
	{"英制夸脱",    "imperial quart",    "qt",   1.1365225},
	{"英制加仑",    "imperial gallon",   "gal",  4.54609},
	{"石油桶",      "oil barrel",        "bbl",  158.987294928},
};

//=================== 小工具 ===================

//字符串在控制台上占几列
//中文和全角符号按 2 列算, 否则两列排版会对不齐
static int DispWidth(const string& s)
{
	int w=0;
	for(size_t i=0;i<s.size();)
	{
		unsigned char c=(unsigned char)s[i];
		size_t len=1;
		int cw=1;
		if((c&0x80)==0x00)
		{
			len=1;
			cw=1;
		}
		else if((c&0xE0)==0xC0)
		{
			len=2;
			cw=1;
		}
		else if((c&0xF0)==0xE0)
		{
			len=3;
			cw=2;         //汉字、全角符号
		}
		else if((c&0xF8)==0xF0)
		{
			len=4;
			cw=2;         //emoji 之类
		}
		w+=cw;
		i+=len;
	}
	return w;
}

//按显示宽度右侧补空格
static string PadTo(const string& s,int width)
{
	int w=DispWidth(s);
	if(w>=width)
	{
		return s;
	}
	return s+string((size_t)(width-w),' ');
}

//单位名称, 例如 "厘米 (cm)"
static string UnitLabel(const UnitDef& u)
{
	//符号为空表示这个单位没有通行的缩写(市制单位就是这种情况), 不加空括号
	string s=Z(u.zh,u.en);
	if(u.sym!=NULL&&u.sym[0]!='\0')
	{
		s+=" (";
		s+=u.sym;
		s+=")";
	}
	return s;
}

//带编号的列表项, 例如 " 4. 厘米 (cm)"
static string MakeItem(int idx,const UnitDef& u)
{
	char buf[32];
	sprintf(buf,"%2d. ",idx);
	return string(buf)+UnitLabel(u);
}

//数字转成好看的字符串
//用 %.10g: 10 位有效数字, 自动去掉尾部多余的 0, 也不会把 0.30000000000000004 这种浮点尾巴露出来
static string Fmt(double v)
{
	if(v==0.0)
	{
		return "0";
	}
	char buf[64];
	sprintf(buf,"%.10g",v);
	string s(buf);

	//把 e+09 规整成 e+9, 少两个字符
	size_t e=s.find('e');
	if(e!=string::npos)
	{
		string mant=s.substr(0,e);
		string exp=s.substr(e+1);
		if(exp.size()>1)
		{
			char sign=exp[0];
			string digits=exp.substr(1);
			while(digits.size()>1&&digits[0]=='0')
			{
				digits.erase(0,1);
			}
			s=mant+"e"+sign+digits;
		}
	}
	return s;
}

//=================== 交互 ===================

//选一个单位; 返回 1..count, 0 = 返回上一级
static int AskUnit(const UnitDef* table,int count,
                   const char* zhModule,const char* enModule,bool isSource)
{
	while(true)
	{
		clearScreen();
		string title=string(Z(zhModule,enModule));
		title+=isSource?Z(" - 选择原单位"," - source unit")
		               :Z(" - 选择目标单位"," - target unit");
		cout<<title<<'\n';
		cout<<"-----------------------------"<<'\n';

		//两列排版: 前一半在左, 后一半在右, 20 个单位也只要 10 行
		int rows=(count+1)/2;
		for(int r=0;r<rows;r++)
		{
			if(r+rows<count)
			{
				cout<<PadTo(MakeItem(r+1,table[r]),38)<<MakeItem(r+rows+1,table[r+rows]);
			}
			else
			{
				cout<<MakeItem(r+1,table[r]);
			}
			cout<<'\n';
		}

		cout<<'\n'<<Z("0. 返回上一级","0. Back")<<'\n';
		cout<<Z("请输入编号, 回车确认: ","Type the number and press Enter: ")<<'\n';

		int idx=ReadInt();
		if(idx==0)
		{
			return 0;
		}
		if(idx<1||idx>count)
		{
			cout<<Z("没有这个编号, 请重新输入。","No such number. Please try again.")<<'\n';
			Sleep(1200);
			continue;
		}
		return idx;
	}
}

//=================== 单个模块的完整流程 ===================

static void RunConvert(const UnitDef* table,int count,
                       const char* zhModule,const char* enModule)
{
	while(true)
	{
		//--------------- 1. 原单位 ---------------
		int from=AskUnit(table,count,zhModule,enModule,true);
		if(from==0)
		{
			return;
		}

		//--------------- 2. 数值 ---------------
		double value=0;
		bool valueOk=false;
		while(true)
		{
			clearScreen();
			cout<<Z(zhModule,enModule)<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("原单位: ","Source: ")<<UnitLabel(table[from-1])<<'\n';
			cout<<'\n';
			cout<<Z("请输入要换算的数值","Enter the value to convert")<<'\n';
			cout<<Z("可以带小数点和负号; 直接回车 -> 返回上一级。",
			        "Decimals and a minus sign are allowed. Enter alone goes back.")<<'\n';
			cout<<'\n';
			cout<<Z("数值: ","Value: ");

			string raw=PressTest("Free");

			//去掉首尾空白
			while(!raw.empty()&&(raw[0]==' '||raw[0]=='\t'))
			{
				raw.erase(0,1);
			}
			while(!raw.empty()&&(raw[raw.size()-1]==' '||raw[raw.size()-1]=='\t'))
			{
				raw.erase(raw.size()-1);
			}
			if(raw.empty())
			{
				break;        // 放弃, 回主菜单
			}

			const char* p=raw.c_str();
			char* end=NULL;
			double x=strtod(p,&end);

			bool bad=(end==p)||(end!=NULL&&*end!='\0');
			//strtod 认得 "inf" 和 "nan", 但换算里这两个值没意义
			if(!bad&&(x!=x||x>1e308||x<-1e308))
			{
				bad=true;
			}
			if(bad)
			{
				cout<<Z("这不是一个有效的数字, 请重新输入。",
				        "That is not a valid number. Please try again.")<<'\n';
				Sleep(1500);
				continue;
			}

			value=x;
			valueOk=true;
			break;
		}
		if(!valueOk)
		{
			continue;
		}

		//--------------- 3. 目标单位 ---------------
		int to=AskUnit(table,count,zhModule,enModule,false);
		if(to==0)
		{
			continue;
		}

		//--------------- 4. 结果 ---------------
		double srcFactor=table[from-1].factor;
		double dstFactor=table[to-1].factor;
		double base=value*srcFactor;
		double result=base/dstFactor;

		clearScreen();
		cout<<Z("换算结果","Result")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("原值: ","Input:  ")<<Fmt(value)<<' '<<table[from-1].sym
		    <<"   "<<UnitLabel(table[from-1])<<'\n';
		cout<<Z("结果: ","Result: ")<<Fmt(result)<<' '<<table[to-1].sym
		    <<"   "<<UnitLabel(table[to-1])<<'\n';
		cout<<'\n';
		cout<<Fmt(value)<<' '<<table[from-1].sym
		    <<" = "<<Fmt(result)<<' '<<table[to-1].sym<<'\n';

		if(from==to)
		{
			cout<<'\n'<<Z("(原单位和目标单位是同一个)","(the source and target units are the same)")<<'\n';
		}

		cout<<'\n'<<Z("A. 查看这个数值在全部单位下的结果","A. Show this value in every unit")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string pick=PressTest("A 0");
		if(pick=="A"||pick=="a")
		{
			clearScreen();
			cout<<Z("全部单位","All units")<<'\n';
			cout<<"-----------------------------"<<'\n';

			int rows=(count+1)/2;
			for(int r=0;r<rows;r++)
			{
				string left=PadTo(UnitLabel(table[r]),22)+Fmt(base/table[r].factor);
				if(r+rows<count)
				{
					cout<<PadTo(left,40)
					    <<PadTo(UnitLabel(table[r+rows]),22)<<Fmt(base/table[r+rows].factor);
				}
				else
				{
					cout<<left;
				}
				cout<<'\n';
			}

			cout<<'\n'<<Z("按任意键继续...","Press any key to continue...")<<'\n';
			PressTest("ALL");
		}
	}
}

//=================== 体积 <-> 容积 互转 ===================
//体积表的基准是立方米, 容积表的基准是升, 两者量纲相同(都是长度的三次方)。
//这里统一折算成立方米来比: 1 升 = 0.001 立方米。
//没有把两张表拼成一张, 是因为 32 个单位混在一起, 用户分不清哪个是体积哪个是容积,
//所以先选类别, 再在那一类里选具体单位。

//把"多少个该单位"折算成立方米
static double ToCubicMeter(double value,int kind,int idx)
{
	if(kind==0)
	{
		return value*VOLUME[idx].factor;        //体积表本身就是 m³ 基准
	}
	//容积表是升基准。这里除以 1000 而不是乘 0.001:
	//1000 在二进制里是精确的, 0.001 不是, 用除法精度更好
	return value*CAPACITY[idx].factor/1000.0;
}

//先选"体积单位还是容积单位", 再在那一类里选具体单位
//kind: 0=体积 1=容积; idx: 该类表里的下标(0 起)
//返回 false = 用户放弃
static bool AskKindAndUnit(bool isSource,int& kind,int& idx)
{
	while(true)
	{
		clearScreen();
		cout<<Z("体积 ↔ 容积互转","Volume <-> capacity")<<'\n';
		cout<<"-----------------------------"<<'\n';
		if(isSource)
		{
			cout<<Z("先选原单位属于哪一类:","Which group does the source unit belong to?")<<'\n';
		}
		else
		{
			cout<<Z("再选目标单位属于哪一类:","Which group does the target unit belong to?")<<'\n';
		}
		cout<<'\n';
		cout<<Z("1. 体积单位(立方毫米 / 立方英尺 / 立方市尺 …)",
		        "1. Volume units (cubic mm / cubic foot / cubic chi ...)")<<'\n';
		cout<<Z("2. 容积单位(毫升 / 升 / 美制加仑 …)",
		        "2. Capacity units (mL / liter / US gallon ...)")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			return false;
		}

		int k=(c=="1")?0:1;
		const UnitDef* table=(k==0)?VOLUME:CAPACITY;
		int count=(k==0)?UNIT_COUNT(VOLUME):UNIT_COUNT(CAPACITY);

		int pick=AskUnit(table,count,
		                 (k==0)?"体积单位":"容积单位",
		                 (k==0)?"Volume units":"Capacity units",
		                 isSource);
		if(pick==0)
		{
			continue;      //回到类别选择
		}
		kind=k;
		idx=pick-1;
		return true;
	}
}

//体积 <-> 容积 的完整流程
static void RunMixed()
{
	while(true)
	{
		//--------------- 1. 原单位 ---------------
		int fromKind=0;
		int fromIdx=0;
		if(!AskKindAndUnit(true,fromKind,fromIdx))
		{
			return;
		}

		//--------------- 2. 数值 ---------------
		double value=0;
		bool valueOk=false;
		while(true)
		{
			const UnitDef& u=(fromKind==0)?VOLUME[fromIdx]:CAPACITY[fromIdx];

			clearScreen();
			cout<<Z("体积 ↔ 容积互转","Volume <-> capacity")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("原单位: ","Source: ")<<UnitLabel(u)
			    <<(fromKind==0?Z("  (体积)","  (volume)"):Z("  (容积)","  (capacity)"))<<'\n';
			cout<<'\n';
			cout<<Z("请输入要换算的数值","Enter the value to convert")<<'\n';
			cout<<Z("可以带小数点和负号; 直接回车 -> 返回上一级。",
			        "Decimals and a minus sign are allowed. Enter alone goes back.")<<'\n';
			cout<<'\n';
			cout<<Z("数值: ","Value: ");

			string raw=PressTest("Free");

			while(!raw.empty()&&(raw[0]==' '||raw[0]=='\t'))
			{
				raw.erase(0,1);
			}
			while(!raw.empty()&&(raw[raw.size()-1]==' '||raw[raw.size()-1]=='\t'))
			{
				raw.erase(raw.size()-1);
			}
			if(raw.empty())
			{
				break;
			}

			const char* p=raw.c_str();
			char* end=NULL;
			double x=strtod(p,&end);

			bool bad=(end==p)||(end!=NULL&&*end!='\0');
			if(!bad&&(x!=x||x>1e308||x<-1e308))
			{
				bad=true;
			}
			if(bad)
			{
				cout<<Z("这不是一个有效的数字, 请重新输入。",
				        "That is not a valid number. Please try again.")<<'\n';
				Sleep(1500);
				continue;
			}

			value=x;
			valueOk=true;
			break;
		}
		if(!valueOk)
		{
			continue;
		}

		//--------------- 3. 目标单位 ---------------
		int toKind=0;
		int toIdx=0;
		if(!AskKindAndUnit(false,toKind,toIdx))
		{
			continue;
		}

		//--------------- 4. 结果 ---------------
		const UnitDef& uf=(fromKind==0)?VOLUME[fromIdx]:CAPACITY[fromIdx];
		const UnitDef& ut=(toKind==0)?VOLUME[toIdx]:CAPACITY[toIdx];

		double base=ToCubicMeter(value,fromKind,fromIdx);
		double result=base/ToCubicMeter(1.0,toKind,toIdx);

		clearScreen();
		cout<<Z("换算结果","Result")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("原值: ","Input:  ")<<Fmt(value)<<' '<<uf.sym<<"   "<<UnitLabel(uf)
		    <<(fromKind==0?Z("  (体积)","  (volume)"):Z("  (容积)","  (capacity)"))<<'\n';
		cout<<Z("结果: ","Result: ")<<Fmt(result)<<' '<<ut.sym<<"   "<<UnitLabel(ut)
		    <<(toKind==0?Z("  (体积)","  (volume)"):Z("  (容积)","  (capacity)"))<<'\n';
		cout<<'\n';
		cout<<Fmt(value)<<' '<<uf.sym<<" = "<<Fmt(result)<<' '<<ut.sym<<'\n';

		if(fromKind==toKind&&fromIdx==toIdx)
		{
			cout<<'\n'<<Z("(原单位和目标单位是同一个)","(the source and target units are the same)")<<'\n';
		}

		cout<<'\n'<<Z("按任意键继续...","Press any key to continue...")<<'\n';
		PressTest("ALL");
	}
}


//=================== 入口 ===================

void unitconv_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("单位换算","Unit converter")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("1. 长度单位换算","1. Length")<<'\n';
		cout<<Z("2. 面积单位换算","2. Area")<<'\n';
		cout<<Z("3. 体积单位换算","3. Volume (cubic)")<<'\n';
		cout<<Z("4. 容积单位换算","4. Capacity")<<'\n';
		cout<<Z("5. 体积 ↔ 容积互转","5. Volume <-> capacity")<<'\n';
		cout<<'\n';
		cout<<Z("体积：立方米/立方英尺这类单位, 容积：升/加仑这类单位。",
		        "Volume uses cubic units; capacity uses liters and gallons.")<<'\n';
		cout<<Z("第 5 项可以在两类之间互转(1 升 = 1 立方分米)。",
		        "Option 5 converts between the two groups (1 liter = 1 cubic decimeter).")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		ccb();
		string c=PressTest("0 1 2 3 4 5");
		if(c=="0")
		{
			clearScreen();
			return;
		}
		if(c=="1")
		{
			RunConvert(LEN,UNIT_COUNT(LEN),"长度单位换算","Length");
			continue;
		}
		if(c=="2")
		{
			RunConvert(AREA,UNIT_COUNT(AREA),"面积单位换算","Area");
			continue;
		}
		if(c=="3")
		{
			RunConvert(VOLUME,UNIT_COUNT(VOLUME),"体积单位换算","Volume");
			continue;
		}
		if(c=="4")
		{
			RunConvert(CAPACITY,UNIT_COUNT(CAPACITY),"容积单位换算","Capacity");
			continue;
		}
		if(c=="5")
		{
			RunMixed();
			continue;
		}
	}
}
