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
模块: vkb - 内置屏幕键盘(Virtual KeyBoard)
职责: 在控制台底部画一个可以用鼠标点的键盘, 让没有实体键盘、或者用触摸屏的用户也能操作本软件
设计要点:
1. 只用控制台自带的鼠标事件(ReadConsoleInput)拿点击坐标, 不依赖 Windows 屏幕键盘,
   也不需要任何插件;
2. 鼠标事件只有在本窗口拿到焦点时才会送达, 所以"焦点"这件事天然由系统保证,
   不需要我们自己去测前台窗口;
3. 调用方通过 PressTest("1 2 3 Enter") 告诉键盘"当前页面能用哪些键":
   能用的画亮色, 用不到的画暗色而且点不动 —— 这就是"只高亮当前页面需要按的键"。
4. 关闭"快速编辑模式"是必须的: 开着它的话, 鼠标一按下控制台就进入选择文本状态,
   点击事件根本送不到程序里来。
 */

#include "vkb.h"

//=================== 一个键的屏幕范围 ===================
struct VKBKey
{
	short x1, y1, x2, y2;   //字符格坐标, 闭区间
	string name;            //点击后返回的键名(和 PressTest 的返回值一致)
	bool valid;             //当前页面能不能按
};

//=================== 键盘布局 ===================
//说明: 每行以 NULL 结尾; disp 是画在屏幕上的, name 是返回给调用方的
struct VKBDef
{
	const char* disp;
	const char* name;
};

static const VKBDef ROW1[] = {{"1","1"},{"2","2"},{"3","3"},{"4","4"},{"5","5"},{"6","6"},{"7","7"},{"8","8"},{"9","9"},{"0","0"},{NULL,NULL}};
static const VKBDef ROW2[] = {{"Q","Q"},{"W","W"},{"E","E"},{"R","R"},{"T","T"},{"Y","Y"},{"U","U"},{"I","I"},{"O","O"},{"P","P"},{NULL,NULL}};
static const VKBDef ROW3[] = {{"A","A"},{"S","S"},{"D","D"},{"F","F"},{"G","G"},{"H","H"},{"J","J"},{"K","K"},{"L","L"},{NULL,NULL}};
static const VKBDef ROW4[] = {{"Z","Z"},{"X","X"},{"C","C"},{"V","V"},{"B","B"},{"N","N"},{"M","M"},{NULL,NULL}};
//功能键分两行: 80 列放不下 13 个键, 挤一行容易点错
static const VKBDef ROW5[] = {{"Ctrl","Ctrl"},{"Alt","Alt"},{"Shift","Shift"},
                              {"Space","Space"},{"Esc","Esc"},{"Tab","Tab"},{NULL,NULL}};
static const VKBDef ROW6[] = {{"Enter","Enter"},{"Backspace","Backspace"},
                              {"←","左"},{"↑","上"},{"↓","下"},{"→","右"},{"-","-"},{".","."},{NULL,NULL}};

//=================== 内部状态 ===================
static vector<VKBKey> g_hitBox;    //本次绘制的可点区域
static bool g_mouseReady = false;  //鼠标输入模式开好了没
static DWORD g_oldMode = 0;        //原来的控制台输入模式(退出时还原)
static bool g_modeSaved = false;

//=================== 小工具 ===================
//算一个 UTF-8 字符串在控制台上占几列(中文/全角符号占 2 列)
static int DispWidth(const char* s)
{
	int w = 0;
	const unsigned char* p = (const unsigned char*)s;
	while(*p)
	{
		if(*p < 0x80)
		{
			w += 1;
			p += 1;
		}
		else if((*p & 0xE0) == 0xC0)
		{
			w += 1;      //两字节的拉丁字母
			p += 2;
		}
		else if((*p & 0xF0) == 0xE0)
		{
			w += 2;      //三字节: 中文、全角符号
			p += 3;
		}
		else
		{
			w += 2;      //四字节(emoji 之类)
			p += 4;
		}
	}
	return w;
}

//判断某个键名在不在"当前页面可用键"列表里
//validKeys 用空格分隔, 例如 "1 2 3 I 0 Enter"
//特例: 传 "ALL"(或空字符串)表示这一页所有键都可用, 键盘会全部高亮。
//      写 "ALL" 比传空串更直观, 尤其是"按任意键继续"这类界面。
static bool KeyIsValid(const string& validKeys, const char* name)
{
	if(validKeys.empty()||validKeys=="ALL")
	{
		return true;    //ALL / 没传 = 不限制, 全部可用
	}
	//逐个词比较, 而不是 substr 查找 —— 否则 "Backspace" 会被 "space" 之类的片段误判
	size_t i = 0;
	while(i < validKeys.size())
	{
		while(i < validKeys.size() && validKeys[i] == ' ')
		{
			i++;
		}
		size_t j = i;
		while(j < validKeys.size() && validKeys[j] != ' ')
		{
			j++;
		}
		if(j > i && validKeys.compare(i, j - i, name) == 0)
		{
			return true;
		}
		i = j;
	}
	return false;
}

//在指定位置画一个键, 记录它的可点范围
static void DrawOneKey(const VKBDef& def, short x, short y, bool valid, WORD normalAttr)
{
	int w = DispWidth(def.disp) + 2;   //[ + 字样 + ]
	WORD attr = valid ? (FOREGROUND_GREEN | FOREGROUND_INTENSITY)   //亮绿: 当前可用
	                  : (FOREGROUND_INTENSITY);                     //暗灰: 按了也没用
	SetConsoleTextAttribute(hOut, attr);
	SetConsoleCursorPosition(hOut, {(SHORT)x, (SHORT)y});
	cout << "[" << def.disp << "]";

	VKBKey k;
	k.x1 = x;
	k.y1 = y;
	k.x2 = (short)(x + w - 1);
	k.y2 = y;
	k.name = def.name;
	k.valid = valid;
	g_hitBox.push_back(k);

	SetConsoleTextAttribute(hOut, normalAttr);
}

//画一行键, 返回这一行结束时的 x
static short DrawRow(const VKBDef* row, short x, short y, const string& validKeys, WORD normalAttr)
{
	for(int i = 0; row[i].disp != NULL; i++)
	{
		bool valid = KeyIsValid(validKeys, row[i].name);
		DrawOneKey(row[i], x, y, valid, normalAttr);
		x = (short)(x + DispWidth(row[i].disp) + 2 + 1);   //键宽 + 一个空格
	}
	return x;
}

//=================== 对外接口 ===================

//打开控制台鼠标输入。只做一次。
void VKB_Init()
{
	if(g_mouseReady)
	{
		return;
	}
	HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
	DWORD mode = 0;
	if(!GetConsoleMode(hIn, &mode))
	{
		return;
	}
	if(!g_modeSaved)
	{
		g_oldMode = mode;
		g_modeSaved = true;
	}
	//关掉快速编辑(必须), 打开鼠标事件
	mode &= ~ENABLE_QUICK_EDIT_MODE;
	mode |= ENABLE_EXTENDED_FLAGS;
	mode |= ENABLE_MOUSE_INPUT;
	if(SetConsoleMode(hIn, mode))
	{
		g_mouseReady = true;
	}
}

//程序退出前还原控制台输入模式(否则用户在这个窗口里再也没法用鼠标选文本)
void VKB_Release()
{
	if(!g_modeSaved)
	{
		return;
	}
	HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
	SetConsoleMode(hIn, g_oldMode);
	g_modeSaved = false;
	g_mouseReady = false;
}

//把光标挪回键盘上方(必要时滚动窗口)
//为什么需要:
//  WinManager 那种 100 项的菜单一次性输出 60 多行, 光标会被顶到可视窗口外面。
//  这时键盘虽然还能画在底部, 但"输入回显"发生在窗口下方, 用户看不到自己点了什么,
//  看起来就像"点了没反应"。所以画键盘之前先把视野滚到光标这里。
static void KeepCursorAboveKeyboard()
{
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		return;
	}
	short safeY=(short)(csbi.srWindow.Bottom-8);   //键盘 6 行 + 说明 1 行, 再留 1 行余量
	short cy=csbi.dwCursorPosition.Y;
	if(cy<=safeY||safeY<0)
	{
		return;   //光标本来就在安全区, 不用动
	}

	short need=(short)(cy-safeY);
	if(need>20)
	{
		need=20;   //最多腾 20 行, 别把正文顶得一张不剩
	}

	//------ 第一步: 缓冲区比窗口高时, 直接把可视窗口往下滚 ------
	if(csbi.srWindow.Bottom<csbi.dwSize.Y-1)
	{
		short room=(short)(csbi.dwSize.Y-1-csbi.srWindow.Bottom);
		short delta=(need<room)?need:room;
		SMALL_RECT sr=csbi.srWindow;
		sr.Top=(short)(sr.Top+delta);
		sr.Bottom=(short)(sr.Bottom+delta);
		SetConsoleWindowInfo(hOut,TRUE,&sr);

		if(!GetConsoleScreenBufferInfo(hOut,&csbi))
		{
			return;
		}
		safeY=(short)(csbi.srWindow.Bottom-7);
		cy=csbi.dwCursorPosition.Y;
		if(cy<=safeY||safeY<0)
		{
			return;
		}
		need=(short)(cy-safeY);
		if(need>20)
		{
			need=20;
		}
	}

	//------ 第二步: 缓冲区已经见底, 只能输出换行让内容整体上滚 ------
	for(int i=0;i<need;i++)
	{
		cout<<'\n';
	}

	//------ 第三步: 滚动之后光标位置不可靠, 直接摆到键盘上方 ------
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		return;
	}
	safeY=(short)(csbi.srWindow.Bottom-7);
	if(safeY<0)
	{
		safeY=0;
	}
	SetConsoleCursorPosition(hOut,{(SHORT)0,(SHORT)safeY});
}

//在窗口底部画键盘
void VKB_Draw(const string& validKeys)
{
	g_hitBox.clear();
	if(g_isVKB != 1)
	{
		return;
	}
	VKB_Init();
	if(!g_mouseReady)
	{
		return;   //这个环境拿不到鼠标事件, 干脆不画, 免得画了又点不动
	}

	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(!GetConsoleScreenBufferInfo(hOut, &csbi))
	{
		return;
	}
	short left = csbi.srWindow.Left;
	short right = csbi.srWindow.Right;
	short bottom = csbi.srWindow.Bottom;
	short top = csbi.srWindow.Top;

	//键盘占 7 行(1 行说明 + 6 行按键); 窗口太矮就不画, 免得把正文挤掉
	if(bottom - top < 15)
	{
		return;
	}

	//先把光标拉回键盘上方: 内容超长时(例如 WinManager 的 100 项菜单)
	//光标会被顶到窗口外, 不处理的话输入回显看不见, 键盘等于没法用
	KeepCursorAboveKeyboard();
	if(!GetConsoleScreenBufferInfo(hOut,&csbi))
	{
		return;
	}
	bottom = csbi.srWindow.Bottom;
	top = csbi.srWindow.Top;
	if(bottom - top < 15)
	{
		return;
	}

	COORD oldPos = csbi.dwCursorPosition;   //记下画之前的光标位置
	WORD normalAttr = csbi.wAttributes;

	short startY = (short)(bottom - 6);     //第 1 行是说明, 下面 6 行是按键
	short startX = (short)(left + 1);

	//------ 先把这一块清干净 ------
	//为什么必须清: 键盘画在"窗口底部", 而窗口会随正文滚动。
	//只画不清的话, 上一次画在更高位置的键盘会留在屏幕上, 和新画的叠在一起,
	//表现就是屏幕上出现两行"屏幕键盘"、按键行里有杂字。
	{
		DWORD written=0;
		int rows=7;   //1 行说明 + 6 行按键
		for(int r=0;r<rows;r++)
		{
			short ry=(short)(startY-1+r);
			if(ry<top||ry>bottom)
			{
				continue;
			}
			COORD p={left,ry};
			FillConsoleOutputCharacterA(hOut,' ',(DWORD)(right-left+1),p,&written);
			FillConsoleOutputAttribute(hOut,normalAttr,(DWORD)(right-left+1),p,&written);
		}
	}

	//------ 说明行 ------
	SetConsoleTextAttribute(hOut, FOREGROUND_INTENSITY);
	SetConsoleCursorPosition(hOut, {startX, (SHORT)(startY - 1)});
	cout << Z("屏幕键盘(点击按键, 或用实体键盘)","On-screen keyboard (click keys, or use your keyboard)");

	//------ 按键 ------
	short y = startY;
	DrawRow(ROW1, startX, y, validKeys, normalAttr); y++;
	DrawRow(ROW2, startX, y, validKeys, normalAttr); y++;
	DrawRow(ROW3, startX, y, validKeys, normalAttr); y++;
	DrawRow(ROW4, startX, y, validKeys, normalAttr); y++;
	DrawRow(ROW5, startX, y, validKeys, normalAttr); y++;
	DrawRow(ROW6, startX, y, validKeys, normalAttr);

	//------ 恢复光标, 不影响上面的正文 ------
	SetConsoleTextAttribute(hOut, normalAttr);
	SetConsoleCursorPosition(hOut, oldPos);
	(void)right;
}

//取一次鼠标点击。点中了可用的键就把键名填进 key 并返回 true。
bool VKB_Poll(string& key)
{
	if(g_isVKB != 1 || !g_mouseReady || g_hitBox.empty())
	{
		return false;
	}
	HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
	INPUT_RECORD rec;
	DWORD n = 0;
	//把队列里的鼠标事件都处理掉(不处理会越堆越多)
	while(PeekConsoleInputW(hIn, &rec, 1, &n) && n > 0)
	{
		if(!ReadConsoleInputW(hIn, &rec, 1, &n))
		{
			break;
		}
		if(rec.EventType != MOUSE_EVENT)
		{
			continue;   //键盘事件交给 GetAsyncKeyState 那条路, 这里不碰
		}
		const MOUSE_EVENT_RECORD& m = rec.Event.MouseEvent;
		if(m.dwEventFlags != 0)
		{
			continue;   //只要"按下"这一种, 移动/滚轮/双击都不要
		}
		if(!(m.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED))
		{
			continue;   //不是左键
		}
		short mx = m.dwMousePosition.X;
		short my = m.dwMousePosition.Y;
		for(size_t i = 0; i < g_hitBox.size(); i++)
		{
			const VKBKey& k = g_hitBox[i];
			if(!k.valid)
			{
				continue;   //当前页面用不到的键, 点了也不响应
			}
			if(mx >= k.x1 && mx <= k.x2 && my >= k.y1 && my <= k.y2)
			{
				key = k.name;
				return true;
			}
		}
	}
	return false;
}

//取一次鼠标点击, 但绝对不碰键盘事件
//为什么还要一个这个版本:
//  VKB_Poll 会把队列里的键盘事件也读出来丢掉(见上面那句 continue)。
//  在以前那样"键盘靠 GetAsyncKeyState 读"的模式下, 丢掉没影响;
//  但"自由输入"(PressTest("Free"))里键盘就是靠这个队列进来的,
//  丢掉就等于把用户打的字吃了。所以这个版本看到队头是键盘事件就立刻让路,
//  原样留给调用方自己去读。
bool VKB_PollMouseOnly(string& key)
{
	if(g_isVKB != 1 || !g_mouseReady || g_hitBox.empty())
	{
		return false;
	}
	HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
	INPUT_RECORD rec;
	DWORD n = 0;
	int guard = 0;
	while(PeekConsoleInputW(hIn, &rec, 1, &n) && n > 0)
	{
		//鼠标一直动的时候会堆一大堆移动事件。这里最多消费 30 条就先返回,
		//让调用方有机会处理别的事(比如读键盘), 下一轮再接着清 —— 不然会卡在这条循环里
		if(++guard > 30)
		{
			return false;
		}
		if(rec.EventType != MOUSE_EVENT)
		{
			return false;   //队头是键盘事件: 一个字节都不动, 交给调用方
		}
		if(!ReadConsoleInputW(hIn, &rec, 1, &n))
		{
			return false;
		}
		if(rec.EventType != MOUSE_EVENT)
		{
			continue;
		}
		const MOUSE_EVENT_RECORD& m = rec.Event.MouseEvent;
		if(m.dwEventFlags != 0)
		{
			continue;   //移动/滚轮/双击都不要
		}
		if(!(m.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED))
		{
			continue;   //不是左键
		}
		short mx = m.dwMousePosition.X;
		short my = m.dwMousePosition.Y;
		for(size_t i = 0; i < g_hitBox.size(); i++)
		{
			const VKBKey& k = g_hitBox[i];
			if(!k.valid)
			{
				continue;
			}
			if(mx >= k.x1 && mx <= k.x2 && my >= k.y1 && my <= k.y2)
			{
				key = k.name;
				return true;
			}
		}
	}
	return false;
}
