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

/*
模块: base64 - Base64 编码解码工具
职责: 提供 Base64 编码和解码功能
说明: 全部按"字节"处理, 所以汉字 / emoji / 数字 / 字母 / 任意文本都能正确编解码
 */

#include "base64.h"

/*具体步骤：(编码)
1.用户输入字符串如abcd
2.将字符串每一位对应的ascll码取出，将ascll码转换为二进制（每个字母8位，不够的在前面补零）
3.将所有二进制数拼接起来，得到一个长的二进制串
4.将长的二进制串每6位一组分割，得到若干个6位二进制数
5.将每个6位二进制数转换为十进制数，得到若干个十进制数
6.将每个十进制数作为索引，从Base64字符表中取出对应的字符，拼接起来得到最终的Base64编码字符串
7.如果原始字符串的长度不是3的倍数，则在编码后的字符串末尾添加一个或两个等号（=）作为填充，使得编码后的字符串长度为4的倍数
如何补充=号？
1.把最后剩下的不满24位的二进制串（如d只有8位）补满24位，补0
2.将补满的24位二进制串每6位一组分割
3.将每个6位二进制数转换为十进制数，得到若干个十进制数
4.将每个十进制数作为索引，从Base64字符表中取出对应的字符，拼接起来得到最终的Base64编码字符串
5.根据原始字符串的长度，确定需要在编码后的字符串末尾添加一个或两个等号（=）作为填充，使得编码后的字符串长度为4的倍数
     ↑注意：以d为实例，最后会变成ZAAA，但是后两个A是补0的，所以要去掉，最后变成ZA==，所以d的Base64编码是ZA==

补充说明(为什么汉字和 emoji 也能正确编码):
Base64 的标准从头到尾都是"三个字节一组", 它根本不知道什么是字符。
一个汉字在 UTF-8 里是 3 个字节, 一个 emoji 是 4 个字节, 数字字母是 1 个字节 ——
只要老老实实按字节取、按字节拼, 出来的结果天然就是对的, 不需要为它们做任何特殊处理。
反过来说, 如果按"字符"去取(一个汉字当一个单位), 那就全错了。
*/

//=================== Base64 字符表 ===================
//64 个字符, 下标就是 6 位二进制数对应的十进制值(0~63)
static const char B64_TABLE[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

//反查表: 字符 -> 0~63; -1 表示这个字符不属于 Base64
static int g_b64Val[256];
static bool g_b64Ready=false;

static void InitB64Table()
{
	if(g_b64Ready)
	{
		return;
	}
	for(int i=0;i<256;i++)
	{
		g_b64Val[i]=-1;
	}
	for(int i=0;i<64;i++)
	{
		g_b64Val[(unsigned char)B64_TABLE[i]]=i;
	}
	//顺便认 URL-safe 变体: 网址里 + 和 / 会被替换成 - 和 _
	//这样从浏览器地址栏拷来的串也能直接解
	g_b64Val[(unsigned char)'-']=62;
	g_b64Val[(unsigned char)'_']=63;
	g_b64Ready=true;
}

//=================== 编码 ===================
//把一段原始字节编成 Base64 字符串
string Base64Encode(const string& raw)
{
	string out;
	int n=(int)raw.size();
	out.reserve(((n+2)/3)*4);   //每 3 字节出 4 个字符, 先把容量留够

	for(int i=0;i<n;i+=3)
	{
		//取出这一组的 3 个字节; 不够的按 0 补(后面再用 = 顶掉)
		unsigned int b0=(unsigned char)raw[i];
		unsigned int b1=0;
		unsigned int b2=0;
		int remain=n-i;                    //这一组还剩下几个真实字节(1~3)
		if(remain>1)
		{
			b1=(unsigned char)raw[i+1];
		}
		if(remain>2)
		{
			b2=(unsigned char)raw[i+2];
		}

		//24 位拼成一个整数, 再每 6 位取一段
		unsigned int block=(b0<<16)|(b1<<8)|b2;

		out+=(char)B64_TABLE[(block>>18)&0x3F];
		out+=(char)B64_TABLE[(block>>12)&0x3F];

		//只剩 1 个字节: 第 3、4 个字符没有真实数据, 用 == 顶掉
		if(remain>1)
		{
			out+=(char)B64_TABLE[(block>>6)&0x3F];
		}
		else
		{
			out+='=';
		}
		if(remain>2)
		{
			out+=(char)B64_TABLE[block&0x3F];
		}
		else
		{
			out+='=';
		}
	}
	return out;
}

//=================== 解码 ===================
//把 Base64 字符串解回原始字节
//ok 用来告诉调用方成不成功(空结果本身也可能是合法的, 比如原文就是空)
string Base64Decode(const string& text,bool& ok)
{
	InitB64Table();
	ok=false;
	string out="";

	//先把空白剔掉: 很多地方导出的 Base64 会每 76 个字符折一次行,
	//直接按原样算会被换行符打断
	string clean;
	clean.reserve(text.size());
	int pad=0;
	for(int i=0;i<(int)text.size();i++)
	{
		unsigned char c=(unsigned char)text[i];
		if(c==' '||c=='\t'||c=='\r'||c=='\n')
		{
			continue;
		}
		if(c=='=')
		{
			pad++;
			continue;
		}
		if(g_b64Val[c]<0)
		{
			return out;      //有不属于 Base64 的字符, 直接判失败
		}
		clean+=(char)c;
	}

	if(clean.empty())
	{
		return out;          //全是空白或全是 =, 不算有效内容
	}
	if(pad>2)
	{
		return out;          //最多两个填充符
	}
	if(clean.size()%4==1)
	{
		return out;          //长度模 4 余 1 是不可能的组合
	}

	unsigned int block=0;
	int group=0;             //当前攒了几个 6 位组

	for(int i=0;i<(int)clean.size();i++)
	{
		block=(block<<6)|(unsigned int)g_b64Val[(unsigned char)clean[i]];
		group++;
		if(group==4)
		{
			out+=(char)((block>>16)&0xFF);
			out+=(char)((block>>8)&0xFF);
			out+=(char)(block&0xFF);
			block=0;
			group=0;
		}
	}

	//末尾不足 4 个的残组: 2 个字符还原 1 字节, 3 个字符还原 2 字节
	if(group==2)
	{
		block<<=12;
		out+=(char)((block>>16)&0xFF);
	}
	else if(group==3)
	{
		block<<=6;
		out+=(char)((block>>16)&0xFF);
		out+=(char)((block>>8)&0xFF);
	}

	ok=true;
	return out;
}

//=================== 判断一段字节能不能当文本显示 ===================
//用途: 解码结果可能是图片/压缩包之类的二进制, 直接 cout 会往屏幕上刷一堆乱码,
//      把整个界面冲掉。所以先验一下: 是合法 UTF-8 才按文字显示, 否则改成十六进制。
static bool IsValidUtf8(const string& s)
{
	int i=0;
	int n=(int)s.size();
	while(i<n)
	{
		unsigned char c=(unsigned char)s[i];
		int more=0;                 //这个字符后面还要跟几个字节

		if(c<0x80)                  //0xxxxxxx: 普通 ASCII
		{
			i++;
			continue;
		}
		else if((c&0xE0)==0xC0)     //110xxxxx: 2 字节
		{
			more=1;
			if(c<0xC2)              //C0 / C1 是"过长编码", 不合法
			{
				return false;
			}
		}
		else if((c&0xF0)==0xE0)     //1110xxxx: 3 字节(汉字在这里)
		{
			more=2;
		}
		else if((c&0xF8)==0xF0)     //11110xxx: 4 字节(emoji 在这里)
		{
			more=3;
			if(c>0xF4)              //超出 Unicode 最大码位
			{
				return false;
			}
		}
		else
		{
			return false;           //落单的后续字节, 或非法的起始字节
		}

		if(i+more>=n)
		{
			return false;           //被截断了
		}
		for(int k=1;k<=more;k++)
		{
			if((((unsigned char)s[i+k])&0xC0)!=0x80)
			{
				return false;       //后续字节必须是 10xxxxxx
			}
		}
		i+=more+1;
	}
	return true;
}

//=================== 十六进制显示 ===================
//把字节串转成 "E4 BD A0" 这种形式, 用于展示二进制结果
static string BytesToHex(const string& s)
{
	static const char* HEX="0123456789ABCDEF";
	string out;
	for(int i=0;i<(int)s.size();i++)
	{
		if(i>0)
		{
			out+=' ';
		}
		unsigned char c=(unsigned char)s[i];
		out+=HEX[c>>4];
		out+=HEX[c&0x0F];
	}
	return out;
}

//=================== 界面: 编码 ===================
void base64_encode()
{
	clearScreen();
	cout<<Z("Base64 编码","Base64 Encode")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<Z("可以编码任何内容: 汉字、emoji、标点、数字、字母","Anything can be encoded: Chinese, emoji, punctuation, digits, letters")<<'\n';
	cout<<Z("用输入法直接打字即可; 也可以点下面的内置键盘, 或者 Ctrl+V 粘贴","Type with your IME, click the on-screen keyboard, or press Ctrl+V to paste")<<'\n';
	cout<<'\n';

	//"Free" = 自由输入: 走控制台输入事件, 汉字和 emoji 都能进来
	string raw=PressTest("Free");

	if(raw.empty())
	{
		cout<<'\n'<<Z("没有输入任何内容。","Nothing was entered.")<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	string result=Base64Encode(raw);

	cout<<'\n';
	cout<<Z("原始内容: ","Original: ")<<raw<<'\n';
	cout<<Z("原始长度: ","Length: ")<<raw.size()<<Z(" 字节"," bytes")<<'\n';
	cout<<'\n';
	cout<<Z("Base64 结果:","Base64 result:")<<'\n';
	cout<<result<<'\n';
	cout<<'\n';
	cout<<Z("1. 复制结果到剪贴板    0. 返回","1. Copy result to clipboard    0. Back")<<'\n';

	string c=PressTest("0 1");
	if(c=="1")
	{
		if(CopyToClipboard(result))
		{
			cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
		}
		else
		{
			cout<<Z("复制失败:剪贴板被别的程序占用了, 请稍后再试。","Copy failed: the clipboard is in use. Try again.")<<'\n';
		}
		Sleep(1200);
	}
}

//=================== 界面: 解码 ===================
void base64_decode()
{
	clearScreen();
	cout<<Z("Base64 解码","Base64 Decode")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<Z("请粘贴或输入 Base64 字符串","Paste or type the Base64 string")<<'\n';
	cout<<Z("可以带空格和换行, 会自动忽略","Spaces and line breaks are ignored")<<'\n';
	cout<<'\n';

	string text=PressTest("Free");

	if(text.empty())
	{
		cout<<'\n'<<Z("没有输入任何内容。","Nothing was entered.")<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	bool ok=false;
	string raw=Base64Decode(text,ok);

	cout<<'\n';
	if(!ok)
	{
		cout<<Z("这不是有效的 Base64: 含有非法字符, 或者长度/填充不对。",
		        "This is not valid Base64: invalid characters, or the length/padding is wrong.")<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	cout<<Z("解码结果: ","Decoded: ")<<raw.size()<<Z(" 字节"," bytes")<<'\n';
	cout<<'\n';

	if(raw.empty())
	{
		cout<<Z("(空内容)","(empty)")<<'\n';
		cout<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
		return;
	}

	if(IsValidUtf8(raw))
	{
		//是合法文本(汉字/emoji/字母数字都算), 直接显示
		cout<<raw<<'\n';
		cout<<'\n';
		cout<<Z("1. 复制结果到剪贴板    0. 返回","1. Copy result to clipboard    0. Back")<<'\n';
		string c=PressTest("0 1");
		if(c=="1")
		{
			if(CopyToClipboard(raw))
			{
				cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
			}
			else
			{
				cout<<Z("复制失败:剪贴板被别的程序占用了, 请稍后再试。","Copy failed: the clipboard is in use. Try again.")<<'\n';
			}
			Sleep(1200);
		}
	}
	else
	{
		//不是文本(可能是图片/压缩包/加密数据), 用十六进制看, 免得刷一屏乱码
		cout<<Z("内容不是文本, 以十六进制显示:","Content is not text; showing hex:")<<'\n';
		cout<<BytesToHex(raw)<<'\n';
		cout<<'\n';
		cout<<Z("按任意键返回...","Press any key to return...")<<'\n';
		PressTest("ALL");
	}
}

//=================== 界面: 主菜单 ===================
void base64_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("Base64 编解码工具","Base64 Encode/Decode Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("完全按字节处理, 汉字 / emoji / 数字 / 字母 / 任意文本都能正确编解码",
		        "Works on raw bytes, so Chinese / emoji / digits / letters / any text are handled correctly")<<'\n';
		cout<<'\n';
		cout<<Z("1. Base64 编码","1. Base64 Encode")<<'\n';
		cout<<Z("2. Base64 解码","2. Base64 Decode")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string choose=PressTest("0 1 2");
		if(choose=="0")
		{
			clearScreen();
			return;
		}
		if(choose=="1")
		{
			base64_encode();
			continue;
		}
		if(choose=="2")
		{
			base64_decode();
			continue;
		}
	}
}
