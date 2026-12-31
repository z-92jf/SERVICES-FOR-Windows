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
模块: textcodec - 文本编码 / 换行符转换
职责: UTF-8 / GBK / UTF-16LE / UTF-16BE 互转, CRLF / LF / CR 换行符转换
说明: 设计取舍写在 textcodec.h 的文件头注释里, 这里只写实现。
 */

#include "textcodec.h"

//这一整块都建立在"Windows 的 wchar_t 是 16 位"这个前提上
static_assert(sizeof(wchar_t)==2,"本模块假设 wchar_t 为 16 位(UTF-16)");

//=================== 基础: UTF-8 <-> UTF-16 ===================

//UTF-8 字节 -> wstring
//失败(遇到非法 UTF-8 序列)返回 false
static bool Utf8ToWide(const string& s,wstring& w)
{
	w.clear();
	if(s.empty())
	{
		return true;
	}
	int need=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.c_str(),(int)s.size(),NULL,0);
	if(need<=0)
	{
		return false;
	}
	w.assign((size_t)need,L'\0');
	int got=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.c_str(),(int)s.size(),&w[0],need);
	if(got<=0)
	{
		w.clear();
		return false;
	}
	w.resize((size_t)got);
	return true;
}

//wstring -> UTF-8 字节
//UTF-8 能表示全部 Unicode, 所以这里不存在"表示不了"的情况, 不带 WC_NO_BEST_FIT_CHARS
static bool WideToUtf8(const wstring& w,string& s)
{
	s.clear();
	if(w.empty())
	{
		return true;
	}
	int need=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),NULL,0,NULL,NULL);
	if(need<=0)
	{
		return false;
	}
	s.assign((size_t)need,'\0');
	int got=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&s[0],need,NULL,NULL);
	if(got<=0)
	{
		s.clear();
		return false;
	}
	s.resize((size_t)got);
	return true;
}

//=================== BOM ===================

#define TE_BOM_NONE     0
#define TE_BOM_UTF8     1
#define TE_BOM_UTF16LE  2
#define TE_BOM_UTF16BE  3

//剥掉开头的 BOM, 返回 BOM 类型; out 是剥完的正文
//说明: 顺序有讲究 —— 先判 3 字节的 UTF-8 BOM, 再判 2 字节的 UTF-16 BOM,
//      这样 EF BB BF 不会被误判, FF FE / FE FF 也不会被 GBK 内容顶掉。
static int StripBom(const string& in,string& out)
{
	out=in;
	if(in.size()>=3
	   &&(unsigned char)in[0]==0xEF
	   &&(unsigned char)in[1]==0xBB
	   &&(unsigned char)in[2]==0xBF)
	{
		out=in.substr(3);
		return TE_BOM_UTF8;
	}
	if(in.size()>=2&&(unsigned char)in[0]==0xFF&&(unsigned char)in[1]==0xFE)
	{
		out=in.substr(2);
		return TE_BOM_UTF16LE;
	}
	if(in.size()>=2&&(unsigned char)in[0]==0xFE&&(unsigned char)in[1]==0xFF)
	{
		out=in.substr(2);
		return TE_BOM_UTF16BE;
	}
	return TE_BOM_NONE;
}

//=================== 解码 / 编码 ===================

//把一段字节按 enc 解码成 wstring
static bool DecodeBytes(const string& in,int enc,wstring& w,string& err)
{
	w.clear();
	err.clear();

	if(enc==TE_UTF16LE)
	{
		if(in.size()%2!=0)
		{
			err=Z("数据长度是奇数, 不是完整的 UTF-16","the byte count is odd, so this is not valid UTF-16");
			return false;
		}
		w.assign(in.size()/2,L'\0');
		if(!in.empty())
		{
			memcpy(&w[0],in.data(),in.size());
		}
		return true;
	}

	if(enc==TE_UTF16BE)
	{
		if(in.size()%2!=0)
		{
			err=Z("数据长度是奇数, 不是完整的 UTF-16","the byte count is odd, so this is not valid UTF-16");
			return false;
		}
		w.assign(in.size()/2,L'\0');
		for(size_t i=0;i<w.size();i++)
		{
			unsigned char hi=(unsigned char)in[i*2];
			unsigned char lo=(unsigned char)in[i*2+1];
			w[i]=(wchar_t)((hi<<8)|lo);
		}
		return true;
	}

	UINT cp=(enc==TE_GBK)?936:CP_UTF8;
	if(in.empty())
	{
		return true;
	}
	//MB_ERR_INVALID_CHARS: 遇到非法序列直接报错, 而不是悄悄跳过。
	//对 UTF-8 尤其重要 —— 不校验的话 GBK 数据会被当成"合法但错乱"的 UTF-8 全部吞下去。
	int need=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,in.c_str(),(int)in.size(),NULL,0);
	if(need<=0)
	{
		err=(enc==TE_GBK)
		    ?Z("这段数据不是合法的 GBK","this data is not valid GBK")
		    :Z("这段数据不是合法的 UTF-8","this data is not valid UTF-8");
		return false;
	}
	w.assign((size_t)need,L'\0');
	int got=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,in.c_str(),(int)in.size(),&w[0],need);
	if(got<=0)
	{
		w.clear();
		err=(enc==TE_GBK)
		    ?Z("这段数据不是合法的 GBK","this data is not valid GBK")
		    :Z("这段数据不是合法的 UTF-8","this data is not valid UTF-8");
		return false;
	}
	w.resize((size_t)got);
	return true;
}

//把 wstring 按 enc 编码成字节
//lossy = 目标编码表示不了某些字符, 它们已经被换成 '?'
static bool EncodeBytes(const wstring& w,int enc,string& out,bool& lossy,string& err)
{
	out.clear();
	err.clear();
	lossy=false;

	if(enc==TE_UTF16LE)
	{
		out.assign(w.size()*2,'\0');
		if(!w.empty())
		{
			memcpy(&out[0],w.data(),w.size()*2);
		}
		return true;
	}

	if(enc==TE_UTF16BE)
	{
		out.assign(w.size()*2,'\0');
		for(size_t i=0;i<w.size();i++)
		{
			unsigned short v=(unsigned short)w[i];
			out[i*2]=(char)((v>>8)&0xFF);
			out[i*2+1]=(char)(v&0xFF);
		}
		return true;
	}

	UINT cp=(enc==TE_GBK)?936:CP_UTF8;
	if(w.empty())
	{
		return true;
	}

	//⚠️ WC_NO_BEST_FIT_CHARS 不能和 CP_UTF8 一起用:
	//   Vista 以后文档明确写了, UTF-8 和 GB18030 的 dwFlags 只能是 0 或 WC_ERR_INVALID_CHARS,
	//   传 WC_NO_BEST_FIT_CHARS 会直接 ERROR_INVALID_FLAGS 失败。
	if(cp==CP_UTF8)
	{
		int need=WideCharToMultiByte(cp,0,w.c_str(),(int)w.size(),NULL,0,NULL,NULL);
		if(need<=0)
		{
			err=Z("编码至 UTF-8 失败","failed to encode as UTF-8");
			return false;
		}
		out.assign((size_t)need,'\0');
		int got=WideCharToMultiByte(cp,0,w.c_str(),(int)w.size(),&out[0],need,NULL,NULL);
		if(got<=0)
		{
			out.clear();
			err=Z("编码至 UTF-8 失败","failed to encode as UTF-8");
			return false;
		}
		out.resize((size_t)got);
		return true;
	}

	//GBK: 一定要用 WC_NO_BEST_FIT_CHARS, 否则 Windows 会挑一个"看起来像"的字符替换掉,
	//     用户拿到的是被悄悄改过的数据, 比直接报错更危险。
	BOOL usedDefault=FALSE;
	int need=WideCharToMultiByte(cp,WC_NO_BEST_FIT_CHARS,w.c_str(),(int)w.size(),
	                             NULL,0,NULL,&usedDefault);
	if(need<=0)
	{
		err=Z("编码至 GBK 失败","failed to encode as GBK");
		return false;
	}
	out.assign((size_t)need,'\0');
	int got=WideCharToMultiByte(cp,WC_NO_BEST_FIT_CHARS,w.c_str(),(int)w.size(),
	                            &out[0],need,NULL,&usedDefault);
	if(got<=0)
	{
		out.clear();
		err=Z("编码至 GBK 失败","failed to encode as GBK");
		return false;
	}
	out.resize((size_t)got);
	lossy=(usedDefault!=FALSE);
	return true;
}

//=================== 换行符 ===================

//把所有换行统一成 LF
//只在 UTF-8 表示上调用: CR 和 LF 都是 ASCII, 多字节序列里不会出现这两个值, 所以按字节扫是安全的
static string ToLf(const string& utf8)
{
	string r;
	r.reserve(utf8.size());
	for(size_t i=0;i<utf8.size();i++)
	{
		if(utf8[i]=='\r')
		{
			r+='\n';
			if(i+1<utf8.size()&&utf8[i+1]=='\n')
			{
				i++;   //CRLF 当成一个 LF
			}
		}
		else
		{
			r+=utf8[i];
		}
	}
	return r;
}

//把 LF 展开成目标换行符
static string FromLf(const string& lf,int mode)
{
	if(mode==TE_NL_KEEP||mode==TE_NL_LF)
	{
		return lf;
	}
	string r;
	r.reserve(lf.size()+lf.size()/8);
	for(size_t i=0;i<lf.size();i++)
	{
		if(lf[i]=='\n')
		{
			if(mode==TE_NL_CRLF)
			{
				r+="\r\n";
			}
			else
			{
				r+='\r';
			}
		}
		else
		{
			r+=lf[i];
		}
	}
	return r;
}

static NewlineStat CountNl(const string& utf8)
{
	NewlineStat st;
	st.crlf=0;
	st.lf=0;
	st.cr=0;
	for(size_t i=0;i<utf8.size();i++)
	{
		if(utf8[i]=='\r')
		{
			if(i+1<utf8.size()&&utf8[i+1]=='\n')
			{
				st.crlf++;
				i++;
			}
			else
			{
				st.cr++;
			}
		}
		else if(utf8[i]=='\n')
		{
			st.lf++;
		}
	}
	return st;
}

//=================== 对外: 编码名 / 路径处理 / BOM ===================

const char* TeEncodingName(int enc)
{
	if(enc==TE_GBK)
	{
		return "GBK";
	}
	if(enc==TE_UTF16LE)
	{
		return "UTF-16LE";
	}
	if(enc==TE_UTF16BE)
	{
		return "UTF-16BE";
	}
	return "UTF-8";
}

string TeCleanPath(const string& raw)
{
	string s=raw;
	//去掉首尾空白
	while(!s.empty()&&(s[0]==' '||s[0]=='\t'||s[0]=='\r'||s[0]=='\n'))
	{
		s.erase(0,1);
	}
	while(!s.empty()&&(s[s.size()-1]==' '||s[s.size()-1]=='\t'||s[s.size()-1]=='\r'||s[s.size()-1]=='\n'))
	{
		s.erase(s.size()-1);
	}
	//从资源管理器拖进来的路径通常带一对引号
	if(s.size()>=2&&s[0]=='\"'&&s[s.size()-1]=='\"')
	{
		s=s.substr(1,s.size()-2);
	}
	return s;
}

string TeAddBomIfNeeded(const string& bytes,int enc)
{
	//UTF-16 的文件不带 BOM 时, 记事本之类会猜错字节序, 所以写文件时补上。
	//UTF-8 和 GBK 不加: 主流工具都按无 BOM 处理, 加了反而容易出问题。
	if(enc==TE_UTF16LE)
	{
		return string("\xFF\xFE")+bytes;
	}
	if(enc==TE_UTF16BE)
	{
		return string("\xFE\xFF")+bytes;
	}
	return bytes;
}

//=================== 对外: 转换 / 统计 / 检测 / 预览 ===================

//一次完整转换: 剥 BOM -> 解码 -> 换行处理 -> 编码
//before / after 分别是换行处理前后的统计, 界面要拿它给用户看
static bool ConvertFull(const string& in,int from,int to,int nlMode,
                        string& out,bool& lossy,string& err,
                        NewlineStat& before,NewlineStat& after,int& bomType)
{
	out.clear();
	lossy=false;
	err.clear();
	before.crlf=before.lf=before.cr=0;
	after.crlf=after.lf=after.cr=0;

	//BOM 是权威标识, 有就以它为准, 用户选错了也按 BOM 算
	string body;
	bomType=StripBom(in,body);
	if(bomType==TE_BOM_UTF8)
	{
		from=TE_UTF8;
	}
	else if(bomType==TE_BOM_UTF16LE)
	{
		from=TE_UTF16LE;
	}
	else if(bomType==TE_BOM_UTF16BE)
	{
		from=TE_UTF16BE;
	}

	wstring w;
	if(!DecodeBytes(body,from,w,err))
	{
		return false;
	}

	string utf8;
	if(!WideToUtf8(w,utf8))
	{
		err=Z("内部转换成 UTF-8 时失败","internal UTF-8 conversion failed");
		return false;
	}
	before=CountNl(utf8);

	string adjusted;
	if(nlMode==TE_NL_KEEP)
	{
		adjusted=utf8;
	}
	else
	{
		adjusted=FromLf(ToLf(utf8),nlMode);
	}
	after=CountNl(adjusted);

	if(!Utf8ToWide(adjusted,w))
	{
		err=Z("内部转回 UTF-16 时失败","internal UTF-16 conversion failed");
		return false;
	}
	return EncodeBytes(w,to,out,lossy,err);
}

bool TeConvertBytes(const string& in,int from,int to,string& out,bool& lossy,string& err)
{
	NewlineStat b,a;
	int bom=0;
	return ConvertFull(in,from,to,TE_NL_KEEP,out,lossy,err,b,a,bom);
}

bool TeCountNewlines(const string& bytes,int enc,NewlineStat& st,string& err)
{
	st.crlf=st.lf=st.cr=0;
	err.clear();

	string body;
	StripBom(bytes,body);

	wstring w;
	if(!DecodeBytes(body,enc,w,err))
	{
		return false;
	}
	string utf8;
	if(!WideToUtf8(w,utf8))
	{
		err=Z("内部转换至 UTF-8 时失败","internal UTF-8 conversion failed");
		return false;
	}
	st=CountNl(utf8);
	return true;
}

string TeDetectEncoding(const string& bytes)
{
	if(bytes.empty())
	{
		return Z("空内容","empty");
	}

	string body;
	int bom=StripBom(bytes,body);

	//1. 有 BOM 直接定, 这是最可靠的线索
	if(bom==TE_BOM_UTF8)
	{
		return "UTF-8 (BOM)";
	}
	if(bom==TE_BOM_UTF16LE)
	{
		return "UTF-16LE (BOM)";
	}
	if(bom==TE_BOM_UTF16BE)
	{
		return "UTF-16BE (BOM)";
	}

	//2. 无 BOM: 先试 UTF-8。
	//   UTF-8 的校验很严, 一段 GBK 中文几乎不可能通过; 反过来 GBK 几乎什么字节都能收,
	//   所以必须先试 UTF-8, 顺序反了会把 UTF-8 误判成 GBK。
	wstring w;
	if(Utf8ToWide(body,w))
	{
		bool asciiOnly=true;
		for(size_t i=0;i<body.size();i++)
		{
			if((unsigned char)body[i]>=0x80)
			{
				asciiOnly=false;
				break;
			}
		}
		if(asciiOnly)
		{
			return Z("纯 ASCII(UTF-8 与 GBK 结果相同)","pure ASCII (UTF-8 and GBK are identical)");
		}
		return Z("UTF-8(无 BOM)","UTF-8 (no BOM)");
	}

	//3. 再试 GBK
	string dummyErr;
	if(DecodeBytes(body,TE_GBK,w,dummyErr))
	{
		return Z("疑似 GBK / ANSI","probably GBK / ANSI");
	}

	return Z("无法识别","unknown");
}

//根据检测结论落成一个具体编码
//用途: 统计换行符、或者用户选了"自动检测"时, 需要一个确定的编码才能往下走
static int GuessEncoding(const string& bytes)
{
	string d=TeDetectEncoding(bytes);
	if(d.find("UTF-16LE")!=string::npos)
	{
		return TE_UTF16LE;
	}
	if(d.find("UTF-16BE")!=string::npos)
	{
		return TE_UTF16BE;
	}
	if(d.find("GBK")!=string::npos)
	{
		return TE_GBK;
	}
	return TE_UTF8;
}

string TeHexPreview(const string& bytes,size_t maxBytes)
{
	string r;
	size_t n=(bytes.size()<maxBytes)?bytes.size():maxBytes;
	char buf[64];

	for(size_t i=0;i<n;i++)
	{
		if(i%16==0)
		{
			if(i>0)
			{
				r+='\n';
			}
			sprintf(buf,"%08X  ",(unsigned int)i);
			r+=buf;
		}
		sprintf(buf,"%02X ",(unsigned char)bytes[i]);
		r+=buf;
	}
	if(n>0)
	{
		r+='\n';
	}
	if(bytes.size()>n)
	{
		sprintf(buf,"%u",(unsigned)(bytes.size()-n));
		r+=Z("... 还有 ","... ");
		r+=buf;
		r+=Z(" 字节没有显示"," more bytes not shown");
		r+='\n';
	}
	return r;
}

//=================== 文件读写(走 W 版 API, 中文路径可用) ===================

static bool ReadFileBytes(const string& path,string& out,string& err)
{
	out.clear();
	err.clear();

	wstring wp;
	if(!Utf8ToWide(path,wp))
	{
		err=Z("路径里有无法识别的字符","the path contains characters that cannot be decoded");
		return false;
	}
	HANDLE h=CreateFileW(wp.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
	                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		DWORD e=GetLastError();
		if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)
		{
			err=Z("文件不存在, 请检查路径","file not found; check the path");
		}
		else if(e==ERROR_ACCESS_DENIED)
		{
			err=Z("无读取权限, 或路径指向文件夹","access denied, or this is a folder");
		}
		else
		{
			err=Z("无法打开此文件","cannot open this file");
		}
		return false;
	}

	LARGE_INTEGER size;
	size.QuadPart=0;
	if(!GetFileSizeEx(h,&size))
	{
		CloseHandle(h);
		err=Z("无法读取文件大小","cannot read the file size");
		return false;
	}
	//本工具面向文本文件, 64 MB 足够; 再大就不是"文本"了
	if(size.QuadPart>64LL*1024LL*1024LL)
	{
		CloseHandle(h);
		err=Z("文件超过 64 MB, 超过工具处理上限","the file is larger than 64 MB; this tool is for text files");
		return false;
	}

	out.resize((size_t)size.QuadPart);
	DWORD total=0;
	while(total<(DWORD)out.size())
	{
		DWORD got=0;
		if(!ReadFile(h,&out[total],(DWORD)out.size()-total,&got,NULL))
		{
			CloseHandle(h);
			out.clear();
			err=Z("读取失败, 文件可能被其它程序占用","read failed; the file may be in use");
			return false;
		}
		if(got==0)
		{
			break;
		}
		total+=got;
	}
	CloseHandle(h);
	out.resize(total);
	return true;
}

static bool WriteFileBytes(const string& path,const string& data,string& err)
{
	err.clear();

	wstring wp;
	if(!Utf8ToWide(path,wp))
	{
		err=Z("路径里有无法识别的字符","the path contains characters that cannot be decoded");
		return false;
	}
	HANDLE h=CreateFileW(wp.c_str(),GENERIC_WRITE,0,NULL,
	                     CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		err=Z("无法创建文件, 可能没有写入权限","cannot create the file; write permission may be denied");
		return false;
	}

	DWORD total=0;
	while(total<(DWORD)data.size())
	{
		DWORD put=0;
		if(!WriteFile(h,data.data()+total,(DWORD)data.size()-total,&put,NULL))
		{
			CloseHandle(h);
			err=Z("写入失败, 磁盘可能已满","write failed; the disk may be full");
			return false;
		}
		if(put==0)
		{
			break;
		}
		total+=put;
	}
	CloseHandle(h);
	return true;
}

//=================== 界面辅助 ===================

static void PauseAnyKey()
{
	cout<<'\n'<<Z("按任意键继续...","Press any key to continue...")<<'\n';
	PressTest("ALL");
}

static void ShowError(const string& msg)
{
	cout<<'\n'<<Z("出错: ","Error: ")<<msg<<'\n';
	PauseAnyKey();
}

static void ShowNlStat(const char* titleZh,const char* titleEn,const NewlineStat& st)
{
	cout<<Z(titleZh,titleEn)
	    <<"CRLF x "<<st.crlf<<Z("   LF x ","    LF x ")<<st.lf<<Z("   CR x ","    CR x ")<<st.cr<<'\n';
}

//让用户选一个编码
//allowAuto: 多一个"自动检测"; allowNone: 多一个"不转换"
//返回 1~4 = 编码, 5 = 自动检测, 0 = 取消/不转换
static int AskEncoding(bool allowAuto,bool allowNone)
{
	cout<<'\n';
	cout<<Z("选择编码:","Pick an encoding:")<<'\n';
	cout<<"  1. UTF-8    2. GBK    3. UTF-16LE    4. UTF-16BE"<<'\n';
	if(allowAuto)
	{
		cout<<Z("  5. 自动检测","  5. Detect automatically (BOM + byte pattern)")<<'\n';
	}
	if(allowNone)
	{
		cout<<Z("  0. 不转换编码","  0. Do not convert the encoding")<<'\n';
	}
	else
	{
		cout<<Z("  0. 取消","  0. Cancel")<<'\n';
	}
	cout<<Z("请选择: ","Your choice: ");

	string keys="0 1 2 3 4";
	if(allowAuto)
	{
		keys+=" 5";
	}
	string c=PressTest(keys);
	if(c=="0")
	{
		return 0;
	}
	if(c=="1") return TE_UTF8;
	if(c=="2") return TE_GBK;
	if(c=="3") return TE_UTF16LE;
	if(c=="4") return TE_UTF16BE;
	if(c=="5"&&allowAuto) return 5;
	return 0;
}

//让用户选换行符
//返回 TE_NL_* , -1 表示取消
static int AskNewline()
{
	cout<<'\n';
	cout<<Z("换行符:","Line endings:")<<'\n';
	cout<<Z("  1. CRLF  (Windows)","  1. CRLF  (Windows)")<<'\n';
	cout<<Z("  2. LF    (Unix / macOS)","  2. LF    (Unix / macOS)")<<'\n';
	cout<<Z("  3. CR    (旧版 Mac)","  3. CR    (classic Mac)")<<'\n';
	cout<<Z("  0. 不转换换行符","  0. Leave them as they are")<<'\n';
	cout<<Z("请选择: ","Your choice: ");
	string c=PressTest("0 1 2 3");
	if(c=="0") return TE_NL_KEEP;
	if(c=="1") return TE_NL_CRLF;
	if(c=="2") return TE_NL_LF;
	if(c=="3") return TE_NL_CR;
	return -1;
}

//读一个文件路径, 空串表示放弃
static string AskFilePath()
{
	cout<<'\n';
	cout<<Z("输入文件路径","Enter the file path")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<Z("可以直接输入, 或按 Ctrl+V 粘贴, 支持中文路径;",
	        "Type it in, press Ctrl+V to paste; Chinese paths are fine.")<<'\n';
	cout<<Z("从资源管理器拖进来时引号会自动不进行处理。",
	        "Quotes added by dragging a file in are removed automatically.")<<'\n';
	cout<<Z("直接回车 -> 返回。","Press Enter with nothing to go back.")<<'\n';
	cout<<'\n';
	cout<<Z("文件路径: ","File path: ");
	string raw=PressTest("Free");
	return TeCleanPath(raw);
}

//预览转换结果
//UTF-8 直接输出; GBK 临时切输出代码页再输出; UTF-16 只能给十六进制
static void ShowPreview(const string& bytes,int enc)
{
	cout<<Z("转换结果预览:","Preview:")<<'\n';
	if(bytes.empty())
	{
		cout<<Z("  (内容为空)","  (empty)")<<'\n';
		return;
	}

	size_t limit=240;
	size_t n=0;

	if(enc==TE_GBK)
	{
		//GBK 高位字节从 0x81 起, 每个字符 1 或 2 字节, 按这个规律走到不切断字符为止
		while(n<bytes.size()&&n<limit)
		{
			unsigned char c=(unsigned char)bytes[n];
			n+=((c&0x80)==0)?1:2;
		}
		if(n>bytes.size())
		{
			n=bytes.size();
		}

		UINT oldCP=GetConsoleOutputCP();
		cout<<"-----"<<'\n';
		cout.flush();
		SetConsoleOutputCP(936);          //这几十秒里让控制台按 GBK 解释原始字节
		cout.write(bytes.data(),(streamsize)n);
		cout.flush();
		SetConsoleOutputCP(oldCP);
		cout<<'\n'<<"-----"<<'\n';
	}
	else if(enc==TE_UTF8)
	{
		//按 UTF-8 的起始字节判断每个字符占几字节, 免得把汉字切成两半
		while(n<bytes.size()&&n<limit)
		{
			unsigned char c=(unsigned char)bytes[n];
			size_t len=1;
			if((c&0x80)==0x00)      len=1;
			else if((c&0xE0)==0xC0) len=2;
			else if((c&0xF0)==0xE0) len=3;
			else if((c&0xF8)==0xF0) len=4;
			n+=len;
		}
		if(n>bytes.size())
		{
			n=bytes.size();
		}
		cout<<"-----"<<'\n';
		cout.write(bytes.data(),(streamsize)n);
		cout<<'\n'<<"-----"<<'\n';
	}
	else
	{
		cout<<Z("UTF-16 无法在控制台上显示, 下面给的是原始字节:",
		        "UTF-16 cannot be displayed in a console; here are the raw bytes:")<<'\n';
		cout<<TeHexPreview(bytes,64)<<'\n';
	}

	if(bytes.size()>n&&enc!=TE_UTF16LE&&enc!=TE_UTF16BE)
	{
		cout<<Z("(只显示前 ","(only the first ")<<n<<Z(" 字节)"," bytes are shown)")<<'\n';
	}
}

//=================== 一、转换文本 ===================

static void TeConvertText()
{
	while(true)
	{
		clearScreen();
		cout<<Z("转换文本","Convert text")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("1. 从剪贴板读取","1. Read from the clipboard")<<'\n';
		cout<<Z("2. 手动输入(单行)","2. Type it in (single line)")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			return;
		}

		string text;
		if(c=="1")
		{
			text=ReadFromClipboard();
			if(text.empty())
			{
				clearScreen();
				cout<<Z("剪贴板里没有文本。","The clipboard holds no text.")<<'\n';
				cout<<Z("可以先在别处选中文字并复制, 再回到这里。",
				        "Select and copy some text elsewhere, then come back.")<<'\n';
				PauseAnyKey();
				continue;
			}
			clearScreen();
			cout<<Z("已从剪贴板读取 ","Read ")<<text.size()<<Z(" 字节(按 UTF-8 计)"," bytes (as UTF-8)")<<'\n';
			cout<<Z("注意: 剪贴板里只有文字, 原始字节在复制时就被删除。",
			        "Note: the clipboard only holds text; the original bytes were lost when it was copied.")<<'\n';
			cout<<Z("只可把这段文字换成别的编码, 修不了\"用错编码打开产生的乱码\"。",
			        "So this can convert the text into another encoding, but cannot undo mojibake caused by the wrong decoding.")<<'\n';
			cout<<Z("要修乱码请用第 2 项\"转换文件\"。","To fix mojibake, use option 2 (convert a file).")<<'\n';
		}
		else
		{
			clearScreen();
			cout<<Z("请输入文本, 回车确认","Enter the text, press Enter when done")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<Z("输入法直接打字、点内置键盘、Ctrl+V 粘贴都可以。",
			        "Type with your IME, click the on-screen keyboard, or press Ctrl+V.")<<'\n';
			cout<<'\n';
			cout<<Z("文本: ","Text: ");
			text=PressTest("Free");
			if(text.empty())
			{
				continue;
			}
		}

		//剪贴板/手动输入拿到的一定是 UTF-8 文本, 源编码没什么可选的
		int to=AskEncoding(false,false);
		if(to==0)
		{
			continue;
		}
		int nl=AskNewline();
		if(nl<0)
		{
			continue;
		}

		string out;
		bool lossy=false;
		string err;
		NewlineStat before,after;
		int bom=0;
		if(!ConvertFull(text,TE_UTF8,to,nl,out,lossy,err,before,after,bom))
		{
			clearScreen();
			ShowError(err);
			continue;
		}

		clearScreen();
		cout<<Z("转换完成","Done")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("源: UTF-8, ","Source: UTF-8, ")<<text.size()<<Z(" 字节"," bytes")<<'\n';
		cout<<Z("结果: ","Result: ")<<TeEncodingName(to)<<", "<<out.size()<<Z(" 字节"," bytes")<<'\n';
		if(nl!=TE_NL_KEEP)
		{
			ShowNlStat("转换前换行符: ","Newlines before: ",before);
			ShowNlStat("转换后换行符: ","Newlines after:  ",after);
		}
		if(lossy)
		{
			cout<<'\n'<<Z("注意: 有字符在目标编码里表示不了, 已经被替换成 '?'。",
			              "Warning: some characters cannot be represented in the target encoding and were replaced with '?'.")<<'\n';
			cout<<Z("emoji、生僻字、部分符号在 GBK 里没有对应码位。",
			        "Emoji, rare characters and some symbols have no GBK code point.")<<'\n';
		}
		cout<<'\n';
		ShowPreview(out,to);

		cout<<'\n';
		cout<<Z("1. 复制结果到剪贴板    0. 返回","1. Copy the result    0. Back")<<'\n';
		string pick=PressTest("0 1");
		if(pick=="1")
		{
			//剪贴板只接受文本, UTF-16 这种带 \0 的字节序列复制过去没意义
			if(to==TE_UTF8)
			{
				if(CopyToClipboard(out))
				{
					cout<<Z("已复制。","Copied.")<<'\n';
				}
				else
				{
					cout<<Z("复制失败, 剪贴板可能别的程序占用。","Copy failed; the clipboard is in use.")<<'\n';
				}
			}
			else if(to==TE_GBK)
			{
				//GBK 字节直接塞进剪贴板会变成乱码: 剪贴板存的是文字不是字节。
				//转成同样的文字再复制, 语义才正确。
				wstring w;
				string e;
				if(DecodeBytes(out,TE_GBK,w,e))
				{
					string asText;
					if(WideToUtf8(w,asText)&&CopyToClipboard(asText))
					{
						cout<<Z("已按文字复制(剪贴板只存文字, 不存原始字节)。",
						        "Copied as text (the clipboard stores text, not raw bytes).")<<'\n';
					}
					else
					{
						cout<<Z("复制失败。","Copy failed.")<<'\n';
					}
				}
			}
			else
			{
				cout<<Z("UTF-16 的结果是二进制，无法复制到剪贴板。",
				        "UTF-16 output is binary; copying it to the clipboard is pointless.")<<'\n';
				cout<<Z("要保存成文件, 请用第 2 项\"转换文件\"。",
				        "To save it as a file, use option 2 (convert a file).")<<'\n';
				PauseAnyKey();
			}
		}
	}
}

//=================== 二、转换文件 ===================

//给原文件算一个"另存"用的路径: a.txt -> a_converted.txt
static string MakeOutputPath(const string& src)
{
	size_t slash=src.find_last_of("\\/");
	size_t dot=src.find_last_of('.');
	if(dot!=string::npos&&(slash==string::npos||dot>slash))
	{
		return src.substr(0,dot)+"_converted"+src.substr(dot);
	}
	return src+"_converted.txt";
}

static void TeConvertFile()
{
	while(true)
	{
		clearScreen();
		string path=AskFilePath();
		if(path.empty())
		{
			return;
		}

		string raw;
		string err;
		if(!ReadFileBytes(path,raw,err))
		{
			clearScreen();
			ShowError(err);
			continue;
		}
		if(raw.empty())
		{
			clearScreen();
			cout<<Z("文件是空的, 没有内容可转。","The file is empty; nothing to convert.")<<'\n';
			PauseAnyKey();
			continue;
		}

		string detected=TeDetectEncoding(raw);

		clearScreen();
		cout<<Z("文件: ","File: ")<<path<<'\n';
		cout<<Z("大小: ","Size: ")<<raw.size()<<Z(" 字节"," bytes")<<'\n';
		cout<<Z("检测结果: ","Detected: ")<<detected<<'\n';

		//先把换行符按检测出的编码统计一遍, 给用户一个参照
		//(检测错了统计也会跟着错, 下一步用户可以改源编码)
		{
			NewlineStat st;
			string e2;
			if(TeCountNewlines(raw,GuessEncoding(raw),st,e2))
			{
				ShowNlStat("换行符(按检测结果试算): ","Newlines (rough check): ",st);
			}
		}

		cout<<'\n';
		cout<<Z("下面开始选转换参数。源编码如果选错, 转换会失败或结果乱掉。",
		        "Now pick the conversion settings. A wrong source encoding will fail or produce garbage.")<<'\n';
		PauseAnyKey();

		clearScreen();
		cout<<Z("文件: ","File: ")<<path<<'\n';
		cout<<Z("检测结果: ","Detected: ")<<detected<<'\n';
		int from=AskEncoding(true,false);
		if(from==0)
		{
			continue;
		}
		if(from==5)
		{
			//"自动检测"落成具体编码, 后面才用得上
			from=GuessEncoding(raw);
			cout<<Z("自动检测结果: ","Auto-detected: ")<<TeEncodingName(from)<<'\n';
			Sleep(700);
		}

		int to=AskEncoding(false,false);
		if(to==0)
		{
			continue;
		}
		int nl=AskNewline();
		if(nl<0)
		{
			continue;
		}

		string out;
		bool lossy=false;
		NewlineStat before,after;
		int bom=0;
		if(!ConvertFull(raw,from,to,nl,out,lossy,err,before,after,bom))
		{
			clearScreen();
			ShowError(err);
			continue;
		}

		//换行符模式是"不改"时, 换不换编码都可能得到一模一样的字节, 提醒一下
		bool sameAsSource=(out==raw&&to==from);

		clearScreen();
		cout<<Z("转换完成","Done")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("源编码: ","Source: ")<<TeEncodingName(from);
		if(bom!=TE_BOM_NONE)
		{
			cout<<Z("(检测到 BOM, 已按 BOM 处理)"," (BOM found; BOM takes precedence)");
		}
		cout<<'\n';
		cout<<Z("结果: ","Result: ")<<TeEncodingName(to)<<", "<<raw.size()<<Z(" 字节 -> "," bytes -> ")<<out.size()<<Z(" 字节"," bytes")<<'\n';
		if(nl!=TE_NL_KEEP)
		{
			ShowNlStat("转换前换行符: ","Newlines before: ",before);
			ShowNlStat("转换后换行符: ","Newlines after:  ",after);
		}
		if(lossy)
		{
			cout<<'\n'<<Z("注意: 有字符在目标编码里表示不了, 已经被替换成 '?'。",
			              "Warning: some characters cannot be represented in the target encoding and were replaced with '?'.")<<'\n';
			cout<<Z("建议先进行备份, 打开确认内容完整再删原件。",
			        "Save to a new file first and verify it before deleting the original.")<<'\n';
		}
		if(sameAsSource)
		{
			cout<<'\n'<<Z("提示: 转换前后字节完全相同, 参数可能选重了。",
			              "Note: the output is byte-identical to the input; you may have picked the same encoding twice.")<<'\n';
		}
		cout<<'\n';
		ShowPreview(out,to);

		//输出方式: 用户明确要求每次问一次
		cout<<'\n'<<Z("结果写到哪里?","Where should the result go?")<<'\n';
		cout<<Z("1. 另存为新文件(原文件不动)","1. Save as a new file (the original is untouched)")<<'\n';
		cout<<Z("2. 覆盖原文件(覆盖前自动备份为 .bak)","2. Overwrite the original (a .bak backup is made first)")<<'\n';
		cout<<Z("0. 不保存","0. Do not save")<<'\n';
		string how=PressTest("0 1 2");
		if(how=="0")
		{
			continue;
		}

		//UTF-16 写文件时补 BOM, 否则记事本之类会猜错字节序
		string toWrite=TeAddBomIfNeeded(out,to);
		string err2;

		if(how=="1")
		{
			string dst=MakeOutputPath(path);
			if(!WriteFileBytes(dst,toWrite,err2))
			{
				ShowError(err2);
				continue;
			}
			clearScreen();
			cout<<Z("已保存: ","Saved: ")<<dst<<'\n';
			PauseAnyKey();
			continue;
		}

		//覆盖: 先备份, 备份失败就不覆盖 —— 宁可不做, 也不能把原文件弄丢
		string bak=path+".bak";
		{
			wstring wp,bw;
			if(!Utf8ToWide(path,wp)||!Utf8ToWide(bak,bw))
			{
				ShowError(Z("路径里有无法识别的字符","the path contains characters that cannot be decoded"));
				continue;
			}
			//同名 .bak 已存在时先删掉, 否则 MoveFile 会失败
			DeleteFileW(bw.c_str());
			if(!MoveFileW(wp.c_str(),bw.c_str()))
			{
				clearScreen();
				cout<<Z("备份失败, 已取消覆盖, 原文件没有编辑。",
				        "Backup failed; the overwrite was cancelled and the original is untouched.")<<'\n';
				cout<<Z("可能的原因: 文件正被别的程序打开, 或当前账户没有改名权限。",
				        "Likely cause: the file is open in another program, or this account lacks rename permission.")<<'\n';
				PauseAnyKey();
				continue;
			}
		}
		if(!WriteFileBytes(path,toWrite,err2))
		{
			clearScreen();
			cout<<Z("写入新内容失败。","Failed to write the new content.")<<'\n';
			cout<<Z("原文件已备份为: ","The original was backed up as: ")<<bak<<'\n';
			cout<<Z("可以手动把 .bak 改回原名恢复。","Rename the .bak back to restore it.")<<'\n';
			PauseAnyKey();
			continue;
		}

		clearScreen();
		cout<<Z("已覆盖: ","Overwritten: ")<<path<<'\n';
		cout<<Z("原文件备份在: ","Backup of the original: ")<<bak<<'\n';
		PauseAnyKey();
	}
}

//=================== 三、检测编码与换行符 ===================

static void TeDetect()
{
	while(true)
	{
		clearScreen();
		cout<<Z("检测编码与换行符","Detect encoding and newlines")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("1. 检测文件","1. Check a file")<<'\n';
		cout<<Z("2. 检测剪贴板内容","2. Check the clipboard")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		string c=PressTest("0 1 2");
		if(c=="0")
		{
			return;
		}

		string data;
		string label;
		if(c=="1")
		{
			clearScreen();
			string path=AskFilePath();
			if(path.empty())
			{
				continue;
			}
			string err;
			if(!ReadFileBytes(path,data,err))
			{
				clearScreen();
				ShowError(err);
				continue;
			}
			label=path;
		}
		else
		{
			data=ReadFromClipboard();
			if(data.empty())
			{
				clearScreen();
				cout<<Z("剪贴板里没有文本。","The clipboard holds no text.")<<'\n';
				PauseAnyKey();
				continue;
			}
			label=Z("(剪贴板)","(clipboard)");
		}

		clearScreen();
		cout<<Z("检测结果","Result")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("来源: ","Source: ")<<label<<'\n';
		cout<<Z("大小: ","Size: ")<<data.size()<<Z(" 字节"," bytes")<<'\n';

		string body;
		int bom=StripBom(data,body);
		cout<<Z("BOM:  ","BOM:   ");
		if(bom==TE_BOM_NONE)
		{
			cout<<Z("没有","none")<<'\n';
		}
		else if(bom==TE_BOM_UTF8)
		{
			cout<<"UTF-8 (EF BB BF)"<<'\n';
		}
		else if(bom==TE_BOM_UTF16LE)
		{
			cout<<"UTF-16LE (FF FE)"<<'\n';
		}
		else
		{
			cout<<"UTF-16BE (FE FF)"<<'\n';
		}

		string detected=TeDetectEncoding(data);
		cout<<Z("编码: ","Encoding: ")<<detected<<'\n';

		//换行符: 按检测出的编码去统计, 否则 UTF-16 的内容会被数错
		{
			NewlineStat st;
			string err;
			if(TeCountNewlines(data,GuessEncoding(data),st,err))
			{
				ShowNlStat("换行符: ","Newlines: ",st);
				if(st.crlf>0&&(st.lf>0||st.cr>0))
				{
					cout<<Z("该文件换行符没有统一，建议进行统一",
					        "This file mixes line-ending styles; unifying them is recommended.")<<'\n';
				}
			}
			else
			{
				cout<<Z("换行符: 无法被计数(","Newlines: cannot count (")<<err<<")"<<'\n';
			}
		}

		cout<<'\n';
		cout<<Z("前 64 字节:","First 64 bytes:")<<'\n';
		cout<<TeHexPreview(body,64);

		PauseAnyKey();
	}
}

//=================== 入口 ===================

void textcodec_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("文本编码 / 换行符转换","Text encoding & newline converter")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<Z("支持 UTF-8 / GBK / UTF-16LE / UTF-16BE 之间的互转,",
		        "Converts between UTF-8 / GBK / UTF-16LE / UTF-16BE,")<<'\n';
		cout<<Z("以及 CRLF / LF / CR 三种换行符的互相替换。",
		        "and between CRLF / LF / CR line endings.")<<'\n';
		cout<<'\n';
		cout<<Z("1. 转换文本(剪贴板 / 手动输入)","1. Convert text (clipboard / typed)")<<'\n';
		cout<<Z("2. 转换文件","2. Convert a file")<<'\n';
		cout<<Z("3. 检测编码与换行符","3. Detect encoding and newlines")<<'\n';
		cout<<Z("0. 返回","0. Back")<<'\n';

		ccb();
		string c=PressTest("0 1 2 3");
		if(c=="0")
		{
			clearScreen();
			return;
		}
		if(c=="1")
		{
			TeConvertText();
			continue;
		}
		if(c=="2")
		{
			TeConvertFile();
			continue;
		}
		if(c=="3")
		{
			TeDetect();
			continue;
		}
	}
}
