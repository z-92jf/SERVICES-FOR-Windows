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
模块: mods - SFWL 模组管理
职责: 浏览/搜索 Modrinth 模组, 筛选后下载安装到指定版本; 启用/禁用/删除已装模组
说明:
1. 布局仿 PCL 的自适应双栏: 左边列表, 右边筛选摘要/操作; 窄终端自动退化成单栏(TwoPane)。
2. 搜索支持中文(PressTest("Free") 走控制台输入, 输入法/粘贴都行)。
3. 安装会按 Modrinth 的依赖信息自动带上必需前置。
4. 只用 Modrinth(免 key); CurseForge 来源已舍弃。
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "mods.h"
#include "mc.h"
#include "../md5.h"
#include "mcdl.h"

//=================== 小工具 ===================

//按 UTF-8 字符截断, 避免切出半个汉字
static string Utf8Cut(const string& in,size_t maxChars)
{
	size_t chars=0;
	size_t i=0;
	while(i<in.size()&&chars<maxChars)
	{
		unsigned char c=(unsigned char)in[i];
		size_t len=1;
		if(c>=0xF0) len=4;
		else if(c>=0xE0) len=3;
		else if(c>=0xC0) len=2;
		if(i+len>in.size())
		{
			break;
		}
		i+=len;
		chars++;
	}
	string out=in.substr(0,i);
	if(i<in.size())
	{
		out+="...";
	}
	return out;
}

//按显示宽度取前 n 列(汉字/全角算 2 列)
static string FitWidth(const string& in,int maxCols)
{
	int cols=0;
	size_t i=0;
	while(i<in.size())
	{
		unsigned char c=(unsigned char)in[i];
		size_t len=1;
		int w=1;
		if(c>=0xF0)
		{
			len=4;
			w=2;
		}
		else if(c>=0xE0)
		{
			len=3;
			w=2;
		}
		else if(c>=0xC0)
		{
			len=2;
		}
		if(i+len>in.size()||cols+w>maxCols)
		{
			break;
		}
		i+=len;
		cols+=w;
	}
	string out=in.substr(0,i);
	if(i<in.size())
	{
		out+="...";
	}
	return out;
}

static string EncUrl(const string& s)
{
	string out;
	for(size_t i=0;i<s.size();i++)
	{
		unsigned char c=(unsigned char)s[i];
		bool plain=(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||
		           c=='-'||c=='_'||c=='.'||c=='~';
		if(plain)
		{
			out+=(char)c;
		}
		else
		{
			char buf[8];
			sprintf(buf,"%%%02X",(int)c);
			out+=buf;
		}
	}
	return out;
}

static string ShortPath(const string& p)
{
	string s=p;
	size_t cut=s.find_last_of("\\/");
	if(cut==string::npos||cut<10)
	{
		return s;
	}
	string tail=s.substr(cut+1);
	string head=s.substr(0,cut);
	size_t cut2=head.find_last_of("\\/");
	if(cut2==string::npos)
	{
		return s;
	}
	string mid=head.substr(cut2+1);
	string out="..."+string("\\")+mid;
	if(!tail.empty())
	{
		out+="\\"+tail;
	}
	return out;
}

static string SafeFileName(const string& name)
{
	string out;
	for(size_t i=0;i<name.size();i++)
	{
		char c=name[i];
		if(c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')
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

static string HumanCount(double n)
{
	char buf[64];
	if(n>=100000000.0)
	{
		sprintf(buf,"%.1f亿",n/100000000.0);
	}
	else if(n>=10000.0)
	{
		sprintf(buf,"%.1f万",n/10000.0);
	}
	else
	{
		sprintf(buf,"%.0f",n);
	}
	return buf;
}

static string NextLoader(const string& cur)
{
	if(cur.empty()) return "fabric";
	if(cur=="fabric") return "forge";
	if(cur=="forge") return "neoforge";
	if(cur=="neoforge") return "quilt";
	return "";
}

//Modrinth 的常用分类(按 PCL 的分类栏顺序挑了一组常用的)
static const char* CATS[]={
	"",
	"optimization","adventure","decoration","worldgen","library","utility",
	"magic","technology","storage","transportation","food","equipment",
	"mobs","management","gameplay","cursed","minigame","social"
};
static const int CAT_COUNT=(int)(sizeof(CATS)/sizeof(CATS[0]));

static string NextCategory(const string& cur)
{
	for(int i=0;i<CAT_COUNT;i++)
	{
		if(cur==CATS[i])
		{
			return CATS[(i+1)%CAT_COUNT];
		}
	}
	return "";
}

static string ModsDirFor(const McVersion& v)
{
	string gd=McGameDirFor(v);
	return gd+"\\mods";
}

//=================== 已安装模组列表 ===================
struct LocalMod
{
	string name;
	bool disabled;
};

static void ListLocalMods(const string& dir,vector<LocalMod>& out)
{
	out.clear();
	wstring pattern=W(dir+"\\*");
	WIN32_FIND_DATAW fd;
	HANDLE h=FindFirstFileW(pattern.c_str(),&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
		{
			continue;
		}
		string name=U(fd.cFileName);
		string low;
		for(size_t i=0;i<name.size();i++)
		{
			char c=name[i];
			if(c>='A'&&c<='Z')
			{
				c=(char)(c-'A'+'a');
			}
			low+=c;
		}
		bool dis=false;
		if(low.size()>9&&low.substr(low.size()-9)==".disabled")
		{
			dis=true;
		}
		else if(low.size()<4||low.substr(low.size()-4)!=".jar")
		{
			continue;
		}
		LocalMod m;
		m.name=name;
		m.disabled=dis;
		out.push_back(m);
	}
	while(FindNextFileW(h,&fd));
	FindClose(h);

	for(size_t i=0;i<out.size();i++)
	{
		for(size_t j=i+1;j<out.size();j++)
		{
			if(out[j].name<out[i].name)
			{
				swap(out[i],out[j]);
			}
		}
	}
}

//=================== 数据 ===================
struct ModHit
{
	string id;        //Modrinth project_id
	string author;
	string title;
	string desc;
	long long downloads;
	long long follows;   //Modrinth 关注数
};

struct ModFileHit
{
	string versionName;
	string fileName;
	string url;
	long long size;
	vector<string> depProjects;   //必需的依赖(Modrinth project_id)
};

struct ModSearchResult
{
	vector<ModHit> hits;
	long long total;
};

struct ModBrowseState
{
	string query;
	string mcver;
	string loader;
	string category;
	int sortMode;   //0=下载量 1=评分(关注数)
	int page;
	ModBrowseState():sortMode(0),page(0) {}
};

//=================== Modrinth ===================
static bool ModrinthSearch(const ModBrowseState& st,ModSearchResult& out,string& err)
{
	out.hits.clear();
	out.total=0;
	string index=(st.sortMode==1)?"follows":"downloads";

	string facets="[[\"project_type:mod\"]";
	if(!st.mcver.empty())
	{
		facets+=",[\"versions:"+st.mcver+"\"]";
	}
	if(!st.loader.empty())
	{
		facets+=",[\"categories:"+st.loader+"\"]";
	}
	if(!st.category.empty())
	{
		facets+=",[\"categories:"+st.category+"\"]";
	}
	facets+="]";

	string url="https://api.modrinth.com/v2/search?query="+EncUrl(st.query)+
	           "&limit=8&offset="+to_string(st.page*8)+
	           "&index="+EncUrl(index)+
	           "&facets="+EncUrl(facets);
	string text;
	if(!McHttpGetText(url,text,err))
	{
		return false;
	}
	JsonValue root;
	string jerr;
	if(!JsonParse(text,root,jerr))
	{
		err="搜索结果的 json 解析失败: "+jerr;
		return false;
	}
	out.total=(long long)root.GetNum("total_hits",0);
	const JsonValue* hits=root.Find("hits");
	if(hits==NULL||hits->kind!=JsonValue::KArr)
	{
		err="搜索结果格式不对(没有 hits)";
		return false;
	}
	for(size_t i=0;i<hits->arr.size();i++)
	{
		const JsonValue& h=hits->arr[i];
		ModHit m;
		m.id=h.GetStr("project_id","");
		if(m.id.empty())
		{
			m.id=h.GetStr("id","");
		}
		m.title=h.GetStr("title","");
		m.author=h.GetStr("author","");
		m.desc=h.GetStr("description","");
		m.downloads=(long long)h.GetNum("downloads",0);
		m.follows=(long long)h.GetNum("follows",0);
		out.hits.push_back(m);
	}
	return true;
}

static bool ModrinthProjectFiles(const string& projectId,const string& mcver,const string& loader,
                                 vector<ModFileHit>& out,string& err)
{
	out.clear();
	string url="https://api.modrinth.com/v2/project/"+EncUrl(projectId)+"/version?";
	bool first=true;
	if(!loader.empty())
	{
		url+="loaders="+EncUrl("[\""+loader+"\"]");
		first=false;
	}
	if(!mcver.empty())
	{
		if(!first)
		{
			url+="&";
		}
		url+="game_versions="+EncUrl("[\""+mcver+"\"]");
	}
	string text;
	if(!McHttpGetText(url,text,err))
	{
		return false;
	}
	JsonValue root;
	string jerr;
	if(!JsonParse(text,root,jerr))
	{
		err="版本列表 json 解析失败: "+jerr;
		return false;
	}
	if(root.kind!=JsonValue::KArr||root.arr.empty())
	{
		err="这个模组没有适合当前 MC 版本/加载器的文件";
		return false;
	}
	for(size_t i=0;i<root.arr.size()&&out.size()<8;i++)
	{
		const JsonValue& ver=root.arr[i];
		const JsonValue* files=ver.Find("files");
		if(files==NULL||files->kind!=JsonValue::KArr||files->arr.empty())
		{
			continue;
		}
		int pick=0;
		for(size_t f=0;f<files->arr.size();f++)
		{
			const JsonValue* pr=files->arr[f].Find("primary");
			if(pr!=NULL&&pr->kind==JsonValue::KBool&&pr->b)
			{
				pick=(int)f;
				break;
			}
		}
		const JsonValue& file=files->arr[pick];
		ModFileHit fh;
		fh.versionName=ver.GetStr("version_number","");
		if(fh.versionName.empty())
		{
			fh.versionName=ver.GetStr("name","");
		}
		fh.fileName=SafeFileName(file.GetStr("filename",""));
		fh.url=file.GetStr("url","");
		fh.size=(long long)file.GetNum("size",0);
		const JsonValue* deps=ver.Find("dependencies");
		if(deps!=NULL&&deps->kind==JsonValue::KArr)
		{
			for(size_t d=0;d<deps->arr.size();d++)
			{
				string dtype=deps->arr[d].GetStr("dependency_type","");
				string pid=deps->arr[d].GetStr("project_id","");
				if(dtype=="required"&&!pid.empty())
				{
					fh.depProjects.push_back(pid);
				}
			}
		}
		if(fh.fileName.empty()||fh.url.empty())
		{
			continue;
		}
		out.push_back(fh);
	}
	if(out.empty())
	{
		err="这个模组没有适合当前 MC 版本/加载器的文件";
		return false;
	}
	return true;
}

static bool SearchAny(const ModBrowseState& st,ModSearchResult& out,string& err)
{
	return ModrinthSearch(st,out,err);
}

static bool ProjectFiles(const string& mcver,const string& loader,const string& projectId,
                         vector<ModFileHit>& out,string& err)
{
	return ModrinthProjectFiles(projectId,mcver,loader,out,err);
}

//=================== 安装(含必需依赖) ===================
static void InstallRec(const string& targetMc,const string& targetLoader,const string& modsDir,
                       const string& projectId,string& report,string& err,vector<string>& visited,int depth)
{
	if(depth>4)
	{
		return;
	}
	for(size_t i=0;i<visited.size();i++)
	{
		if(visited[i]==projectId)
		{
			return;
		}
	}
	visited.push_back(projectId);

	vector<ModFileHit> files;
	string ferr;
	if(!ProjectFiles(targetMc,targetLoader,projectId,files,ferr))
	{
		report+="  ! 依赖 "+projectId+" 取文件失败: "+ferr+"\n";
		return;
	}
	ModFileHit fh=files[0];   //最新匹配
	string dst=modsDir+"\\"+fh.fileName;
	if(!FileExists(dst))
	{
		EnsureDirTree(modsDir);
		string derr;
		if(!McDownloadFile(fh.url,dst,derr))
		{
			err="下载失败("+fh.fileName+"): "+derr;
			return;
		}
		report+="  + "+fh.fileName+"\n";
	}
	else
	{
		report+="  = "+fh.fileName+" (已存在)\n";
	}
	for(size_t d=0;d<fh.depProjects.size();d++)
	{
		InstallRec(targetMc,targetLoader,modsDir,fh.depProjects[d],report,err,visited,depth+1);
	}
}

//=================== 页面: 模组详情 + 安装 ===================
static void PageModDetail(const ModHit& hit,const McVersion& v,
                          const string& targetMc,const string& targetLoader)
{
	string modsDir=ModsDirFor(v);

	vector<ModFileHit> files;
	string ferr;
	bool hasFiles=ProjectFiles(targetMc,targetLoader,hit.id,files,ferr);
	int page=0;
	const int perPage=8;

	while(true)
	{
		TwoPane pane;
		pane.leftRatio=50;

		pane.left.push_back(Z("模组: ","Mod: ")+Utf8Cut(hit.title,36));
		pane.left.push_back(Z("作者: ","Author: ")+(hit.author.empty()?string("-"):hit.author));
		pane.left.push_back(Z("来源: Modrinth","Source: Modrinth"));
		pane.left.push_back(Z("下载量: ","Downloads: ")+HumanCount((double)hit.downloads));
		pane.left.push_back(Z("关注数: ","Follows: ")+HumanCount((double)hit.follows));
		pane.left.push_back("");
		pane.left.push_back(FitWidth(hit.desc,48));
		pane.left.push_back("");
		pane.left.push_back(Z("安装到: ","Install to: ")+ShortPath(modsDir));

		int pages=((int)files.size()+perPage-1)/perPage;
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

		if(hasFiles)
		{
			pane.right.push_back(Z("选择版本安装 (自动带上必需依赖):","Pick a version (required dependencies installed too):"));
			int begin=page*perPage;
			int end=begin+perPage;
			if(end>(int)files.size())
			{
				end=(int)files.size();
			}
			for(int i=begin;i<end;i++)
			{
				string line=to_string(i-begin+1)+". "+Utf8Cut(files[i].versionName,24);
				if(files[i].size>0)
				{
					line+="  "+HumanCount((double)(files[i].size/1024))+"KB";
				}
				pane.right.push_back(line);
			}
			if(pages>1)
			{
				pane.right.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+
				                       Z(" 页    N:下一页    P:上一页","    N: next    P: previous"));
			}
		}
		else
		{
			pane.right.push_back(Z("没有可安装的文件: ","No installable file: "));
			pane.right.push_back(FitWidth(ferr,44));
		}
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw("Modrinth - "+Utf8Cut(hit.title,30));

		string keys="0";
		if(hasFiles)
		{
			keys+=" 1 2 3 4 5 6 7 8";
			if(pages>1)
			{
				keys+=" N P";
			}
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
		if(c.size()==1&&c[0]>='1'&&c[0]<='8')
		{
			int idx=page*perPage+(c[0]-'1');
			if(idx<0||idx>=(int)files.size())
			{
				continue;
			}
			clearScreen();
			cout<<Z("正在安装: ","Installing: ")<<files[idx].fileName<<'\n';
			string report,err;
			vector<string> visited;
			//先把选中的这个文件装上, 再装它的必需依赖
			{
				string dst=modsDir+"\\"+files[idx].fileName;
				if(!FileExists(dst))
				{
					EnsureDirTree(modsDir);
					string derr;
					if(!McDownloadFile(files[idx].url,dst,derr))
					{
						err="下载失败: "+derr;
						report="";
					}
					else
					{
						report+="  + "+files[idx].fileName+"\n";
					}
				}
				else
				{
					report+="  = "+files[idx].fileName+" (已存在)\n";
				}
			}
			if(err.empty())
			{
				for(size_t d=0;d<files[idx].depProjects.size();d++)
				{
					InstallRec(targetMc,targetLoader,modsDir,files[idx].depProjects[d],report,err,visited,0);
				}
			}
			clearScreen();
			cout<<Z("安装结果: ","Result: ")<<'\n';
			if(!report.empty())
			{
				cout<<report;
			}
			if(!err.empty())
			{
				cout<<Z("失败: ","Failed: ")<<err<<'\n';
			}
			else
			{
				cout<<Z("完成。下次启动这个版本时模组就会加载。","Done. It will load the next time you launch this version.")<<'\n';
			}
			cout<<Z("键入任意键返回","Press any key to return")<<'\n';
			PressTest("ALL");
		}
	}
}

//=================== 页面: 筛选 ===================
static void PageModFilters(ModBrowseState& st,const string& targetMc,const string& targetLoader)
{
	while(true)
	{
		TwoPane pane;
		pane.leftRatio=50;
		pane.left.push_back("1."+string(Z("加载器: ","Loader: "))+(st.loader.empty()?string(Z("全部","any")):st.loader));
		pane.left.push_back("2."+string(Z("MC 版本: ","MC version: "))+(st.mcver.empty()?string(Z("全部","any")):st.mcver));
		pane.left.push_back("3."+string(Z("分类: ","Category: "))+(st.category.empty()?string(Z("全部","any")):st.category));
		pane.left.push_back("4."+string(Z("排序: ","Sort: "))+(st.sortMode==0?string(Z("下载量","downloads")):string(Z("评分(关注数)","rating (follows)"))));
		pane.left.push_back("");
		pane.left.push_back("5."+string(Z("恢复成目标版本 (","Reset to target version ("))+targetMc+" / "+(targetLoader.empty()?string(Z("无加载器","none")):targetLoader)+")");
		pane.left.push_back("6."+string(Z("清除全部筛选","Clear all filters")));
		pane.left.push_back("");
		pane.left.push_back("0."+string(Z("返回","Back")));

		pane.right.push_back(Z("按编号切换/修改筛选条件","Press a number to change that filter"));
		pane.right.push_back("");
		pane.right.push_back(Z("模组来源: Modrinth","Mod source: Modrinth"));
		pane.Draw(Z("筛选","Filters"));

		string c=PressTest("0 1 2 3 4 5 6");
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="1")
		{
			st.loader=NextLoader(st.loader);
			st.page=0;
			continue;
		}
		if(c=="2")
		{
			//版本号: ASCII 逐键输入就行
			clearScreen();
			cout<<Z("输入 MC 版本号(例如 1.20.1), 直接回车=全部版本: ","Enter MC version (e.g. 1.20.1), Enter = any: ")<<'\n';
			string v=PressTest("Free");
			v=Trim(v);
			st.mcver=v;
			st.page=0;
			continue;
		}
		if(c=="3")
		{
			st.category=NextCategory(st.category);
			st.page=0;
			continue;
		}
		if(c=="4")
		{
			st.sortMode=(st.sortMode==0)?1:0;
			st.page=0;
			continue;
		}
		if(c=="5")
		{
			st.mcver=targetMc;
			st.loader=targetLoader;
			st.page=0;
			continue;
		}
		if(c=="6")
		{
			st.mcver="";
			st.loader="";
			st.category="";
			st.page=0;
			continue;
		}
	}
}

//=================== 页面: 浏览 / 搜索 模组 ===================
static void PageModBrowse(const McVersion& v,const string& targetMc,const string& targetLoader)
{
	ModBrowseState st;
	st.mcver=targetMc;
	st.loader=targetLoader;

	string loadedKey="";
	ModSearchResult res;
	const int perPage=8;

	while(true)
	{
		string key=st.query+"|"+st.mcver+"|"+st.loader+"|"+st.category+"|"+
		           to_string(st.sortMode)+"|"+to_string(st.page);
		if(key!=loadedKey)
		{
			clearScreen();
			cout<<Z("正在加载模组列表...","Loading mods...")<<'\n';
			string err;
			ModSearchResult tmp;
			if(!SearchAny(st,tmp,err))
			{
				clearScreen();
				string msg=err;
				cout<<Z("加载失败: ","Load failed: ")<<msg<<'\n';
				cout<<Z("键入任意键返回 (可按 X 调整筛选)","Press any key to go back (X = filters)")<<'\n';
				PressTest("ALL");
				return;
			}
			res=tmp;
			loadedKey=key;
			if(res.hits.empty()&&st.page>0)
			{
				st.page--;
				continue;
			}
		}

		long long total=res.total;
		int pages=(int)((total+perPage-1)/perPage);
		if(pages<1)
		{
			pages=1;
		}

		TwoPane pane;
		pane.leftRatio=56;

		//左栏: 结果列表
		if(res.hits.empty())
		{
			pane.left.push_back(Z("(没有找到匹配的模组)","(no mods found)"));
		}
		for(size_t i=0;i<res.hits.size();i++)
		{
			char num[16];
			sprintf(num,"%d. ",(int)i+1);
			string line=string(num)+Utf8Cut(res.hits[i].title,24);
			if(!res.hits[i].author.empty())
			{
				line+=" ["+Utf8Cut(res.hits[i].author,12)+"]";
			}
			pane.left.push_back(line);
			string info="   下载 "+HumanCount((double)res.hits[i].downloads);
			info+="  关注 "+HumanCount((double)res.hits[i].follows);
			pane.left.push_back(info);
			pane.left.push_back("   "+FitWidth(res.hits[i].desc,48));
		}

		//右栏: 筛选摘要 + 按键提示
		pane.right.push_back(Z("模组来源: Modrinth","Mod source: Modrinth"));
		pane.right.push_back(Z("关键词: ","Keyword: ")+(st.query.empty()?string(Z("(全部)","(all)")):Utf8Cut(st.query,24)));
		pane.right.push_back(Z("筛选: ","Filter: "));
		pane.right.push_back("  MC: "+(st.mcver.empty()?string(Z("全部","any")):st.mcver));
		pane.right.push_back("  "+string(Z("加载器: ","Loader: "))+(st.loader.empty()?string(Z("全部","any")):st.loader));
		pane.right.push_back("  "+string(Z("分类: ","Category: "))+(st.category.empty()?string(Z("全部","any")):st.category));
		pane.right.push_back("  "+string(Z("排序: ","Sort: "))+(st.sortMode==0?string(Z("下载量","downloads")):string(Z("评分(关注数)","rating"))));
		pane.right.push_back(Z("共 ","Total ")+HumanCount((double)total)+Z(" 个"," mods"));
		pane.right.push_back(Z("第 ","Page ")+to_string(st.page+1)+" / "+to_string(pages)+Z(" 页",""));
		pane.right.push_back("");
		pane.right.push_back("S - "+string(Z("搜索 (支持中文)","Search (Chinese ok)")));
		pane.right.push_back("X - "+string(Z("筛选 (加载器/版本/分类/排序)","Filters")));
		pane.right.push_back("O - "+string(Z("切换排序","Toggle sort")));
		pane.right.push_back("N/P - "+string(Z("翻页","Page")));
		pane.right.push_back(Z("编号 - 查看详情并安装","Number - details & install"));
		pane.right.push_back("0 - "+string(Z("返回","Back")));
		pane.Draw(Z("Modrinth 模组","Modrinth mods"));

		string keys="0 1 2 3 4 5 6 7 8 S X O N P";
		string c=PressTest(keys);
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="N"||c=="n")
		{
			if(st.page+1<pages)
			{
				st.page++;
			}
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(st.page>0)
			{
				st.page--;
			}
			continue;
		}
		if(c=="O"||c=="o")
		{
			st.sortMode=(st.sortMode==0)?1:0;
			st.page=0;
			continue;
		}
		if(c=="S"||c=="s")
		{
			clearScreen();
			cout<<Z("搜索模组 (支持中文/英文, 可直接 Ctrl+V 粘贴)","Search mods (Chinese/English, Ctrl+V paste ok)")<<'\n';
			cout<<Z("输入关键词后回车; 直接回车 = 显示全部: ","Type a keyword then Enter; empty Enter = all: ")<<'\n';
			string q=PressTest("Free");
			q=Trim(q);
			st.query=q;
			st.page=0;
			continue;
		}
		if(c=="X"||c=="x")
		{
			PageModFilters(st,targetMc,targetLoader);
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='8')
		{
			int idx=c[0]-'1';
			if(idx>=0&&idx<(int)res.hits.size())
			{
				PageModDetail(res.hits[idx],v,targetMc,targetLoader);
			}
			continue;
		}
	}
}

//=================== 页面: 已安装模组管理 ===================
static void PageLocalMods(const McVersion& v)
{
	string dir=ModsDirFor(v);
	int page=0;
	const int perPage=8;

	while(true)
	{
		vector<LocalMod> mods;
		ListLocalMods(dir,mods);
		int total=(int)mods.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1) pages=1;
		if(page>=pages) page=pages-1;
		if(page<0) page=0;

		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total) end=total;

		TwoPane pane;
		pane.leftRatio=58;
		for(int i=begin;i<end;i++)
		{
			char num[16];
			sprintf(num,"%d. ",i-begin+1);
			string line=string(num)+Utf8Cut(mods[i].name,40);
			line+=mods[i].disabled?Z("  [已禁用]","  [disabled]"):Z("  [启用]","  [enabled]");
			pane.left.push_back(line);
		}
		if(total==0)
		{
			pane.left.push_back(Z("(还没有安装任何模组)","(no mods installed yet)"));
		}
		pane.right.push_back(Z("目标版本: ","Target: ")+v.name);
		pane.right.push_back(Z("mods 目录: ","Mods folder: ")+ShortPath(dir));
		pane.right.push_back(Z("共 ","Total ")+to_string(total)+Z(" 个"," mods"));
		if(pages>1)
		{
			pane.right.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+"  N/P");
		}
		pane.right.push_back("");
		pane.right.push_back(Z("输入编号管理; 0 返回","Number to manage; 0. Back"));
		pane.Draw(Z("已安装模组","Installed mods"));

		string keys="0 1 2 3 4 5 6 7 8";
		if(pages>1) keys+=" N P";
		string c=PressTest(keys);
		if(c=="0") return;
		if(c=="N"||c=="n")
		{
			if(page+1<pages) page++;
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(page>0) page--;
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='8')
		{
			int idx=begin+(c[0]-'1');
			if(idx>=0&&idx<total)
			{
				string full=dir+"\\"+mods[idx].name;
				while(true)
				{
					TwoPane op;
					op.leftRatio=55;
					op.left.push_back(Z("模组: ","Mod: ")+Utf8Cut(mods[idx].name,40));
					op.left.push_back(mods[idx].disabled?Z("状态: 已禁用","State: disabled"):Z("状态: 启用","State: enabled"));
					op.right.push_back(mods[idx].disabled?Z("1.启用","1. Enable"):Z("1.禁用","1. Disable"));
					op.right.push_back(Z("2.删除","2. Delete"));
					op.right.push_back("0."+string(Z("返回","Back")));
					op.Draw(Z("模组操作","Mod actions"));

					string oc=PressTest("0 1 2");
					if(oc=="0") break;
					if(oc=="1")
					{
						string target;
						if(mods[idx].disabled)
						{
							target=dir+"\\"+mods[idx].name.substr(0,mods[idx].name.size()-9);
						}
						else
						{
							target=full+".disabled";
						}
						if(!MoveFileW(W(full).c_str(),W(target).c_str()))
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
						if(!DeleteFileW(W(full).c_str()))
						{
							clearScreen();
							cout<<Z("删除失败(文件可能被占用)","Delete failed (file in use?)")<<'\n';
							cout<<Z("键入任意键返回","Press any key to return")<<'\n';
							PressTest("ALL");
						}
						break;
					}
				}
			}
		}
	}
}

//=================== 页面: 某个版本的模组面板 ===================
static void PageModsFor(const McVersion& v)
{
	string mcver=McDetectMcVer(v.name);
	string loader=McDetectLoader(v);
	string dir=ModsDirFor(v);

	while(true)
	{
		vector<LocalMod> mods;
		ListLocalMods(dir,mods);

		TwoPane pane;
		pane.leftRatio=50;
		pane.left.push_back(Z("版本: ","Version: ")+v.name);
		pane.left.push_back(Z("MC 版本: ","MC version: ")+(mcver.empty()?string(Z("未知","unknown")):mcver));
		pane.left.push_back(Z("加载器: ","Loader: ")+(loader.empty()?string(Z("未检测到(可能原版)","none (vanilla?)")):loader));
		pane.left.push_back(Z("mods 目录: ","Mods folder: ")+ShortPath(dir));
		pane.left.push_back(Z("已安装: ","Installed: ")+to_string(mods.size())+Z(" 个",""));

		pane.right.push_back(Z("1.浏览并下载模组","1. Browse mods"));
		pane.right.push_back(Z("2.管理已安装模组","2. Manage installed mods"));
		pane.right.push_back("");
		pane.right.push_back(Z("0.返回","0. Back"));
		pane.Draw(Z("模组管理","Mods"));

		string c=PressTest("0 1 2");
		if(c=="0") return;
		if(c=="1")
		{
			PageModBrowse(v,mcver,loader);
			continue;
		}
		if(c=="2")
		{
			PageLocalMods(v);
			continue;
		}
	}
}

//=================== 主入口: 先选版本 ===================
void mods_main()
{
	vector<McVersion> list=McCachedVersions();
	if(list.empty())
	{
		clearScreen();
		cout<<Z("还没有版本列表。请先在 SFWL启动器（MC） 里按 S 扫描已有版本。",
		        "No versions found. Press S to scan in the SFWL launcher first.")<<'\n';
		cout<<Z("键入任意键返回","Press any key to return")<<'\n';
		PressTest("ALL");
		return;
	}

	int page=0;
	const int perPage=9;
	while(true)
	{
		int total=(int)list.size();
		int pages=(total+perPage-1)/perPage;
		if(pages<1) pages=1;
		if(page>=pages) page=pages-1;
		if(page<0) page=0;
		int begin=page*perPage;
		int end=begin+perPage;
		if(end>total) end=total;

		TwoPane pane;
		pane.leftRatio=56;
		for(int i=begin;i<end;i++)
		{
			char num[16];
			sprintf(num,"%d. ",i-begin+1);
			string line=string(num)+list[i].name;
			string mc=McDetectMcVer(list[i].name);
			if(!mc.empty())
			{
				line+="  [MC "+mc+"]";
			}
			pane.left.push_back(line);
		}
		pane.right.push_back(Z("先选要安装模组的版本","Pick the target version"));
		pane.right.push_back("");
		if(pages>1)
		{
			pane.right.push_back(Z("第 ","Page ")+to_string(page+1)+" / "+to_string(pages)+Z(" 页",""));
			pane.right.push_back("N/P "+string(Z("翻页","page")));
		}
		pane.right.push_back("0.返回");
		pane.Draw(Z("模组管理 - 选择版本","Mods - pick a version"));

		string keys="0 1 2 3 4 5 6 7 8 9";
		if(pages>1) keys+=" N P";
		string c=PressTest(keys);
		if(c=="0") return;
		if(c=="N"||c=="n")
		{
			if(page+1<pages) page++;
			continue;
		}
		if(c=="P"||c=="p")
		{
			if(page>0) page--;
			continue;
		}
		if(c.size()==1&&c[0]>='1'&&c[0]<='9')
		{
			int idx=begin+(c[0]-'1');
			if(idx>=0&&idx<total)
			{
				PageModsFor(list[idx]);
			}
		}
	}
}
