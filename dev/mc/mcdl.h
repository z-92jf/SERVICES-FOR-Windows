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
职责: 拉取版本清单、下载指定版本的游戏文件、补齐 Java 运行时
说明:
1. 只从 Mojang 官方源下载(清单 / 版本 json / 客户端 jar / 库 / 资源),
   不打包、不分发任何 Minecraft 文件。
2. 清单缓存在 <exe目录>\out\mc\find\manifest.json, 24 小时内不重复联网。
3. Java 用 Eclipse Temurin(Adoptium) 的 JRE, 下载到 <exe目录>\out\mc\jre\<主版本号>\,
   每个主版本只下一次。
4. 下载过程中的进度直接画在控制台上(定位重写, 不清屏)。
*/
#pragma once
#include "../common.h"

//版本清单里的一条
struct McRemoteVersion
{
	string id;          //版本号, 例如 1.21.4 / 24w14potato
	string type;        //release / snapshot / old_beta / old_alpha
	string url;         //这个版本自己的 json 地址
	string releaseTime; //"2024-12-03T10:12:34+00:00"
	bool aprilFools;    //是不是愚人节版(4 月 1 日发布的 snapshot)
};

//默认的 MC 根目录(%APPDATA%\.minecraft)
string McDefaultRoot();

//取版本清单。out 清空后按官方顺序(新版本在前)填好
//force=false 时优先用 24 小时内的缓存
bool McFetchManifest(vector<McRemoteVersion>& out,bool force,string& err);

//把一个版本完整下到 root 下: versions / libraries / assets
//已经存在的文件会跳过, 所以重复调用是安全的(增量补全)
bool McDownloadVersion(const string& id,const string& jsonUrl,const string& root,string& err);

//保证有 major 对应的 Java, 返回 javaw.exe 的完整路径; 失败返回空串
string McEnsureJava(int major,string& err);

//给别处(模组下载)用的 HTTP 封装: 省得再写一套 WinINet
bool McHttpGetText(const string& url,string& out,string& err);
//下载单个文件到 path, 进度画在第 1~3 行(调用前请先 clearScreen)
bool McDownloadFile(const string& url,const string& path,string& err);

//手动安装 Java: 从本地 zip 解压到 <exe>\out\mc\jre\<主版本> (目录名是主版本号)
//主版本号从压缩包文件名里的 OpenJDK17U 之类推断; 失败返回空串
string McInstallJavaFromZip(const string& zipPath,int& majorOut,string& err);

//通用 HTTP 请求(POST/自定义请求头): method="GET"/"POST"
//headers 是额外的请求头, 每行一个 "Name: value\r\n"; body 只在 POST 时用
//失败(err 非空)时 out 里可能仍有服务器返回的出错正文(2xx 以外会保留前 300 字节)
bool McHttpRequest(const string& method,const string& url,const string& headers,
                   const string& body,string& out,string& err);

