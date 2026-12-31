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
模块: regtest - 正则表达式测试
职责: 输入一条正则表达式和一段测试文本, 显示匹配位置、匹配内容和捕获组
说明: 用 C++ 自带的 <regex>(ECMAScript 语法), 不引第三方库。
      ECMAScript 就是 JavaScript 用的那套正则, 语法和大多数人熟悉的写法一致。
*/

#include "regtest.h"
#include <regex>

//=================== 工具 ===================
//UTF-8 → UTF-16。
//为什么整个模块要用宽字符版的正则(wregex):
//   libstdc++ 的 std::regex 是按"字节"工作的, 一个 . 只吃掉一个字节。
//   而中文在 UTF-8 里是 3 字节 —— 实测 a.c 匹配不了 "a中c", 中文场景基本不能用。
//   wregex 按 wchar_t 工作, Windows 上的 wchar_t 是 UTF-16, 一个汉字正好一个单元, . 就能正常匹配。
static wstring Utf8ToWide(const string& s)
{
	if(s.empty())
	{
		return L"";
	}
	int need=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(need<=0)
	{
		return L"";
	}
	wstring w((size_t)need,L'\0');
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],need);
	return w;
}

//UTF-16 → UTF-8(匹配结果要转回来才能显示)
static string WideToUtf8(const wstring& w)
{
	if(w.empty())
	{
		return "";
	}
	int need=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),NULL,0,NULL,NULL);
	if(need<=0)
	{
		return "";
	}
	string s((size_t)need,'\0');
	WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],need,NULL,NULL);
	return s;
}

//按"字符"截断(不切断 UTF-8 多字节序列), 超长加省略号。
//为什么不能按字节截: 中文是 3 字节, 从中间切断会显示成乱码。
static string Shorten(const string& s,size_t maxChars)
{
	string r;
	size_t chars=0;
	size_t i=0;
	while(i<s.size()&&chars<maxChars)
	{
		unsigned char c=(unsigned char)s[i];
		int len=1;
		if((c&0xE0)==0xC0)      len=2;
		else if((c&0xF0)==0xE0) len=3;
		else if((c&0xF8)==0xF0) len=4;
		if(i+(size_t)len>s.size())
		{
			len=1;
		}
		r.append(s,i,(size_t)len);
		i+=(size_t)len;
		chars++;
	}
	if(i<s.size())
	{
		r+="...";
	}
	return r;
}

//把不可见字符换成看得见的写法。
//测试文本里经常有 Tab / 换行, 直接打出来会把界面顶乱, 而且看不出到底匹配到了什么。
//⚠️ 按"字符"而不是按字节截断: 中文是 3 字节, 按字节截会切出半个汉字变成乱码。
static string ShowEscaped(const string& s,size_t maxBytes)
{
	string r;
	char buf[16];
	size_t i=0;
	while(i<s.size())
	{
		unsigned char c=(unsigned char)s[i];
		string piece;
		size_t step=1;

		if(c=='\n')       piece="\\n";
		else if(c=='\r')  piece="\\r";
		else if(c=='\t')  piece="\\t";
		else if(c==0)     piece="\\0";
		else if(c<0x20)
		{
			sprintf(buf,"\\x%02X",(unsigned)c);
			piece=buf;
		}
		else
		{
			//普通字符: 按 UTF-8 长度整块取, 绝不切开
			size_t len=1;
			if((c&0xE0)==0xC0)      len=2;
			else if((c&0xF0)==0xE0) len=3;
			else if((c&0xF8)==0xF0) len=4;
			if(i+len>s.size())
			{
				len=1;
			}
			piece=s.substr(i,len);
			step=len;
		}

		if(r.size()+piece.size()>maxBytes)
		{
			r+="...";
			break;
		}
		r+=piece;
		i+=step;
	}
	return r;
}

//正则错误码 → 人话。
//std::regex_error::what() 给的是英文短句(如 "Unexpected end of regex"),
//对中文用户不够直观, 所以两边都给: 中文解释 + 原始信息。
static string RegexErrorText(const regex_error& e)
{
	switch(e.code())
	{
		case regex_constants::error_collate:
			return Z("非法的字符类名","invalid collating element name");
		case regex_constants::error_ctype:
			return Z("非法的字符类型名","invalid character class name");
		case regex_constants::error_escape:
			return Z("转义序列不完整或不合法(反斜杠后面少东西了)",
			         "invalid or incomplete escape sequence");
		case regex_constants::error_backref:
			return Z("引用了不存在的捕获组","invalid back reference");
		case regex_constants::error_brack:
			return Z("方括号 [] 没有配对","unmatched [ or [^");
		case regex_constants::error_paren:
			return Z("圆括号 () 没有配对","unmatched ( or \\(");
		case regex_constants::error_brace:
			return Z("花括号 {} 没有配对","unmatched { or \\{");
		case regex_constants::error_badbrace:
			return Z("花括号里的次数写法不对","invalid range in {} expression");
		case regex_constants::error_range:
			return Z("字符范围写反了(比如 [z-a])","invalid character range");
		case regex_constants::error_space:
			return Z("内存不足","insufficient memory");
		case regex_constants::error_badrepeat:
			return Z("* + ? 前面没有可以重复的内容","* + ? { not preceded by valid expression");
		case regex_constants::error_complexity:
			return Z("表达式太复杂, 超出回溯上限","complexity exceeds preset limits");
		case regex_constants::error_stack:
			return Z("回溯太深, 内存栈溢出","stack overflow during backtracking");
		default:
			return Z("未知错误","unknown error");
	}
}

//=================== 界面: 语法速查 ===================
static void ShowCheatSheet()
{
	clearScreen();
	cout<<Z("正则表达式语法速查 (ECMAScript / JavaScript 写法)","Regex cheat sheet (ECMAScript / JavaScript)")<<'\n';
	cout<<"----------------------------------------"<<'\n';

	cout<<Z("字符类","Character classes")<<'\n';
	cout<<"  \\d        "<<Z("数字 0-9","digits 0-9")<<"          \\D   "<<Z("非数字","not a digit")<<'\n';
	cout<<"  \\w        "<<Z("字母/数字/下划线","letter/digit/underscore")<<"   \\W   "<<Z("非 \\w","not \\w")<<'\n';
	cout<<"  \\s        "<<Z("空白(空格 Tab 换行)","whitespace")<<"    \\S   "<<Z("非空白","not whitespace")<<'\n';
	cout<<"  .         "<<Z("任意字符(默认不含换行)","any character except newline")<<'\n';
	cout<<"  [abc]     a b c "<<Z("之一","one of")<<"           [^abc]  "<<Z("不是 a b c","not a b c")<<'\n';
	cout<<"  [a-z]     "<<Z("字母范围","letter range")<<"            [0-9a-zA-Z]  "<<Z("可以混着写","can be combined")<<'\n';
	cout<<'\n';

	cout<<Z("位置","Anchors")<<'\n';
	cout<<"  ^         "<<Z("字符串开头(开多行模式 = 每行开头)","start (or line start in multiline)")<<'\n';
	cout<<"  $         "<<Z("字符串结尾(开多行模式 = 每行结尾)","end (or line end in multiline)")<<'\n';
	cout<<"  \\b        "<<Z("单词边界","word boundary")<<'\n';
	cout<<'\n';

	cout<<Z("重复次数","Quantifiers")<<'\n';
	cout<<"  *         "<<Z("0 次或多次","zero or more")<<'\n';
	cout<<"  +         "<<Z("1 次或多次","one or more")<<'\n';
	cout<<"  ?         "<<Z("0 次或 1 次","zero or one")<<"   "<<Z("加在后面变非贪婪: *? +? ??","append for lazy: *? +? ??")<<'\n';
	cout<<"  {n}       "<<Z("正好 n 次","exactly n")<<'\n';
	cout<<"  {n,}      "<<Z("至少 n 次","at least n")<<'\n';
	cout<<"  {n,m}     "<<Z("n 到 m 次","between n and m")<<'\n';
	cout<<'\n';

	cout<<Z("分组与选择","Groups and alternation")<<'\n';
	cout<<"  (abc)     "<<Z("捕获组, 结果里会单独列出来","capturing group, listed separately in the result")<<'\n';
	cout<<"  (?:abc)   "<<Z("只分组不捕获","non-capturing group")<<'\n';
	cout<<"  a|b       "<<Z("a 或 b","a or b")<<'\n';
	cout<<'\n';

	cout<<Z("转义","Escaping")<<'\n';
	cout<<"  "<<Z("反斜杠 + 符号 = 按普通字符匹配: \\.  \\(  \\)  \\[  \\]",
	           "backslash + symbol matches it literally: \\.  \\(  \\)  \\[  \\]")<<'\n';
	cout<<"  "<<Z("例: 匹配 1.5 要写成 1\\.5, 不然 . 会匹配任意字符",
	           "e.g. to match 1.5 write 1\\.5, otherwise . matches anything")<<'\n';
	cout<<'\n';

	cout<<Z("中文和 emoji","Chinese and emoji")<<'\n';
	cout<<"  "<<Z("一个汉字算 1 个字符, . 能正常匹配它",
	           "One Chinese character counts as one unit; . matches it correctly")<<'\n';
	cout<<"  "<<Z("\\w / \\d / \\s 对汉字的表现和 JavaScript 不完全一样(本实现里 \\w 也会匹配汉字)",
	           "\\w / \\d / \\s differ from JavaScript on Chinese (in this build \\w matches Chinese too)")<<'\n';
	cout<<"  "<<Z("要匹配汉字就把字直接写进去, 例如 [一-龥]; \\x{4e00} 这种转义 <regex> 不认",
	           "To match Chinese, put the characters in directly, e.g. [一-龥]; \\x{4e00} escapes are not supported")<<'\n';
	cout<<"  "<<Z("emoji 在 UTF-16 里占 2 个单元, . 只会吃掉一半, 匹配整个 emoji 要用 .{2}",
	           "An emoji takes 2 UTF-16 units, so . only eats half; use .{2} to match a whole emoji")<<'\n';
	cout<<'\n';

	cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
	PressTest("ALL");
}

//=================== 界面: 匹配结果 ===================
static void ShowResult(const string& pattern,const string& text,
                       bool icase,bool multiline)
{
	clearScreen();
	cout<<Z("匹配结果","Match result")<<'\n';
	cout<<"----------------------------------------"<<'\n';
	cout<<Z("表达式: ","Pattern: ")<<ShowEscaped(pattern,120)<<'\n';
	cout<<Z("文本:   ","Text:    ")<<ShowEscaped(Shorten(text,60),150)<<'\n';
	cout<<'\n';

	//ECMAScript 是 <regex> 的默认语法, 也是 JavaScript 用的那套
	auto flags=regex_constants::ECMAScript;
	if(icase)
	{
		flags|=regex_constants::icase;
	}
	if(multiline)
	{
		flags|=regex_constants::multiline;
	}

	//转成宽字符再匹配(理由见 Utf8ToWide 的注释)
	wstring wp=Utf8ToWide(pattern);
	wstring wt=Utf8ToWide(text);

	wregex re;
	try
	{
		re=wregex(wp,flags);
	}
	catch(const regex_error& e)
	{
		cout<<Z("表达式有语法错误: ","Syntax error in the pattern: ")<<'\n';
		cout<<"    "<<RegexErrorText(e)<<'\n';
		cout<<"    ("<<e.what()<<")"<<'\n';
		cout<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	const int MAX_SHOW=20;    //最多显示 20 处, 免得一屏刷不完
	int count=0;

	try
	{
		//wsregex_iterator 会自动往下找, 找到末尾为止。
		//零宽匹配(比如 a*)不会死循环: 迭代器遇到长度 0 的匹配会自动前进一个字符
		for(wsregex_iterator it(wt.begin(),wt.end(),re),end;it!=end;++it)
		{
			count++;
			if(count>MAX_SHOW)
			{
				continue;   //超出上限就只数不显示
			}

			wsmatch m=*it;
			//位置/长度的单位是 UTF-16 单元: 一个汉字算 1, 一个 emoji 算 2
			cout<<Z("[","[ ")<<count<<Z("] 位置 ","]  at ")<<(long long)m.position(0)
			    <<Z("  长度 ","  length ")<<(long long)m.length(0)<<'\n';
			cout<<"    "<<ShowEscaped(WideToUtf8(m.str(0)),300)<<'\n';

			//捕获组: m[0] 是整个匹配, 从 1 开始才是用户写的括号
			if(m.size()>1)
			{
				for(size_t g=1;g<m.size();g++)
				{
					cout<<"    "<<Z("组","group ")<<g<<": ";
					if(m[g].matched)
					{
						cout<<ShowEscaped(WideToUtf8(m[g].str()),200);
					}
					else
					{
						cout<<Z("(这个分支没参与匹配)","(did not participate)");
					}
					cout<<'\n';
				}
			}
			cout<<'\n';
		}
	}
	catch(const regex_error& e)
	{
		//极端情况下匹配过程本身也会抛(回溯爆栈)
		cout<<Z("匹配过程中出错: ","Error while matching: ")<<e.what()<<'\n';
		cout<<'\n'<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	if(count==0)
	{
		cout<<Z("没有匹配到任何内容。","No matches.")<<'\n';
		cout<<Z("检查一下: 表达式里的反斜杠是不是被输入法吃掉了, 或者换个更简单的写法试试。",
		       "Check whether backslashes were swallowed by the IME, or try a simpler pattern.")<<'\n';
	}
	else
	{
		cout<<Z("共找到 ","Found ")<<count<<Z(" 处匹配"," match(es)")<<'\n';
		if(count>MAX_SHOW)
		{
			cout<<Z("(只显示前 ","(only the first ")<<MAX_SHOW<<Z(" 处)",")")<<'\n';
		}
	}

	cout<<'\n'<<Z("按任意键返回...","Press any key to return...")<<'\n';
	PressTest("ALL");
}

//=================== 主界面 ===================
void regtest_main()
{
	string pattern;
	string text;
	bool icase=false;
	bool multiline=false;

	while(true)
	{
		clearScreen();
		cout<<Z("正则表达式测试","Regex tester")<<'\n';
		cout<<"----------------------------------------"<<'\n';

		//当前表达式
		cout<<Z("表达式: ","Pattern: ");
		if(pattern.empty())
		{
			cout<<Z("(还没输入)","(empty)");
		}
		else
		{
			cout<<ShowEscaped(pattern,100);
		}
		cout<<'\n';

		//当前文本
		cout<<Z("文本:   ","Text:    ");
		if(text.empty())
		{
			cout<<Z("(还没输入)","(empty)");
		}
		else
		{
			cout<<ShowEscaped(Shorten(text,50),120);
		}
		cout<<'\n';

		//选项
		cout<<Z("选项:   忽略大小写[","Options: ignore case [");
		cout<<(icase?Z("开","on"):Z("关","off"));
		cout<<Z("]  多行模式[","]  multiline [");
		cout<<(multiline?Z("开","on"):Z("关","off"));
		cout<<"]"<<'\n';

		cout<<'\n';
		cout<<Z("1.修改表达式","1. Edit pattern")<<'\n';
		cout<<Z("2.修改文本","2. Edit text")<<'\n';
		cout<<Z("3.忽略大小写 (切换)","3. Toggle ignore case")<<'\n';
		cout<<Z("4.多行模式 (切换)","4. Toggle multiline")<<'\n';
		cout<<Z("5.执行匹配","5. Run match")<<'\n';
		cout<<Z("6.语法速查","6. Cheat sheet")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';
		cout<<'\n';
		cout<<Z("请选择: ","Your choice: ");

		string c=PressTest("0 1 2 3 4 5 6");

		if(c=="0")
		{
			return;
		}

		if(c=="1")
		{
			clearScreen();
			cout<<Z("输入正则表达式","Enter the pattern")<<'\n';
			cout<<"----------------------------------------"<<'\n';
			cout<<Z("直接打字就行; 反斜杠 \\ 在回车键上方那个键(Shift+\\ 不用按, 反斜杠本身在它上面)",
			       "Just type. The backslash key sits above Enter on most layouts")<<'\n';
			cout<<Z("Ctrl+V 可以粘贴; 直接回车 = 取消修改","Ctrl+V pastes; press Enter alone to cancel")<<'\n';
			cout<<'\n';
			string s=PressTest("Free");
			if(!s.empty())
			{
				pattern=s;
			}
			continue;
		}

		if(c=="2")
		{
			clearScreen();
			cout<<Z("输入测试文本","Enter the test text")<<'\n';
			cout<<"----------------------------------------"<<'\n';
			cout<<Z("多行文本请用 Ctrl+V 粘贴 —— 回车是确认键, 直接打字输不了换行",
			       "Paste multi-line text with Ctrl+V; Enter confirms, so newlines cannot be typed here")<<'\n';
			cout<<Z("直接回车 = 取消修改","Press Enter alone to cancel")<<'\n';
			cout<<'\n';
			string s=PressTest("Free");
			if(!s.empty())
			{
				//剪贴板里的换行是 CRLF, 统一成 LF。
				//不统一的话多行模式下 $ 后面会多出一个看不见的 \r, 匹配位置会错位。
				string t;
				for(size_t i=0;i<s.size();i++)
				{
					if(s[i]=='\r')
					{
						if(i+1<s.size()&&s[i+1]=='\n')
						{
							continue;   //\r\n 里的 \r 扔掉
						}
						t+='\n';        //单独的 \r(老 Mac 换行) 转成 \n
					}
					else
					{
						t+=s[i];
					}
				}
				text=t;
			}
			continue;
		}

		if(c=="3")
		{
			icase=!icase;
			continue;
		}
		if(c=="4")
		{
			multiline=!multiline;
			continue;
		}

		if(c=="5")
		{
			if(pattern.empty())
			{
				clearScreen();
				cout<<Z("还没有输入正则表达式。","No pattern entered yet.")<<'\n';
				Sleep(1200);
				continue;
			}
			if(text.empty())
			{
				clearScreen();
				cout<<Z("还没有输入测试文本。","No test text entered yet.")<<'\n';
				Sleep(1200);
				continue;
			}
			ShowResult(pattern,text,icase,multiline);
			continue;
		}

		if(c=="6")
		{
			ShowCheatSheet();
			continue;
		}
	}
}
