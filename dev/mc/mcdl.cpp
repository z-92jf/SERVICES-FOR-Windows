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
模块: mcdl - MC 下载
职责: 版本清单、下载游戏文件、补齐 Java
说明: 见 mcdl.h 的文件头
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wininet.h>
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <zlib.h>
#include "mcdl.h"
#include "mcbase.h"

//下载 / 进度显示 / 文本抓取都在 dev\download.h(.cpp) 里（update 也共用这一份）
#include "../download.h"

//=================== 给其他模块用的入口 ===================
bool McHttpGetText(const string& url,string& out,string& err)
{
	return HttpGetText(url,out,err);
}

bool McDownloadFile(const string& url,const string& path,string& err)
{
	return DlDownloadFile(url,path,err);
}

//=================== SHA-1 ===================
//Mojang 的清单里给的是 SHA-1, 只用来校验客户端 jar 这一个必查项
struct Sha1Ctx
{
	unsigned int h[5];
	unsigned long long total;
	unsigned char buf[64];
	size_t used;
};

static unsigned int Rol(unsigned int v,int n)
{
	return (v<<n)|(v>>(32-n));
}

static void Sha1Init(Sha1Ctx& c)
{
	c.h[0]=0x67452301;
	c.h[1]=0xEFCDAB89;
	c.h[2]=0x98BADCFE;
	c.h[3]=0x10325476;
	c.h[4]=0xC3D2E1F0;
	c.total=0;
	c.used=0;
}

static void Sha1Block(Sha1Ctx& c,const unsigned char* p)
{
	unsigned int w[80];
	for(int i=0;i<16;i++)
	{
		w[i]=((unsigned int)p[i*4]<<24)|((unsigned int)p[i*4+1]<<16)|
		     ((unsigned int)p[i*4+2]<<8)|(unsigned int)p[i*4+3];
	}
	for(int i=16;i<80;i++)
	{
		w[i]=Rol(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
	}
	unsigned int a=c.h[0],b=c.h[1],cc=c.h[2],d=c.h[3],e=c.h[4];
	for(int i=0;i<80;i++)
	{
		unsigned int f,k;
		if(i<20)
		{
			f=(b&cc)|((~b)&d);
			k=0x5A827999;
		}
		else if(i<40)
		{
			f=b^cc^d;
			k=0x6ED9EBA1;
		}
		else if(i<60)
		{
			f=(b&cc)|(b&d)|(cc&d);
			k=0x8F1BBCDC;
		}
		else
		{
			f=b^cc^d;
			k=0xCA62C1D6;
		}
		unsigned int tmp=Rol(a,5)+f+e+k+w[i];
		e=d;
		d=cc;
		cc=Rol(b,30);
		b=a;
		a=tmp;
	}
	c.h[0]+=a;
	c.h[1]+=b;
	c.h[2]+=cc;
	c.h[3]+=d;
	c.h[4]+=e;
}

static void Sha1Update(Sha1Ctx& c,const unsigned char* p,size_t n)
{
	c.total+=n;
	while(n>0)
	{
		size_t take=64-c.used;
		if(take>n)
		{
			take=n;
		}
		memcpy(c.buf+c.used,p,take);
		c.used+=take;
		p+=take;
		n-=take;
		if(c.used==64)
		{
			Sha1Block(c,c.buf);
			c.used=0;
		}
	}
}

static void Sha1Final(Sha1Ctx& c,unsigned char out[20])
{
	unsigned long long bits=c.total*8;
	unsigned char pad=0x80;
	Sha1Update(c,&pad,1);
	unsigned char zero=0;
	while(c.used!=56)
	{
		Sha1Update(c,&zero,1);
	}
	unsigned char len[8];
	for(int i=0;i<8;i++)
	{
		len[i]=(unsigned char)(bits>>(56-i*8));
	}
	Sha1Update(c,len,8);
	for(int i=0;i<5;i++)
	{
		out[i*4]=(unsigned char)(c.h[i]>>24);
		out[i*4+1]=(unsigned char)(c.h[i]>>16);
		out[i*4+2]=(unsigned char)(c.h[i]>>8);
		out[i*4+3]=(unsigned char)(c.h[i]);
	}
}

//算文件 SHA-1; 返回 40 位小写十六进制
static string Sha1File(const string& path,bool& ok)
{
	ok=false;
	HANDLE f=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(f==INVALID_HANDLE_VALUE)
	{
		return "";
	}
	Sha1Ctx c;
	Sha1Init(c);
	unsigned char buf[65536];
	DWORD read=0;
	while(ReadFile(f,buf,sizeof(buf),&read,NULL)&&read>0)
	{
		Sha1Update(c,buf,read);
	}
	CloseHandle(f);

	unsigned char dig[20];
	Sha1Final(c,dig);
	static const char* HEX="0123456789abcdef";
	string out;
	for(int i=0;i<20;i++)
	{
		out+=HEX[dig[i]>>4];
		out+=HEX[dig[i]&15];
	}
	ok=true;
	return out;
}

//=================== ZIP 全量解压 ===================
//和 mc.cpp 里"只解 dll"那份不同: 这里要把整个包解出来(Java 运行时用)
//stripFirst=true 时去掉第一层目录(Adoptium 的包里是 jdk-xx-jre/)
static unsigned int ZipU32(const unsigned char* p)
{
	return (unsigned int)p[0]|((unsigned int)p[1]<<8)|((unsigned int)p[2]<<16)|((unsigned int)p[3]<<24);
}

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
	unsigned char buf[65536];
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

static bool ExtractZipAll(const string& zipPath,const string& destDir,bool stripFirst,
                          string& err)
{
	string data;
	if(!ReadBinFile(zipPath,data))
	{
		err="读不了压缩包: "+zipPath;
		return false;
	}
	EnsureDirTree(destDir);

	const unsigned char* p=(const unsigned char*)data.data();
	size_t n=data.size();
	size_t i=0;
	int count=0;

	while(i+30<=n)
	{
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
		if(!isDir)
		{
			if(stripFirst)
			{
				size_t cut=name.find('\\');
				if(cut==string::npos)
				{
					i=dataStart+csize;
					continue;   //顶层文件(极少)直接跳过
				}
				name=name.substr(cut+1);
			}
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
			if(ok&&!name.empty())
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

	if(count==0)
	{
		err="压缩包里没有解出任何文件";
		return false;
	}
	return true;
}

//=================== 版本清单 ===================
static string ManifestFile()
{
	return McFindDir()+"manifest.json";
}

static string ManifestStampFile()
{
	return McFindDir()+"manifest.time";
}

//把清单 json 解析成结构; errors 由调用方决定要不要报
static bool ParseManifest(const string& text,vector<McRemoteVersion>& out,string& err)
{
	out.clear();
	JsonValue root;
	if(!JsonParse(text,root,err))
	{
		err="版本清单格式有问题("+err+")";
		return false;
	}
	const JsonValue* list=root.Find("versions");
	if(list==NULL||list->kind!=JsonValue::KArr)
	{
		err="版本清单里没有 versions 数组";
		return false;
	}
	for(int i=0;i<list->Count();i++)
	{
		const JsonValue& item=list->arr[i];
		McRemoteVersion v;
		v.id=item.GetStr("id");
		v.type=item.GetStr("type");
		v.url=item.GetStr("url");
		v.releaseTime=item.GetStr("releaseTime");
		if(v.id.empty()||v.url.empty())
		{
			continue;
		}
		//愚人节版: Mojang 把它们标成 snapshot, 但发布时间是 4 月 1 日
		v.aprilFools=(v.type=="snapshot"&&v.releaseTime.find("-04-01T")!=string::npos);
		out.push_back(v);
	}
	if(out.empty())
	{
		err="版本清单是空的";
		return false;
	}
	return true;
}

bool McFetchManifest(vector<McRemoteVersion>& out,bool force,string& err)
{
	out.clear();
	err="";

	string cache=ManifestFile();
	string stamp=ManifestStampFile();

	if(!force&&FileExists(cache)&&FileExists(stamp))
	{
		string stampText;
		if(ReadTextFile(stamp,stampText))
		{
			long long when=_atoi64(Trim(stampText).c_str());
			long long now=(long long)time(NULL);
			if(when>0&&now-when>0&&now-when<24*3600)
			{
				string text;
				if(ReadTextFile(cache,text)&&ParseManifest(text,out,err))
				{
					return true;   //24 小时内直接用缓存
				}
				out.clear();
				err="";
			}
		}
	}

	string url="https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";
	string text;
	if(!HttpGetText(url,text,err))
	{
		return false;
	}
	if(!ParseManifest(text,out,err))
	{
		return false;
	}
	EnsureDirTree(McFindDir());
	WriteTextFile(cache,text);
	WriteTextFile(stamp,to_string((long long)time(NULL)));
	return true;
}

string McDefaultRoot()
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

//=================== 下载一个完整版本 ===================
//本模块自己判断 rules(只认 os.name), 不用 mc.cpp 里的那份
static bool DlRulesAllow(const JsonValue* rules)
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

struct DlTask
{
	string url;
	string path;
	long long size;
};

//把 "a/b/c.json" 这种斜杠路径转成反斜杠
static void ToWinPath(string& p)
{
	for(size_t i=0;i<p.size();i++)
	{
		if(p[i]=='/')
		{
			p[i]='\\';
		}
	}
}

//循环下载任务表; 已有的文件(大小对上)直接跳过
static bool RunTasks(vector<DlTask>& tasks,const string& stage,string& err)
{
	g_bytesTotal=0;
	g_bytesDone=0;
	g_filesTotal=(int)tasks.size();
	g_filesDone=0;
	for(size_t i=0;i<tasks.size();i++)
	{
		if(tasks[i].size>0)
		{
			g_bytesTotal+=tasks[i].size;
		}
	}

	int skipped=0;
	for(size_t i=0;i<tasks.size();i++)
	{
		DlTask& t=tasks[i];
		if(FileExists(t.path))
		{
			//大小能对上就算已经下过, 跳过(第二次点击下载会很快)
			if(t.size<=0)
			{
				skipped++;
				continue;
			}
			wstring wp=W(t.path);
			HANDLE h=CreateFileW(wp.c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,
			                     OPEN_EXISTING,0,NULL);
			if(h!=INVALID_HANDLE_VALUE)
			{
				LARGE_INTEGER sz;
				GetFileSizeEx(h,&sz);
				CloseHandle(h);
				if(sz.QuadPart==t.size)
				{
					skipped++;
					g_bytesDone+=t.size;
					g_filesDone++;
					continue;
				}
			}
		}
		if(!HttpDownload(t.url,t.path,t.size,stage,err))
		{
			return false;
		}
		g_filesDone++;
		ShowProgress(stage,t.path);
	}
	g_bytesDone=g_bytesTotal;
	ShowProgress(stage,"");
	if(skipped>0)
	{
		ProgLine(4,"");
	}
	return true;
}

bool McDownloadVersion(const string& id,const string& jsonUrl,const string& root,string& err)
{
	err="";
	if(id.empty()||jsonUrl.empty())
	{
		err="版本信息不完整";
		return false;
	}
	if(root.empty())
	{
		err="没有可用的 MC 目录";
		return false;
	}

	clearScreen();
	cout<<Z("准备下载 ","Preparing ")<<id<<'\n';

	string vdir=root+"\\versions\\"+id;
	EnsureDirTree(vdir);
	string jpath=vdir+"\\"+id+".json";

	//---------- 1) 版本 json ----------
	if(!FileExists(jpath))
	{
		ProgLine(1,Z("获取版本信息","fetching version json"));
		if(!HttpDownload(jsonUrl,jpath,0,Z("版本信息","version json"),err))
		{
			return false;
		}
	}
	string text;
	if(!ReadTextFile(jpath,text))
	{
		err="读不到版本 json: "+jpath;
		return false;
	}
	JsonValue v;
	string jerr;
	if(!JsonParse(text,v,jerr))
	{
		err="版本 json 格式有问题("+jerr+")";
		return false;
	}

	string mainClass=v.GetStr("mainClass");
	if(mainClass.empty())
	{
		string pn=v.GetStr("inheritsFrom");
		if(pn.empty())
		{
			err="版本 json 里没有 mainClass";
			return false;
		}
	}

	//---------- 2) 收集: 客户端 jar + 库 ----------
	vector<DlTask> core;
	vector<DlTask> nativesOnly;

	const JsonValue* dl=v.Find("downloads");
	if(dl!=NULL)
	{
		const JsonValue* cl=dl->Find("client");
		if(cl!=NULL)
		{
			DlTask t;
			t.url=cl->GetStr("url");
			t.size=(long long)cl->GetNum("size",0);
			t.path=vdir+"\\"+id+".jar";
			if(!t.url.empty())
			{
				core.push_back(t);
			}
		}
	}

	string libRoot=root+"\\libraries\\";
	const JsonValue* libs=v.Find("libraries");
	if(libs!=NULL&&libs->kind==JsonValue::KArr)
	{
		for(int i=0;i<libs->Count();i++)
		{
			const JsonValue& lib=libs->arr[i];
			if(!DlRulesAllow(lib.Find("rules")))
			{
				continue;
			}
			string name=lib.GetStr("name");
			const JsonValue* downloads=lib.Find("downloads");

			//新式 natives: name 里带 :natives-windows
			if(name.find(":natives-windows")!=string::npos)
			{
				if(downloads==NULL)
				{
					continue;
				}
				const JsonValue* art=downloads->Find("artifact");
				if(art==NULL)
				{
					continue;
				}
				string url=art->GetStr("url");
				string path=art->GetStr("path");
				if(url.empty()||path.empty())
				{
					continue;
				}
				ToWinPath(path);
				DlTask t;
				t.url=url;
				t.size=(long long)art->GetNum("size",0);
				t.path=libRoot+path;
				nativesOnly.push_back(t);
				continue;
			}

			//老式 natives: natives.windows = classifiers 里的键
			const JsonValue* natives=lib.Find("natives");
			if(natives!=NULL)
			{
				string cls=natives->GetStr("windows","");
				if(cls.empty()||downloads==NULL)
				{
					continue;
				}
				const JsonValue* classifiers=downloads->Find("classifiers");
				if(classifiers==NULL)
				{
					continue;
				}
				const JsonValue* c=classifiers->Find(cls);
				if(c==NULL)
				{
					continue;
				}
				string url=c->GetStr("url");
				string path=c->GetStr("path");
				if(url.empty()||path.empty())
				{
					continue;
				}
				ToWinPath(path);
				DlTask t;
				t.url=url;
				t.size=(long long)c->GetNum("size",0);
				t.path=libRoot+path;
				nativesOnly.push_back(t);
				continue;
			}

			//普通库
			string url;
			string path;
			long long size=0;
			if(downloads!=NULL)
			{
				const JsonValue* art=downloads->Find("artifact");
				if(art!=NULL)
				{
					url=art->GetStr("url");
					path=art->GetStr("path");
					size=(long long)art->GetNum("size",0);
				}
			}
			if(url.empty()||path.empty())
			{
				continue;   //原版的库都有 downloads, 没有的跳过
			}
			ToWinPath(path);
			DlTask t;
			t.url=url;
			t.size=size;
			t.path=libRoot+path;
			core.push_back(t);
		}
	}

	//---------- 3) 客户端 jar + 库 ----------
	clearScreen();
	cout<<Z("正在下载游戏文件...","Downloading game files...")<<'\n';
	ProgLine(4,Z("(已存在的文件会自动跳过)","(existing files are skipped)"));
	if(!RunTasks(core,Z("游戏文件","game files"),err))
	{
		return false;
	}

	//客户端 jar 是最关键的一个文件, 下完按官方清单里的 SHA-1 对一遍
	if(dl!=NULL)
	{
		const JsonValue* cl=dl->Find("client");
		if(cl!=NULL)
		{
			string want=cl->GetStr("sha1");
			string jar=vdir+"\\"+id+".jar";
			if(!want.empty()&&FileExists(jar))
			{
				ProgLine(1,Z("校验客户端 jar","verifying client jar"));
				bool hashOk=false;
				string got=Sha1File(jar,hashOk);
				if(hashOk&&_stricmp(got.c_str(),want.c_str())!=0)
				{
					DeleteFileW(W(jar).c_str());
					err="客户端 jar 校验失败(可能下载被截断), 已删除, 请重新下载";
					return false;
				}
			}
		}
	}
	if(!RunTasks(nativesOnly,Z("本地库","natives"),err))
	{
		return false;
	}

	//---------- 4) 资源索引 + 资源 ----------
	const JsonValue* ai=v.Find("assetIndex");
	if(ai==NULL)
	{
		clearScreen();
		cout<<Z("这个版本没有资源索引, 跳过资源下载。","This version has no asset index; skipping assets.")<<'\n';
		Sleep(1200);
		return true;
	}
	string aid=ai->GetStr("id");
	string aurl=ai->GetStr("url");
	string ajson=root+"\\assets\\indexes\\"+aid+".json";
	EnsureDirTree(root+"\\assets\\indexes");

	if(!FileExists(ajson))
	{
		clearScreen();
		cout<<Z("正在下载资源索引...","Downloading asset index...")<<'\n';
		if(!HttpDownload(aurl,ajson,0,Z("资源索引","asset index"),err))
		{
			return false;
		}
	}

	string atext;
	if(!ReadTextFile(ajson,atext))
	{
		err="读不到资源索引: "+ajson;
		return false;
	}
	JsonValue aj;
	string aerr;
	if(!JsonParse(atext,aj,aerr))
	{
		err="资源索引格式有问题("+aerr+")";
		return false;
	}

	//objects: { "hash": {"size":123} }, 文件放在 objects\<前两位>\<hash>
	vector<DlTask> assets;
	const JsonValue* objects=aj.Find("objects");
	if(objects!=NULL&&objects->kind==JsonValue::KObj)
	{
		string objRoot=root+"\\assets\\objects\\";
		for(size_t i=0;i<objects->obj.size();i++)
		{
			const JsonValue& info=objects->obj[i].second;
			//新格式(1.21.4 起): 键是资源路径, hash 放在对象的 hash 字段里
			//老格式: 键本身就是 hash, 对象里只有 size
			string hash=info.GetStr("hash","");
			if(hash.empty())
			{
				hash=objects->obj[i].first;
			}
			if(hash.size()<4)
			{
				continue;
			}
			DlTask t;
			t.size=(long long)info.GetNum("size",0);
			t.path=objRoot+hash.substr(0,2)+"\\"+hash;
			t.url="https://resources.download.minecraft.net/"+hash.substr(0,2)+"/"+hash;
			assets.push_back(t);
		}
	}

	clearScreen();
	cout<<Z("正在下载资源文件 ","Downloading assets: ")<<assets.size()<<Z(" 个(这一步最久)"," files (this takes the longest)")<<'\n';
	if(!RunTasks(assets,Z("资源文件","assets"),err))
	{
		return false;
	}

	clearScreen();
	cout<<Z("下载完成: ","Done: ")<<id<<'\n';
	NotifyTaskDone(Z("游戏下载完成","Game download complete"),id);
	Sleep(900);
	return true;
}

//=================== Java 补齐 ===================
string McEnsureJava(int major,string& err)
{
	err="";
	if(major<6||major>30)
	{
		major=17;
	}
	string base=ExeDir()+"out\\mc\\jre\\"+to_string(major)+"\\";
	string javaw=base+"bin\\javaw.exe";
	if(FileExists(javaw))
	{
		return javaw;
	}

	clearScreen();
	cout<<Z("没有找到 Java ","Java not found: ")<<major<<'\n';
	cout<<Z("正在自动下载 Eclipse Temurin JRE(约 40~50 MB)...",
	        "Downloading Eclipse Temurin JRE (~40-50 MB)...")<<'\n';
	Sleep(700);

	//优先走清华镜像: Adoptium 官方会 302 到 GitHub, 国内直连经常卡在握手阶段。
	//镜像目录页里直接列着 zip, 挑第一个 jre_x64_windows 的就能下。
	vector<string> urls;
	string mirror="https://mirrors.tuna.tsinghua.edu.cn/Adoptium/"+to_string(major)+"/jre/x64/windows/";
	string listing,lerr;
	if(HttpGetText(mirror,listing,lerr))
	{
		size_t pos=0;
		while(true)
		{
			pos=listing.find("OpenJDK",pos);
			if(pos==string::npos)
			{
				break;
			}
			size_t end=listing.find(".zip",pos);
			if(end==string::npos)
			{
				break;
			}
			string name=listing.substr(pos,end+4-pos);
			if(name.find("jre_x64_windows")!=string::npos)
			{
				urls.push_back(mirror+name);
				break;   //镜像里 GA 版本一般只留最新一个
			}
			pos=end;
		}
	}
	//镜像拿不到目录就退回官方地址
	urls.push_back("https://api.adoptium.net/v3/binary/latest/"+to_string(major)+
	               "/ga/windows/x64/jre/hotspot/normal/eclipse");

	string zip=McFindDir()+"jre"+to_string(major)+".zip";
	string lastErr;
	for(size_t i=0;i<urls.size();i++)
	{
		string u=urls[i];
		if(i>0)
		{
			clearScreen();
			cout<<Z("镜像失败, 改用官方源重试...","Mirror failed, retrying with the official source...")<<'\n';
			Sleep(600);
		}
		//HttpDownload 的 progress 是全局的, 这里单独归零
		g_bytesDone=0;
		g_bytesTotal=0;
		g_filesDone=0;
		g_filesTotal=1;
		if(!HttpDownload(u,zip,0,Z("Java 运行时","Java runtime"),lastErr))
		{
			continue;
		}
		break;
	}
	if(!FileExists(zip))
	{
		err=lastErr;
		err+=Z("\n(如果一直失败, 可以在启动配置里选 7.手动安装 Java, 用浏览器下载 zip 后选进来)",
		       "\n(If this keeps failing, choose 7. Install Java manually in launch settings)");
		return "";
	}

	clearScreen();
	cout<<Z("正在解压 Java...","Extracting Java...")<<'\n';
	string zerr;
	if(!ExtractZipAll(zip,base,true,zerr))
	{
		err="解压 Java 失败: "+zerr;
		return "";
	}
	if(!FileExists(javaw))
	{
		err="解压完成但没找到 bin\\javaw.exe, 可能下载被拦截或包结构变了";
		return "";
	}
	DeleteFileW(W(zip).c_str());
	return javaw;
}

//=================== 手动安装 Java ===================
//用户自己从镜像站下好 zip 之后, 走这里解压安装。
//主版本号从文件名推: OpenJDK8U-... / OpenJDK17U-... / OpenJDK21U-...
string McInstallJavaFromZip(const string& zipPath,int& majorOut,string& err)
{
	majorOut=0;
	err="";
	if(!FileExists(zipPath))
	{
		err="找不到文件: "+zipPath;
		return "";
	}

	//从文件名里去掉目录, 只看最后一段
	string base=zipPath;
	size_t cut=base.find_last_of("\\/");
	if(cut!=string::npos)
	{
		base=base.substr(cut+1);
	}
	string low;
	for(size_t i=0;i<base.size();i++)
	{
		char c=base[i];
		if(c>='A'&&c<='Z')
		{
			c=(char)(c-'A'+'a');
		}
		low+=c;
	}

	int major=0;
	size_t p=low.find("openjdk");
	if(p!=string::npos)
	{
		size_t q=p+7;
		while(q<low.size()&&low[q]>='0'&&low[q]<='9')
		{
			major=major*10+(low[q]-'0');
			q++;
		}
	}
	if(major<6||major>30)
	{
		//文件名看不出来: 认 jre8 / jre-17 / java17 这类写法
		size_t j=low.find("jre");
		if(j==string::npos)
		{
			j=low.find("java");
		}
		if(j!=string::npos)
		{
			size_t q=j;
			while(q<low.size()&&(low[q]<'0'||low[q]>'9'))
			{
				q++;
			}
			while(q<low.size()&&low[q]>='0'&&low[q]<='9')
			{
				major=major*10+(low[q]-'0');
				q++;
			}
		}
	}
	if(major<6||major>30)
	{
		err="文件名里看不出 Java 主版本号(应类似 OpenJDK17U-jre_x64_windows_hotspot_xxx.zip)";
		return "";
	}
	majorOut=major;

	string dest=ExeDir()+"out\\mc\\jre\\"+to_string(major)+"\\";
	clearScreen();
	cout<<Z("正在解压 Java ","Extracting Java ")<<major<<" ..."<<'\n';
	string zerr;
	if(!ExtractZipAll(zipPath,dest,true,zerr))
	{
		err="解压 Java 失败: "+zerr;
		return "";
	}
	string javaw=dest+"bin\\javaw.exe";
	if(!FileExists(javaw))
	{
		err="解压完成但没找到 bin\\javaw.exe";
		return "";
	}
	return javaw;
}

//=================== 通用 HTTP 请求 ===================
//WinINet 版 GET/POST 带自定义头(备用, 目前没有调用者)
bool McHttpRequest(const string& method,const string& url,const string& headers,
                   const string& body,string& out,string& err)
{
	out="";
	err="";

	//自己拆 URL: scheme://host[:port]/path?query
	string scheme,host,path;
	size_t p=url.find("://");
	if(p==string::npos)
	{
		err="地址格式不对: "+url;
		return false;
	}
	scheme=url.substr(0,p);
	string rest=url.substr(p+3);
	size_t slash=rest.find('/');
	if(slash==string::npos)
	{
		host=rest;
		path="/";
	}
	else
	{
		host=rest.substr(0,slash);
		path=rest.substr(slash);
	}
	bool https=(scheme=="https");
	INTERNET_PORT port=https?INTERNET_DEFAULT_HTTPS_PORT:INTERNET_DEFAULT_HTTP_PORT;
	size_t colon=host.find(':');
	if(colon!=string::npos)
	{
		port=(INTERNET_PORT)atoi(host.substr(colon+1).c_str());
		host=host.substr(0,colon);
	}

	HINTERNET ses=InternetOpenA("Mozilla/5.0 (Windows NT 10.0; Win64; x64) MSAL/2.0 SFW",
	                            INTERNET_OPEN_TYPE_PRECONFIG,NULL,NULL,0);
	if(ses==NULL)
	{
		err="无法初始化网络(WinINet)";
		return false;
	}
	DWORD to=25000;
	InternetSetOptionA(ses,INTERNET_OPTION_CONNECT_TIMEOUT,&to,sizeof(to));
	InternetSetOptionA(ses,INTERNET_OPTION_RECEIVE_TIMEOUT,&to,sizeof(to));
	InternetSetOptionA(ses,INTERNET_OPTION_SEND_TIMEOUT,&to,sizeof(to));

	DWORD flags=INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE|INTERNET_FLAG_NO_UI;
	if(https)
	{
		flags|=INTERNET_FLAG_SECURE;
	}
	HINTERNET conn=InternetConnectA(ses,host.c_str(),port,NULL,NULL,INTERNET_SERVICE_HTTP,0,0);
	if(conn==NULL)
	{
		char tmp[160];
		sprintf(tmp,"连不上服务器(错误 %lu): ",GetLastError());
		err=tmp;
		err+=host;
		InternetCloseHandle(ses);
		return false;
	}
	HINTERNET req=HttpOpenRequestA(conn,method.c_str(),path.c_str(),NULL,NULL,NULL,flags,0);
	if(req==NULL)
	{
		err="无法创建请求";
		InternetCloseHandle(conn);
		InternetCloseHandle(ses);
		return false;
	}

	DWORD bodyLen=(DWORD)body.size();
	BOOL ok=HttpSendRequestA(req,
	                         headers.empty()?NULL:headers.c_str(),
	                         headers.empty()?0:(DWORD)-1L,
	                         (method=="POST"&&bodyLen>0)?(LPVOID)body.data():NULL,
	                         (method=="POST")?bodyLen:0);
	if(!ok)
	{
		char tmp[160];
		sprintf(tmp,"发送请求失败(错误 %lu)",GetLastError());
		err=tmp;
		InternetCloseHandle(req);
		InternetCloseHandle(conn);
		InternetCloseHandle(ses);
		return false;
	}

	DWORD status=0;
	DWORD sl=sizeof(status);
	if(!HttpQueryInfoA(req,HTTP_QUERY_STATUS_CODE|HTTP_QUERY_FLAG_NUMBER,&status,&sl,NULL))
	{
		status=0;
	}

	char buf[8192];
	DWORD read=0;
	while(InternetReadFile(req,buf,sizeof(buf),&read)&&read>0)
	{
		out.append(buf,read);
	}
	InternetCloseHandle(req);
	InternetCloseHandle(conn);
	InternetCloseHandle(ses);

	if(status<200||status>=300)
	{
		char tmp[64];
		sprintf(tmp,"HTTP %lu",status);
		err=tmp;
		if(out.size()>300)
		{
			out=out.substr(0,300);
		}
		return false;
	}
	if(out.empty())
	{
		err="服务器返回了空内容: "+url;
		return false;
	}
	return true;
}
