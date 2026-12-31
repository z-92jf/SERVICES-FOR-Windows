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
模块: mcbase - MC 相关的公共底层
职责: 路径/文件小工具 + 极简 JSON 解析 + 版本 json 继承合并
说明:
1. mc.cpp(扫描与启动)和 mcdl.cpp(下载)都要用这些, 所以抽出来放这里。
2. 全部是 static, 每个 .cpp 各编一份, 不用担心符号冲突。
3. 只做"读": 版本 json 里的东西我们从不写回去。
*/
#pragma once
#include "../common.h"

//=================== 小工具 ===================

//UTF-8 -> UTF-16。所有文件 API 都走 W 版, 中文路径才不会打不开
inline wstring W(const string& utf8)
{
	if(utf8.empty())
	{
		return L"";
	}
	int n=MultiByteToWideChar(CP_UTF8,0,utf8.c_str(),(int)utf8.size(),NULL,0);
	if(n<=0)
	{
		return L"";
	}
	wstring out(n,L'\0');
	MultiByteToWideChar(CP_UTF8,0,utf8.c_str(),(int)utf8.size(),&out[0],n);
	return out;
}

//UTF-16 -> UTF-8
inline string U(const wstring& ws)
{
	if(ws.empty())
	{
		return "";
	}
	int n=WideCharToMultiByte(CP_UTF8,0,ws.c_str(),(int)ws.size(),NULL,0,NULL,NULL);
	if(n<=0)
	{
		return "";
	}
	string out(n,'\0');
	WideCharToMultiByte(CP_UTF8,0,ws.c_str(),(int)ws.size(),&out[0],n,NULL,NULL);
	return out;
}

//取 exe 所在目录, 带结尾反斜杠
inline string ExeDir()
{
	wchar_t self[MAX_PATH*2]={0};
	if(GetModuleFileNameW(NULL,self,MAX_PATH*2)==0)
	{
		return "";
	}
	wstring p=self;
	size_t cut=p.find_last_of(L"\\/");
	if(cut==wstring::npos)
	{
		return "";
	}
	return U(p.substr(0,cut+1));
}

//缓存目录: <exe目录>\out\mc\find (结尾带反斜杠)
inline string McFindDir()
{
	return ExeDir()+"out\\mc\\find\\";
}

inline bool FileExists(const string& path)
{
	if(path.empty())
	{
		return false;
	}
	DWORD a=GetFileAttributesW(W(path).c_str());
	return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);
}

inline bool DirExists(const string& path)
{
	if(path.empty())
	{
		return false;
	}
	DWORD a=GetFileAttributesW(W(path).c_str());
	return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);
}

//逐级创建目录(最后一段也创建)
inline bool EnsureDirTree(const string& path)
{
	if(path.empty())
	{
		return false;
	}
	if(DirExists(path))
	{
		return true;
	}
	string acc;
	for(size_t i=0;i<path.size();i++)
	{
		acc+=path[i];
		bool last=(i+1==path.size());
		if(path[i]=='\\'||path[i]=='/'||last)
		{
			if(!acc.empty())
			{
				CreateDirectoryW(W(acc).c_str(),NULL);
			}
		}
	}
	return DirExists(path);
}

inline bool ReadTextFile(const string& path,string& out)
{
	out="";
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	char buf[8192];
	DWORD read=0;
	while(ReadFile(h,buf,sizeof(buf),&read,NULL)&&read>0)
	{
		out.append(buf,read);
	}
	CloseHandle(h);
	//去掉 UTF-8 BOM
	if(out.size()>=3&&(unsigned char)out[0]==0xEF&&(unsigned char)out[1]==0xBB&&(unsigned char)out[2]==0xBF)
	{
		out=out.substr(3);
	}
	return true;
}

inline bool WriteTextFile(const string& path,const string& data)
{
	size_t cut=path.find_last_of("\\/");
	if(cut!=string::npos)
	{
		EnsureDirTree(path.substr(0,cut));
	}
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
	                     FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	if(!data.empty())
	{
		DWORD done=0;
		WriteFile(h,data.data(),(DWORD)data.size(),&done,NULL);
	}
	CloseHandle(h);
	return true;
}

inline string Trim(const string& s)
{
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	return s.substr(a,b-a+1);
}

inline void SplitLines(const string& s,vector<string>& out)
{
	out.clear();
	string cur;
	for(size_t i=0;i<s.size();i++)
	{
		char c=s[i];
		if(c=='\r')
		{
			continue;
		}
		if(c=='\n')
		{
			string t=Trim(cur);
			if(!t.empty())
			{
				out.push_back(t);
			}
			cur="";
			continue;
		}
		cur+=c;
	}
	string t=Trim(cur);
	if(!t.empty())
	{
		out.push_back(t);
	}
}

inline bool ReadBinFile(const string& path,string& out)
{
	out="";
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	char buf[8192];
	DWORD read=0;
	while(ReadFile(h,buf,sizeof(buf),&read,NULL)&&read>0)
	{
		out.append(buf,read);
	}
	CloseHandle(h);
	return true;
}


//去掉路径末尾的分隔符(保留 "C:\" 这种)
inline string StripTrailingSlash(const string& p)
{
	string s=Trim(p);
	while(s.size()>1&&(s[s.size()-1]=='\\'||s[s.size()-1]=='/'))
	{
		s=s.substr(0,s.size()-1);
	}
	return s;
}

//=================== 极简 JSON 解析 ===================
//只做读: 版本 json 里的东西我们不会写回去。
//支持 object / array / string(含 \u 转义) / number / true / false / null
struct JsonValue
{
	enum Kind { KNull, KBool, KNum, KStr, KArr, KObj };

	Kind kind;
	bool b;
	double num;
	string str;
	vector<JsonValue> arr;
	vector<pair<string,JsonValue> > obj;

	JsonValue():kind(KNull),b(false),num(0) {}

	const JsonValue* Find(const string& key) const
	{
		if(kind!=KObj)
		{
			return NULL;
		}
		for(size_t i=0;i<obj.size();i++)
		{
			if(obj[i].first==key)
			{
				return &obj[i].second;
			}
		}
		return NULL;
	}
	string GetStr(const string& key,const string& def="") const
	{
		const JsonValue* v=Find(key);
		if(v!=NULL&&v->kind==KStr)
		{
			return v->str;
		}
		return def;
	}
	double GetNum(const string& key,double def=0) const
	{
		const JsonValue* v=Find(key);
		if(v!=NULL&&v->kind==KNum)
		{
			return v->num;
		}
		return def;
	}
	int Count() const
	{
		return (kind==KArr)?(int)arr.size():0;
	}
};

//把一个 Unicode 码点按 UTF-8 写进字符串
inline void AppendUtf8(string& out,unsigned int cp)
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

struct JsonParser
{
	const string* src;
	size_t p;
	string err;

	JsonParser():src(NULL),p(0) {}

	void SkipWs()
	{
		while(p<src->size())
		{
			char c=(*src)[p];
			if(c==' '||c=='\t'||c=='\r'||c=='\n')
			{
				p++;
				continue;
			}
			break;
		}
	}

	bool ParseHex4(unsigned int& v)
	{
		v=0;
		for(int i=0;i<4;i++)
		{
			if(p>=src->size())
			{
				err="\\u 转义不完整";
				return false;
			}
			char c=(*src)[p++];
			int d;
			if(c>='0'&&c<='9')
			{
				d=c-'0';
			}
			else if(c>='a'&&c<='f')
			{
				d=c-'a'+10;
			}
			else if(c>='A'&&c<='F')
			{
				d=c-'A'+10;
			}
			else
			{
				err="\\u 后面不是十六进制";
				return false;
			}
			v=(v<<4)|(unsigned int)d;
		}
		return true;
	}

	bool ParseString(string& out)
	{
		out="";
		if(p>=src->size()||(*src)[p]!='"')
		{
			err="这里应该有引号";
			return false;
		}
		p++;
		while(p<src->size())
		{
			char c=(*src)[p++];
			if(c=='"')
			{
				return true;
			}
			if(c!='\\')
			{
				out+=c;
				continue;
			}
			if(p>=src->size())
			{
				break;
			}
			char e=(*src)[p++];
			if(e=='n')
			{
				out+='\n';
			}
			else if(e=='t')
			{
				out+='\t';
			}
			else if(e=='r')
			{
				out+='\r';
			}
			else if(e=='b')
			{
				out+='\b';
			}
			else if(e=='f')
			{
				out+='\f';
			}
			else if(e=='"')
			{
				out+='"';
			}
			else if(e=='\\')
			{
				out+='\\';
			}
			else if(e=='/')
			{
				out+='/';
			}
			else if(e=='u')
			{
				unsigned int cp=0;
				if(!ParseHex4(cp))
				{
					return false;
				}
				//代理对: 高区 D800-DBFF 后面还跟一个 \u
				if(cp>=0xD800&&cp<=0xDBFF)
				{
					if(p+1<src->size()&&(*src)[p]=='\\'&&(*src)[p+1]=='u')
					{
						p+=2;
						unsigned int lo=0;
						if(!ParseHex4(lo))
						{
							return false;
						}
						cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00);
					}
				}
				AppendUtf8(out,cp);
			}
			else
			{
				out+=e;
			}
		}
		err="字符串没有结束引号";
		return false;
	}

	bool ParseNumber(double& out)
	{
		size_t a=p;
		while(p<src->size())
		{
			char c=(*src)[p];
			if((c>='0'&&c<='9')||c=='-'||c=='+'||c=='.'||c=='e'||c=='E')
			{
				p++;
				continue;
			}
			break;
		}
		if(a==p)
		{
			err="这里应该是一个数字";
			return false;
		}
		out=atof(src->substr(a,p-a).c_str());
		return true;
	}

	bool ParseValue(JsonValue& out);

	bool ParseArray(JsonValue& out)
	{
		out.kind=JsonValue::KArr;
		p++;   //'['
		SkipWs();
		if(p<src->size()&&(*src)[p]==']')
		{
			p++;
			return true;
		}
		while(p<src->size())
		{
			JsonValue item;
			if(!ParseValue(item))
			{
				return false;
			}
			out.arr.push_back(item);
			SkipWs();
			if(p<src->size()&&(*src)[p]==',')
			{
				p++;
				SkipWs();
				continue;
			}
			if(p<src->size()&&(*src)[p]==']')
			{
				p++;
				return true;
			}
			err="数组里缺少逗号或右括号";
			return false;
		}
		err="数组没有结束";
		return false;
	}

	bool ParseObject(JsonValue& out)
	{
		out.kind=JsonValue::KObj;
		p++;   //'{'
		SkipWs();
		if(p<src->size()&&(*src)[p]=='}')
		{
			p++;
			return true;
		}
		while(p<src->size())
		{
			SkipWs();
			string key;
			if(!ParseString(key))
			{
				return false;
			}
			SkipWs();
			if(p>=src->size()||(*src)[p]!=':')
			{
				err="键后面缺少冒号";
				return false;
			}
			p++;
			SkipWs();
			JsonValue v;
			if(!ParseValue(v))
			{
				return false;
			}
			out.obj.push_back(make_pair(key,v));
			SkipWs();
			if(p<src->size()&&(*src)[p]==',')
			{
				p++;
				continue;
			}
			if(p<src->size()&&(*src)[p]=='}')
			{
				p++;
				return true;
			}
			err="对象里缺少逗号或右花括号";
			return false;
		}
		err="对象没有结束";
		return false;
	}
};

inline bool JsonParser::ParseValue(JsonValue& out)
{
	SkipWs();
	if(p>=src->size())
	{
		err="内容读取进行到一半时截断";
		return false;
	}
	char c=(*src)[p];
	if(c=='{')
	{
		return ParseObject(out);
	}
	if(c=='[')
	{
		return ParseArray(out);
	}
	if(c=='"')
	{
		out.kind=JsonValue::KStr;
		return ParseString(out.str);
	}
	if(c=='t'&&src->compare(p,4,"true")==0)
	{
		p+=4;
		out.kind=JsonValue::KBool;
		out.b=true;
		return true;
	}
	if(c=='f'&&src->compare(p,5,"false")==0)
	{
		p+=5;
		out.kind=JsonValue::KBool;
		out.b=false;
		return true;
	}
	if(c=='n'&&src->compare(p,4,"null")==0)
	{
		p+=4;
		out.kind=JsonValue::KNull;
		return true;
	}
	if(c=='-'||(c>='0'&&c<='9'))
	{
		out.kind=JsonValue::KNum;
		return ParseNumber(out.num);
	}
	err="认不出的内容";
	return false;
}

//解析整个文件内容; 成功返回 true
inline bool JsonParse(const string& text,JsonValue& out,string& err)
{
	JsonParser jp;
	jp.src=&text;
	jp.p=0;
	out=JsonValue();
	if(!jp.ParseValue(out))
	{
		err=jp.err;
		return false;
	}
	return true;
}

