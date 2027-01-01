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
模块: download - 带进度条的 HTTP 下载
职责: 通用下载（进度显示在控制台 1~3 行）、文本抓取、任务完成通知
说明:
1. 从 mc\mcdl.cpp 抽出来的: update.cpp 的更新包下载和 MC 的下载共用这一份。
2. 进度用全局变量统计（g_bytesDone 等）: 多文件批次先设总量再逐个累加;
   单文件下载由 DlDownloadFile 归零后调 HttpDownload。
3. 进度画在第 1~3 行（定位重写不清屏），调用完可 ProgLine(4,"") 清掉残留。
4. 下载完成且窗口不在前台时, NotifyTaskDone 会弹托盘气泡提醒。
*/
#pragma once
#include "common.h"
#include <wininet.h>

//=================== 进度统计 ===================
extern long long g_bytesDone;
extern long long g_bytesTotal;
extern int g_filesDone;
extern int g_filesTotal;

//定位重写第 row 行（0 起）
void ProgLine(int row,const string& text);
string HumanSize(long long bytes);
void ShowProgress(const string& stage,const string& cur);

//=================== HTTP ===================
//extraHeaders: 附加请求头(每行以 \r\n 结尾), 用来加 Range 等; 不需要就传空串
bool HttpOpen(const string& url,HINTERNET& session,HINTERNET& handle,string& err,
              const string& extraHeaders="");
bool HttpGetText(const string& url,string& out,string& err);
//下载到 path; expectSize>0 时用来算进度（不知道总长传 0）
bool HttpDownload(const string& url,const string& path,long long expectSize,
                  const string& stage,string& err);
//单个文件下载: 清零进度 -> 清屏 -> 下载 -> 收尾, 失败时 err 有原因
bool DlDownloadFile(const string& url,const string& path,string& err);

//桌面气泡通知: 任务完成时调用; 用户正在看本程序时不弹
void NotifyTaskDone(const string& title,const string& text);
