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
模块: start - 启动画面 + 启动前完整性检查
职责: 程序一启动时先画一个启动画面, 同时把"运行必须的东西"检查一遍
说明: 由 main() 在读完配置、首次配置之前调用; 第一次使用(还没走过首次导向)时跳过
      以后要往启动阶段加点什么(动画/自检/公告), 直接加在这个模块里就行, 不用动 main
 */
#pragma once
#include "common.h"

//启动画面 + 完整性检查入口
//流程: 画画面 -> 检查配置与外部程序(至少停留 3 秒) -> 清屏 ->
//      有问题就问用户要不要修复, 没问题就静默返回
void start();

//=================== 启动落点(system\start) ===================
//用途: 让"重启程序"也能直接回到用户刚才要去的地方。
//  典型场景: 系统信息里需要管理员权限的分类, 用户选择提权重启;
//           重启前把 "system-info" 写进 <exe目录>\system\start,
//           新进程在启动画面之后读到它, 就直接进入系统信息, 不用重新走登录。
//约定: 文件不存在 / 内容为空 / 认不出 → 正常启动(进首页)。
string ReadStartTarget();                   //读一次并立刻删除该文件; 没内容返回空串
bool RunStartTarget(const string& target);  //执行目标模块; 返回 true = 处理过了
bool WriteStartTarget(const string& name);    //写一个落点(断点恢复用); 失败返回 false
