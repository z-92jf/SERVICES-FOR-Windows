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
模块: nettools - 网络小工具
职责: 具体实现见 nettools.h 的说明
 */
#include <bits/stdc++.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include "nettools.h"
using namespace std;

//=================== 小工具 ===================

static string NtTrim(const string& s)
{
	size_t a=s.find_first_not_of(" \t\r\n");
	if(a==string::npos)
	{
		return "";
	}
	size_t b=s.find_last_not_of(" \t\r\n");
	return s.substr(a,b-a+1);
}

static string NtErrText(int code)
{
	switch(code)
	{
		case WSAECONNREFUSED: return "连接被拒绝(端口没有程序监听)";
		case WSAETIMEDOUT: return "连接超时";
		case WSAENETUNREACH: return "网络不可达";
		case WSAEHOSTUNREACH: return "主机不可达";
		case WSAEADDRNOTAVAIL: return "地址不可用";
		case WSAECONNRESET: return "连接被重置";
		case WSAHOST_NOT_FOUND: return "找不到主机";
		case WSATRY_AGAIN: return "DNS 暂时失败, 可稍后重试";
		case WSANO_DATA: return "该主机名没有可用地址";
		case WSANOTINITIALISED: return "网络组件未初始化";
		default: return "错误码 "+to_string(code);
	}
}

//=================== 底层函数 ===================

bool NetTcpCheck(const string& host,int port,int timeoutMs,string& addrUsed,string& err,unsigned long& costMs)
{
	addrUsed="";
	err="";
	costMs=0;
	if(host.empty())
	{
		err="主机名不能为空";
		return false;
	}
	if(port<1||port>65535)
	{
		err="端口要在 1~65535 之间";
		return false;
	}
	if(timeoutMs<1)
	{
		timeoutMs=5000;
	}
	WSADATA wsa;
	if(WSAStartup(MAKEWORD(2,2),&wsa)!=0)
	{
		err="网络组件初始化失败(Winsock)";
		return false;
	}
	DWORD t0=GetTickCount();
	addrinfo hints;
	memset(&hints,0,sizeof(hints));
	hints.ai_family=AF_UNSPEC;
	hints.ai_socktype=SOCK_STREAM;
	hints.ai_protocol=IPPROTO_TCP;
	addrinfo* res=NULL;
	string portStr=to_string(port);
	int rc=getaddrinfo(host.c_str(),portStr.c_str(),&hints,&res);
	if(rc!=0||res==NULL)
	{
		err="无法解析主机名: "+NtErrText(rc);
		costMs=(unsigned long)(GetTickCount()-t0);
		WSACleanup();
		return false;
	}

	bool connected=false;
	bool timedOut=false;
	int lastErr=0;
	for(addrinfo* ai=res;ai!=NULL;ai=ai->ai_next)
	{
		DWORD used=GetTickCount()-t0;
		if((DWORD)timeoutMs<=used)
		{
			timedOut=true;
			break;
		}
		DWORD remain=(DWORD)timeoutMs-used;
		SOCKET s=socket(ai->ai_family,ai->ai_socktype,ai->ai_protocol);
		if(s==INVALID_SOCKET)
		{
			lastErr=WSAGetLastError();
			continue;
		}
		u_long nb=1;
		ioctlsocket(s,FIONBIO,&nb);
		int cr=connect(s,ai->ai_addr,(int)ai->ai_addrlen);
		if(cr==SOCKET_ERROR)
		{
			int we=WSAGetLastError();
			if(we==WSAEWOULDBLOCK||we==WSAEINPROGRESS)
			{
				fd_set wfds;
				fd_set efds;
				FD_ZERO(&wfds);
				FD_ZERO(&efds);
				FD_SET(s,&wfds);
				FD_SET(s,&efds);
				timeval tv;
				tv.tv_sec=(long)(remain/1000);
				tv.tv_usec=(long)((remain%1000)*1000);
				int sr=select(0,NULL,&wfds,&efds,&tv);
				if(sr>0&&(FD_ISSET(s,&wfds)||FD_ISSET(s,&efds)))
				{
					int soerr=0;
					int slen=(int)sizeof(soerr);
					getsockopt(s,SOL_SOCKET,SO_ERROR,(char*)&soerr,&slen);
					if(soerr==0&&FD_ISSET(s,&wfds))
					{
						cr=0;
					}
					else
					{
						lastErr=soerr!=0?soerr:WSAECONNREFUSED;
						cr=SOCKET_ERROR;
					}
				}
				else if(sr==0)
				{
					timedOut=true;
					closesocket(s);
					break;   //总时间到了, 不再试后面的地址
				}
				else
				{
					lastErr=WSAGetLastError();
					cr=SOCKET_ERROR;
				}
			}
			else
			{
				lastErr=we;
			}
		}
		if(cr==0)
		{
			char numbuf[NI_MAXHOST];
			numbuf[0]='\0';
			if(getnameinfo(ai->ai_addr,(socklen_t)ai->ai_addrlen,numbuf,sizeof(numbuf),NULL,0,NI_NUMERICHOST)==0)
			{
				addrUsed=numbuf;
			}
			if(ai->ai_family==AF_INET6&&!addrUsed.empty()&&addrUsed[0]!='[')
			{
				addrUsed="["+addrUsed+"]";
			}
			connected=true;
			closesocket(s);
			break;
		}
		closesocket(s);
	}
	freeaddrinfo(res);
	costMs=(unsigned long)(GetTickCount()-t0);
	WSACleanup();
	if(connected)
	{
		return true;
	}
	if(timedOut)
	{
		err="连接超时(超过 "+to_string(timeoutMs)+" ms)";
	}
	else if(lastErr!=0)
	{
		err=NtErrText(lastErr);
	}
	else
	{
		err="连接失败";
	}
	return false;
}

bool NetDnsLookup(const string& host,vector<string>& v4,vector<string>& v6,string& err)
{
	v4.clear();
	v6.clear();
	err="";
	if(host.empty())
	{
		err="主机名不能为空";
		return false;
	}
	WSADATA wsa;
	if(WSAStartup(MAKEWORD(2,2),&wsa)!=0)
	{
		err="网络组件初始化失败(Winsock)";
		return false;
	}
	addrinfo hints;
	memset(&hints,0,sizeof(hints));
	hints.ai_family=AF_UNSPEC;
	hints.ai_socktype=SOCK_STREAM;
	addrinfo* res=NULL;
	int rc=getaddrinfo(host.c_str(),NULL,&hints,&res);
	if(rc!=0||res==NULL)
	{
		err=NtErrText(rc);
		WSACleanup();
		return false;
	}
	for(addrinfo* ai=res;ai!=NULL;ai=ai->ai_next)
	{
		char numbuf[NI_MAXHOST];
		numbuf[0]='\0';
		if(getnameinfo(ai->ai_addr,(socklen_t)ai->ai_addrlen,numbuf,sizeof(numbuf),NULL,0,NI_NUMERICHOST)!=0)
		{
			continue;
		}
		string ip=numbuf;
		if(ai->ai_family==AF_INET)
		{
			if(find(v4.begin(),v4.end(),ip)==v4.end())
			{
				v4.push_back(ip);
			}
		}
		else if(ai->ai_family==AF_INET6)
		{
			if(find(v6.begin(),v6.end(),ip)==v6.end())
			{
				v6.push_back(ip);
			}
		}
	}
	freeaddrinfo(res);
	WSACleanup();
	if(v4.empty()&&v6.empty())
	{
		err="没有解析到任何地址";
		return false;
	}
	return true;
}

//=================== 界面: 输入解析 ===================

//拆分 "主机 端口" 或 "主机:端口"; 不支持带冒号的 IPv6 字面量(要用空格写法)
static bool NtParseHostPort(const string& input,string& host,int& port)
{
	string s=NtTrim(input);
	if(s.empty())
	{
		return false;
	}
	vector<string> parts;
	size_t i=0;
	while(i<s.size())
	{
		while(i<s.size()&&(s[i]==' '||s[i]=='\t'))
		{
			i++;
		}
		if(i>=s.size())
		{
			break;
		}
		size_t j=i;
		while(j<s.size()&&s[j]!=' '&&s[j]!='\t')
		{
			j++;
		}
		parts.push_back(s.substr(i,j-i));
		i=j;
	}
	string p;
	if(parts.size()>=2)
	{
		host=parts[0];
		p=parts[1];
	}
	else
	{
		size_t c=s.rfind(':');
		if(c==string::npos)
		{
			return false;
		}
		host=s.substr(0,c);
		p=s.substr(c+1);
	}
	if(host.empty()||p.empty()||p.size()>5)
	{
		return false;
	}
	for(size_t k=0;k<p.size();k++)
	{
		if(p[k]<'0'||p[k]>'9')
		{
			return false;
		}
	}
	port=atoi(p.c_str());
	return port>=1&&port<=65535;
}

//=================== 界面: 两个页面 ===================

static void NtPageTcp()
{
	while(true)
	{
		clearScreen();
		cout<<Z("TCP 端口连通测试","TCP port check")<<'\n';
		cout<<"----------------------------------------"<<'\n';
		cout<<Z("只测试能否建立连接, 不发送任何数据; 超时 5 秒。","Only checks whether a connection can be made; 5s timeout.")<<'\n';
		cout<<Z("输入 主机 端口(例如 example.com 443; 直接回车返回)","Enter host and port (e.g. example.com 443; Enter to go back)")<<'\n';
		cout<<Z("输入: ","Input: ");
		string s=NtTrim(PressTest("Free"));
		if(s.empty())
		{
			return;
		}
		string host;
		int port=0;
		if(!NtParseHostPort(s,host,port))
		{
			cout<<'\n'<<Z("格式不对, 应为: 主机 端口 (例如 example.com 443)","Bad format; expected: host port (e.g. example.com 443)")<<'\n';
			cout<<Z("按任意键继续","Press any key to continue")<<'\n';
			PressTest();
			continue;
		}
		cout<<'\n'<<Z("正在连接 ","Connecting to ")<<host<<":"<<port<<" ..."<<'\n';
		string addr,err;
		unsigned long cost=0;
		bool ok=NetTcpCheck(host,port,5000,addr,err,cost);
		if(ok)
		{
			cout<<Z("结果: 连接成功","Result: connected")<<"  ("<<addr<<Z(", 用时 "," , ")<<cost<<Z(" ms)"," ms)")<<'\n';
		}
		else
		{
			cout<<Z("结果: 连接失败","Result: failed")<<" - "<<err<<Z(" (用时 "," (")<<cost<<Z(" ms)"," ms)")<<'\n';
		}
		cout<<'\n'<<Z("按任意键继续","Press any key to continue")<<'\n';
		PressTest();
	}
}

static void NtPageDns()
{
	while(true)
	{
		clearScreen();
		cout<<Z("DNS 解析","DNS lookup")<<'\n';
		cout<<"----------------------------------------"<<'\n';
		cout<<Z("查询域名对应的 IP 地址(域名或 IP 都行, 直接回车返回)","Look up IP addresses of a host (domain or IP; Enter to go back)")<<'\n';
		cout<<Z("输入: ","Input: ");
		string host=NtTrim(PressTest("Free"));
		if(host.empty())
		{
			return;
		}
		bool hasSpace=false;
		for(size_t i=0;i<host.size();i++)
		{
			if(host[i]==' '||host[i]=='\t')
			{
				hasSpace=true;
				break;
			}
		}
		if(hasSpace)
		{
			cout<<'\n'<<Z("主机名里不能有空格。","A host name cannot contain spaces.")<<'\n';
			cout<<Z("按任意键继续","Press any key to continue")<<'\n';
			PressTest();
			continue;
		}
		cout<<'\n'<<Z("正在解析 ","Resolving ")<<host<<" ..."<<'\n';
		vector<string> v4;
		vector<string> v6;
		string err;
		if(!NetDnsLookup(host,v4,v6,err))
		{
			cout<<Z("解析失败: ","Lookup failed: ")<<err<<'\n';
		}
		else
		{
			cout<<Z("解析结果: ","Result: ")<<host<<'\n';
			for(size_t i=0;i<v4.size();i++)
			{
				cout<<"  IPv4: "<<v4[i]<<'\n';
			}
			for(size_t i=0;i<v6.size();i++)
			{
				cout<<"  IPv6: "<<v6[i]<<'\n';
			}
			cout<<Z("共 ","Total ")<<(v4.size()+v6.size())<<Z(" 个地址"," address(es)")<<'\n';
		}
		cout<<'\n'<<Z("按任意键继续","Press any key to continue")<<'\n';
		PressTest();
	}
}

//=================== 界面: 入口 ===================

void nettools_main()
{
	while(true)
	{
		clearScreen();
		cout<<Z("网络小工具","Network tools")<<'\n';
		cout<<"----------------------------------------"<<'\n';
		cout<<Z("1.TCP 端口连通测试","1. TCP port check")<<'\n';
		cout<<Z("2.DNS 解析","2. DNS lookup")<<'\n';
		cout<<Z("0.返回","0. Back")<<'\n';
		string c=PressTest("0 1 2");
		if(c=="0"||c=="Esc")
		{
			return;
		}
		if(c=="1")
		{
			NtPageTcp();
		}
		else if(c=="2")
		{
			NtPageDns();
		}
	}
}
