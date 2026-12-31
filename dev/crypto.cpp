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
模块: crypto - 密码加密
职责: SHA-256 哈希 + 随机盐, 具体实现见 crypto.h 的说明
 */
#include <bits/stdc++.h>
#include <windows.h>
#include <wincrypt.h>
#include "crypto.h"
using namespace std;

//=================== 内部工具 ===================

//32字节的 SHA-256 结果转成 64 位小写十六进制
static string Sha256Hex(const string& in)
{
	HCRYPTPROV hProv=0;
	HCRYPTHASH hHash=0;
	if(!CryptAcquireContext(&hProv,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))
	{
		return "";
	}
	if(!CryptCreateHash(hProv,CALG_SHA_256,0,0,&hHash))
	{
		CryptReleaseContext(hProv,0);
		return "";
	}
	CryptHashData(hHash,(BYTE*)in.data(),(DWORD)in.size(),0);
	BYTE buf[32];
	DWORD len=32;
	BOOL ok=CryptGetHashParam(hHash,HP_HASHVAL,buf,&len,0);
	CryptDestroyHash(hHash);
	CryptReleaseContext(hProv,0);
	if(!ok)
	{
		return "";
	}
	static const char* hexd="0123456789abcdef";
	string out;
	out.reserve(64);
	for(int i=0;i<32;i++)
	{
		out+=hexd[buf[i]>>4];
		out+=hexd[buf[i]&15];
	}
	return out;
}

//16字节随机盐, 返回 32 位小写十六进制
//优先用系统的密码学随机数; 万一取不到就退回到时间+计数混合(仍然每次不同)
static string RandomSalt()
{
	BYTE raw[16];
	memset(raw,0,sizeof(raw));
	bool ok=false;
	HCRYPTPROV hProv=0;
	if(CryptAcquireContext(&hProv,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))
	{
		ok = (CryptGenRandom(hProv,16,raw)!=0);
		CryptReleaseContext(hProv,0);
	}
	if(!ok)
	{
		static unsigned long long counter=0;
		unsigned long long seed=(unsigned long long)GetTickCount64();
		seed^=(++counter)*0x9E3779B97F4A7C15ULL;
		seed^=(unsigned long long)(size_t)&counter;
		for(int i=0;i<16;i++)
		{
			seed=seed*6364136223846793005ULL+1442695040888963407ULL;
			raw[i]=(BYTE)(seed>>33);
		}
	}
	static const char* hexd="0123456789abcdef";
	string out;
	out.reserve(32);
	for(int i=0;i<16;i++)
	{
		out+=hexd[raw[i]>>4];
		out+=hexd[raw[i]&15];
	}
	return out;
}

//=================== 对外接口 ===================

string MakePasswordHash(const string& password)
{
	string salt=RandomSalt();
	//盐取不到的情况(CryptoAPI 整个不可用)基本不会发生, 但仍要给出可用的结果
	if(salt.empty())
	{
		salt="00000000000000000000000000000000";
	}
	return salt+"$"+Sha256Hex(salt+password);
}

bool VerifyPassword(const string& password, const string& stored)
{
	size_t p=stored.find('$');
	if(p==string::npos)
	{
		//不是加密格式(比如旧的明文), 一律判为失败
		return false;
	}
	string salt=stored.substr(0,p);
	string want=stored.substr(p+1);
	string got=Sha256Hex(salt+password);
	if(got.empty()||got.size()!=want.size())
	{
		return false;
	}
	//逐字节比较完整走完, 不在第一个不同处就返回
	unsigned char diff=0;
	for(size_t i=0;i<got.size();i++)
	{
		diff|=(unsigned char)(got[i]^want[i]);
	}
	return diff==0;
}

bool IsPasswordHash(const string& stored)
{
	size_t p=stored.find('$');
	if(p==string::npos)
	{
		return false;
	}
	if(p!=32)
	{
		return false;
	}
	//盐 + 1个$ + 64位哈希 = 97
	return stored.size()==97;
}
