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
模块: unitconv - 单位换算
职责: 长度 / 面积 / 体积 / 容积 四类单位的互相换算
说明:
1.每个单位只记一个系数:"1 个该单位 = factor 个基准单位"。
   换算是 值 x 源系数 / 目标系数, 所以加新单位只需要多写一行, 不用写 N x N 条换算关系。
   基准分别是 米 / 平方米 / 立方米 / 升。
2.体积和容积分开列: 量纲虽然一样(都是长度的三次方), 但习惯用法不同 ——
   体积用立方单位描述物体占多大, 容积用升和加仑描述能装多少。
3.系数尽量用精确定义值, 不用四舍五入的近似:
   1 英寸 = 0.0254 米、1 美制加仑 = 3.785411784 升、1 市尺 = 1/3 米, 这些都是定义值。
注意事项:
1.换算全程用 double。有 15~16 位有效数字, 对日常生活和工程估算足够;
   但涉及极大(光年)乘极小(纳米)的组合时会掉精度, 这是浮点数本身的上限, 不是算错了。
2.数值输入用 PressTest("Free"), 内置键盘也能一位一位点(第五行有个小数点)。
 */
#pragma once
#include "common.h"

//单位换算入口
void unitconv_main();
