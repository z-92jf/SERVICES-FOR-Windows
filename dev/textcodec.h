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
模块: textcodec - 文本编码 / 换行符转换
职责: UTF-8 / GBK / UTF-16LE / UTF-16BE 互转, CRLF / LF / CR 换行符转换
说明:
1.所有编码互转都经过 UTF-16 中转。Win32 的多字节接口本来就是拿 UTF-16 当桥,
   自己另写映射表既没必要也容易错。
2.换行符处理放在 UTF-8 表示上做。CR 和 LF 在 UTF-8 里都是单字节,
   而 UTF-16 下 CRLF 占 4 个字节、还分字节序, 直接在那里找子串很容易踩坑。
3.编码成 GBK 时必须带 WC_NO_BEST_FIT_CHARS。不加这个标志, Windows 会把目标代码页
   表示不了的字符"最佳近似"成别的字符(比如某些符号被换成长得像的汉字),
   数据被悄悄改掉而用户完全察觉不到。加了之后用 lpUsedDefaultChar 就能知道丢没丢字符。
注意事项:
1.剪贴板里只有 Unicode 文本, 原始字节在复制那一刻就已经丢了。所以剪贴板模式
   只能做"把一段文字换成另一种编码的字节", 没法修复"用错编码打开产生的乱码"。
   要修乱码必须走文件模式 —— 只有文件还留着原始字节。
2.路径按 UTF-8 传进来(界面层用 PressTest("Free") 拿到的就是 UTF-8),
   内部统一转 UTF-16 再调 W 版 API, 所以中文路径能正常打开。
 */
#pragma once
#include "common.h"

//=================== 编码编号 ===================
//和界面上 1~4 的选项一一对应, 留 0 方便判"取消"
#define TE_UTF8       1
#define TE_GBK        2
#define TE_UTF16LE    3
#define TE_UTF16BE    4

//=================== 换行符模式 ===================
#define TE_NL_KEEP    0   //不改
#define TE_NL_CRLF    1   //Windows
#define TE_NL_LF      2   //Unix / macOS
#define TE_NL_CR      3   //旧版 Mac

//换行符统计
struct NewlineStat
{
	int crlf;   //\r\n
	int lf;     //单独的 \n
	int cr;     //单独的 \r
};

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

//编码的显示名: "UTF-8" / "GBK" / "UTF-16LE" / "UTF-16BE"
const char* TeEncodingName(int enc);

//把一段字节从 from 解码、再按 to 编码
//lossy = 有字符在目标编码里表示不了, 已经被替换成 '?'
//返回 false 时 err 里是原因(源数据不是合法的该编码、或文件太大之类)
bool TeConvertBytes(const string& in,int from,int to,string& out,bool& lossy,string& err);

//统计换行符。内部先按 enc 解码, 所以 UTF-16 的内容也能统计对
bool TeCountNewlines(const string& bytes,int enc,NewlineStat& st,string& err);

//判断一段字节大概是哪种编码, 返回一句人话, 例如 "UTF-8(无 BOM)" / "疑似 GBK / ANSI"
string TeDetectEncoding(const string& bytes);

//前 maxBytes 个字节的十六进制预览, 每行 16 字节
string TeHexPreview(const string& bytes,size_t maxBytes);

//整理用户给的路径: 去掉首尾空白和成对的引号(从资源管理器拖进来通常带引号)
string TeCleanPath(const string& raw);

//给 UTF-16 的结果补上 BOM(写文件时用), 其余编码原样返回
string TeAddBomIfNeeded(const string& bytes,int enc);

//=================== 界面 ===================
void textcodec_main();
