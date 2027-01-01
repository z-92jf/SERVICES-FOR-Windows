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
模块: mc - SFWL (MC 启动器)
职责: 扫描本机已有的 Minecraft 版本, 并直接启动
说明: 见 mc.h 的文件头
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <zlib.h>
#include "mc.h"
#include "../md5.h"   //离线 UUID 要用 MD5
#include "mcdl.h"      //下载 / Java 补齐
#include "mcbase.h"   //工具函数 + JSON 解析(和 mcdl 共用)
#include "mods.h"     //模组下载 / 管理
#include "auth.h"     //账号(离线)
#include "savebackup.h"  //存档备份 / 恢复

//=================== 缓存: out\mc\find ===================
//paths.txt   一行一个自定义根目录(UTF-8)
//versions.txt 一行一个 "版本名<TAB>根目录"
static string PathsFile()
{
	return McFindDir()+"paths.txt";
}

static string VersionsFile()
{
	return McFindDir()+"versions.txt";
}

static string ConfigFile()
{
	return McFindDir()+"config.ini";
}

static void LoadPaths(vector<string>& out)
{
	out.clear();
	string text;
	if(!ReadTextFile(PathsFile(),text))
	{
		return;
	}
	vector<string> lines;
	SplitLines(text,lines);
	for(size_t i=0;i<lines.size();i++)
	{
		string p=StripTrailingSlash(lines[i]);
		if(!p.empty())
		{
			out.push_back(p);
		}
	}
}

static void SavePaths(const vector<string>& paths)
{
	string data;
	for(size_t i=0;i<paths.size();i++)
	{
		data+=paths[i];
		data+="\r\n";
	}
	WriteTextFile(PathsFile(),data);
}

//默认的 MC 目录: %APPDATA%\.minecraft
static string DefaultMcRoot()
{
	wchar_t buf[MAX_PATH*2]={0};
	if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_APPDATA,NULL,0,buf)))
	{
		string s=U(buf);
		if(!s.empty())
		{
			return s+"\\.minecraft";
		}
	}
	return "";
}

static void LoadVersions(vector<McVersion>& out)
{
	out.clear();
	string text;
	if(!ReadTextFile(VersionsFile(),text))
	{
		return;
	}
	vector<string> lines;
	SplitLines(text,lines);
	for(size_t i=0;i<lines.size();i++)
	{
		size_t cut=lines[i].find('\t');
		if(cut==string::npos)
		{
			continue;
		}
		McVersion v;
		v.name=Trim(lines[i].substr(0,cut));
		v.root=StripTrailingSlash(Trim(lines[i].substr(cut+1)));
		if(v.name.empty()||v.root.empty())
		{
			continue;
		}
		v.jsonPath=v.root+"\\versions\\"+v.name+"\\"+v.name+".json";
		v.jarPath=v.root+"\\versions\\"+v.name+"\\"+v.name+".jar";
		out.push_back(v);
	}
}

static void SaveVersions(const vector<McVersion>& list)
{
	string data;
	for(size_t i=0;i<list.size();i++)
	{
		data+=list[i].name;
		data+="\t";
		data+=list[i].root;
		data+="\r\n";
	}
	WriteTextFile(VersionsFile(),data);
}

//=================== 扫描 ===================
//在一个 MC 根目录下找 <root>\versions\*\*\*.json
static void ScanOneRoot(const string& root,vector<McVersion>& out)
{
	string vdir=root+"\\versions";
	if(!DirExists(vdir))
	{
		return;
	}

	wstring pattern=W(vdir+"\\*");
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0)
		{
			continue;
		}
		string name=U(fd.cFileName);
		if(name=="."||name=="..")
		{
			continue;
		}
		string json=vdir+"\\"+name+"\\"+name+".json";
		if(!FileExists(json))
		{
			continue;   //没有 json 就不算能启动的版本
		}
		McVersion v;
		v.name=name;
		v.root=root;
		v.jsonPath=json;
		v.jarPath=vdir+"\\"+name+"\\"+name+".jar";
		out.push_back(v);
	}
	while(FindNextFileW(h,&fd));
	FindClose(h);
}

//把"默认目录 + 自定义路径"逐个扫一遍, 去重后写缓存
static void ScanAll(const vector<string>& paths,vector<McVersion>& out)
{
	out.clear();
	vector<string> roots;

	string def=DefaultMcRoot();
	if(!def.empty()&&DirExists(def))
	{
		roots.push_back(def);
	}
	for(size_t i=0;i<paths.size();i++)
	{
		string p=StripTrailingSlash(paths[i]);
		bool dup=false;
		for(size_t k=0;k<roots.size();k++)
		{
			if(_stricmp(roots[k].c_str(),p.c_str())==0)
			{
				dup=true;
				break;
			}
		}
		if(!dup&&DirExists(p))
		{
			roots.push_back(p);
		}
	}

	for(size_t i=0;i<roots.size();i++)
	{
		ScanOneRoot(roots[i],out);
	}

	//按版本名排序(不区分大小写), 同名再按路径排
	for(size_t i=0;i+1<out.size();i++)
	{
		for(size_t k=0;k+1<out.size();k++)
		{
			const McVersion& a=out[k];
			const McVersion& b=out[k+1];
			int cmp=_stricmp(a.name.c_str(),b.name.c_str());
			if(cmp>0||(cmp==0&&_stricmp(a.root.c_str(),b.root.c_str())>0))
			{
				McVersion t=out[k];
				out[k]=out[k+1];
				out[k+1]=t;
			}
		}
	}

	SaveVersions(out);
}

//=================== 启动配置(out\mc\find\config.ini) ===================
static string ConfigGet(const char* key,const string& def)
{
	wchar_t buf[1024];
	buf[0]=0;
	string file=ConfigFile();
	GetPrivateProfileStringW(L"launch",W(key).c_str(),W(def).c_str(),buf,1024,W(file).c_str());
	return U(buf);
}

static void ConfigSet(const char* key,const string& value)
{
	string file=ConfigFile();
	EnsureDirTree(McFindDir());
	WritePrivateProfileStringW(L"launch",W(key).c_str(),W(value).c_str(),W(file).c_str());
}

static string CfgUserName()
{
	string s=ConfigGet("username","Steve");
	if(s.empty())
	{
		s="Steve";
	}
	return s;
}

//=================== 版本独立设置(仿 PCL: 每个版本可单独覆盖) ===================
//<exe>\out\mc\find\vercfg\<版本名>.ini 的 [launch] 段; 没设的项回落到全局 config.ini
static string SafeVerName(const string& name)
{
	string out;
	for(size_t i=0;i<name.size();i++)
	{
		char c=name[i];
		if(c=='\\'||c=='/'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')
		{
			out+='_';
		}
		else
		{
			out+=c;
		}
	}
	return out;
}

static string VerCfgFile(const McVersion& v)
{
	return McFindDir()+"vercfg\\"+SafeVerName(v.name)+".ini";
}

static string VerCfgGet(const McVersion& v,const char* key)
{
	wchar_t buf[1024];
	buf[0]=0;
	GetPrivateProfileStringW(L"launch",W(key).c_str(),L"",buf,1024,W(VerCfgFile(v)).c_str());
	return U(buf);
}

static void VerCfgSet(const McVersion& v,const char* key,const string& value)
{
	EnsureDirTree(McFindDir()+"vercfg");
	WritePrivateProfileStringW(L"launch",W(key).c_str(),W(value).c_str(),W(VerCfgFile(v)).c_str());
}

//取生效值: 版本设置非空就用版本的, 否则用全局
static string CfgFor(const McVersion* vp,const char* key,const string& def)
{
	if(vp!=NULL)
	{
		string ver=VerCfgGet(*vp,key);
		if(!ver.empty())
		{
			return ver;
		}
	}
	return ConfigGet(key,def);
}

static void CfgStore(const McVersion* vp,const char* key,const string& value)
{
	if(vp!=NULL)
	{
		VerCfgSet(*vp,key,value);
	}
	else
	{
		ConfigSet(key,value);
	}
}

//按物理内存推荐默认最大内存: 取一半, 按 256 MB 向下取整, 限制在 512 ~ 16384 MB
static int McRecommendMemoryMb()
{
	MEMORYSTATUSEX ms;
	memset(&ms,0,sizeof(ms));
	ms.dwLength=sizeof(ms);
	if(!GlobalMemoryStatusEx(&ms))
	{
		return 2048;
	}
	unsigned long long totalMb=ms.ullTotalPhys/(1024ULL*1024ULL);
	int mb=(int)(totalMb/2);
	mb=(mb/256)*256;
	if(mb<512)
	{
		mb=512;
	}
	if(mb>16384)
	{
		mb=16384;
	}
	return mb;
}

//没手动设置过最大内存(版本设置和全局设置都没填)时返回 true
static bool CfgMemoryIsAuto(const McVersion* vp)
{
	return CfgFor(vp,"memory_mb","").empty();
}

static int CfgMemoryMbFor(const McVersion* vp)
{
	string s=CfgFor(vp,"memory_mb","");
	int mb;
	if(s.empty())
	{
		mb=McRecommendMemoryMb();
	}
	else
	{
		mb=atoi(s.c_str());
	}
	if(mb<512)
	{
		mb=512;
	}
	if(mb>32768)
	{
		mb=32768;
	}
	return mb;
}

static string CfgJavaPathFor(const McVersion* vp)
{
	return CfgFor(vp,"java","");
}

static string CfgJvmArgsFor(const McVersion* vp)
{
	return CfgFor(vp,"jvm_args","");
}

//用户自定义的游戏参数(追加在 --username / --gameDir 这些后面)
static string CfgGameArgsFor(const McVersion* vp)
{
	return CfgFor(vp,"game_args","");
}

static string CfgGameDirFor(const McVersion* vp)
{
	return CfgFor(vp,"game_dir","");
}

static bool CfgIsolateFor(const McVersion* vp)
{
	return CfgFor(vp,"isolate","1")!="0";
}

//窗口大小: "宽x高"(例如 854x480); 空=游戏默认
static string CfgWindowFor(const McVersion* vp)
{
	return CfgFor(vp,"window_size","");
}


//=================== 版本 json -> 启动参数 ===================
struct McLaunchInfo
{
	string clientJar;    //实际要用的客户端 jar(继承版本可能落在父版本目录里)
	string mainClass;
	string assetIndex;
	string versionType;
	int javaMajor;
	vector<string> cpItems;     //classpath 里的每一项(绝对路径)
	vector<string> nativeJars;  //要解压的 natives jar
	vector<string> jvmArgs;     //已经替换过变量的 jvm 参数
	vector<string> gameArgs;    //已经替换过变量的游戏参数
};

//判断某条 library 的 rules 是否放行(只认 os.name, 不处理 arch 和版本正则)
static bool RulesAllow(const JsonValue* rules)
{
	if(rules==NULL||rules->kind!=JsonValue::KArr)
	{
		return true;
	}
	bool allow=false;
	for(int i=0;i<rules->Count();i++)
	{
		const JsonValue& r=rules->arr[i];
		string action=r.GetStr("action");
		bool match=true;
		const JsonValue* os=r.Find("os");
		if(os!=NULL)
		{
			string name=os->GetStr("name","");
			if(!name.empty()&&name!="windows")
			{
				match=false;
			}
		}
		if(match)
		{
			allow=(action=="allow");
		}
	}
	return allow;
}

//把 arguments 数组展开成字符串列表; 数组元素可能是字符串, 也可能是带 rules 的对象
static void FlattenArgs(const JsonValue* list,vector<string>& out)
{
	if(list==NULL)
	{
		return;
	}
	if(list->kind==JsonValue::KStr)
	{
		if(!list->str.empty())
		{
			out.push_back(list->str);
		}
		return;
	}
	if(list->kind!=JsonValue::KArr)
	{
		return;
	}
	for(int i=0;i<list->Count();i++)
	{
		const JsonValue& item=list->arr[i];
		if(item.kind==JsonValue::KStr)
		{
			out.push_back(item.str);
			continue;
		}
		if(item.kind==JsonValue::KObj)
		{
			if(!RulesAllow(item.Find("rules")))
			{
				continue;
			}
			const JsonValue* value=item.Find("value");
			if(value!=NULL)
			{
				FlattenArgs(value,out);
			}
		}
	}
}

//老版本的 minecraftArguments 是一整行, 按空格切
static void SplitLegacyArgs(const string& line,vector<string>& out)
{
	string cur;
	for(size_t i=0;i<line.size();i++)
	{
		char c=line[i];
		if(c==' '||c=='\t')
		{
			if(!cur.empty())
			{
				out.push_back(cur);
				cur="";
			}
		}
		else
		{
			cur+=c;
		}
	}
	if(!cur.empty())
	{
		out.push_back(cur);
	}
}

//离线模式的 UUID: MD5("OfflinePlayer:名字") 加上横线, version 固定为 3
static string OfflineUuid(const string& name)
{
	string h=Md5Text("OfflinePlayer:"+name);
	if(h.size()!=32)
	{
		return "00000000000030008000000000000000";
	}
	char buf[64];
	sprintf(buf,"%s-%s-3%s-%s-%s",
	        h.substr(0,8).c_str(),
	        h.substr(8,4).c_str(),
	        h.substr(13,3).c_str(),
	        h.substr(16,4).c_str(),
	        h.substr(20,12).c_str());
	//第 13 位固定是 3(版本号), 上面已经用 '3' 覆盖了第 13 个字符
	return buf;
}

//替换 ${xxx} 变量
static string ReplaceVars(const string& in,const vector<pair<string,string> >& vars)
{
	string out;
	size_t i=0;
	while(i<in.size())
	{
		if(in[i]=='$'&&i+1<in.size()&&in[i+1]=='{')
		{
			size_t end=in.find('}',i+2);
			if(end==string::npos)
			{
				out+=in.substr(i);
				break;
			}
			string key=in.substr(i+2,end-(i+2));
			string val;
			for(size_t k=0;k<vars.size();k++)
			{
				if(vars[k].first==key)
				{
					val=vars[k].second;
					break;
				}
			}
			out+=val;
			i=end+1;
			continue;
		}
		out+=in[i];
		i++;
	}
	return out;
}

//=================== inheritsFrom: 把父版本合并进来 ===================
//Forge / Fabric 的版本 json 只写"自己新增的那部分", 原版的 mainClass、库、参数
//全靠在 inheritsFrom 里指过去。不合并的话这些版本直接启动不了。
//合并规则(和官方启动器一致):
//  标量: 子有就用子的, 没有才从父补
//  libraries: 父在前、子在后; 同一个 group:artifact(:classifier) 以子为准, 父那条丢掉
//  arguments: 父的 game/jvm 在前, 子的追加在后
//  minecraftArguments: 子有就用子, 否则用父的
static string LibKeyOf(const string& name)
{
	//"org.lwjgl:lwjgl:3.3.1"          -> "org.lwjgl:lwjgl:"
	//"org.lwjgl:lwjgl:3.3.1:natives-windows" -> "org.lwjgl:lwjgl:natives-windows"
	size_t a=name.find(':');
	if(a==string::npos)
	{
		return name;
	}
	size_t b=name.find(':',a+1);
	if(b==string::npos)
	{
		return name;
	}
	string group=name.substr(0,a);
	string art=name.substr(a+1,b-a-1);
	string rest=name.substr(b+1);
	size_t c=rest.find(':');
	string cls=(c==string::npos)?string(""):rest.substr(c+1);
	return group+":"+art+":"+cls;
}

static void AppendArrayItems(const JsonValue* src,JsonValue& dst)
{
	if(src==NULL||src->kind!=JsonValue::KArr)
	{
		return;
	}
	for(int i=0;i<src->Count();i++)
	{
		dst.arr.push_back(src->arr[i]);
	}
}

//把 parent 合并进 child(child 优先)
static void MergeVersionJson(const JsonValue& parent,JsonValue& child)
{
	//---------- 1) 标量: 子缺就补 ----------
	const char* keys[]={"mainClass","assets","type","minecraftArguments","id"};
	for(int k=0;k<5;k++)
	{
		string key=keys[k];
		const JsonValue* c=child.Find(key);
		if(c!=NULL&&!(c->kind==JsonValue::KStr&&c->str.empty()))
		{
			continue;   //子版本自己有, 不动
		}
		const JsonValue* p=parent.Find(key);
		if(p==NULL)
		{
			continue;
		}
		bool replaced=false;
		for(size_t i=0;i<child.obj.size();i++)
		{
			if(child.obj[i].first==key)
			{
				child.obj[i].second=*p;
				replaced=true;
				break;
			}
		}
		if(!replaced)
		{
			child.obj.push_back(make_pair(key,*p));
		}
	}

	//---------- 2) 对象型的标量 ----------
	const char* objs[]={"assetIndex","javaVersion"};
	for(int k=0;k<2;k++)
	{
		string key=objs[k];
		if(child.Find(key)==NULL)
		{
			const JsonValue* p=parent.Find(key);
			if(p!=NULL)
			{
				child.obj.push_back(make_pair(key,*p));
			}
		}
	}

	//---------- 3) libraries ----------
	JsonValue mergedLibs;
	mergedLibs.kind=JsonValue::KArr;
	const JsonValue* pl=parent.Find("libraries");
	const JsonValue* cl=child.Find("libraries");
	if(pl!=NULL&&pl->kind==JsonValue::KArr)
	{
		for(int i=0;i<pl->Count();i++)
		{
			string key=LibKeyOf(pl->arr[i].GetStr("name"));
			bool overridden=false;
			if(cl!=NULL&&cl->kind==JsonValue::KArr)
			{
				for(int j=0;j<cl->Count();j++)
				{
					if(LibKeyOf(cl->arr[j].GetStr("name"))==key)
					{
						overridden=true;
						break;
					}
				}
			}
			if(!overridden)
			{
				mergedLibs.arr.push_back(pl->arr[i]);
			}
		}
	}
	if(cl!=NULL&&cl->kind==JsonValue::KArr)
	{
		for(int i=0;i<cl->Count();i++)
		{
			mergedLibs.arr.push_back(cl->arr[i]);
		}
	}
	bool hadLib=false;
	for(size_t i=0;i<child.obj.size();i++)
	{
		if(child.obj[i].first=="libraries")
		{
			child.obj[i].second=mergedLibs;
			hadLib=true;
			break;
		}
	}
	if(!hadLib&&!mergedLibs.arr.empty())
	{
		child.obj.push_back(make_pair("libraries",mergedLibs));
	}

	//---------- 4) arguments ----------
	const JsonValue* pa=parent.Find("arguments");
	const JsonValue* ca=child.Find("arguments");
	if(pa!=NULL&&pa->kind==JsonValue::KObj)
	{
		JsonValue mergedArgs;
		mergedArgs.kind=JsonValue::KObj;
		const char* kinds[]={"game","jvm"};
		for(int k=0;k<2;k++)
		{
			string kind=kinds[k];
			JsonValue arr;
			arr.kind=JsonValue::KArr;
			AppendArrayItems(pa->Find(kind),arr);
			if(ca!=NULL&&ca->kind==JsonValue::KObj)
			{
				AppendArrayItems(ca->Find(kind),arr);
			}
			if(!arr.arr.empty())
			{
				mergedArgs.obj.push_back(make_pair(kind,arr));
			}
		}
		bool hadArgs=false;
		for(size_t i=0;i<child.obj.size();i++)
		{
			if(child.obj[i].first=="arguments")
			{
				child.obj[i].second=mergedArgs;
				hadArgs=true;
				break;
			}
		}
		if(!hadArgs&&!mergedArgs.obj.empty())
		{
			child.obj.push_back(make_pair("arguments",mergedArgs));
		}
	}
}

//递归读版本 json: 有 inheritsFrom 就先把父版本读进来合并
//depth 防循环引用
static bool LoadVersionJsonMerged(const string& root,const string& name,JsonValue& out,string& err,int depth)
{
	if(depth>6)
	{
		err="版本继承层数太多, 可能有循环引用";
		return false;
	}
	string jsonPath=root+"\\versions\\"+name+"\\"+name+".json";
	string text;
	if(!ReadTextFile(jsonPath,text))
	{
		err="读不到版本 json: "+jsonPath;
		return false;
	}
	JsonValue child;
	string jerr;
	if(!JsonParse(text,child,jerr))
	{
		err="版本 json 格式有问题("+jsonPath+"): "+jerr;
		return false;
	}

	string parentName=child.GetStr("inheritsFrom");
	if(!parentName.empty())
	{
		JsonValue parent;
		if(LoadVersionJsonMerged(root,parentName,parent,err,depth+1))
		{
			MergeVersionJson(parent,child);
		}
		else
		{
			//父版本不在就跳过继承: 至少还能试一次, 报错时用户能看到是哪儿的问题
			err="";
		}
	}
	out=child;
	return true;
}

//=================== 给 mods.cpp 的公开入口 ===================
vector<McVersion> McCachedVersions()
{
	vector<McVersion> v;
	LoadVersions(v);
	return v;
}

string McCfgRead(const char* key,const string& def)
{
	return ConfigGet(key,def);
}

void McCfgWrite(const char* key,const string& value)
{
	ConfigSet(key,value);
}

//学 PCL: 默认开启版本隔离, 每个版本的游戏目录 = versions\<版本名>
//(mods / saves / config 都跟着隔离)。版本设置/全局设置里都能关掉。
string McGameDirFor(const McVersion& v)
{
	string gd=CfgGameDirFor(&v);
	if(!gd.empty())
	{
		return gd;
	}
	if(CfgIsolateFor(&v))
	{
		return v.root+"\\versions\\"+v.name;
	}
	return v.root;
}

//=================== 版本号/加载器推断 ===================
//从版本名开头抠 MC 版本号: "1.20.1-Fabric 0.19.3" -> "1.20.1"
string McDetectMcVer(const string& name)
{
	size_t i=0;
	while(i<name.size()&&((name[i]>='0'&&name[i]<='9')||name[i]=='.'))
	{
		i++;
	}
	string s=name.substr(0,i);
	while(!s.empty()&&s[s.size()-1]=='.')
	{
		s.erase(s.size()-1);
	}
	if(s.find('.')==string::npos)
	{
		return "";
	}
	return s;
}

//从合并后的版本 json 的 libraries 里认加载器
string McDetectLoader(const McVersion& v)
{
	JsonValue root;
	string err;
	if(!McLoadMergedJson(v,root,err))
	{
		return "";
	}
	const JsonValue* libs=root.Find("libraries");
	if(libs==NULL||libs->kind!=JsonValue::KArr)
	{
		return "";
	}
	for(size_t i=0;i<libs->arr.size();i++)
	{
		string nm=libs->arr[i].GetStr("name");
		string low;
		for(size_t k=0;k<nm.size();k++)
		{
			char c=nm[k];
			if(c>='A'&&c<='Z')
			{
				c=(char)(c-'A'+'a');
			}
			low+=c;
		}
		if(low.find("fabric-loader")!=string::npos||low.find("fabricmc:fabric")!=string::npos)
		{
			return "fabric";
		}
		if(low.find("quilt-loader")!=string::npos)
		{
			return "quilt";
		}
		if(low.find("neoforge")!=string::npos)
		{
			return "neoforge";
		}
		if(low.find("minecraftforge:forge")!=string::npos||low.find(":fmlloader")!=string::npos)
		{
			return "forge";
		}
	}
	return "";
}

bool McLoadMergedJson(const McVersion& v,JsonValue& out,string& err)
{
	return LoadVersionJsonMerged(v.root,v.name,out,err,0);
}

//从版本 json 里把启动要用的东西都解析出来
//只看这一个 json, 不处理 inheritsFrom(Forge/Fabric 靠这个继承原版)
static bool BuildLaunchInfo(const McVersion& v,McLaunchInfo& info,string& err)
{
	//有 inheritsFrom 的版本(Forge/Fabric)会先把父版本读进来合并
	JsonValue root;
	if(!LoadVersionJsonMerged(v.root,v.name,root,err,0))
	{
		return false;
	}

	info.mainClass=root.GetStr("mainClass");
	if(info.mainClass.empty())
	{
		err="版本 json 里没有 mainClass(继承的父版本可能缺失)";
		return false;
	}

	//客户端 jar: 子版本目录里没有就用父版本的(Forge/Fabric 很常见)
	info.clientJar=v.jarPath;
	if(!FileExists(info.clientJar))
	{
		string pn=root.GetStr("inheritsFrom");
		if(!pn.empty())
		{
			string pj=v.root+"\\versions\\"+pn+"\\"+pn+".jar";
			if(FileExists(pj))
			{
				info.clientJar=pj;
			}
		}
	}

	info.versionType=root.GetStr("type","release");
	info.assetIndex=root.GetStr("assets","");

	const JsonValue* ai=root.Find("assetIndex");
	if(ai!=NULL)
	{
		string id=ai->GetStr("id","");
		if(!id.empty())
		{
			info.assetIndex=id;
		}
	}
	if(info.assetIndex.empty())
	{
		info.assetIndex="legacy";
	}

	info.javaMajor=8;
	const JsonValue* jv=root.Find("javaVersion");
	if(jv!=NULL)
	{
		double m=jv->GetNum("majorVersion",8);
		if(m>=6&&m<=30)
		{
			info.javaMajor=(int)m;
		}
	}

	//---------- libraries ----------
	string libRoot=v.root+"\\libraries\\";
	const JsonValue* libs=root.Find("libraries");
	if(libs!=NULL&&libs->kind==JsonValue::KArr)
	{
		for(int i=0;i<libs->Count();i++)
		{
			const JsonValue& lib=libs->arr[i];
			if(!RulesAllow(lib.Find("rules")))
			{
				continue;
			}
			string name=lib.GetStr("name");
			const JsonValue* downloads=lib.Find("downloads");

			//情况一: 新式写法, name 末尾带 :natives-windows, 本体就在 artifact 里
			bool isNative=(name.find(":natives-windows")!=string::npos);
			if(isNative)
			{
				string path;
				if(downloads!=NULL)
				{
					const JsonValue* art=downloads->Find("artifact");
					if(art!=NULL)
					{
						path=art->GetStr("path","");
					}
				}
				if(path.empty())
				{
					continue;
				}
				info.nativeJars.push_back(libRoot+path);
				continue;
			}

			//情况二: 老式写法, natives 里写着 windows 用哪个 classifier
			const JsonValue* natives=lib.Find("natives");
			if(natives!=NULL)
			{
				string cls=natives->GetStr("windows","");
				if(cls.empty())
				{
					continue;
				}
				if(downloads!=NULL)
				{
					const JsonValue* classifiers=downloads->Find("classifiers");
					if(classifiers!=NULL)
					{
						const JsonValue* c=classifiers->Find(cls);
						if(c!=NULL)
						{
							string path=c->GetStr("path","");
							if(!path.empty())
							{
								info.nativeJars.push_back(libRoot+path);
							}
						}
					}
				}
				continue;
			}

			//情况三: 普通库, 进 classpath
			string path;
			if(downloads!=NULL)
			{
				const JsonValue* art=downloads->Find("artifact");
				if(art!=NULL)
				{
					path=art->GetStr("path","");
				}
			}
			if(path.empty())
			{
				//没有 downloads 字段(Forge 之类自己装的库): 按 group:artifact:version 推路径
				string g,a,ver;
				size_t c1=name.find(':');
				size_t c2=(c1==string::npos)?string::npos:name.find(':',c1+1);
				if(c1!=string::npos&&c2!=string::npos)
				{
					g=name.substr(0,c1);
					a=name.substr(c1+1,c2-c1-1);
					ver=name.substr(c2+1);
					for(size_t k=0;k<g.size();k++)
					{
						if(g[k]=='.')
						{
							g[k]='/';
						}
					}
					path=g+"/"+a+"/"+ver+"/"+a+"-"+ver+".jar";
				}
			}
			if(path.empty())
			{
				continue;
			}
			for(size_t k=0;k<path.size();k++)
			{
				if(path[k]=='/')
				{
					path[k]='\\';
				}
			}
			info.cpItems.push_back(libRoot+path);
		}
	}

	//---------- 参数 ----------
	vector<pair<string,string> > vars;
	vars.push_back(make_pair("natives_directory",v.root+"\\versions\\"+v.name+"\\natives"));
	vars.push_back(make_pair("launcher_name","SFW"));
	vars.push_back(make_pair("launcher_version",APP_VERSION));
	vars.push_back(make_pair("version_name",v.name));
	vars.push_back(make_pair("version_type",info.versionType));
	vars.push_back(make_pair("game_directory",McGameDirFor(v)));
	vars.push_back(make_pair("assets_root",v.root+"\\assets"));
	vars.push_back(make_pair("assets_index_name",info.assetIndex));
	//账号: 账号页保存的离线玩家名优先; 没有就用全局离线用户名
	McAccount acc;
	string pname=(McAccountLoad(acc)&&acc.mode==1&&!acc.name.empty())?acc.name:CfgUserName();
	string puuid=OfflineUuid(pname);
	vars.push_back(make_pair("auth_player_name",pname));
	vars.push_back(make_pair("auth_uuid",puuid));
	vars.push_back(make_pair("auth_access_token","0"));
	vars.push_back(make_pair("auth_session","0"));
	vars.push_back(make_pair("auth_xuid","0"));
	vars.push_back(make_pair("clientid","0"));
	vars.push_back(make_pair("user_type","legacy"));
	vars.push_back(make_pair("user_properties","{}"));
	vars.push_back(make_pair("classpath_separator",";"));

	//classpath = 全部库 + 客户端 jar, 用分号连接
	//注意: 这里必须放完整值, 因为新版 json 的 jvm 参数里自带 "-cp ${classpath}",
	//      替换进去之后就是最终的命令行, 后面不能再补一次 -cp
	string cpStr;
	for(size_t k=0;k<info.cpItems.size();k++)
	{
		cpStr+=info.cpItems[k];
		cpStr+=";";
	}
	cpStr+=info.clientJar;
	vars.push_back(make_pair("classpath",cpStr));

	const JsonValue* args=root.Find("arguments");
	if(args!=NULL)
	{
		vector<string> jvmRaw;
		vector<string> gameRaw;
		FlattenArgs(args->Find("jvm"),jvmRaw);
		FlattenArgs(args->Find("game"),gameRaw);
		for(size_t i=0;i<jvmRaw.size();i++)
		{
			info.jvmArgs.push_back(ReplaceVars(jvmRaw[i],vars));
		}
		for(size_t i=0;i<gameRaw.size();i++)
		{
			info.gameArgs.push_back(ReplaceVars(gameRaw[i],vars));
		}
	}
	else
	{
		//1.12 及以前: 一整行 minecraftArguments
		string legacy=root.GetStr("minecraftArguments");
		if(legacy.empty())
		{
			err="版本 json 里既没有 arguments 也没有 minecraftArguments";
			return false;
		}
		vector<string> raw;
		SplitLegacyArgs(legacy,raw);
		for(size_t i=0;i<raw.size();i++)
		{
			info.gameArgs.push_back(ReplaceVars(raw[i],vars));
		}
	}
	return true;
}

//=================== 二进制读文件 & zip 解压 ===================
//把一段 raw deflate 数据解开
static bool InflateRaw(const unsigned char* src,size_t srcLen,vector<unsigned char>& out)
{
	z_stream zs;
	memset(&zs,0,sizeof(zs));
	if(inflateInit2(&zs,-MAX_WBITS)!=Z_OK)
	{
		return false;
	}
	zs.next_in=(Bytef*)src;
	zs.avail_in=(uInt)srcLen;

	unsigned char buf[32768];
	int ret=Z_OK;
	while(ret!=Z_STREAM_END)
	{
		zs.next_out=buf;
		zs.avail_out=sizeof(buf);
		ret=inflate(&zs,Z_NO_FLUSH);
		if(ret!=Z_OK&&ret!=Z_STREAM_END)
		{
			inflateEnd(&zs);
			return false;
		}
		out.insert(out.end(),buf,buf+(sizeof(buf)-zs.avail_out));
		if(ret==Z_OK&&zs.avail_out==sizeof(buf))
		{
			break;
		}
	}
	inflateEnd(&zs);
	return true;
}

static unsigned int ZipU32(const unsigned char* p)
{
	return (unsigned int)p[0]|((unsigned int)p[1]<<8)|((unsigned int)p[2]<<16)|((unsigned int)p[3]<<24);
}

//把 zip 里的 *.dll 解到 destDir(natives jar 只需要这一层)
//返回解出来的文件数
static int ExtractNativesZip(const string& zipPath,const string& destDir,string& err)
{
	string data;
	if(!ReadBinFile(zipPath,data))
	{
		err="读不了 natives 包: "+zipPath;
		return 0;
	}
	EnsureDirTree(destDir);

	const unsigned char* p=(const unsigned char*)data.data();
	size_t n=data.size();
	size_t i=0;
	int count=0;

	while(i+30<=n)
	{
		//local file header 固定签名 PK\003\004
		if(!(p[i]==0x50&&p[i+1]==0x4B&&p[i+2]==0x03&&p[i+3]==0x04))
		{
			break;
		}
		unsigned int method=ZipU32(p+i+8)&0xFFFF;
		unsigned int csize=ZipU32(p+i+18);
		unsigned int nameLen=ZipU32(p+i+26)&0xFFFF;
		unsigned int extraLen=ZipU32(p+i+28)&0xFFFF;

		if(i+30+nameLen+extraLen>n)
		{
			break;
		}
		string name((const char*)(p+i+30),nameLen);
		for(size_t k=0;k<name.size();k++)
		{
			if(name[k]=='/')
			{
				name[k]='\\';
			}
		}
		size_t dataStart=i+30+nameLen+extraLen;
		if(dataStart+csize>n)
		{
			break;
		}

		bool isDir=(name.empty()||name[name.size()-1]=='\\');
		bool isDll=(name.size()>4&&_stricmp(name.c_str()+name.size()-4,".dll")==0);
		if(!isDir&&isDll)
		{
			vector<unsigned char> out;
			bool ok=false;
			if(method==0)
			{
				out.assign(p+dataStart,p+dataStart+csize);
				ok=true;
			}
			else if(method==8)
			{
				ok=InflateRaw(p+dataStart,csize,out);
			}
			if(ok)
			{
				string full=destDir+"\\"+name;
				size_t cut=full.find_last_of('\\');
				if(cut!=string::npos)
				{
					EnsureDirTree(full.substr(0,cut));
				}
				HANDLE h=CreateFileW(W(full).c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
				                     FILE_ATTRIBUTE_NORMAL,NULL);
				if(h!=INVALID_HANDLE_VALUE)
				{
					DWORD done=0;
					if(!out.empty())
					{
						WriteFile(h,out.data(),(DWORD)out.size(),&done,NULL);
					}
					CloseHandle(h);
					count++;
				}
			}
		}

		i=dataStart+csize;
	}
	return count;
}

//=================== Java 探测 ===================
//按"越可能匹配版本越优先"的顺序找 javaw.exe
//没做版本校验: 找到就用, 起不来看报错(用户可以在配置里手动指定)
static string FindJava(const McVersion* vp,const string& mcRoot,int wantMajor=0)
{
	//1. 配置里手填的(版本设置优先)
	string cfg=CfgJavaPathFor(vp);
	if(!cfg.empty())
	{
		if(FileExists(cfg))
		{
			return cfg;
		}
		string alt=cfg+"\\bin\\javaw.exe";
		if(FileExists(alt))
		{
			return alt;
		}
	}

	//1.5 自己下载/手动安装过的 JRE: out\mc\jre\<主版本> (目录名是主版本号)
	if(wantMajor>0)
	{
		string own=ExeDir()+"out\\mc\\jre\\"+to_string(wantMajor)+"\\bin\\javaw.exe";
		if(FileExists(own))
		{
			return own;
		}
	}

	//2. 官方启动器自带的 runtime(版本最匹配)
	if(!mcRoot.empty())
	{
		string rt=mcRoot+"\\runtime";
		wstring pattern=W(rt+"\\*");
		WIN32_FIND_DATAW fd;
		HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
		if(h!=INVALID_HANDLE_VALUE)
		{
			do
			{
				if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0)
				{
					continue;
				}
				string name=U(fd.cFileName);
				if(name=="."||name=="..")
				{
					continue;
				}
				string cand=rt+"\\"+name+"\\bin\\javaw.exe";
				if(FileExists(cand))
				{
					FindClose(h);
					return cand;
				}
			}
			while(FindNextFileW(h,&fd));
			FindClose(h);
		}
	}

	//3. JAVA_HOME
	wchar_t buf[MAX_PATH*2]={0};
	if(GetEnvironmentVariableW(L"JAVA_HOME",buf,MAX_PATH*2)>0)
	{
		string home=U(buf);
		string cand=home+"\\bin\\javaw.exe";
		if(FileExists(cand))
		{
			return cand;
		}
	}

	//4. PATH 里的 javaw.exe
	wchar_t found[MAX_PATH*2]={0};
	if(SearchPathW(NULL,L"javaw.exe",NULL,MAX_PATH*2,found,NULL)>0)
	{
		string s=U(found);
		if(FileExists(s))
		{
			return s;
		}
	}

	//5. 常见安装目录扫一遍
	const wchar_t* bases[]={
		L"C:\\Program Files\\Java",
		L"C:\\Program Files\\Eclipse Adoptium",
		L"C:\\Program Files\\Microsoft",
		L"C:\\Program Files (x86)\\Java"
	};
	for(int b=0;b<4;b++)
	{
		string base=U(bases[b]);
		if(!DirExists(base))
		{
			continue;
		}
		wstring pattern=W(base+"\\*");
		WIN32_FIND_DATAW fd;
		HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
		if(h==INVALID_HANDLE_VALUE)
		{
			continue;
		}
		do
		{
			if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0)
			{
				continue;
			}
			string name=U(fd.cFileName);
			if(name=="."||name=="..")
			{
				continue;
			}
			string cand=base+"\\"+name+"\\bin\\javaw.exe";
			if(FileExists(cand))
			{
				FindClose(h);
				return cand;
			}
		}
		while(FindNextFileW(h,&fd));
		FindClose(h);
	}

	//6. 没指定主版本时(详情页显示), 扫一下 out\mc\jre 里随便哪个
	if(wantMajor==0)
	{
		string jreRoot=ExeDir()+"out\\mc\\jre";
		wstring pattern=W(jreRoot+"\\*");
		WIN32_FIND_DATAW fd;
		HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
		if(h!=INVALID_HANDLE_VALUE)
		{
			do
			{
				if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0)
				{
					continue;
				}
				string name=U(fd.cFileName);
				if(name=="."||name=="..")
				{
					continue;
				}
				string cand=jreRoot+"\\"+name+"\\bin\\javaw.exe";
				if(FileExists(cand))
				{
					FindClose(h);
					return cand;
				}
			}
			while(FindNextFileW(h,&fd));
			FindClose(h);
		}
	}

	return "";
}

//命令行里带空格的项要加引号
static string QuoteArg(const string& s)
{
	if(s.empty())
	{
		return "\"\"";
	}
	if(s.find(' ')!=string::npos||s.find('\t')!=string::npos)
	{
		return "\""+s+"\"";
	}
	return s;
}

//把用户填的额外参数按空白切分后追加到命令行(不处理引号里的空格, 和 JVM 参数的处理一致)
static void AppendUserArgs(string& cmdLine,const string& extra)
{
	if(extra.empty())
	{
		return;
	}
	string cur;
	for(size_t i=0;i<=extra.size();i++)
	{
		char c=(i<extra.size())?extra[i]:' ';
		if(c==' '||c=='\t')
		{
			if(!cur.empty())
			{
				cmdLine+=" ";
				cmdLine+=cur;
				cur="";
			}
		}
		else
		{
			cur+=c;
		}
	}
}

//=================== 启动 ===================
//返回 true = 进程已经起来了
static bool LaunchGame(const McVersion& v,string& err)
{
	McLaunchInfo info;
	if(!BuildLaunchInfo(v,info,err))
	{
		return false;
	}
	if(info.clientJar.empty()||!FileExists(info.clientJar))
	{
		err="缺少客户端 jar, 这个版本的安装并不完整: "+v.jarPath;
		return false;
	}

	//classpath 必须是 <全部库>;<客户端 jar>
	string cp;
	for(size_t i=0;i<info.cpItems.size();i++)
	{
		cp+=info.cpItems[i];
		cp+=";";
	}
	cp+=info.clientJar;

	//natives 解到版本目录下, 每次启动前重解一遍(文件很小, 省得判断新旧)
	string nativesDir=v.root+"\\versions\\"+v.name+"\\natives";
	if(!DirExists(nativesDir))
	{
		EnsureDirTree(nativesDir);
	}
	for(size_t i=0;i<info.nativeJars.size();i++)
	{
		if(FileExists(info.nativeJars[i]))
		{
			string subErr;
			ExtractNativesZip(info.nativeJars[i],nativesDir,subErr);
		}
	}

	//jvm 参数里如果已经带了 -cp / -classpath, 就不重复加
	bool hasCp=false;
	for(size_t i=0;i<info.jvmArgs.size();i++)
	{
		if(info.jvmArgs[i]=="-cp"||info.jvmArgs[i]=="-classpath")
		{
			hasCp=true;
			break;
		}
	}

	string java=FindJava(&v,v.root,info.javaMajor);
	if(java.empty())
	{
		//按版本 json 里要求的 javaVersion 自动下一份 Temurin JRE
		clearScreen();
		cout<<Z("没有可用的 Java, 正在自动准备 ","No usable Java, preparing ")<<
		     info.javaMajor<<Z(" ..."," ...")<<'\n';
		string jerr;
		java=McEnsureJava(info.javaMajor,jerr);
		if(java.empty())
		{
			err="没找到 Java, 自动下载也失败了: "+jerr;
			return false;
		}
		clearScreen();
		cout<<Z("Java 已就绪: ","Java ready: ")<<java<<'\n';
		Sleep(800);
	}

	//---------- 拼命令行 ----------
	string cmdLine;
	cmdLine+="\""+java+"\"";

	char numBuf[64];
	sprintf(numBuf," -Xmx%dM",CfgMemoryMbFor(&v));
	cmdLine+=numBuf;

	//用户自定义的 jvm 参数(按空格切, 不处理引号里的空格)
	string extra=CfgJvmArgsFor(&v);
	if(!extra.empty())
	{
		string cur;
		for(size_t i=0;i<=extra.size();i++)
		{
			char c=(i<extra.size())?extra[i]:' ';
			if(c==' '||c=='\t')
			{
				if(!cur.empty())
				{
					cmdLine+=" ";
					cmdLine+=cur;
					cur="";
				}
			}
			else
			{
				cur+=c;
			}
		}
	}

	//jvm 参数里已经替换好了 real classpath, 原样加进去即可
	for(size_t i=0;i<info.jvmArgs.size();i++)
	{
		cmdLine+=" ";
		cmdLine+=QuoteArg(info.jvmArgs[i]);
	}
	if(!hasCp)
	{
		cmdLine+=" -cp ";
		cmdLine+=QuoteArg(cp);
	}

	cmdLine+=" ";
	cmdLine+=QuoteArg(info.mainClass);

	//窗口大小(版本设置里填了 宽x高 才加, 否则保持游戏默认)
	{
		string ws=CfgWindowFor(&v);
		int ww=0,wh=0;
		if(sscanf(ws.c_str(),"%dx%d",&ww,&wh)==2&&ww>=100&&wh>=100)
		{
			cmdLine+=" --width "+to_string(ww)+" --height "+to_string(wh);
		}
	}

	for(size_t i=0;i<info.gameArgs.size();i++)
	{
		cmdLine+=" ";
		cmdLine+=QuoteArg(info.gameArgs[i]);
	}

	//用户自定义的游戏参数(放在最后, 可以覆盖前面 --width 之类)
	AppendUserArgs(cmdLine,CfgGameArgsFor(&v));

	//工作目录: 自定义目录 > 版本隔离(versions\<版本名>) > MC 根目录
	string workDir=McGameDirFor(v);

	//---------- CreateProcess ----------
	STARTUPINFOW si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si,sizeof(si));
	si.cb=sizeof(si);
	ZeroMemory(&pi,sizeof(pi));

	//CreateProcessW 要可写的命令行缓冲区
	wstring wcmd=W(cmdLine);
	vector<wchar_t> buf(wcmd.begin(),wcmd.end());
	buf.push_back(0);

	wstring wwork=W(workDir);

	BOOL ok=CreateProcessW(W(java).c_str(),buf.data(),NULL,NULL,FALSE,
	                       0,NULL,wwork.empty()?NULL:wwork.c_str(),&si,&pi);
	if(!ok)
	{
		char tmp[128];
		sprintf(tmp,"启动失败(错误码 %lu)。",GetLastError());
		err=tmp;
		return false;
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return true;
}

//=================== 界面 ===================

//路径太长会把边框撑破, 只留最后两段
static string ShortRoot(const string& root)
{
	string s=root;
	if(s.size()<=28)
	{
		return s;
	}
	size_t p1=s.find_last_of('\\');
	if(p1==string::npos||p1==0)
	{
		return s;
	}
	size_t p2=s.find_last_of('\\',p1-1);
	if(p2==string::npos)
	{
		return "..."+s.substr(p1);
	}
	return "..."+s.substr(p2);
}

//=================== 启动/版本设置 (双栏) ===================
//vp==NULL: 全局设置(默认值, 存在 out\mc\find\config.ini)
//vp!=NULL: 某个版本的独立设置(out\mc\find\vercfg\<版本>.ini, 留空 = 继承全局)
static string SrcTag(const McVersion* vp,const char* key)
{
	if(vp==NULL)
	{
		return "";
	}
	string ver=VerCfgGet(*vp,key);
	return ver.empty()?Z(" (继承全局)"," (from global)"):Z(" (版本设置)"," (version)");
}

static void PageConfig(const McVersion* vp)
{
	bool isGlobal=(vp==NULL);
	while(true)
	{
		TwoPane pane;
		pane.leftRatio=46;

		int no=1;
		if(isGlobal)
		{
			pane.left.push_back(to_string(no++)+Z(".离线用户名: ",". Offline username: ")+CfgUserName());
		}
		string memStr=to_string(CfgMemoryMbFor(vp))+" MB"+SrcTag(vp,"memory_mb");
		if(vp==NULL&&CfgMemoryIsAuto(NULL))
		{
			memStr+=Z(" (自动推荐)"," (auto)");
		}
		pane.left.push_back(to_string(no++)+Z(".最大内存: ",". Max memory: ")+memStr);

		string jvm=CfgFor(vp,"jvm_args","");
		pane.left.push_back(to_string(no++)+Z(".JVM 参数: ",". JVM args: ")+(jvm.empty()?string(Z("(无)","(none)")):jvm)+SrcTag(vp,"jvm_args"));

		string jp=CfgFor(vp,"java","");
		pane.left.push_back(to_string(no++)+Z(".Java 路径: ",". Java path: ")+(jp.empty()?string(Z("自动探测","auto")):ShortRoot(jp))+SrcTag(vp,"java"));

		string gd=CfgFor(vp,"game_dir","");
		pane.left.push_back(to_string(no++)+Z(".游戏目录: ",". Game dir: ")+(gd.empty()?string(Z("跟随隔离设置","follow isolation")):ShortRoot(gd))+SrcTag(vp,"game_dir"));

		bool iso=CfgIsolateFor(vp);
		pane.left.push_back(to_string(no++)+Z(".版本隔离: ",". Version isolation: ")+
		                    (iso?string(Z("开启","on")):string(Z("关闭(共用根目录)","off (shared root)")))+SrcTag(vp,"isolate"));

		string ws=CfgWindowFor(vp);
		pane.left.push_back(to_string(no++)+Z(".窗口大小: ",". Window size: ")+(ws.empty()?string(Z("默认","default")):ws)+SrcTag(vp,"window_size"));

		string ga=CfgFor(vp,"game_args","");
		pane.left.push_back(to_string(no++)+Z(".游戏参数: ",". Game args: ")+(ga.empty()?string(Z("(无)","(none)")):ga)+SrcTag(vp,"game_args"));

		if(isGlobal)
		{
			pane.left.push_back(to_string(no++)+".手动安装 Java (从 zip)");
		}
		else
		{
			pane.left.push_back(to_string(no++)+".清除本版本单独设置");
		}

		if(isGlobal)
		{
			pane.right.push_back(Z("全局设置: 所有版本的默认值","Global defaults for every version"));
			pane.right.push_back("");
			pane.right.push_back(Z("9.从 zip 装 Java","9. Install Java zip"));
		}
		else
		{
			pane.right.push_back(Z("版本设置: 只对当前版本生效","Only for this version"));
			pane.right.push_back(Z("留空则继承全局设置","Empty = inherit global"));
			pane.right.push_back("");
			pane.right.push_back(Z("右侧的编号和左侧一一对应","Numbers on the left match the keys"));
		}
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(isGlobal?string(Z("全局设置","Global settings")):(string(Z("版本设置 - ","Version settings - "))+vp->name));

		int maxItem=isGlobal?9:8;
		string keys="0 1 2 3 4 5 6 7 8 9";
		//版本设置只有 0~8
		if(!isGlobal)
		{
			keys="0 1 2 3 4 5 6 7 8";
		}
		string c=PressTest(keys);
		if(c=="0"||c=="Esc")
		{
			return;
		}

		//把编号映射到对应的配置项 key
		//全局: 1=username 2=memory_mb 3=jvm_args 4=java 5=game_dir 6=isolate 7=window_size 8=game_args 9=java手动
		//版本: 1=memory_mb 2=jvm_args 3=java 4=game_dir 5=isolate 6=window_size 7=game_args 8=清除
		if(c.size()!=1||c[0]<'1'||c[0]>='0'+maxItem+1)
		{
			continue;
		}
		int sel=c[0]-'0';

		if(isGlobal&&sel==1)
		{
			string v=CinString("name",Z("请输入默认离线用户名(1~16 位字母/数字)","Enter default offline username"));
			v=Trim(v);
			if(!v.empty()&&v.size()<=16)
			{
				ConfigSet("username",v);
			}
			continue;
		}
		if(isGlobal&&sel==9)
		{
			//手动安装 Java(从 zip)
			while(true)
			{
				TwoPane jp2;
				jp2.leftRatio=50;
				jp2.left.push_back(string(Z("镜像(推荐): ","TUNA mirror: ")));
				jp2.left.push_back("https://mirrors.tuna.tsinghua.edu.cn/Adoptium/");
				jp2.left.push_back(Z("下载 <主版本>/jre/x64/windows/ 下的","Pick OpenJDK*U-jre_x64_windows_hotspot_*.zip"));
				jp2.left.push_back("OpenJDK*U-jre_x64_windows_hotspot_*.zip");
				jp2.left.push_back("");
				jp2.left.push_back(Z("1.选择已下载的 zip 安装","1. Install from a downloaded zip"));
				jp2.left.push_back(Z("0.返回","0. Back"));
				jp2.right.push_back(Z("自动下载一直失败时用这个","Use when auto download keeps failing"));
				jp2.Draw(Z("手动安装 Java","Install Java manually"));
				string jc=PressTest("0 1");
				if(jc=="0")
				{
					break;
				}
				clearScreen();
				cout<<Z("把下载好的 zip 拖进窗口, 或输入完整路径(直接回车返回): ",
				        "Drag the zip here or type its full path (Enter to go back): ")<<'\n';
				string zp=PressTest("Free");
				zp=Trim(zp);
				if(zp.size()>=2&&zp[0]=='"'&&zp[zp.size()-1]=='"')
				{
					zp=zp.substr(1,zp.size()-2);
				}
				if(zp.empty())
				{
					continue;
				}
				int major=0;
				string jerr;
				string installed=McInstallJavaFromZip(zp,major,jerr);
				if(installed.empty())
				{
					cout<<Z("安装失败: ","Install failed: ")<<jerr<<'\n';
				}
				else
				{
					cout<<Z("安装完成: ","Installed: ")<<ShortRoot(installed)<<'\n';
					cout<<Z("启动需要 Java ","Game requiring Java ")<<major<<Z(" 的版本时会自动用它。"," will use it automatically.")<<'\n';
				}
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
			}
			continue;
		}

		if(!isGlobal&&sel==8)
		{
			DeleteFileW(W(VerCfgFile(*vp)).c_str());
			continue;
		}

		//把 sel 定到配置 key
		const char* key="";
		if(isGlobal)
		{
			switch(sel)
			{
			case 2: key="memory_mb"; break;
			case 3: key="jvm_args"; break;
			case 4: key="java"; break;
			case 5: key="game_dir"; break;
			case 6: key="isolate"; break;
			case 7: key="window_size"; break;
			case 8: key="game_args"; break;
			default: break;
			}
		}
		else
		{
			switch(sel)
			{
			case 1: key="memory_mb"; break;
			case 2: key="jvm_args"; break;
			case 3: key="java"; break;
			case 4: key="game_dir"; break;
			case 5: key="isolate"; break;
			case 6: key="window_size"; break;
			case 7: key="game_args"; break;
			default: break;
			}
		}
		if(key[0]==0)
		{
			continue;
		}
		string k=key;
		if(k=="memory_mb")
		{
			clearScreen();
			cout<<Z("当前最大内存: ","Current max memory: ")<<CfgMemoryMbFor(vp)<<" MB";
			if(CfgMemoryIsAuto(vp))
			{
				cout<<Z(" (自动推荐)"," (auto)");
			}
			cout<<'\n';
			cout<<Z("按本机物理内存推荐: ","Recommended for this PC: ")<<McRecommendMemoryMb()<<" MB"<<'\n';
			cout<<Z("请输入新的数值(MB, 512~32768, 直接回车保持不变): ","Enter the new value (MB, 512-32768, Enter to keep): ")<<'\n';
			int mb=ReadInt();
			if(mb>=512&&mb<=32768)
			{
				CfgStore(vp,key,to_string(mb));
			}
			continue;
		}
		if(k=="isolate")
		{
			CfgStore(vp,key,CfgIsolateFor(vp)?"0":"1");
			continue;
		}
		if(k=="jvm_args")
		{
			clearScreen();
			cout<<Z("请输入额外的 JVM 参数(直接回车=清除该项)","Enter extra JVM arguments (Enter to clear)")<<'\n';
			CfgStore(vp,key,Trim(PressTest("Free")));
			continue;
		}
		if(k=="game_args")
		{
			clearScreen();
			cout<<Z("请输入额外的游戏参数(例如 --demo; 直接回车=清除该项)","Enter extra game arguments (e.g. --demo; Enter to clear)")<<'\n';
			CfgStore(vp,key,Trim(PressTest("Free")));
			continue;
		}
		if(k=="java")
		{
			clearScreen();
			cout<<Z("请输入 javaw.exe 的完整路径(直接回车=自动探测)","Enter the full path of javaw.exe (Enter = auto)")<<'\n';
			string v=Trim(PressTest("Free"));
			if(v.size()>=2&&v[0]=='"'&&v[v.size()-1]=='"')
			{
				v=v.substr(1,v.size()-2);
			}
			CfgStore(vp,key,v);
			continue;
		}
		if(k=="game_dir")
		{
			clearScreen();
			cout<<Z("请输入游戏目录(直接回车=跟随隔离设置)","Enter the game folder (Enter = follow isolation)")<<'\n';
			string v=Trim(PressTest("Free"));
			if(v.size()>=2&&v[0]=='"'&&v[v.size()-1]=='"')
			{
				v=v.substr(1,v.size()-2);
			}
			CfgStore(vp,key,StripTrailingSlash(v));
			continue;
		}
		if(k=="window_size")
		{
			clearScreen();
			cout<<Z("请输入窗口大小, 格式 宽x高(例如 854x480; 直接回车=游戏默认)","Enter window size as WxH (e.g. 854x480; Enter = default)")<<'\n';
			string v=Trim(PressTest("Free"));
			int ww=0,wh=0;
			if(!v.empty()&&sscanf(v.c_str(),"%dx%d",&ww,&wh)!=2)
			{
				clearScreen();
				cout<<Z("格式不对, 要像 854x480 这样。","Bad format, use WxH like 854x480.")<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			CfgStore(vp,key,v);
			continue;
		}
	}
}

//详情页用: 判断这个版本到底有没有可用的客户端 jar
//继承版本(Forge/Fabric 那种只写自己那部分的)的 jar 在父版本目录里
static bool HasUsableJar(const McVersion& v)
{
	if(FileExists(v.jarPath))
	{
		return true;
	}
	string text;
	if(!ReadTextFile(v.jsonPath,text))
	{
		return false;
	}
	JsonValue root;
	string jerr;
	if(!JsonParse(text,root,jerr))
	{
		return false;
	}
	string pn=root.GetStr("inheritsFrom");
	if(pn.empty())
	{
		return false;
	}
	string pj=v.root+"\\versions\\"+pn+"\\"+pn+".jar";
	return FileExists(pj);
}

//=================== 启动日志摘要 ===================
//只读文件末尾 maxBytes 字节: latest.log 可能有几 MB, 不必整份读进来
static bool ReadFileTail(const string& path,size_t maxBytes,string& out)
{
	out="";
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	LARGE_INTEGER sz;
	if(!GetFileSizeEx(h,&sz))
	{
		CloseHandle(h);
		return false;
	}
	unsigned long long total=(unsigned long long)sz.QuadPart;
	unsigned long long start=(total>maxBytes)?(total-maxBytes):0;
	LARGE_INTEGER pos;
	pos.QuadPart=(LONGLONG)start;
	if(!SetFilePointerEx(h,pos,NULL,FILE_BEGIN))
	{
		CloseHandle(h);
		return false;
	}
	out.resize((size_t)(total-start));
	DWORD got=0;
	if(!out.empty()&&!ReadFile(h,&out[0],(DWORD)out.size(),&got,NULL))
	{
		CloseHandle(h);
		return false;
	}
	out.resize(got);
	CloseHandle(h);
	if(start>0)
	{
		//可能从一行中间切开: 丢掉第一段碎片, 保证从完整行开始
		size_t nl=out.find('\n');
		if(nl!=string::npos)
		{
			out=out.substr(nl+1);
		}
		else
		{
			out="";
		}
	}
	//去掉 UTF-8 BOM(不常见, 防一下)
	if(out.size()>=3&&(unsigned char)out[0]==0xEF&&(unsigned char)out[1]==0xBB&&(unsigned char)out[2]==0xBF)
	{
		out=out.substr(3);
	}
	return true;
}

//日志里像错误/异常的行
static bool IsLogErrorLine(const string& line)
{
	string low;
	low.reserve(line.size());
	for(size_t i=0;i<line.size();i++)
	{
		char ch=line[i];
		if(ch>='A'&&ch<='Z')
		{
			ch=(char)(ch-'A'+'a');
		}
		low+=ch;
	}
	static const char* keywords[]={"error","exception","fatal","caused by","crash","failed"};
	int count=(int)(sizeof(keywords)/sizeof(keywords[0]));
	for(int i=0;i<count;i++)
	{
		if(low.find(keywords[i])!=string::npos)
		{
			return true;
		}
	}
	return false;
}

//按字符数截断(UTF-8 安全), 免得一条超长堆栈把屏幕撑爆
static string CutLogLine(const string& s,size_t maxChars)
{
	size_t chars=0;
	size_t i=0;
	while(i<s.size()&&chars<maxChars)
	{
		unsigned char c=(unsigned char)s[i];
		size_t len=1;
		if(c>=0xF0)
		{
			len=4;
		}
		else if(c>=0xE0)
		{
			len=3;
		}
		else if(c>=0xC0)
		{
			len=2;
		}
		if(i+len>s.size())
		{
			break;
		}
		i+=len;
		chars++;
	}
	string r=s.substr(0,i);
	if(i<s.size())
	{
		r+="...";
	}
	return r;
}

//只读文件开头 maxBytes 字节(崩溃报告开头就有 Description / Time / Caused by, 不用整份读)
static bool ReadFileHead(const string& path,size_t maxBytes,string& out)
{
	out="";
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return false;
	}
	vector<char> buf(maxBytes);
	DWORD got=0;
	BOOL ok=ReadFile(h,&buf[0],(DWORD)maxBytes,&got,NULL);
	CloseHandle(h);
	if(!ok||got==0)
	{
		return false;
	}
	out.assign(&buf[0],got);
	if(out.size()>=3&&(unsigned char)out[0]==0xEF&&(unsigned char)out[1]==0xBB&&(unsigned char)out[2]==0xBF)
	{
		out=out.substr(3);
	}
	return true;
}

//在 crash-reports 目录里找最新改动的一个文件; 找不到返回空串
static string NewestCrashReport(const string& dir)
{
	string best="";
	unsigned long long bestTime=0;
	wstring pattern=W(dir)+L"\\*";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return best;
	}
	do
	{
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			continue;
		}
		unsigned long long t=((unsigned long long)fd.ftLastWriteTime.dwHighDateTime<<32)|(unsigned long long)fd.ftLastWriteTime.dwLowDateTime;
		if(t>=bestTime)
		{
			bestTime=t;
			best=dir+"\\"+U(fd.cFileName);
		}
	}while(FindNextFileW(h,&fd));
	FindClose(h);
	return best;
}

//崩溃报告摘要: 看最新一份的开头, 挑出 Description / Time / 异常类 / Caused by 这几类行
static void ShowCrashReportSummary(const McVersion& v)
{
	string dir=McGameDirFor(v)+"\\crash-reports";
	string path=NewestCrashReport(dir);
	if(path.empty())
	{
		return;   //没崩溃过(或没有这个目录): 不占屏幕
	}
	string head;
	if(!ReadFileHead(path,8192,head))
	{
		return;
	}
	vector<string> desc;
	vector<string> exc;
	vector<string> caused;
	size_t start=0;
	while(start<head.size())
	{
		size_t nl=head.find('\n',start);
		string line;
		if(nl==string::npos)
		{
			line=head.substr(start);
			start=head.size();
		}
		else
		{
			line=head.substr(start,nl-start);
			start=nl+1;
		}
		if(!line.empty()&&line[line.size()-1]=='\r')
		{
			line.erase(line.size()-1);
		}
		if(line.empty())
		{
			continue;
		}
		if(line.find("Caused by:")!=string::npos)
		{
			if(caused.size()<3)
			{
				caused.push_back(line);
			}
			continue;
		}
		if(line.find("Description:")!=string::npos||line.find("Time:")!=string::npos||line.find("Minecraft Version:")!=string::npos)
		{
			if(desc.size()<6)
			{
				desc.push_back(line);
			}
			continue;
		}
		//异常首行通常是 java.lang.XxxException: ... (不缩进, 不是 at ...)
		if(line[0]!=' '&&line[0]!='\t'&&(line.find("Exception")!=string::npos||line.find("Error")!=string::npos))
		{
			if(exc.size()<2)
			{
				exc.push_back(line);
			}
		}
	}
	cout<<'\n'<<Z("===== 崩溃报告摘要 =====","===== Crash report summary =====")<<'\n';
	cout<<Z("最新报告: ","Latest report: ")<<path<<'\n';
	if(desc.empty()&&exc.empty()&&caused.empty())
	{
		cout<<Z("报告里没找到常见的摘要行, 请直接打开上面的文件查看。","No common summary lines found; open the file above to read it.")<<'\n';
		return;
	}
	for(size_t i=0;i<desc.size();i++)
	{
		cout<<"  "<<CutLogLine(desc[i],160)<<'\n';
	}
	for(size_t i=0;i<exc.size();i++)
	{
		cout<<"  "<<CutLogLine(exc[i],160)<<'\n';
	}
	for(size_t i=0;i<caused.size();i++)
	{
		cout<<"  "<<CutLogLine(caused[i],160)<<'\n';
	}
	cout<<Z("完整报告见上面的路径。","Full report is at the path above.")<<'\n';
}

//在屏幕上打印某个版本的 logs\latest.log 摘要
static void ShowLaunchLogSummary(const McVersion& v)
{
	string logPath=McGameDirFor(v)+"\\logs\\latest.log";
	cout<<'\n'<<Z("===== 启动日志摘要 =====","===== Launch log summary =====")<<'\n';
	cout<<Z("日志文件: ","Log file: ")<<logPath<<'\n';

	string tail;
	if(!ReadFileTail(logPath,32768,tail))
	{
		cout<<Z("找不到或打不开日志文件。请先启动一次游戏, 日志会生成在游戏目录的 logs\\latest.log。",
		        "The log file is missing or unreadable. Launch the game once first; the log is written to logs\\latest.log in the game folder.")<<'\n';
		ShowCrashReportSummary(v);
		return;
	}

	//按行拆开(兼容 \r\n)
	vector<string> lines;
	size_t start=0;
	while(start<tail.size())
	{
		size_t nl=tail.find('\n',start);
		string line;
		if(nl==string::npos)
		{
			line=tail.substr(start);
			start=tail.size();
		}
		else
		{
			line=tail.substr(start,nl-start);
			start=nl+1;
		}
		if(!line.empty()&&line[line.size()-1]=='\r')
		{
			line.erase(line.size()-1);
		}
		if(!line.empty())
		{
			lines.push_back(line);
		}
	}
	if(lines.empty())
	{
		cout<<Z("日志里没有内容。","The log is empty.")<<'\n';
		ShowCrashReportSummary(v);
		return;
	}

	//优先显示像错误/异常的行; 一条都找不到就显示最后几行
	vector<string> picked;
	for(size_t i=0;i<lines.size();i++)
	{
		if(IsLogErrorLine(lines[i]))
		{
			picked.push_back(lines[i]);
		}
	}
	bool fromErrors=!picked.empty();
	if(!fromErrors)
	{
		picked=lines;
	}
	size_t count=picked.size()>8?8:picked.size();
	size_t begin=picked.size()-count;
	if(fromErrors)
	{
		cout<<Z("发现可能相关的错误行, 显示最后 ","Likely error lines found; showing the last ")<<count<<Z(" 条:"," lines:")<<'\n';
	}
	else
	{
		cout<<Z("没有发现明显的错误关键字, 显示日志最后 ","No obvious error keywords; showing the last ")<<count<<Z(" 行:"," lines:")<<'\n';
	}
	for(size_t i=begin;i<picked.size();i++)
	{
		cout<<"  "<<CutLogLine(picked[i],160)<<'\n';
	}
	cout<<Z("完整日志见上面的路径。","Full log is at the path above.")<<'\n';
	ShowCrashReportSummary(v);
}

//=================== 版本目录管理 ===================
//用资源管理器打开目录; 不存在就提示一句
static void OpenFolderFor(const string& dir)
{
	if(!DirExists(dir))
	{
		clearScreen();
		cout<<Z("目录不存在: ","Folder does not exist: ")<<dir<<'\n';
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		PressTest("ALL");
		return;
	}
	ShellExecuteW(NULL,L"open",W(dir).c_str(),NULL,NULL,SW_SHOWNORMAL);
}

//递归删除目录; 符号链接/junction 只删链接本身不跟进去, 只读文件先去掉只读属性
static bool DeleteDirTree(const wstring& dir)
{
	wstring base=dir;
	if(!base.empty()&&base[base.size()-1]!=L'\\')
	{
		base+=L'\\';
	}
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW((base+L"*").c_str(),&fd);
	if(h!=INVALID_HANDLE_VALUE)
	{
		do
		{
			if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
			{
				continue;
			}
			wstring full=base+fd.cFileName;
			if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
			{
				if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
				{
					RemoveDirectoryW(full.c_str());
				}
				else
				{
					DeleteDirTree(full);
				}
			}
			else
			{
				SetFileAttributesW(full.c_str(),FILE_ATTRIBUTE_NORMAL);
				DeleteFileW(full.c_str());
			}
		}while(FindNextFileW(h,&fd));
		FindClose(h);
	}
	return RemoveDirectoryW(dir.c_str())!=FALSE;
}

//把一个版本从缓存列表(versions.txt)里去掉, 免得删完列表里还挂着
static void RemoveVersionFromCache(const McVersion& v)
{
	vector<McVersion> all;
	LoadVersions(all);
	vector<McVersion> keep;
	for(size_t i=0;i<all.size();i++)
	{
		if(all[i].name==v.name&&all[i].root==v.root)
		{
			continue;
		}
		keep.push_back(all[i]);
	}
	SaveVersions(keep);
}

//=================== 资源包 / 光影包管理 ===================
struct PackItem
{
	string name;      //磁盘上的名字(禁用时带 .disabled 后缀)
	bool disabled;
};

//列出目录里的资源包/光影包(文件或文件夹都算), 按名字排序
static void ListPacks(const string& dir,vector<PackItem>& out)
{
	out.clear();
	wstring pattern=W(dir)+L"\\*";
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
		{
			continue;
		}
		PackItem it;
		it.name=U(fd.cFileName);
		size_t len=it.name.size();
		it.disabled=(len>9&&it.name.compare(len-9,9,".disabled")==0);
		out.push_back(it);
	}while(FindNextFileW(h,&fd));
	FindClose(h);
	sort(out.begin(),out.end(),[](const PackItem& a,const PackItem& b){return a.name<b.name;});
}

static int CountPacks(const string& dir)
{
	vector<PackItem> packs;
	ListPacks(dir,packs);
	return (int)packs.size();
}

//递归复制目录(导入文件夹形式的包用)
static bool CopyDirTree(const wstring& src,const wstring& dst)
{
	CreateDirectoryW(dst.c_str(),NULL);
	wstring pattern=src;
	if(!pattern.empty()&&pattern[pattern.size()-1]!=L'\\')
	{
		pattern+=L'\\';
	}
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW((pattern+L"*").c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return true;   //空目录也算成功
	}
	bool ok=true;
	do
	{
		if(wcscmp(fd.cFileName,L".")==0||wcscmp(fd.cFileName,L"..")==0)
		{
			continue;
		}
		wstring s=pattern+fd.cFileName;
		wstring d=dst;
		if(!d.empty()&&d[d.size()-1]!=L'\\')
		{
			d+=L'\\';
		}
		d+=fd.cFileName;
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
			{
				continue;
			}
			if(!CopyDirTree(s,d))
			{
				ok=false;
			}
		}
		else
		{
			if(!CopyFileW(s.c_str(),d.c_str(),TRUE))
			{
				ok=false;
			}
		}
	}while(FindNextFileW(h,&fd));
	FindClose(h);
	return ok;
}

//资源包(shaders=false -> resourcepacks) / 光影包(shaders=true -> shaderpacks) 列表页
static void PagePackList(const McVersion& v,bool shaders)
{
	string dir=McGameDirFor(v)+(shaders?"\\shaderpacks":"\\resourcepacks");
	string title=shaders?string(Z("光影包","Shader packs")):string(Z("资源包","Resource packs"));
	int page=0;
	const int perPage=8;
	while(true)
	{
		vector<PackItem> packs;
		ListPacks(dir,packs);
		int total=(int)packs.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1)
		{
			pages=1;
		}
		if(page>=pages)
		{
			page=pages-1;
		}
		if(page<0)
		{
			page=0;
		}
		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total)
		{
			end=total;
		}

		TwoPane pane;
		pane.leftRatio=58;
		for(int i=begin;i<end;i++)
		{
			char num[16];
			sprintf(num,"%d. ",i-begin+1);
			string shown=packs[i].name;
			if(packs[i].disabled)
			{
				shown=shown.substr(0,shown.size()-9);
			}
			string line=string(num)+CutLogLine(shown,40);
			line+=packs[i].disabled?Z("  [已禁用]","  [disabled]"):Z("  [启用]","  [enabled]");
			pane.left.push_back(line);
		}
		if(total==0)
		{
			pane.left.push_back(shaders?string(Z("(还没有光影包)","(no shader packs yet)")):string(Z("(还没有资源包)","(no resource packs yet)")));
		}
		pane.right.push_back(Z("目标版本: ","Target: ")+v.name);
		pane.right.push_back((shaders?string(Z("shaderpacks 目录: ","shaderpacks folder: ")):string(Z("resourcepacks 目录: ","resourcepacks folder: ")))+ShortRoot(dir));
		pane.right.push_back(Z("共 ","Total ")+to_string(total)+Z(" 个"," items"));
		if(pages>1)
		{
			pane.right.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+"  N/P");
		}
		pane.right.push_back("");
		pane.right.push_back(Z("输入编号管理  I.导入  0.返回","Number to manage  I.Import  0.Back"));
		pane.Draw(title);

		string keys="0 1 2 3 4 5 6 7 8 I";
		if(pages>1)
		{
			keys+=" N P";
		}
		string c=PressTest(keys);
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="N"||c=="n")
		{
			if(page+1<pages)
			{
				page++;
			}
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(page>0)
			{
				page--;
			}
			continue;
		}
		if(c=="I"||c=="i")
		{
			clearScreen();
			cout<<title<<Z(" - 导入"," - Import")<<'\n';
			cout<<(shaders?string(Z("把光影包(.zip 或文件夹)复制到 shaderpacks 目录。","Copy a shader pack (.zip or folder) into the shaderpacks folder."))
			              :string(Z("把资源包(.zip 或文件夹)复制到 resourcepacks 目录。","Copy a resource pack (.zip or folder) into the resourcepacks folder.")))<<'\n';
			cout<<Z("输入源路径(可把文件/文件夹拖进窗口; 直接回车返回): ","Enter source path (drag the file/folder here; Enter to go back): ");
			string raw=PressTest("Free");
			string src=Trim(raw);
			if(src.size()>=2&&src[0]=='"'&&src[src.size()-1]=='"')
			{
				src=Trim(src.substr(1,src.size()-2));
			}
			if(src.empty())
			{
				continue;
			}
			wstring wsrc=W(src);
			DWORD attr=GetFileAttributesW(wsrc.c_str());
			if(attr==INVALID_FILE_ATTRIBUTES)
			{
				clearScreen();
				cout<<Z("找不到这个文件或文件夹: ","Not found: ")<<src<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			string base=src;
			size_t cut=base.find_last_of("\\/");
			if(cut!=string::npos)
			{
				base=base.substr(cut+1);
			}
			if(base.empty())
			{
				continue;
			}
			if(!DirExists(dir))
			{
				EnsureDirTree(dir);
			}
			string dst=dir+"\\"+base;
			if(GetFileAttributesW(W(dst).c_str())!=INVALID_FILE_ATTRIBUTES)
			{
				clearScreen();
				cout<<Z("目标目录里已经有同名的项: ","An item with the same name already exists: ")<<base<<'\n';
				cout<<Z("请先删除或改名后再导入。","Delete or rename it first.")<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			bool ok=false;
			if(attr&FILE_ATTRIBUTE_DIRECTORY)
			{
				ok=CopyDirTree(wsrc,W(dst));
			}
			else
			{
				ok=CopyFileW(wsrc.c_str(),W(dst).c_str(),TRUE)!=FALSE;
			}
			clearScreen();
			if(ok)
			{
				cout<<Z("导入成功: ","Imported: ")<<base<<'\n';
			}
			else
			{
				cout<<Z("导入失败(可能是权限或磁盘问题): ","Import failed (permission or disk issue): ")<<base<<'\n';
			}
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='8')
		{
			int idx=begin+(c[0]-'1');
			if(idx<0||idx>=total)
			{
				continue;
			}
			string full=dir+"\\"+packs[idx].name;
			wstring wfull=W(full);
			DWORD fattr=GetFileAttributesW(wfull.c_str());
			bool isDir=(fattr!=INVALID_FILE_ATTRIBUTES&&(fattr&FILE_ATTRIBUTE_DIRECTORY));
			bool disabled=packs[idx].disabled;
			string shown=packs[idx].name;
			if(disabled)
			{
				shown=shown.substr(0,shown.size()-9);
			}
			while(true)
			{
				TwoPane op;
				op.leftRatio=55;
				op.left.push_back(title+": "+CutLogLine(shown,40));
				op.left.push_back(disabled?Z("状态: 已禁用","State: disabled"):Z("状态: 启用","State: enabled"));
				op.right.push_back(disabled?Z("1.启用","1. Enable"):Z("1.禁用","1. Disable"));
				op.right.push_back(Z("2.删除","2. Delete"));
				op.right.push_back("0."+string(Z("返回","Back")));
				op.Draw(title+Z("操作"," actions"));
				string oc=PressTest("0 1 2");
				if(oc=="0"||oc=="Esc")
				{
					break;
				}
				if(oc=="1")
				{
					string target=disabled?(dir+"\\"+shown):(full+".disabled");
					if(!MoveFileW(wfull.c_str(),W(target).c_str()))
					{
						clearScreen();
						cout<<Z("改名失败(文件可能被占用)","Rename failed (file in use?)")<<'\n';
						cout<<Z("键入任意键返回","Press any key to return")<<'\n';
						PressTest("ALL");
					}
					break;
				}
				if(oc=="2")
				{
					clearScreen();
					cout<<Z("确定要删除吗? (Y/N): ","Delete it? (Y/N): ");
					string yn=PressTest("Y N");
					if(yn!="Y"&&yn!="y")
					{
						continue;
					}
					bool ok=false;
					if(isDir)
					{
						ok=DeleteDirTree(wfull);
					}
					else
					{
						ok=DeleteFileW(wfull.c_str())!=FALSE;
					}
					clearScreen();
					if(ok)
					{
						cout<<Z("已删除: ","Deleted: ")<<shown<<'\n';
					}
					else
					{
						cout<<Z("删除失败(文件可能被占用或没有权限)","Delete failed (in use or no permission)")<<'\n';
					}
					cout<<Z("键入任意键返回","Press any key to return")<<'\n';
					PressTest("ALL");
					break;
				}
			}
			continue;
		}
	}
}

//资源包 / 光影包管理入口
static void PagePacks(const McVersion& v)
{
	while(true)
	{
		string gd=McGameDirFor(v);
		TwoPane pane;
		pane.leftRatio=55;
		pane.left.push_back(Z("目标版本: ","Target: ")+v.name);
		pane.left.push_back(Z("游戏目录: ","Game folder: ")+ShortRoot(gd));
		pane.left.push_back(Z("资源包: ","Resource packs: ")+to_string(CountPacks(gd+"\\resourcepacks"))+Z(" 个"," items"));
		pane.left.push_back(Z("光影包: ","Shader packs: ")+to_string(CountPacks(gd+"\\shaderpacks"))+Z(" 个"," items"));
		pane.right.push_back(Z("1.资源包 (resourcepacks)","1. Resource packs (resourcepacks)"));
		pane.right.push_back(Z("2.光影包 (shaderpacks)","2. Shader packs (shaderpacks)"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("资源包 / 光影包","Resource packs / Shader packs"));
		string c=PressTest("0 1 2");
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="1")
		{
			PagePackList(v,false);
		}
		else if(c=="2")
		{
			PagePackList(v,true);
		}
	}
}

//单个版本的详情 + 启动 (返回 true = 版本被删掉了, 调用方要刷新列表)
static bool PageDetail(const McVersion& v)
{
	while(true)
	{
		TwoPane pane;
		pane.leftRatio=52;

		string java=FindJava(&v,v.root);
		string mc=McDetectMcVer(v.name);
		string loader=McDetectLoader(v);

		pane.left.push_back(Z("版本: ","Version: ")+v.name);
		pane.left.push_back(Z("MC 版本: ","MC version: ")+(mc.empty()?string(Z("未知","unknown")):mc));
		pane.left.push_back(Z("加载器: ","Loader: ")+(loader.empty()?string(Z("原版","Vanilla")):loader));
		pane.left.push_back(Z("目录: ","Folder: ")+ShortRoot(v.root));
		pane.left.push_back(string(Z("客户端 jar: ","Client jar: "))+
		                   (HasUsableJar(v)?Z("已找到","found"):Z("缺失","missing")));
		pane.left.push_back(string(Z("Java: ","Java: "))+
		                   (java.empty()?string(Z("没找到","not found")):ShortRoot(java)));
		pane.left.push_back(Z("账号: ","Account: ")+McAccountDisplay());
		pane.left.push_back(Z("内存: ","Memory: ")+to_string(CfgMemoryMbFor(&v))+" MB"+
		                   (CfgMemoryIsAuto(&v)?string(Z(" (自动推荐)"," (auto)")):string("")));

		string ws=CfgWindowFor(&v);
		pane.left.push_back(Z("窗口: ","Window: ")+(ws.empty()?string(Z("默认","default")):ws));
		pane.left.push_back(Z("隔离: ","Isolation: ")+(CfgIsolateFor(&v)?string(Z("开","on")):string(Z("关","off"))));

		pane.right.push_back(Z("1.启动游戏","1. Launch"));
		pane.right.push_back(Z("2.版本设置","2. Version settings"));
		pane.right.push_back(Z("3.管理模组","3. Mods"));
		pane.right.push_back(Z("4.查看日志摘要","4. Log summary"));
		pane.right.push_back(Z("5.打开游戏目录","5. Open game folder"));
		pane.right.push_back(Z("6.打开 mods 目录","6. Open mods folder"));
		pane.right.push_back(Z("7.删除此版本","7. Delete this version"));
		pane.right.push_back(Z("8.资源包 / 光影包","8. Resource / Shader packs"));
		pane.right.push_back(Z("9.存档备份 / 恢复","9. Save backup / restore"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("SFWL启动器（MC）","SFWL Launcher (MC)"));

		string c=PressTest("0 1 2 3 4 5 6 7 8 9");
		if(c=="0"||c=="Esc")
		{
			return false;
		}
		if(c=="2")
		{
			PageConfig(&v);
			continue;
		}
		if(c=="3")
		{
			//进入模组管理前把版本列表缓存好(它读 McCachedVersions)
			mods_main();
			continue;
		}
		if(c=="4")
		{
			clearScreen();
			ShowLaunchLogSummary(v);
			cout<<'\n'<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(c=="5")
		{
			OpenFolderFor(McGameDirFor(v));
			continue;
		}
		if(c=="6")
		{
			OpenFolderFor(McGameDirFor(v)+"\\mods");
			continue;
		}
		if(c=="7")
		{
			string verDir=v.root+"\\versions\\"+v.name;
			clearScreen();
			cout<<Z("即将删除版本: ","About to delete version: ")<<v.name<<'\n';
			cout<<Z("版本目录: ","Version folder: ")<<verDir<<'\n';
			cout<<Z("该目录里的存档 / 模组 / 配置会一起删除, 无法恢复。","Saves, mods and configs inside it will be deleted too; this cannot be undone.")<<'\n';
			cout<<Z("确定要删除吗? (Y/N): ","Delete it? (Y/N): ");
			string yn=PressTest("Y N");
			if(yn!="Y"&&yn!="y")
			{
				continue;
			}
			bool existed=DirExists(verDir);
			if(existed)
			{
				DeleteDirTree(W(verDir));
			}
			DeleteFileW(W(VerCfgFile(v)).c_str());
			RemoveVersionFromCache(v);
			clearScreen();
			if(existed&&DirExists(verDir))
			{
				cout<<Z("删除失败: 部分文件可能被占用或没有权限。","Delete failed: some files may be in use or access was denied.")<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			cout<<Z("已删除版本: ","Version deleted: ")<<v.name<<'\n';
			cout<<Z("键入任意键返回版本列表","Press any key to return to the version list")<<'\n';
			PressTest("ALL");
			return true;
		}
		if(c=="8")
		{
			PagePacks(v);
			continue;
		}
		if(c=="9")
		{
			savebackup_main(v);
			continue;
		}
		if(c=="1")
		{
			clearScreen();
			cout<<Z("正在启动 ","Launching ")<<v.name<<" ..."<<'\n';
			string err;
			if(LaunchGame(v,err))
			{
				cout<<Z("已经启动了, 稍等一会儿游戏窗口就会出现。",
				        "Launched. The game window should appear in a moment.")<<'\n';
				cout<<Z("如果窗口一直不出现, 可能是Java版本错误: 可以前往 https://www.java.com/zh-CN/download/ 下载并安装正确的版本。",
				        "If nothing appears, the Java version is probably wrong: Java 8 for 1.16 and below, 17 for 1.17-1.20.4, 21 for 1.20.5+.")<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
			}
			else
			{
				cout<<Z("启动失败: ","Launch failed: ")<<err<<'\n';
				ShowLaunchLogSummary(v);
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
			}
			continue;
		}
		return false;
	}
}

//版本列表(分页, 一页 9 个)
static void PageVersions(vector<McVersion>& list)
{
	int page=0;
	const int perPage=9;

	while(true)
	{
		int total=(int)list.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1)
		{
			pages=1;
		}
		if(page>=pages)
		{
			page=pages-1;
		}
		if(page<0)
		{
			page=0;
		}

		PageFrame pg;
		pg.Add(Z("共 ","Total ")+to_string(total)+Z(" 个版本"," versions"));
		pg.Blank();

		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total)
		{
			end=total;
		}
		for(int i=begin;i<end;i++)
		{
			char num[16];
			sprintf(num,"%d. ",i-begin+1);
			string line=string(num)+list[i].name;
			line+="  [";
			line+=ShortRoot(list[i].root);
			line+="]";
			pg.Add(line);
		}

		pg.Blank();
		if(pages>1)
		{
			pg.Add(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+
			       Z(" 页    N:下一页    P:上一页","    N: next    P: previous"));
		}
		pg.Add(Z("输入编号选择版本, 0.返回","Type a number to pick, 0. Back"));
		pg.Draw(Z("版本列表","Version list"));

		string keys="0 1 2 3 4 5 6 7 8 9";
		if(pages>1)
		{
			keys+=" N P";
		}
		string c=PressTest(keys);

		if(c=="0")
		{
			return;
		}
		if(c=="N"||c=="n")
		{
			page++;
			continue;
		}
		if(c=="P"||c=="p")
		{
			page--;
			continue;
		}
		int idx=atoi(c.c_str());
		if(idx<1||idx>perPage)
		{
			continue;
		}
		int real=begin+idx-1;
		if(real>=total)
		{
			continue;
		}
		if(PageDetail(list[real]))
		{
			list.erase(list.begin()+real);
		}
	}
}

//路径管理: 列出并删除
static void PageManagePaths(vector<string>& paths)
{
	if(paths.empty())
	{
		clearScreen();
		cout<<Z("还没有添加过自定义路径。","No custom paths yet.")<<'\n';
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		PressTest("ALL");
		return;
	}

	while(true)
	{
		PageFrame pg;
		pg.Add(Z("自定义路径: ","Custom paths: ")+to_string(paths.size())+Z(" 个",""));
		pg.Blank();
		for(size_t i=0;i<paths.size();i++)
		{
			char num[16];
			sprintf(num,"%d. ",(int)i+1);
			string line=string(num)+ShortRoot(paths[i]);
			if(!DirExists(paths[i]))
			{
				line+=Z("  (不存在)","  (missing)");
			}
			pg.Add(line);
		}
		pg.Blank();
		pg.Add(Z("输入编号删除该路径, 0.返回","Type a number to delete, 0. Back"));
		pg.Draw(Z("管理路径","Manage paths"));

		string keys="0";
		for(size_t i=1;i<=paths.size()&&i<=9;i++)
		{
			keys+=" ";
			keys+=(char)('0'+(int)i);
		}
		string c=PressTest(keys);
		if(c=="0")
		{
			return;
		}
		int idx=atoi(c.c_str());
		if(idx<1||idx>(int)paths.size())
		{
			continue;
		}
		paths.erase(paths.begin()+(idx-1));
		SavePaths(paths);
		clearScreen();
		cout<<Z("已删除。","Deleted.")<<'\n';
		Sleep(900);
		if(paths.empty())
		{
			return;
		}
	}
}

//扫描页: 添加/管理路径, 开始扫描, 看结果
static void PageScan(vector<string>& paths)
{
	while(true)
	{
		vector<McVersion> cached;
		LoadVersions(cached);

		PageFrame pg;
		pg.Add(Z("自定义路径: ","Custom paths: ")+to_string(paths.size())+Z(" 个",""));
		pg.Add(Z("默认目录: ","Default: ")+ShortRoot(DefaultMcRoot()));
		pg.Add(Z("上次扫描: ","Last scan: ")+to_string(cached.size())+Z(" 个版本"," versions"));
		pg.Blank();
		pg.Add(Z("1.开始扫描","1. Scan now"));
		pg.Add(Z("2.添加自定义路径","2. Add a custom path"));
		pg.Add(Z("3.管理路径(删除)","3. Manage paths (delete)"));
		pg.Add(Z("4.查看版本列表","4. Version list"));
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("扫描已有 MC 版本","Scan installed versions"));

		string c=PressTest("0 1 2 3 4");
		if(c=="0")
		{
			return;
		}

		if(c=="2")
		{
				clearScreen();
				cout<<Z("请输入 MC 目录(里面有 versions 文件夹的, 例如 D:/MC/.minecraft)",
				        "Enter the Minecraft folder (the one containing a versions subfolder)")<<'\n';
				cout<<Z("(可以直接把文件夹拖进窗口, 也可以 Ctrl+V 粘贴路径)","(drag the folder into the window, or press Ctrl+V to paste)")<<'\n';
				string raw=PressTest("Free");
			raw=Trim(raw);
			//从资源管理器拖进来的路径通常带一对引号
			if(raw.size()>=2&&raw[0]=='"'&&raw[raw.size()-1]=='"')
			{
				raw=raw.substr(1,raw.size()-2);
			}
			raw=StripTrailingSlash(raw);
			if(raw.empty())
			{
				continue;
			}
			if(!DirExists(raw))
			{
				clearScreen();
				cout<<Z("这个目录不存在: ","Folder not found: ")<<raw<<'\n';
				cout<<Z("键入任意键返回","Press any key to return")<<'\n';
				PressTest("ALL");
				continue;
			}
			bool dup=false;
			for(size_t i=0;i<paths.size();i++)
			{
				if(_stricmp(paths[i].c_str(),raw.c_str())==0)
				{
					dup=true;
					break;
				}
			}
			if(dup)
			{
				clearScreen();
				cout<<Z("该路径已被包含。","That path is already in the list.")<<'\n';
				Sleep(1500);
				continue;
			}
			paths.push_back(raw);
			SavePaths(paths);
			clearScreen();
			cout<<Z("已添加: ","Added: ")<<raw<<'\n';
			Sleep(1200);
			continue;
		}

		if(c=="3")
		{
			PageManagePaths(paths);
			continue;
		}

		if(c=="1")
		{
			clearScreen();
			cout<<Z("正在扫描, 请稍等...","Scanning, please wait...")<<'\n';
			vector<McVersion> list;
			ScanAll(paths,list);
			clearScreen();
			cout<<Z("扫描完成, 找到 ","Done. Found ")<<list.size()<<Z(" 个版本。"," versions.")<<'\n';
			Sleep(1400);
			continue;
		}

		if(c=="4")
		{
			vector<McVersion> list;
			LoadVersions(list);
			if(list.empty())
			{
				clearScreen();
				cout<<Z("还没有扫描结果, 请先进行版本扫描。",
				        "No scan result yet. Run 1 first.")<<'\n';
				Sleep(1800);
				continue;
			}
			PageVersions(list);
			continue;
		}
	}
}

//=================== 下载界面 ===================
//列表分页时一页放几条
#define MC_LIST_PER_PAGE 8

//"2024-12-03T10:12:34+00:00" -> "2024-12-03"
static string ShortDate(const string& iso)
{
	if(iso.size()<10)
	{
		return iso;
	}
	return iso.substr(0,10);
}

//版本列表的类型: 0=正式版 1=愚人节版 2=快照 3=旧版(old_beta/old_alpha)
//在版本列表里选一个并下载
static void PageRemoteList(int kind)
{
	clearScreen();
	cout<<Z("正在获取版本清单...","Fetching version list...")<<'\n';
	cout<<Z("(第一次获取需要联网)","(first run needs network; cached for 24 hours)")<<'\n';

	vector<McRemoteVersion> all;
	string err;
	if(!McFetchManifest(all,false,err))
	{
		clearScreen();
		cout<<Z("获取版本清单失败: ","Failed to fetch the version list: ")<<err<<'\n';
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		PressTest("ALL");
		return;
	}

	const char* kindZh="正式版";
	const char* kindEn="Release";
	if(kind==1)
	{
		kindZh="愚人节版";
		kindEn="April Fools";
	}
	else if(kind==2)
	{
		kindZh="快照";
		kindEn="Snapshot";
	}
	else if(kind==3)
	{
		kindZh="旧版";
		kindEn="Old";
	}

	//按类型挑出来
	vector<McRemoteVersion> pool;
	for(size_t i=0;i<all.size();i++)
	{
		if(kind==1)
		{
			if(all[i].aprilFools)
			{
				pool.push_back(all[i]);
			}
		}
		else if(kind==0)
		{
			if(all[i].type=="release")
			{
				pool.push_back(all[i]);
			}
		}
		else if(kind==2)
		{
			if(all[i].type=="snapshot"&&!all[i].aprilFools)
			{
				pool.push_back(all[i]);
			}
		}
		else if(kind==3)
		{
			if(all[i].type=="old_beta"||all[i].type=="old_alpha")
			{
				pool.push_back(all[i]);
			}
		}
	}
	if(pool.empty())
	{
		clearScreen();
		cout<<Z("未找到此版本","No versions of that kind in the list.")<<'\n';
		Sleep(1800);
		return;
	}

	string filter;
	int page=0;

	while(true)
	{
		//过滤
		vector<McRemoteVersion> shown;
		for(size_t i=0;i<pool.size();i++)
		{
			if(filter.empty()||pool[i].id.find(filter)!=string::npos)
			{
				shown.push_back(pool[i]);
			}
		}

		int total=(int)shown.size();
		int pages=(total+MC_LIST_PER_PAGE-1)/MC_LIST_PER_PAGE;
		if(pages<1)
		{
			pages=1;
		}
		if(page>=pages)
		{
			page=pages-1;
		}
		if(page<0)
		{
			page=0;
		}

		PageFrame pg;
		pg.Add(string(Z("类型: ","Kind: "))+Z(kindZh,kindEn)+
		       "   "+(filter.empty()?(string(Z("未搜索","no filter")))
		                            :(string(Z("搜索: ","filter: "))+filter)));
		pg.Add(Z("共 ","Total ")+to_string(total)+Z(" 个"," versions"));
		pg.Blank();

		int begin=page*MC_LIST_PER_PAGE;
		int end=begin+MC_LIST_PER_PAGE;
		if(end>total)
		{
			end=total;
		}
		if(total==0)
		{
			pg.Add(Z("没有匹配的版本","nothing matches"));
		}
		for(int i=begin;i<end;i++)
		{
			char num[16];
			sprintf(num,"%d. ",i-begin+1);
			string line=string(num)+shown[i].id;
			//版本号和日期撑不满的用空格补, 保持日期对齐
			int pad=22-(int)StrWidth(shown[i].id);
			for(int k=0;k<pad;k++)
			{
				line+=" ";
			}
			line+=ShortDate(shown[i].releaseTime);
			pg.Add(line);
		}

		pg.Blank();
		if(pages>1)
		{
			pg.Add(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+
			       Z(" 页    N/P 或 ←/→ :翻页","    N/P or <-/-> : page"));
		}
		pg.Add(Z("S:搜索    选择编号下载    0:返回",
		         "S: search    type a number to download    0: back"));
		pg.Draw(string(Z(kindZh,kindEn))+Z("列表"," versions"));

		string keys="0 S N P";
		for(int i=1;i<=MC_LIST_PER_PAGE;i++)
		{
			keys+=" ";
			keys+=(char)('0'+i);
		}
		string c=PressTest(keys);

		if(c=="0")
		{
			return;
		}
		if(c=="左"||c=="P"||c=="p")
		{
			page--;
			continue;
		}
		if(c=="右"||c=="N"||c=="n")
		{
			page++;
			continue;
		}
		if(c=="S"||c=="s")
		{
			clearScreen();
			cout<<Z("输入要搜索的版本号片段(直接回车清除搜索): ",
			        "Type part of a version id (Enter to clear): ")<<'\n';
			string kw=PressTest("Free");
			filter=Trim(kw);
			page=0;
			continue;
		}

		int idx=atoi(c.c_str());
		if(idx<1||idx>MC_LIST_PER_PAGE)
		{
			continue;
		}
		int real=begin+idx-1;
		if(real>=total)
		{
			continue;
		}

		//---------- 确认页 ----------
		const McRemoteVersion& pick=shown[real];
		while(true)
		{
			PageFrame cp;
			cp.Add(Z("版本: ","Version: ")+pick.id);
			cp.Add(Z("类型: ","Kind: ")+pick.type);
			cp.Add(Z("发布: ","Released: ")+ShortDate(pick.releaseTime));
			cp.Blank();
			cp.Add(Z("下载到: ","Download to: ")+ShortRoot(McDefaultRoot()));
			cp.Blank();
			cp.Add(Z("1.开始下载","1. Start download"));
			cp.Blank();
			cp.Add(Z("0.返回列表","0. Back to the list"));
			cp.Draw(Z("确认下载","Confirm download"));

			string confirm=PressTest("0 1");
			if(confirm=="0")
			{
				break;
			}
			if(confirm!="1")
			{
				continue;
			}

			string root=McDefaultRoot();
			if(root.empty())
			{
				clearScreen();
				cout<<Z("找不到 %APPDATA% 目录, 无法确定下载位置。",
				        "Cannot locate %APPDATA%; download folder unknown.")<<'\n';
				Sleep(2200);
				break;
			}

			clearScreen();
			string dlErr;
			bool ok=McDownloadVersion(pick.id,pick.url,root,dlErr);
			clearScreen();
			if(ok)
			{
				cout<<Z("下载完成: ","Downloaded: ")<<pick.id<<'\n';
				cout<<Z("文件在: ","Files in: ")<<root<<'\n';
				cout<<Z("重新扫描后即可见",
				        "Go back to the scan page and run a scan to see it.")<<'\n';
			}
			else
			{
				cout<<Z("下载失败: ","Download failed: ")<<dlErr<<'\n';
			}
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
			break;
		}
	}
}

//下载入口: 正式版 / 愚人节版
static void PageDownload()
{
	while(true)
	{
		PageFrame pg;
		pg.Add(Z("1.正式版","1. Release versions"));
		pg.Add(Z("2.快照 (Snapshot)","2. Snapshot versions"));
		pg.Add(Z("3.旧版 (old_beta / old_alpha)","3. Old versions (old_beta / old_alpha)"));
		pg.Add(Z("4.愚人节版","4. April Fools versions"));
		pg.Blank();
		pg.Add(Z("说明: 只从 Mojang 官方源下载，不进行二次更改",
		         "Note: files come straight from Mojang's servers; nothing is bundled."));
		pg.Blank();
		pg.Add(Z("0.返回","0. Back"));
		pg.Draw(Z("下载 MC 版本","Download Minecraft"));

		string c=PressTest("0 1 2 3 4");
		if(c=="0")
		{
			return;
		}
		if(c=="1")
		{
			PageRemoteList(0);
			continue;
		}
		if(c=="2")
		{
			PageRemoteList(2);
			continue;
		}
		if(c=="3")
		{
			PageRemoteList(3);
			continue;
		}
		if(c=="4")
		{
			PageRemoteList(1);
			continue;
		}
	}
}

//=================== 入口 ===================
void mc_main()
{
	//确保缓存目录存在, 后面写的 paths/versions/config 都在里面
	EnsureDirTree(McFindDir());

	vector<string> paths;
	LoadPaths(paths);
	static int page=0;
	const int perPage=8;   //左栏每个版本占两行

	while(true)
	{
		vector<McVersion> cached;
		LoadVersions(cached);
		int total=(int)cached.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1)
		{
			pages=1;
		}
		if(page>=pages)
		{
			page=pages-1;
		}
		if(page<0)
		{
			page=0;
		}
		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total)
		{
			end=total;
		}

		TwoPane pane;
		pane.leftRatio=48;

		//左栏: 版本列表(仿 PCL 的版本卡片: 名字 + 加载器/MC版本)
		pane.left.push_back(Z("版本 (","Versions (")+to_string(total)+Z(" 个, 路径 "," , paths ")+to_string(paths.size())+Z(" 个)"," )"));
		for(int i=begin;i<end;i++)
		{
			pane.left.push_back(to_string(i-begin+1)+". "+cached[i].name);
			string mc=McDetectMcVer(cached[i].name);
			string loader=McDetectLoader(cached[i]);
			string tag="   [";
			tag+=(loader.empty()?string(Z("原版","Vanilla")):loader);
			if(!mc.empty())
			{
				tag+=" · MC "+mc;
			}
			tag+="]";
			pane.left.push_back(tag);
		}
		if(total==0)
		{
			pane.left.push_back(Z("(没有版本, 按 S 扫描)","(no versions yet, press S to scan)"));
		}
		if(pages>1)
		{
			pane.left.push_back(Z("<- N 上一页    第 ","<- N    Page ")+to_string(page+1)+" / "+to_string(pages)+Z(" 页    P 下一页 ->","    P ->")+"");
		}

		//右栏: 账号 + 快捷操作
		pane.right.push_back(Z("账号: ","Account: ")+McAccountDisplay());
		pane.right.push_back("");
		pane.right.push_back(Z("输入编号: 打开版本(启动/设置)","Number: open version"));
		pane.right.push_back("S - "+string(Z("扫描已有版本/管理路径","Scan versions / paths")));
		pane.right.push_back("D - "+string(Z("下载新的 MC 版本","Download a new version")));
		pane.right.push_back("M - "+string(Z("模组管理 (Modrinth)","Mods (Modrinth)")));
		pane.right.push_back("A - "+string(Z("离线账号","Offline account")));
		pane.right.push_back("J - "+string(Z("全局设置 (Java/内存/隔离)","Global settings")));
		pane.right.push_back("");
		pane.right.push_back("0 - "+string(Z("返回主菜单","Back")));
		pane.Draw(Z("SFWL启动器（MC）","SFWL Launcher (MC)"));

		string keys="0 1 2 3 4 5 6 7 8 S D M A J";
		if(pages>1)
		{
			keys+=" N P";
		}
		string c=PressTest(keys);
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="N"||c=="n")
		{
			if(page+1<pages)
			{
				page++;
			}
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(page>0)
			{
				page--;
			}
			continue;
		}
		if(c=="S"||c=="s")
		{
			PageScan(paths);
			LoadPaths(paths);
			continue;
		}
		if(c=="D"||c=="d")
		{
			PageDownload();
			continue;
		}
		if(c=="M"||c=="m")
		{
			mods_main();
			continue;
		}
		if(c=="A"||c=="a")
		{
			auth_main();
			continue;
		}
		if(c=="J"||c=="j")
		{
			PageConfig(NULL);
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='8')
		{
			int idx=begin+(c[0]-'1');
			if(idx>=0&&idx<total)
			{
				PageDetail(cached[idx]);
			}
		}
	}
}
