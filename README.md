# SERVICES FOR Windows

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)
[![Version](https://img.shields.io/badge/version-1.1.6-blue.svg)](更新说明.txt)
[![Platform](https://img.shields.io/badge/platform-Windows%207%2B%20x64-lightgrey.svg)](#系统要求)

SERVICES FOR Windows 是一个以Windows平台为基础的快速响应工具集成，由 纯C++ 语言编写，单个 exe 即可运行；软件内含有 SFWL启动器（MC）、Win 工具箱和小游戏[^1]。纯控制台界面+多种交互方式，小白也能轻松上手。

## 目录

- [功能特性](#功能特性)
- [系统要求](#系统要求)
- [下载与运行](#下载与运行)
- [从源码构建](#从源码构建)
- [目录结构](#目录结构)
- [许可证与版权](#许可证与版权)
- [反馈与联系](#反馈与联系)

## 功能特性

### Win 工具箱

- **Windows 多功能管理器 V2.0**：内置50+系统功能快速跳转，以及网络重置、ip配置查询等多种实用功能。
- **进制转换**：十进制 / 任意进制（2~36）互转。
- **Base64 编解码**：支持 URL-safe 变体，非文本结果以十六进制显示。
- **时间工具**：时间校对、时钟（公历/农历/干支）、倒计时、正计时、时间戳转换。
- **MD5 校验**：计算、核对、计算并核对文件 MD5。
- **文本编码 / 换行符转换**：UTF-8 / GBK / UTF-16 互转，CRLF / LF / CR 互换。
- **单位换算**：长度、面积、体积、容积共 68 个单位可供换算。
- **系统信息查询**：系统、处理器、内存、存储、显示、网络等系统信息一键查询、复制。
- **正则表达式测试**：支持忽略大小写、多行模式与捕获组。
- **文本差异比对**：字符级差异，可保存标准 unified diff 文件。

### SFWL启动器（MC）

- 扫描本机已安装的 Minecraft 版本（可添加多个自定义路径）
- 启动游戏，合并 Forge / Fabric 的 `inheritsFrom` 继承；支持版本隔离
- 下载正式版 / 愚人节版（Mojang 官方源，客户端 jar 做 SHA-1 校验）
- Java 自动补齐（Adoptium，优先清华 TUNA 镜像）与手动 zip 安装
- 离线账号（本地保存）
- **Modrinth 模组管理**：浏览、中文搜索、筛选、排序、自动下载必需依赖、启用/禁用/删除已装模组

### 小游戏（11 个）

贪吃蛇、恶魔轮盘、斗地主、飞机大战、扫雷、五子棋、俄罗斯方块、我们得出去、找 TNT、猜数字、石头剪刀布。

### 其他

- 简体中文 / English 双语界面
- 内置屏幕键盘，适合鼠标或触屏操作
- 断点恢复、快速启动、关闭窗口行为设置（正常关闭 / 最小化 / 最小化到托盘）
- **离线使用**：除检查更新、下载 MC/模组/Java 外不联网

## 界面截图

![主菜单](D:\我的\SERVICES FOR Windows\开发者版本\Latest\Screenshot\主菜单.png)

![SFWL](D:\我的\SERVICES FOR Windows\开发者版本\Latest\Screenshot\SFWL.png)

![Win工具箱](D:\我的\SERVICES FOR Windows\开发者版本\Latest\Screenshot\Win工具箱.png)

## 系统要求

<!-- 【写什么】已照程序实际要求列好，按需增删。 -->

| 项目 | 要求 |
|---|---|
| 操作系统 | Windows 7 SP1 及以上（仅 x64[^2]） |
| 说明 | Windows 10 / 11 直接运行；Windows 7 SP1、8.1 需先安装 KB2999226 通用 C 运行库补丁，见 `使用说明.md` 的“低版本系统适配指南” |
| 控制台窗口 | 至少 80 列 × 25 行 |
| 内存 / 磁盘 | 内存 2 GB 及以上，磁盘大小大于 50 MB |

## 下载与运行

- 官方网站：<https://sfw.us.ci/download>
- GitHub Releases：{贴下载页链接，没有就删掉这一行}

下载解压/安装后运行 `main.exe` 即可。`trayhost.exe` 用于“最小化到托盘”功能。

## 快速上手

- 未登录时主菜单：`1.Win工具箱`、`2.SFWL启动器（MC）`、`3.登录`、`4.注册新账号`、`5.设置`、`6.初始化`、`0.退出程序`
- 不注册也能使用 Win 工具箱和 SFWL 启动器；小游戏和账户管理需要先注册并登录本地离线账号
- 完整操作说明见 [`使用说明.md`](使用说明.md)（PDF 版在官网提供）

## 从源码构建

环境：MinGW-w64（g++ 支持 C++17），建议用 MSYS2 安装；zlib 开发库（MinGW 自带）

在 `dev\` 目录中执行（或直接运行 `dev\a-run.bat`，并修改其中的 MinGW 路径）：

```bat
g++ -std=c++17 -Wall -O2 -static -s *.cpp mc\mc.cpp mc\mcdl.cpp mc\mods.cpp mc\auth.cpp -o main.exe ^
  -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
  -lwininet -ladvapi32 -lwinmm -liphlpapi -lws2_32 -lpsapi -lgdi32 -lz -lshell32

windres trayhost\trayhost.rc -o trayhost\trayhost_res.o -I trayhost
g++ -std=c++17 -Wall -O2 -static -s -mwindows trayhost\trayhost.cpp trayhost\trayhost_res.o ^
  -o trayhost\trayhost.exe -finput-charset=UTF-8 -fexec-charset=UTF-8
```

然后把生成的 `main.exe` 和 `trayhost.exe` 复制到仓库根目录。

## 目录结构

```text
dev\                     主程序源码（C++17）与构建脚本
  mc\                    SFWL启动器：MC 扫描/启动/下载、Modrinth 模组、离线账号
  trayhost\              托盘小程序源码与资源
need-exe\game\           小游戏源码（C++）
bits\                    图标等资源文件
out\                     运行时数据与缓存（部分由程序生成）
LICENSE                  GPLv3 英文原文（具有法律效力）
LICENSE-CHINESE          GPLv3 中文参考译文（非官方）
使用说明.md              完整使用说明（帮助文档）
更新说明.txt             版本更新记录
安装后.txt               安装后的简短提示
```

> `system\`、`*.exe`、`*.pdf` 等不进仓库（见 `.gitignore`）。

## 许可证与版权

本项目以 **GNU 通用公共许可证第 3 版（GPLv3）** 开源：

- 英文原文（具有法律效力）：[`LICENSE`](LICENSE)
- 简体中文参考译文（非官方，无法律效力，仅供参考）：[`LICENSE-CHINESE`](LICENSE-CHINESE)

你可以自由使用、修改和分发本软件（包括商业用途）；分发本软件或其修改版时，必须同时提供对应源码、保留版权与许可证声明，并以同一许可证授权。本软件按“现状”提供，不附带任何担保。

Copyright (C) 2026 加法工作室 (Additive Studio)

## 注意事项与免责声明

- **小游戏来源**：部分小游戏来源于网络，因无法找到原作者而未能署名，如有侵权请联系我们立即撤下；收录的游戏均为网上公开代码或加法工作室原创。详见 `使用说明.md`。
- **与第三方无隶属关系**：SFWL启动器与 Mojang、Modrinth、Adoptium 均无关联；Minecraft 游戏文件只从 Mojang 官方源获取，模组来自 Modrinth，Java 来自 Adoptium（优先清华镜像）。
- **非官方 Minecraft 启动器**：本程序不是 Minecraft 官方产品，不能保证 100% 的游戏正常启动；SFWL启动器 在下载时不会随意修改官方游戏文件，运行游戏需自备 Java 环境（Java 可由启动器自动补齐）。
- **数据存放**：账号、设置等数据均保存在本机程序目录下，程序不收集、不上传你的个人信息；部分功能需要联网，具体见 `使用说明.md`。
- **杀毒软件误报**：程序会调用若干系统命令，个别杀毒软件可能误报，源码公开可自行审查。
- **开发说明**：部分代码在 AI 工具辅助下完成。

## 反馈与联系

- 问题反馈 / 功能建议：欢迎[提交 Issue](https://github.com/z-92jf/SERVICES-FOR-Windows/issues)
- 邮箱：<Zhq_jf@outlook.com>
- 官方网站：<https://sfw.us.ci>
- 加入加法工作室：<z_92jf@hotmail.com>

## 参与贡献

欢迎提交 Issue 和 Pull Request。提交 PR 即表示你同意以 GPLv3 许可你的贡献。修改界面文案时请留意中英文两套文案（`Z("中文","English")`）都要改。

## 致谢

- [zlib](https://zlib.net/)：数据压缩（zlib License）
- [Mojang 版本清单](https://launchermeta.mojang.com/)、[Modrinth API](https://docs.modrinth.com/)、[Adoptium](https://adoptium.net/)、[清华 TUNA 镜像](https://mirrors.tuna.tsinghua.edu.cn/)：SFWL 启动器使用的数据与下载来源
- 由 杭州深度求索人工智能基础技术研究有限公司 提供的 AI 模型服务。

## 脚标

[^1]: 部分小游戏来自网络，因无法找到原作者，不能声明原作者。如有侵权，请联系下架！
[^2]: 我们会在以后加入x32版本
