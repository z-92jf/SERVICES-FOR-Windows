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
模块: sha - SHA-256 / SHA-512 校验工具
职责: 具体实现见 sha.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include "sha.h"
using namespace std;

//=================== SHA-256 核心 (FIPS 180-4) ===================

struct Sha256Ctx
{
	uint32_t state[8];
	uint64_t total;             //已经吃进去的字节数
	unsigned char buffer[64];   //还没凑满 64 字节的尾巴
	unsigned int buflen;
};

//前 64 个质数立方根小数部分的前 32 位
static const uint32_t SHA256_K[64]=
{
	0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,
	0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
	0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,
	0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
	0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,
	0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
	0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,
	0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
	0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,
	0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
	0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,
	0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
	0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,
	0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
	0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,
	0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U
};

static uint32_t ShaRor32(uint32_t x,unsigned int n)
{
	return (x>>n)|(x<<(32-n));
}

static void Sha256Init(Sha256Ctx& c)
{
	c.state[0]=0x6a09e667U;
	c.state[1]=0xbb67ae85U;
	c.state[2]=0x3c6ef372U;
	c.state[3]=0xa54ff53aU;
	c.state[4]=0x510e527fU;
	c.state[5]=0x9b05688cU;
	c.state[6]=0x1f83d9abU;
	c.state[7]=0x5be0cd19U;
	c.total=0;
	c.buflen=0;
}

static void Sha256Transform(uint32_t state[8],const unsigned char block[64])
{
	uint32_t w[64];
	for(int i=0;i<16;i++)
	{
		//大端: 高字节在前
		w[i]=((uint32_t)block[i*4]<<24)
			|((uint32_t)block[i*4+1]<<16)
			|((uint32_t)block[i*4+2]<<8)
			|(uint32_t)block[i*4+3];
	}
	for(int i=16;i<64;i++)
	{
		uint32_t s0=ShaRor32(w[i-15],7)^ShaRor32(w[i-15],18)^(w[i-15]>>3);
		uint32_t s1=ShaRor32(w[i-2],17)^ShaRor32(w[i-2],19)^(w[i-2]>>10);
		w[i]=w[i-16]+s0+w[i-7]+s1;
	}

	uint32_t a=state[0],b=state[1],c=state[2],d=state[3];
	uint32_t e=state[4],f=state[5],g=state[6],h=state[7];

	for(int i=0;i<64;i++)
	{
		uint32_t S1=ShaRor32(e,6)^ShaRor32(e,11)^ShaRor32(e,25);
		uint32_t ch=(e&f)^((~e)&g);
		uint32_t temp1=h+S1+ch+SHA256_K[i]+w[i];
		uint32_t S0=ShaRor32(a,2)^ShaRor32(a,13)^ShaRor32(a,22);
		uint32_t maj=(a&b)^(a&c)^(b&c);
		uint32_t temp2=S0+maj;
		h=g;
		g=f;
		f=e;
		e=d+temp1;
		d=c;
		c=b;
		b=a;
		a=temp1+temp2;
	}

	state[0]+=a;
	state[1]+=b;
	state[2]+=c;
	state[3]+=d;
	state[4]+=e;
	state[5]+=f;
	state[6]+=g;
	state[7]+=h;
}

static void Sha256Update(Sha256Ctx& c,const unsigned char* p,size_t n)
{
	c.total+=(uint64_t)n;
	size_t i=0;
	while(i<n)
	{
		unsigned int room=64-c.buflen;
		unsigned int take=(unsigned int)((n-i<room)?(n-i):room);
		memcpy(c.buffer+c.buflen,p+i,take);
		c.buflen+=take;
		i+=take;
		if(c.buflen==64)
		{
			Sha256Transform(c.state,c.buffer);
			c.buflen=0;
		}
	}
}

static void Sha256Final(Sha256Ctx& c,unsigned char out[32])
{
	//长度按位算, 64 位大端
	uint64_t bits=c.total*8;

	unsigned char pad[64];
	memset(pad,0,sizeof(pad));
	pad[0]=0x80;
	unsigned int padLen=(c.buflen<56)?(56-c.buflen):(120-c.buflen);

	unsigned char lenBytes[8];
	for(int i=0;i<8;i++)
	{
		lenBytes[i]=(unsigned char)((bits>>(56-8*i))&0xFF);
	}

	Sha256Update(c,pad,padLen);
	Sha256Update(c,lenBytes,8);

	for(int i=0;i<8;i++)
	{
		out[i*4]  =(unsigned char)((c.state[i]>>24)&0xFF);
		out[i*4+1]=(unsigned char)((c.state[i]>>16)&0xFF);
		out[i*4+2]=(unsigned char)((c.state[i]>>8)&0xFF);
		out[i*4+3]=(unsigned char)(c.state[i]&0xFF);
	}

	memset(&c,0,sizeof(c));
}

//=================== SHA-512 核心 (FIPS 180-4) ===================

struct Sha512Ctx
{
	uint64_t state[8];
	uint64_t total;             //已经吃进去的字节数(实际文件不会超过 2^64 字节)
	unsigned char buffer[128];  //还没凑满 128 字节的尾巴
	unsigned int buflen;
};

//前 80 个质数立方根小数部分的前 64 位
static const uint64_t SHA512_K[80]=
{
	0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,
	0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,
	0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,
	0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,
	0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,
	0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
	0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,
	0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,0x06ca6351e003826fULL,0x142929670a0e6e70ULL,
	0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,
	0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
	0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,
	0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
	0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,
	0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,
	0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
	0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,
	0xca273eceea26619cULL,0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,
	0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
	0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,
	0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL
};

static uint64_t ShaRor64(uint64_t x,unsigned int n)
{
	return (x>>n)|(x<<(64-n));
}

static void Sha512Init(Sha512Ctx& c)
{
	c.state[0]=0x6a09e667f3bcc908ULL;
	c.state[1]=0xbb67ae8584caa73bULL;
	c.state[2]=0x3c6ef372fe94f82bULL;
	c.state[3]=0xa54ff53a5f1d36f1ULL;
	c.state[4]=0x510e527fade682d1ULL;
	c.state[5]=0x9b05688c2b3e6c1fULL;
	c.state[6]=0x1f83d9abfb41bd6bULL;
	c.state[7]=0x5be0cd19137e2179ULL;
	c.total=0;
	c.buflen=0;
}

static void Sha512Transform(uint64_t state[8],const unsigned char block[128])
{
	uint64_t w[80];
	for(int i=0;i<16;i++)
	{
		uint64_t v=0;
		for(int j=0;j<8;j++)
		{
			v=(v<<8)|(uint64_t)block[i*8+j];
		}
		w[i]=v;
	}
	for(int i=16;i<80;i++)
	{
		uint64_t s0=ShaRor64(w[i-15],1)^ShaRor64(w[i-15],8)^(w[i-15]>>7);
		uint64_t s1=ShaRor64(w[i-2],19)^ShaRor64(w[i-2],61)^(w[i-2]>>6);
		w[i]=w[i-16]+s0+w[i-7]+s1;
	}

	uint64_t a=state[0],b=state[1],c=state[2],d=state[3];
	uint64_t e=state[4],f=state[5],g=state[6],h=state[7];

	for(int i=0;i<80;i++)
	{
		uint64_t S1=ShaRor64(e,14)^ShaRor64(e,18)^ShaRor64(e,41);
		uint64_t ch=(e&f)^((~e)&g);
		uint64_t temp1=h+S1+ch+SHA512_K[i]+w[i];
		uint64_t S0=ShaRor64(a,28)^ShaRor64(a,34)^ShaRor64(a,39);
		uint64_t maj=(a&b)^(a&c)^(b&c);
		uint64_t temp2=S0+maj;
		h=g;
		g=f;
		f=e;
		e=d+temp1;
		d=c;
		c=b;
		b=a;
		a=temp1+temp2;
	}

	state[0]+=a;
	state[1]+=b;
	state[2]+=c;
	state[3]+=d;
	state[4]+=e;
	state[5]+=f;
	state[6]+=g;
	state[7]+=h;
}

static void Sha512Update(Sha512Ctx& c,const unsigned char* p,size_t n)
{
	c.total+=(uint64_t)n;
	size_t i=0;
	while(i<n)
	{
		unsigned int room=128-c.buflen;
		unsigned int take=(unsigned int)((n-i<room)?(n-i):room);
		memcpy(c.buffer+c.buflen,p+i,take);
		c.buflen+=take;
		i+=take;
		if(c.buflen==128)
		{
			Sha512Transform(c.state,c.buffer);
			c.buflen=0;
		}
	}
}

static void Sha512Final(Sha512Ctx& c,unsigned char out[64])
{
	//长度按位算, 128 位大端: 这里用"字节数×8"拆成高低两个 64 位
	uint64_t hi=c.total>>61;
	uint64_t lo=c.total<<3;

	unsigned char pad[128];
	memset(pad,0,sizeof(pad));
	pad[0]=0x80;
	unsigned int padLen=(c.buflen<112)?(112-c.buflen):(240-c.buflen);

	unsigned char lenBytes[16];
	for(int i=0;i<8;i++)
	{
		lenBytes[i]  =(unsigned char)((hi>>(56-8*i))&0xFF);
		lenBytes[8+i]=(unsigned char)((lo>>(56-8*i))&0xFF);
	}

	Sha512Update(c,pad,padLen);
	Sha512Update(c,lenBytes,16);

	for(int i=0;i<8;i++)
	{
		uint64_t v=c.state[i];
		for(int j=0;j<8;j++)
		{
			out[i*8+j]=(unsigned char)((v>>(56-8*j))&0xFF);
		}
	}

	memset(&c,0,sizeof(c));
}

//把摘要转成小写十六进制
static string ShaBytesToHex(const unsigned char* d,size_t n)
{
	static const char* hexd="0123456789abcdef";
	string s;
	s.reserve(n*2);
	for(size_t i=0;i<n;i++)
	{
		s+=hexd[d[i]>>4];
		s+=hexd[d[i]&15];
	}
	return s;
}

//=================== 字符串与路径的小工具 ===================

//UTF-8 转 UTF-16。转不了(空串/编码坏掉)时返回空串
static wstring ShaUtf8ToWide(const string& s)
{
	wstring w;
	if(s.empty())
	{
		return w;
	}
	int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),NULL,0);
	if(n<=0)
	{
		return w;
	}
	w.resize(n);
	MultiByteToWideChar(CP_UTF8,0,s.c_str(),(int)s.size(),&w[0],n);
	return w;
}

//统一成小写, 并去掉空格 / 连字符 / 冒号
static string ShaNormalizeText(const string& s)
{
	string r;
	r.reserve(s.size());
	for(size_t i=0;i<s.size();i++)
	{
		char ch=s[i];
		if(ch==' '||ch=='\t'||ch=='\r'||ch=='\n'||ch=='-'||ch==':')
		{
			continue;
		}
		if(ch>='A'&&ch<='Z')
		{
			ch=(char)(ch-'A'+'a');
		}
		r+=ch;
	}
	return r;
}

//取文件大小(顺便挡掉文件夹)。path 是 UTF-8
static bool ShaGetFileSizeUtf8(const string& path,unsigned long long& size)
{
	wstring wpath=ShaUtf8ToWide(path);
	if(wpath.empty())
	{
		return false;
	}
	WIN32_FILE_ATTRIBUTE_DATA d;
	if(!GetFileAttributesExW(wpath.c_str(),GetFileExInfoStandard,&d))
	{
		return false;
	}
	if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)
	{
		return false;
	}
	size=((unsigned long long)d.nFileSizeHigh<<32)|(unsigned long long)d.nFileSizeLow;
	return true;
}

//文件大小转成人看的形式
static string ShaFormatSize(unsigned long long n)
{
	char buf[64];
	if(n<1024ULL)
	{
		sprintf(buf,"%llu B",n);
	}
	else if(n<1024ULL*1024ULL)
	{
		sprintf(buf,"%.1f KB",(double)n/1024.0);
	}
	else if(n<1024ULL*1024ULL*1024ULL)
	{
		sprintf(buf,"%.1f MB",(double)n/(1024.0*1024.0));
	}
	else
	{
		sprintf(buf,"%.2f GB",(double)n/(1024.0*1024.0*1024.0));
	}
	return string(buf);
}

//=================== 对外接口 ===================

//algo: 1 = SHA-256, 2 = SHA-512
static string ShaFileImpl(const string& path,int algo,bool& ok)
{
	ok=false;
	if(path.empty())
	{
		return "";
	}

	wstring wpath=ShaUtf8ToWide(path);
	if(wpath.empty())
	{
		return "";
	}

	//只读打开, 不锁文件: 别的程序还照常能读写它
	HANDLE h=CreateFileW(wpath.c_str(),GENERIC_READ,
		FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return "";
	}

	//文件夹也能打开句柄, 但读出来是 0 字节, 会误算成"空文件的哈希"
	DWORD attr=GetFileAttributesW(wpath.c_str());
	if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY))
	{
		CloseHandle(h);
		return "";
	}

	Sha256Ctx c256;
	Sha512Ctx c512;
	if(algo==1)
	{
		Sha256Init(c256);
	}
	else
	{
		Sha512Init(c512);
	}

	static const DWORD BUFSIZE=64*1024;
	vector<unsigned char> buf(BUFSIZE);

	bool readOk=true;
	while(true)
	{
		DWORD got=0;
		if(!ReadFile(h,&buf[0],BUFSIZE,&got,NULL))
		{
			readOk=false;
			break;
		}
		if(got==0)
		{
			break;   //到文件末尾了
		}
		if(algo==1)
		{
			Sha256Update(c256,&buf[0],(size_t)got);
		}
		else
		{
			Sha512Update(c512,&buf[0],(size_t)got);
		}
	}

	CloseHandle(h);

	if(!readOk)
	{
		return "";
	}

	if(algo==1)
	{
		unsigned char digest[32];
		Sha256Final(c256,digest);
		ok=true;
		return ShaBytesToHex(digest,32);
	}

	unsigned char digest[64];
	Sha512Final(c512,digest);
	ok=true;
	return ShaBytesToHex(digest,64);
}

string Sha256File(const string& path,bool& ok)
{
	return ShaFileImpl(path,1,ok);
}

string Sha512File(const string& path,bool& ok)
{
	return ShaFileImpl(path,2,ok);
}

string Sha256Text(const string& text)
{
	Sha256Ctx c;
	Sha256Init(c);
	if(!text.empty())
	{
		Sha256Update(c,(const unsigned char*)text.data(),text.size());
	}
	unsigned char digest[32];
	Sha256Final(c,digest);
	return ShaBytesToHex(digest,32);
}

string Sha512Text(const string& text)
{
	Sha512Ctx c;
	Sha512Init(c);
	if(!text.empty())
	{
		Sha512Update(c,(const unsigned char*)text.data(),text.size());
	}
	unsigned char digest[64];
	Sha512Final(c,digest);
	return ShaBytesToHex(digest,64);
}

bool ShaHashMatch(const string& actual,const string& expected)
{
	string a=ShaNormalizeText(actual);
	string b=ShaNormalizeText(expected);
	if(a.empty()||b.empty())
	{
		return false;
	}
	return a==b;
}

string ShaCleanPath(const string& raw)
{
	string s=raw;

	//去掉首尾空白(换行/制表符/空格)
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	s=s.substr(a,b-a+1);

	//去掉成对的引号: 从资源管理器拖进来、或者右键"复制为路径"都会带一对
	if(s.size()>=2)
	{
		char f=s[0];
		char l=s[s.size()-1];
		if((f=='"'&&l=='"')||(f=='\''&&l=='\''))
		{
			s=s.substr(1,s.size()-2);
			a=s.find_first_not_of(" \t");
			if(a==string::npos)
			{
				return "";
			}
			b=s.find_last_not_of(" \t");
			s=s.substr(a,b-a+1);
		}
	}

	return s;
}

//=================== 界面 ===================

//读一个文件路径。用户什么都不填直接回车时返回空串(= 放弃)
static string ShaAskFilePath()
{
	cout<<Z("输入文件路径","Enter the file path")<<'\n';
	cout<<"-----------------------------"<<'\n';
	cout<<Z("可以直接输入路径, 或按 Ctrl+V 粘贴；中文路径可以输入;",
	        "Type it directly, or press Ctrl+V to paste; Chinese paths are fine;")<<'\n';
	cout<<Z("也可直接从文件资源管理器中将文件拖拽到此",
	        "Dragging a file in also works; quotes around the path are removed.")<<'\n';
	cout<<Z("直接回车, 回到上一级","Press Enter with nothing to go back.")<<'\n';
	cout<<'\n';
	cout<<Z("文件路径: ","File path: ");
	string raw=PressTest("Free");
	return ShaCleanPath(raw);
}

//algo: 1 = SHA-256, 2 = SHA-512
static void ShaRunOne(int algo)
{
	const string title=(algo==1)?"SHA-256":"SHA-512";

	while(true)
	{
		//--------------- 子菜单: 计算 / 核对 / 计算并核对 ---------------
		clearScreen();
		cout<<title<<Z(" 校验工具"," Checksum Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<'\n';
		cout<<Z("1.计算文件 ","1. Compute file ")<<title<<'\n';
		cout<<Z("2.核对文件 ","2. Verify file ")<<title<<'\n';
		cout<<Z("3.计算并核对","3. Compute and verify")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string choose=PressTest("0 1 2 3");
		if(choose=="0")
		{
			clearScreen();
			return;
		}
		if(choose!="1"&&choose!="2"&&choose!="3")
		{
			continue;
		}

		bool showValue=(choose=="1"||choose=="3");
		bool doVerify=(choose=="2"||choose=="3");

		//--------------- 输入路径 + 计算 ---------------
		string hash;
		bool got=false;

		while(true)
		{
			clearScreen();
			cout<<title<<Z(" 校验工具"," Checksum Tool")<<'\n';
			cout<<"-----------------------------"<<'\n';
			cout<<'\n';
			string path=ShaAskFilePath();
			if(path.empty())
			{
				break;   //用户放弃
			}

			unsigned long long fsize=0;
			if(!ShaGetFileSizeUtf8(path,fsize))
			{
				cout<<'\n'<<Z("文件未找到。","File not found.")<<'\n';
				cout<<Z("检查文件路径, 确认其非文件夹。",
				        "Check the path, and make sure it is not a folder.")<<'\n';
				cout<<'\n'<<Z("按任意键重新输入, 按 0 放弃。","Press any key to retry, or 0 to give up.")<<'\n';
				if(PressTest("0")=="0")
				{
					break;
				}
				continue;
			}

			cout<<'\n';
			cout<<Z("文件大小: ","Size: ")<<ShaFormatSize(fsize)<<'\n';
			if(fsize>=256ULL*1024ULL*1024ULL)
			{
				cout<<Z("文件较大, 计算要几秒钟, 请勿关闭界面。",
				        "This file is large; computing takes a few seconds and the screen will not update meanwhile.")<<'\n';
			}
			else
			{
				cout<<Z("正在计算...","Computing...")<<'\n';
			}

			bool ok=false;
			string result=ShaFileImpl(path,algo,ok);
			if(!ok)
			{
				cout<<'\n'<<Z("读取失败。","Failed to read the file.")<<'\n';
				cout<<Z("文件可能被其它程序占用, 或当前账户没有读取权限。",
				        "The file may be in use by another program, or this account has no read permission.")<<'\n';
				cout<<'\n'<<Z("按任意键重新输入, 按 0 放弃。","Press any key to retry, or 0 to give up.")<<'\n';
				if(PressTest("0")=="0")
				{
					break;
				}
				continue;
			}

			hash=result;
			got=true;
			break;
		}

		if(!got)
		{
			continue;   //没算成就回子菜单
		}

		//--------------- 显示结果 ---------------
		clearScreen();
		cout<<title<<Z(" 校验工具"," Checksum Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		if(showValue)
		{
			cout<<'\n';
			cout<<title<<": "<<hash<<'\n';

			//一键复制: 64/128 位十六进制没人会手抄
			cout<<'\n';
			cout<<Z("C.复制此值        Enter.继续","C. Copy this value        Enter. Continue")<<'\n';
			string copyKey=PressTest("C Enter");
			if(copyKey=="C"||copyKey=="c")
			{
				if(CopyToClipboard(hash))
				{
					cout<<Z("已复制到剪贴板。","Copied to clipboard.")<<'\n';
				}
				else
				{
					cout<<Z("复制失败, 剪贴板被其它程序占用, 可稍后重试。",
					        "Copy failed; another program is holding the clipboard. Try again later.")<<'\n';
				}
			}
		}

		//--------------- 核对 ---------------
		if(doVerify)
		{
			cout<<'\n';
			cout<<Z("粘贴或输入要对照的哈希值","Paste or type the checksum to compare")<<" ("<<title<<")"<<'\n';
			cout<<'\n';
			cout<<Z("对照值: ","Expected: ");
			string expect=PressTest("Free");
			cout<<'\n';

			if(expect.empty())
			{
				cout<<Z("没有输入内容, 跳过核对。","Nothing entered; comparison skipped.")<<'\n';
			}
			else if(ShaHashMatch(hash,expect))
			{
				cout<<Z("一致。文件是完整的, 没有被改动或损坏。",
				        "Match. The file is intact and has not been altered or corrupted.")<<'\n';
			}
			else
			{
				cout<<Z("不一致。文件可能已经损坏。",
				        "Mismatch. The file may be incomplete or corrupted.")<<'\n';
				if(!showValue)
				{
					//"核对"模式下上面没给出实际值, 这里补上, 方便排查
					cout<<'\n';
					cout<<Z("实际的 ","Actual ")<<title<<": "<<hash<<'\n';
				}
				cout<<'\n';
				cout<<Z("建议重新下载一次再试。","We recommend downloading it again.")<<'\n';
			}
		}

		cout<<'\n';
		cout<<Z("按任意键返回。","Press any key to return.")<<'\n';
		PressTest();
	}
}

void sha_main()
{
	while(true)
	{
		//--------------- 主菜单: 选算法 ---------------
		clearScreen();
		cout<<Z("SHA 校验工具","SHA Checksum Tool")<<'\n';
		cout<<"-----------------------------"<<'\n';
		cout<<'\n';
		cout<<Z("1.SHA-256","1. SHA-256")<<'\n';
		cout<<Z("2.SHA-512","2. SHA-512")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';

		ccb();
		string pick=PressTest("0 1 2");
		if(pick=="0")
		{
			clearScreen();
			return;
		}
		if(pick!="1"&&pick!="2")
		{
			continue;
		}
		ShaRunOne((pick=="1")?1:2);
	}
}
