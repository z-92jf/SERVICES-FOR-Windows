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
模块: texttools - 文本处理套件
职责: 具体实现见 texttools.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "texttools.h"
using namespace std;

//=================== UTF-8 / 文本小工具 ===================

//读一个 UTF-8 字符, 成功时 cp 为码点并让 i 前进
static bool TtDecode(const string& s,size_t& i,unsigned int& cp)
{
	if(i>=s.size())
	{
		return false;
	}
	unsigned char c=(unsigned char)s[i];
	size_t len=1;
	unsigned int v=0;
	if(c<0x80)
	{
		cp=c;
		i+=1;
		return true;
	}
	else if((c&0xE0)==0xC0)
	{
		len=2;
		v=c&0x1F;
	}
	else if((c&0xF0)==0xE0)
	{
		len=3;
		v=c&0x0F;
	}
	else if((c&0xF8)==0xF0)
	{
		len=4;
		v=c&0x07;
	}
	else
	{
		return false;
	}
	if(i+len>s.size())
	{
		return false;
	}
	for(size_t k=1;k<len;k++)
	{
		unsigned char cc=(unsigned char)s[i+k];
		if((cc&0xC0)!=0x80)
		{
			return false;
		}
		v=(v<<6)|(cc&0x3F);
	}
	cp=v;
	i+=len;
	return true;
}

static void TtAppend(string& out,unsigned int cp)
{
	if(cp<0x80)
	{
		out+=(char)cp;
	}
	else if(cp<0x800)
	{
		out+=(char)(0xC0|(cp>>6));
		out+=(char)(0x80|(cp&0x3F));
	}
	else if(cp<0x10000)
	{
		out+=(char)(0xE0|(cp>>12));
		out+=(char)(0x80|((cp>>6)&0x3F));
		out+=(char)(0x80|(cp&0x3F));
	}
	else
	{
		out+=(char)(0xF0|(cp>>18));
		out+=(char)(0x80|((cp>>12)&0x3F));
		out+=(char)(0x80|((cp>>6)&0x3F));
		out+=(char)(0x80|(cp&0x3F));
	}
}

static size_t TtCharCount(const string& s)
{
	size_t n=0;
	for(size_t i=0;i<s.size();i++)
	{
		if(((unsigned char)s[i]&0xC0)!=0x80)
		{
			n++;
		}
	}
	return n;
}

static size_t TtNoSpaceCount(const string& s)
{
	size_t n=0;
	for(size_t i=0;i<s.size();i++)
	{
		char c=s[i];
		if(c==' '||c=='\t'||c=='\r'||c=='\n')
		{
			continue;
		}
		if(((unsigned char)c&0xC0)!=0x80)
		{
			n++;
		}
	}
	return n;
}

static string TtToUpper(const string& s)
{
	string r=s;
	for(size_t i=0;i<r.size();i++)
	{
		if(r[i]>='a'&&r[i]<='z')
		{
			r[i]=(char)(r[i]-'a'+'A');
		}
	}
	return r;
}

static string TtToLower(const string& s)
{
	string r=s;
	for(size_t i=0;i<r.size();i++)
	{
		if(r[i]>='A'&&r[i]<='Z')
		{
			r[i]=(char)(r[i]-'A'+'a');
		}
	}
	return r;
}

//按行拆开(去掉 \r); 末尾的换行不算多一行
static vector<string> TtSplitLines(const string& s)
{
	vector<string> lines;
	if(s.empty())
	{
		return lines;
	}
	size_t start=0;
	while(start<=s.size())
	{
		size_t nl=s.find('\n',start);
		string line;
		if(nl==string::npos)
		{
			line=s.substr(start);
			start=s.size()+1;
		}
		else
		{
			line=s.substr(start,nl-start);
			start=nl+1;
		}
		if(!line.empty()&&line[line.size()-1]=='\r')
		{
			line.erase(line.size()-1);
		}
		lines.push_back(line);
		if(nl==string::npos)
		{
			break;
		}
	}
	if(!s.empty()&&s[s.size()-1]=='\n'&&!lines.empty()&&lines.back().empty())
	{
		lines.pop_back();
	}
	return lines;
}

static string TtJoinLines(const vector<string>& lines)
{
	string r;
	for(size_t i=0;i<lines.size();i++)
	{
		if(i>0)
		{
			r+='\n';
		}
		r+=lines[i];
	}
	return r;
}

static string TtDedupLines(const string& s)
{
	vector<string> lines=TtSplitLines(s);
	vector<string> out;
	set<string> seen;
	for(size_t i=0;i<lines.size();i++)
	{
		if(seen.insert(lines[i]).second)
		{
			out.push_back(lines[i]);
		}
	}
	return TtJoinLines(out);
}

static string TtSortLines(const string& s)
{
	vector<string> lines=TtSplitLines(s);
	sort(lines.begin(),lines.end());
	return TtJoinLines(lines);
}

static string TtDropEmptyLines(const string& s)
{
	vector<string> lines=TtSplitLines(s);
	vector<string> out;
	for(size_t i=0;i<lines.size();i++)
	{
		if(!lines[i].empty())
		{
			out.push_back(lines[i]);
		}
	}
	return TtJoinLines(out);
}

static string TtFullToHalf(const string& s)
{
	string out;
	size_t i=0;
	while(i<s.size())
	{
		size_t old=i;
		unsigned int cp=0;
		if(!TtDecode(s,i,cp))
		{
			//坏字节原样带过去, 不把后面的内容吃掉
			out+=s[old];
			i=old+1;
			continue;
		}
		if(cp>=0xFF01&&cp<=0xFF5E)
		{
			cp-=0xFEE0;   //全角 ASCII 区
		}
		else if(cp==0x3000)
		{
			cp=0x20;      //全角空格
		}
		TtAppend(out,cp);
	}
	return out;
}

static string TtReplaceAll(string s,const string& from,const string& to,size_t& count)
{
	count=0;
	if(from.empty())
	{
		return s;
	}
	size_t pos=0;
	while(true)
	{
		pos=s.find(from,pos);
		if(pos==string::npos)
		{
			break;
		}
		s.replace(pos,from.size(),to);
		pos+=to.size();
		count++;
	}
	return s;
}

//预览过长的结果时只显示前面一部分, 且不切在汉字中间
static string TtPreview(const string& s)
{
	static const size_t LIMIT=6000;
	if(s.size()<=LIMIT)
	{
		return s;
	}
	size_t cut=LIMIT;
	while(cut>0&&((unsigned char)s[cut]&0xC0)==0x80)
	{
		cut--;
	}
	string r=s.substr(0,cut);
	r+="\n";
	r+=Z("... (结果较长, 只显示前 6000 字节, 共 ","... (result is long; showing the first 6000 bytes of ");
	r+=to_string(s.size());
	r+=Z(" 字节; 完整内容已是当前文本)"," bytes; the full text is now the current text)");
	return r;
}

static void TtWaitKey()
{
	cout<<'\n'<<Z("按任意键返回","Press any key to return")<<'\n';
	PressTest();
}

static void TtApply(string& text,const string& result)
{
	text=result;
	clearScreen();
	cout<<Z("处理结果","Result")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<TtPreview(text)<<'\n';
	cout<<'\n'<<Z("结果已设为当前文本, 可继续处理。","The result is now the current text; you can keep processing it.")<<'\n';
	TtWaitKey();
}

//=================== 界面 ===================

void texttools_main()
{
	string text;

	while(true)
	{
		clearScreen();
		cout<<Z("文本处理套件","Text toolkit")<<'\n';
		cout<<"-----------------------------"<<'\n';
		if(text.empty())
		{
			cout<<Z("当前文本: (未输入)","Current text: (empty)")<<'\n';
		}
		else
		{
			cout<<Z("当前文本: ","Current text: ")<<TtCharCount(text)<<Z(" 字符 / "," chars / ")
			    <<TtSplitLines(text).size()<<Z(" 行 / "," lines / ")<<text.size()<<Z(" 字节"," bytes")<<'\n';
		}
		cout<<'\n';
		cout<<Z("1.输入文本（剪贴板 / 手动）","1. Enter text (clipboard / typing)")<<'\n';
		cout<<Z("2.大小写转换","2. Change case")<<'\n';
		cout<<Z("3.行去重","3. Remove duplicate lines")<<'\n';
		cout<<Z("4.行排序（升序）","4. Sort lines (ascending)")<<'\n';
		cout<<Z("5.去掉空行","5. Remove empty lines")<<'\n';
		cout<<Z("6.全角转半角","6. Full-width to half-width")<<'\n';
		cout<<Z("7.查找替换","7. Find and replace")<<'\n';
		cout<<Z("8.字数统计","8. Count characters")<<'\n';
		cout<<Z("9.复制当前文本到剪贴板","9. Copy current text to clipboard")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string op=PressTest("0 1 2 3 4 5 6 7 8 9");
		if(op=="0")
		{
			clearScreen();
			return;
		}

		if(op=="1")
		{
			clearScreen();
			cout<<Z("输入文本","Enter text")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("1.从剪贴板读取","1. Read from the clipboard")<<'\n';
			cout<<Z("2.手动输入（单行）","2. Type text (one line)")<<'\n';
			cout<<Z("0.返回","0. Back")<<'\n';
			ccb();
			string src=PressTest("0 1 2");
			if(src=="1")
			{
				string s=ReadFromClipboard();
				if(s.empty())
				{
					cout<<'\n'<<Z("剪贴板里没有文本。","The clipboard holds no text.")<<'\n';
					TtWaitKey();
				}
				else
				{
					text=s;
					cout<<'\n'<<Z("已读取 ","Read ")<<text.size()<<Z(" 字节。"," bytes.")<<'\n';
					TtWaitKey();
				}
			}
			else if(src=="2")
			{
				cout<<'\n'<<Z("输入一行文本（直接回车放弃）","Type one line (Enter to cancel)")<<'\n';
				cout<<Z("文本: ","Text: ");
				string s=PressTest("Free");
				if(s.empty())
				{
					continue;
				}
				text=s;
				cout<<'\n'<<Z("已输入 ","Entered ")<<text.size()<<Z(" 字节。"," bytes.")<<'\n';
				TtWaitKey();
			}
			continue;
		}

		if(op=="9")
		{
			clearScreen();
			if(text.empty())
			{
				cout<<Z("当前文本为空, 没有内容可复制。","The current text is empty; nothing to copy.")<<'\n';
			}
			else if(CopyToClipboard(text))
			{
				cout<<Z("已复制当前文本到剪贴板。","Current text copied to the clipboard.")<<'\n';
			}
			else
			{
				cout<<Z("复制失败, 剪贴板被其它程序占用。","Copy failed; the clipboard is busy.")<<'\n';
			}
			TtWaitKey();
			continue;
		}

		//以下是需要文本的操作
		if(text.empty())
		{
			clearScreen();
			cout<<Z("还没有输入文本, 请先选 1 输入。","No text yet; choose 1 to enter some first.")<<'\n';
			TtWaitKey();
			continue;
		}

		if(op=="2")
		{
			clearScreen();
			cout<<Z("大小写转换","Change case")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("1.全部转大写","1. UPPERCASE")<<'\n';
			cout<<Z("2.全部转小写","2. lowercase")<<'\n';
			cout<<Z("0.返回","0. Back")<<'\n';
			cout<<'\n'<<Z("只转换英文字母, 汉字和其它字符不变。","Only English letters are changed.")<<'\n';
			ccb();
			string cs=PressTest("0 1 2");
			if(cs=="1")
			{
				TtApply(text,TtToUpper(text));
			}
			else if(cs=="2")
			{
				TtApply(text,TtToLower(text));
			}
			continue;
		}
		if(op=="3")
		{
			TtApply(text,TtDedupLines(text));
			continue;
		}
		if(op=="4")
		{
			TtApply(text,TtSortLines(text));
			continue;
		}
		if(op=="5")
		{
			TtApply(text,TtDropEmptyLines(text));
			continue;
		}
		if(op=="6")
		{
			TtApply(text,TtFullToHalf(text));
			continue;
		}
		if(op=="7")
		{
			clearScreen();
			cout<<Z("查找替换","Find and replace")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("输入要查找的文字","Find")<<Z(": ",": ");
			string from=PressTest("Free");
			if(from.empty())
			{
				cout<<'\n'<<Z("没有输入查找内容, 已取消。","Nothing entered; cancelled.")<<'\n';
				TtWaitKey();
				continue;
			}
			cout<<'\n'<<Z("替换为(留空 = 删除找到的文字)","Replace with (empty = delete)")<<Z(": ",": ");
			string to=PressTest("Free");
			size_t count=0;
			string result=TtReplaceAll(text,from,to,count);
			text=result;
			clearScreen();
			cout<<Z("处理结果","Result")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<TtPreview(text)<<'\n';
			cout<<'\n'<<Z("共替换 ","Replaced ")<<count<<Z(" 处。"," occurrence(s).")<<'\n';
			cout<<Z("结果已设为当前文本, 可继续处理。","The result is now the current text; you can keep processing it.")<<'\n';
			TtWaitKey();
			continue;
		}
		if(op=="8")
		{
			clearScreen();
			cout<<Z("字数统计","Character count")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("字符数(含空白): ","Characters (incl. whitespace): ")<<TtCharCount(text)<<'\n';
			cout<<Z("字符数(不含空白): ","Characters (excl. whitespace): ")<<TtNoSpaceCount(text)<<'\n';
			cout<<Z("行数: ","Lines: ")<<TtSplitLines(text).size()<<'\n';
			cout<<Z("字节数(UTF-8): ","Bytes (UTF-8): ")<<text.size()<<'\n';
			TtWaitKey();
			continue;
		}
	}
}
