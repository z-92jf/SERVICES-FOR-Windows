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
模块: savebackup - 存档备份 / 恢复 (SFWL)
职责: 把一个版本的 saves 目录打包成 zip 备份, 以及从备份 zip 还原
说明:
1. 备份是"不压缩(STORED)"的 zip, 文件名用 UTF-8; 放在 <exe>\out\mc\backups\.
2. 恢复只处理压缩包里以 saves/ 开头的条目(STORE 和 DEFLATE 都支持), 其他条目忽略,
   并拒绝带 ".." / 盘符的路径. 恢复是覆盖同名文件, 不会删除现有存档.
*/
#pragma once
#include "mc.h"

//=================== 底层函数(不弹界面, 别处也能直接调) ===================

//把 srcDir 递归打包成 zip(不压缩)
//fileCount: 写进 zip 的文件数; totalBytes: 这些文件的总大小(未压缩)
//成功返回 true; 失败时 err 说明原因, 且不会留下半个 zip
bool BackupZipDir(const string& srcDir,const string& zipPath,int& fileCount,long long& totalBytes,string& err);

//把备份 zip 里 saves/ 下的文件还原到 savesDir(覆盖同名文件)
//返回还原的文件数; 0 表示没有可还原的文件(看 err); -1 表示打不开备份
int RestoreBackupZip(const string& zipPath,const string& savesDir,string& err);

//=================== 界面入口 ===================
//版本详情页"9.存档备份 / 恢复"
void savebackup_main(const McVersion& v);
