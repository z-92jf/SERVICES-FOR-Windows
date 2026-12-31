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
模块: diffcheck - 文本差异比对
职责: 比对两个文本文件, 逐行列出增删, 并生成 unified diff 文件
说明: 实现细节见 diffcheck.h 的文件头
 */
#include "diffcheck.h"
#include "textcodec.h"

//=================== 小工具 ===================

//UTF-8 -> UTF-16。所有文件 API 都走 W 版, 中文路径才不会打不开
static wstring W(const string& utf8)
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

//取 exe 所在目录, 带结尾反斜杠
static string ExeDir()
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
	p=p.substr(0,cut+1);

	//宽转 UTF-8
	int n=WideCharToMultiByte(CP_UTF8,0,p.c_str(),(int)p.size(),NULL,0,NULL,NULL);
	string out(n,'\0');
	WideCharToMultiByte(CP_UTF8,0,p.c_str(),(int)p.size(),&out[0],n,NULL,NULL);
	return out;
}

//逐级创建目录(路径各段都不存在时也能建)
static void MakeDirs(const string& dir)
{
	wstring w=W(dir);
	if(w.empty())
	{
		return;
	}
	for(size_t i=0;i<w.size();i++)
	{
		if(w[i]==L'\\'||w[i]==L'/')
		{
			if(i>2)      //跳过 "D:\" 这种盘符
			{
				wstring part=w.substr(0,i);
				CreateDirectoryW(part.c_str(),NULL);
			}
		}
	}
	CreateDirectoryW(w.c_str(),NULL);
}

static bool FileExists(const string& path)
{
	DWORD a=GetFileAttributesW(W(path).c_str());
	return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)==0;
}

//读整个文件。上限 32 MB: 再大就不是"逐行比对"能好好处理的场景了
static bool ReadAllBytes(const string& path,string& out,string& err)
{
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
	                     NULL,OPEN_EXISTING,0,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		err=Z("无法打开该文件(路径错误, 或者没有读取权限)","cannot open the file (bad path or no permission)");
		return false;
	}

	LARGE_INTEGER sz;
	if(!GetFileSizeEx(h,&sz))
	{
		CloseHandle(h);
		err=Z("无法读取文件大小","cannot get the file size");
		return false;
	}
	if(sz.QuadPart>32LL*1024*1024)
	{
		CloseHandle(h);
		err=Z("文件超过 32 MB, 不适合逐行比对","file is larger than 32 MB");
		return false;
	}

	out.resize((size_t)sz.QuadPart);
	DWORD got=0;
	if(out.empty())
	{
		CloseHandle(h);
		return true;
	}
	if(!ReadFile(h,&out[0],(DWORD)out.size(),&got,NULL))
	{
		CloseHandle(h);
		err=Z("读取失败","read failed");
		return false;
	}
	CloseHandle(h);
	out.resize(got);
	return true;
}

static bool WriteAllBytes(const string& path,const string& data,string& err)
{
	HANDLE h=CreateFileW(W(path).c_str(),GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
	                     FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		err=Z("写入失败(目录不存在, 或者没有写入权限)","cannot write (missing folder or no permission)");
		return false;
	}
	DWORD done=0;
	if(!data.empty())
	{
		WriteFile(h,data.data(),(DWORD)data.size(),&done,NULL);
	}
	CloseHandle(h);
	return true;
}

//猜编码: BOM 优先, 没有 BOM 就用"严格 UTF-8 解码能不能过"来判断
static int GuessEncoding(const string& b)
{
	if(b.size()>=3&&(unsigned char)b[0]==0xEF&&(unsigned char)b[1]==0xBB
	   &&(unsigned char)b[2]==0xBF)
	{
		return TE_UTF8;
	}
	if(b.size()>=2&&(unsigned char)b[0]==0xFF&&(unsigned char)b[1]==0xFE)
	{
		return TE_UTF16LE;
	}
	if(b.size()>=2&&(unsigned char)b[0]==0xFE&&(unsigned char)b[1]==0xFF)
	{
		return TE_UTF16BE;
	}
	if(b.empty())
	{
		return TE_UTF8;
	}

	//MB_ERR_INVALID_CHARS: 有一个字节不合法就返回 0, 正好当"是不是 UTF-8"的判据
	int need=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.data(),(int)b.size(),NULL,0);
	if(need>0)
	{
		return TE_UTF8;
	}
	return TE_GBK;
}

//把原始字节解成 UTF-8 文本
static bool ToUtf8Text(const string& raw,int enc,string& text,string& err)
{
	if(enc==TE_UTF8)
	{
		text=raw;
		return true;
	}
	bool lossy=false;
	if(!TeConvertBytes(raw,enc,TE_UTF8,text,lossy,err))
	{
		return false;
	}
	return true;
}

//按 LF 切行, 顺便把 CR 丢掉 —— 两边换行符不同的时候,
//不统一就会变成"每一行都不一样", 那样的结果没有意义
static vector<string> SplitLines(const string& text)
{
	vector<string> lines;
	string cur;
	for(size_t i=0;i<text.size();i++)
	{
		char c=text[i];
		if(c=='\n')
		{
			lines.push_back(cur);
			cur.clear();
		}
		else if(c=='\r')
		{
			//丢掉
		}
		else
		{
			cur+=c;
		}
	}
	if(!cur.empty())
	{
		lines.push_back(cur);
	}
	return lines;
}

//=================== 差异算法 ===================
//type: ' ' 相同 / '-' 只在 A / '+' 只在 B
struct DiffOp
{
	char type;
	string text;
};

static bool ComputeDiff(const vector<string>& a,const vector<string>& b,
                        vector<DiffOp>& ops,string& err)
{
	long long n=(long long)a.size();
	long long m=(long long)b.size();

	//n*m 超过 400 万就放弃: 每个格子 2 字节, 再多就吃掉几十 MB 内存
	if(n*m>4000000LL)
	{
		err=Z("两个文件总行数过多(行数相乘超过 400 万), 请先拆分再比对",
		      "the files are too large to diff line by line; split them first");
		return false;
	}

	//dp[i][j] = a[i..] 与 b[j..] 的最长公共子序列长度
	size_t w=(size_t)(m+1);
	vector<unsigned short> dp((size_t)(n+1)*w,0);

	for(long long i=n-1;i>=0;i--)
	{
		for(long long j=m-1;j>=0;j--)
		{
			if(a[(size_t)i]==b[(size_t)j])
			{
				dp[(size_t)i*w+(size_t)j]=(unsigned short)(dp[(size_t)(i+1)*w+(size_t)(j+1)]+1);
			}
			else
			{
				unsigned short x=dp[(size_t)(i+1)*w+(size_t)j];
				unsigned short y=dp[(size_t)i*w+(size_t)(j+1)];
				dp[(size_t)i*w+(size_t)j]=(x>y)?x:y;
			}
		}
	}

	//回溯
	long long i=0,j=0;
	while(i<n&&j<m)
	{
		if(a[(size_t)i]==b[(size_t)j])
		{
			ops.push_back({' ',a[(size_t)i]});
			i++;
			j++;
		}
		else if(dp[(size_t)(i+1)*w+(size_t)j]>=dp[(size_t)i*w+(size_t)(j+1)])
		{
			ops.push_back({'-',a[(size_t)i]});
			i++;
		}
		else
		{
			ops.push_back({'+',b[(size_t)j]});
			j++;
		}
	}
	while(i<n)
	{
		ops.push_back({'-',a[(size_t)i]});
		i++;
	}
	while(j<m)
	{
		ops.push_back({'+',b[(size_t)j]});
		j++;
	}
	return true;
}

//=================== unified diff ===================
//每个 op 记录它在 A / B 里对应的行号(从 1 开始), 生成 @@ 头要用
struct OpPos
{
	int aLine;   //这一行在 A 里的行号; '+' 记的是"插在 A 的第几行之后"
	int bLine;
};

static string BuildUnified(const vector<DiffOp>& ops,
                           const string& nameA,const string& nameB)
{
	string out;
	out+="--- "+nameA+"\n";
	out+="+++ "+nameB+"\n";

	//先算每个 op 的行号
	vector<OpPos> pos(ops.size());
	int al=1,bl=1;
	for(size_t k=0;k<ops.size();k++)
	{
		pos[k].aLine=al;
		pos[k].bLine=bl;
		if(ops[k].type==' ')
		{
			al++; bl++;
		}
		else if(ops[k].type=='-')
		{
			al++;
		}
		else
		{
			bl++;
		}
	}

	//找出所有变更位置
	vector<size_t> change;
	for(size_t k=0;k<ops.size();k++)
	{
		if(ops[k].type!=' ')
		{
			change.push_back(k);
		}
	}
	if(change.empty())
	{
		out+="(两个文件内容完全相同)\n";
		return out;
	}

	//以变更点为中心, 前后各带 3 行上下文, 相邻的合并成一个 hunk
	const int CTX=3;
	size_t idx=0;
	while(idx<change.size())
	{
		size_t lo=(change[idx]>(size_t)CTX)?change[idx]-CTX:0;
		size_t hi=change[idx]+CTX;
		if(hi>=ops.size())
		{
			hi=ops.size()-1;
		}

		//向后合并: 两段上下文挨着就并成一块
		size_t next=idx+1;
		while(next<change.size()&&change[next]<=hi+1+(size_t)CTX)
		{
			hi=change[next]+CTX;
			if(hi>=ops.size())
			{
				hi=ops.size()-1;
			}
			next++;
		}

		//hunk 头: 行号与行数按实际内容统计
		int aStart=pos[lo].aLine;
		int bStart=pos[lo].bLine;
		int aCount=0,bCount=0;
		for(size_t k=lo;k<=hi;k++)
		{
			if(ops[k].type==' '||ops[k].type=='-')
			{
				aCount++;
			}
			if(ops[k].type==' '||ops[k].type=='+')
			{
				bCount++;
			}
		}
		//起点修正: 纯插入的情况下 A 侧行数可能是 0
		if(aCount==0)
		{
			aStart--;
		}
		if(bCount==0)
		{
			bStart--;
		}

		char head[128];
		sprintf(head,"@@ -%d,%d +%d,%d @@\n",aStart,aCount,bStart,bCount);
		out+=head;

		for(size_t k=lo;k<=hi;k++)
		{
			out+=ops[k].type;
			out+=ops[k].text;
			out+='\n';
		}

		idx=next;
	}
	return out;
}

//=================== 行内(字符级)差异 ===================
//为什么还要做这一层: 逐行比对只能告诉你"这两行不一样",
//但一行里改一个词和整行重写, 在屏幕上长得完全一样。用户要的是"到底哪个字变了"。

//把 UTF-8 按"字符"切开(不是按字节), 中文和 emoji 各算一个
static void SplitCharsUtf8(const string& s,vector<string>& out)
{
	const unsigned char* p=(const unsigned char*)s.c_str();
	while(*p)
	{
		int step=1;
		if(*p<0x80)
		{
			step=1;
		}
		else if((*p&0xE0)==0xC0)
		{
			step=2;
		}
		else if((*p&0xF0)==0xE0)
		{
			step=3;
		}
		else
		{
			step=4;
		}
		out.push_back(string((const char*)p,step));
		p+=step;
	}
}

//把两行拼成一行, 只给变动的字加标记:
//  删掉的: [-内容-]      新增的: {+内容+}
//连续的同类型字符会攒成一段再标记, 不会变成 [-a-][-b-][-c-]
static string InlineDiff(const string& a,const string& b)
{
	vector<string> ca,cb;
	SplitCharsUtf8(a,ca);
	SplitCharsUtf8(b,cb);

	int n=(int)ca.size();
	int m=(int)cb.size();

	//一行上千字就不逐字算了: 算得慢, 屏幕上也没法看, 直接整段标出来
	if((long long)n*m>250000LL)
	{
		return "[-"+a+"-]{+"+b+"+}";
	}

	size_t w=(size_t)(m+1);
	vector<unsigned short> dp((size_t)(n+1)*w,0);

	for(int i=n-1;i>=0;i--)
	{
		for(int j=m-1;j>=0;j--)
		{
			if(ca[(size_t)i]==cb[(size_t)j])
			{
				dp[(size_t)i*w+(size_t)j]=(unsigned short)(dp[(size_t)(i+1)*w+(size_t)(j+1)]+1);
			}
			else
			{
				unsigned short x=dp[(size_t)(i+1)*w+(size_t)j];
				unsigned short y=dp[(size_t)i*w+(size_t)(j+1)];
				dp[(size_t)i*w+(size_t)j]=(x>y)?x:y;
			}
		}
	}

	string out;
	string del,add;

	auto flushMarks=[&]()
	{
		if(!del.empty())
		{
			out+="[-"+del+"-]";
			del.clear();
		}
		if(!add.empty())
		{
			out+="{+"+add+"+}";
			add.clear();
		}
	};

	int i=0,j=0;
	while(i<n&&j<m)
	{
		if(ca[(size_t)i]==cb[(size_t)j])
		{
			flushMarks();
			out+=ca[(size_t)i];
			i++;
			j++;
		}
		else if(dp[(size_t)(i+1)*w+(size_t)j]>=dp[(size_t)i*w+(size_t)(j+1)])
		{
			del+=ca[(size_t)i];
			i++;
		}
		else
		{
			add+=cb[(size_t)j];
			j++;
		}
	}
	while(i<n)
	{
		del+=ca[(size_t)i];
		i++;
	}
	while(j<m)
	{
		add+=cb[(size_t)j];
		j++;
	}
	flushMarks();
	return out;
}

//=================== 界面 ===================
static string AskFilePath(const char* titleZh,const char* titleEn)
{
	cout<<'\n'<<Z(titleZh,titleEn)<<'\n';
	cout<<Z("(可以将文件直接拖入窗口; 直接回车返回上一级目录)","(drag the file here, or press Enter to cancel)")<<'\n';
	string raw=PressTest("Free");
	string p=TeCleanPath(raw);
	return p;
}

//把一个文件读成"UTF-8 行数组"; 需要时先转成 txt 副本
static bool PrepareLines(const string& path,vector<string>& lines,string& err,
                         bool& convertedFromOther)
{
	convertedFromOther=false;

	if(!FileExists(path))
	{
		err=Z("找不到这个文件","file not found");
		return false;
	}

	string raw;
	if(!ReadAllBytes(path,raw,err))
	{
		return false;
	}

	//二进制文件: 有明显多的 0 字节就不是文本
	int zero=0;
	for(size_t i=0;i<raw.size()&&i<4096;i++)
	{
		if(raw[i]=='\0')
		{
			zero++;
		}
	}
	if(zero>8)
	{
		err=Z("二进制文件无法进行操作","this looks like a binary file, not text");
		return false;
	}

	int enc=GuessEncoding(raw);

	//扩展名不是 .txt: 问用户要不要先转一份 txt 副本
	string lower=path;
	for(size_t i=0;i<lower.size();i++)
	{
		if(lower[i]>='A'&&lower[i]<='Z')
		{
			lower[i]=(char)(lower[i]-'A'+'a');
		}
	}
	bool isTxt=(lower.size()>=4&&lower.substr(lower.size()-4)==".txt");

	if(!isTxt)
	{
		cout<<'\n'<<Z("该文件不是.txt文本文件。","This file is not a .txt file.")<<'\n';
		cout<<Z("比对结果按文本行来算, 建议先转成 UTF-8 的 txt 副本再比(原文件不会改动)。",
		       "Comparison works on text lines. Converting a UTF-8 txt copy first is safer (the original is untouched).")<<'\n';
		cout<<Z("要帮您转成 txt 吗? (y/n): ","Convert it to txt first? (y/n): ");
		string yn=PressTest("Y N y n");
		if(yn=="y"||yn=="Y")
		{
			string dir=ExeDir()+string("out\\temp\\difference_check\\");
			MakeDirs(dir);

			//用文件名 + 编码后缀, 避免两个不同目录的同名文件互相覆盖
			size_t cut=path.find_last_of("\\/");
			string base=(cut==string::npos)?path:path.substr(cut+1);
			base+=".txt";
			string dst=dir+base;

			string text;
			if(!ToUtf8Text(raw,enc,text,err))
			{
				return false;
			}
			if(!WriteAllBytes(dst,text,err))
			{
				return false;
			}
			cout<<Z("副本已保存: ","Copy saved to: ")<<dst<<'\n';
			convertedFromOther=true;

			raw=text;
			enc=TE_UTF8;
		}
	}

	string text;
	if(enc==TE_UTF8)
	{
		text=raw;
	}
	else if(!ToUtf8Text(raw,enc,text,err))
	{
		return false;
	}

	lines=SplitLines(text);
	return true;
}

void diffcheck_main()
{
	while(true)
	{
		clearScreen();

		//------- 第一步: 选两个文件 -------
		string pathA=AskFilePath("请输入第一个文件(A)的完整路径: ","Path of the first file (A): ");
		if(pathA.empty())
		{
			return;
		}
		string pathB=AskFilePath("请输入第二个文件(B)的完整路径: ","Path of the second file (B): ");
		if(pathB.empty())
		{
			return;
		}

		vector<string> a,b;
		string err;
		bool convA=false,convB=false;

		clearScreen();
		cout<<Z("正在读取...","Reading...")<<'\n';
		if(!PrepareLines(pathA,a,err,convA))
		{
			cout<<'\n'<<Z("A文件 读取失败: ","A failed: ")<<err<<'\n';
			cout<<Z("按任意键返回","Press any key to go back")<<'\n';
			PressTest("ALL");
			continue;
		}
		if(!PrepareLines(pathB,b,err,convB))
		{
			cout<<'\n'<<Z("B文件 读取失败: ","B failed: ")<<err<<'\n';
			cout<<Z("按任意键返回","Press any key to go back")<<'\n';
			PressTest("ALL");
			continue;
		}

		//------- 第二步: 算差异 -------
		vector<DiffOp> ops;
		if(!ComputeDiff(a,b,ops,err))
		{
			cout<<'\n'<<err<<'\n';
			cout<<Z("按任意键返回","Press any key to go back")<<'\n';
			PressTest("ALL");
			continue;
		}

		//把"删一段 + 加一段"配成对, 算作"修改"。
		//配不上的才算纯删除 / 纯新增 —— 这样统计数字才和预览对得上。
		int sameCount=0;
		int pairCount=0;      //成对的修改(行数)
		int onlyA=0;          //只在 A 有(纯删除)
		int onlyB=0;          //只在 B 有(纯新增)
		{
			size_t i=0;
			while(i<ops.size())
			{
				if(ops[i].type==' ')
				{
					sameCount++;
					i++;
					continue;
				}
				if(ops[i].type=='+')
				{
					onlyB++;
					i++;
					continue;
				}
				//连续的 '-' 后面跟连续的 '+', 视为一组改动
				size_t j=i;
				while(j<ops.size()&&ops[j].type=='-') j++;
				size_t k=j;
				while(k<ops.size()&&ops[k].type=='+') k++;

				int dc=(int)(j-i);
				int ac=(int)(k-j);
				int pr=(dc<ac)?dc:ac;

				pairCount+=pr;
				onlyA+=dc-pr;
				onlyB+=ac-pr;
				i=k;
			}
		}

		//------- 第三步: 展示 -------
		PageFrame pg;
		pg.Add(Z("文件 A: ","File A: ")+pathA);
		pg.Add(Z("文件 B: ","File B: ")+pathB);
		if(convA||convB)
		{
			pg.Add(Z("(有文件已转成 txt 副本放在 out\\temp\\difference_check)",
			         "(a txt copy was created under out\\temp\\difference_check)"));
		}
		pg.Blank();
		pg.Add(Z("A 共 ","A total ")+to_string(a.size())+Z(" 行, "," lines, ")
		       +Z("B 共 ","B total ")+to_string(b.size())+Z(" 行"," lines"));
		pg.Add(Z("相同 ","same ")+to_string(sameCount)+Z(" 行"," lines"));
		pg.Add(Z("修改 ","changed ")+to_string(pairCount)+Z(" 行"," lines"));
		pg.Add(Z("只在 A 有 ","only in A: ")+to_string(onlyA)+Z(" 行"," lines"));
		pg.Add(Z("只在 B 有 ","only in B: ")+to_string(onlyB)+Z(" 行"," lines"));

		if(pairCount==0&&onlyA==0&&onlyB==0)
		{
			pg.Blank();
			pg.Add(Z("两个文件内容完全一致。","The two files are identical."));
		}
		pg.Draw(Z("比对结果","Diff result"));

		//差异预览: 成对的修改合并成一行, 变化的部分用 [-旧-] / {+新+} 标出来
		if(pairCount>0||onlyA>0||onlyB>0)
		{
			cout<<'\n'<<Z("差异预览(最多 24 行, [-旧-] 表示删掉的字, {+新+} 表示新加的字):",
			               "Preview (up to 24 lines; [-old-] removed, {+new+} added):")<<'\n';

			int shown=0;
			int lineA=1,lineB=1;
			size_t i=0;

			while(i<ops.size()&&shown<24)
			{
				if(ops[i].type==' ')
				{
					lineA++;
					lineB++;
					i++;
					continue;
				}
				if(ops[i].type=='+')
				{
					char pre[40];
					sprintf(pre,"B%-4d + ",lineB);
					string t=ops[i].text;
					if(t.size()>100) t=t.substr(0,100)+"...";
					cout<<pre<<t<<'\n';
					lineB++;
					i++;
					shown++;
					continue;
				}

				//'-' 开头的块: 后面如果紧跟 '+' 块, 逐行配成"修改"
				size_t j=i;
				while(j<ops.size()&&ops[j].type=='-') j++;
				size_t k=j;
				while(k<ops.size()&&ops[k].type=='+') k++;

				int dc=(int)(j-i);
				int ac=(int)(k-j);
				int pr=(dc<ac)?dc:ac;

				for(int p=0;p<pr&&shown<24;p++)
				{
					char pre[48];
					sprintf(pre,"A%-4d/B%-4d ~ ",lineA+p,lineB+p);
					string t=InlineDiff(ops[i+(size_t)p].text,ops[j+(size_t)p].text);
					if(t.size()>160) t=t.substr(0,160)+"...";
					cout<<pre<<t<<'\n';
					shown++;
				}
				for(int p=pr;p<dc&&shown<24;p++)
				{
					char pre[40];
					sprintf(pre,"A%-4d - ",lineA+p);
					string t=ops[i+(size_t)p].text;
					if(t.size()>100) t=t.substr(0,100)+"...";
					cout<<pre<<t<<'\n';
					shown++;
				}
				for(int p=pr;p<ac&&shown<24;p++)
				{
					char pre[40];
					sprintf(pre,"B%-4d + ",lineB+p);
					string t=ops[j+(size_t)p].text;
					if(t.size()>100) t=t.substr(0,100)+"...";
					cout<<pre<<t<<'\n';
					shown++;
				}

				lineA+=dc;
				lineB+=ac;
				i=k;
			}

			int total=pairCount+onlyA+onlyB;
			if(total>shown)
			{
				cout<<Z("... 还有 ","... and ")+to_string(total-shown)+Z(" 行没有显示"," more lines")<<'\n';
			}
			cout<<Z("(.diff 文件是标准 unified diff, 按整行记录, 方便 git / patch 使用)",
			         "(.diff is standard unified diff, line-based, for git / patch)")<<'\n';
		}

		//------- 第四步: 保存 .diff -------
		cout<<'\n'<<Z("要保存 .diff 文件吗? (y/n): ","Save a .diff file? (y/n): ");
		string save=PressTest("Y N y n");
		if(save=="y"||save=="Y")
		{
			string defDir=ExeDir()+string("out\\");
			MakeDirs(defDir);

			//默认名字: 两个文件的文件名 + .diff
			size_t ca=pathA.find_last_of("\\/");
			size_t cb=pathB.find_last_of("\\/");
			string na=(ca==string::npos)?pathA:pathA.substr(ca+1);
			string nb=(cb==string::npos)?pathB:pathB.substr(cb+1);
			string def=defDir+na+"-vs-"+nb+".diff";

			cout<<Z("保存位置(直接回车使用默认位置): ","Save to (Enter for default): ")<<'\n';
			cout<<def<<'\n';
			string raw=PressTest("Free");
			string dst=TeCleanPath(raw);
			if(dst.empty())
			{
				dst=def;
			}
			//用户很可能直接把一个文件夹粘进来(截图里就出现过)。
			//那就把默认文件名放进这个文件夹, 而不是把文件夹名当文件名加 .diff。
			DWORD dattr=GetFileAttributesW(W(dst).c_str());
			if(dattr!=INVALID_FILE_ATTRIBUTES&&(dattr&FILE_ATTRIBUTE_DIRECTORY))
			{
				if(!dst.empty()&&dst[dst.size()-1]!='\\'&&dst[dst.size()-1]!='/')
				{
					dst+="\\";
				}
				dst+=na+"-vs-"+nb+".diff";
			}
			else if(dst.size()<5||dst.substr(dst.size()-5)!=".diff")
			{
				//没写扩展名就补一个
				dst+=".diff";
			}

			string uni=BuildUnified(ops,pathA,pathB);
			if(WriteAllBytes(dst,uni,err))
			{
				cout<<'\n'<<Z("已保存: ","Saved: ")<<dst<<'\n';
			}
			else
			{
				cout<<'\n'<<Z("保存失败: ","Save failed: ")<<err<<'\n';
			}
		}

		cout<<'\n'<<Z("按任意键返回Win工具箱","Press any key to go back")<<'\n';
		PressTest("ALL");
		return;
	}
}
