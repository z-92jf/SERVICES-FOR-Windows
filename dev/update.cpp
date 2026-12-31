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
模块: update - 自动检查更新
职责: 向官网请求版本信息, 提示用户更新
说明: 采用 WinINet(A3方案), 只"提示 + 下载", 不自动替换程序
注意事项:
1. 构建时需要在链接参数里加 -lwininet
2. 任何网络失败都必须静默跳过, 绝对不能拖慢或卡住启动
3. 官网数据源: https://sfw.us.ci/version.txt (key=value 纯文本)
   格式示例:
   version=1.1.3
   date=2026-11-01
   url=https://sfw.us.ci/download
   file=https://sfw.us.ci/dl/SERVICES.FOR.Windows.V1.1.3.exe
   notes=修复了五子棋判和问题|优化了启动速度
 */

#include "update.h"
#include <wininet.h>
#include "download.h"   //进度条下载(和 MC 共用)

//=================== 常量 ===================
static const string UPDATE_URL      = "https://sfw.us.ci/version.txt";  //版本信息
static const string DOWNLOAD_PAGE   = "https://sfw.us.ci/download";     //下载页(兜底)
static const int    CHECK_INTERVAL  = 24 * 60 * 60;                     //24小时内不重复检查
static const int    HTTP_TIMEOUT_MS = 3000;                             //检查更新的超时

//=================== 路径 ===================
//下载下来的安装包放在这里
static string getUpdateDir()       { return GetExecutableDirWithDoubleSlash() + "\\out\\update"; }

//更新检查的两个状态值现在存在 settings.ini 里, 不再单独开文件:
//  [update] last_check   上次"检查成功"的 unix 时间戳, 用来做 24 小时缓存
//  [update] skip_version 用户按 E 拒绝过的版本号, 命中就不再提示
//(1.1.3 之前分别是 out\\variable\\lastupdatecheck.sfw 和 skipversion.sfw)

//=================== 小工具 ===================
static string trim(const string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if(a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

//注: 1.1.3 之前这里还有 readNumberFile / writeNumberFile / readTextFile / writeTextFile
//    四个小函数, 专门读写 out\\variable\\ 下的两个 .sfw 文件。
//    改成 settings.ini 之后全部走 GetSetting / SetSetting, 这四段代码已经删掉。

//=================== 网络 (WinINet) ===================
//从URL读取文本, 失败返回false
//=================== 版本信息解析 ===================
//把 key=value 文本解析成键值对
static void parseVersionInfo(const string& text, map<string,string>& kv)
{
    stringstream ss(text);
    string line;
    while(getline(ss, line))
    {
        size_t pos = line.find('=');
        if(pos == string::npos) continue;
        string k = trim(line.substr(0, pos));
        string v = trim(line.substr(pos + 1));
        if(!k.empty())
        {
            kv[k] = v;
        }
    }
}

//判断 remote 是否比 local 新 (逐段比较, 不能用字符串比)
static bool isNewerVersion(const string& remote, const string& local)
{
    int a[3] = {0, 0, 0};
    int b[3] = {0, 0, 0};
    sscanf(remote.c_str(), "%d.%d.%d", &a[0], &a[1], &a[2]);
    sscanf(local.c_str(),  "%d.%d.%d", &b[0], &b[1], &b[2]);
    for(int i = 0; i < 3; i++)
    {
        if(a[i] != b[i]) return a[i] > b[i];
    }
    return false;
}

//=================== 界面 ===================
//显示更新提示, 返回用户按下的键
static string showUpdatePrompt(const string& version, const string& notes)
{
    clearScreen();
    cout<<Z("检测到新版本 ","New version available: ")<<version<<'\n';
    cout<<'\n';
    cout<<Z("更新内容：","What's new:")<<'\n';
    if(notes.empty())
    {
        cout<<Z("(暂无详细说明)","(No details yet)")<<'\n';
    }
    else
    {
        //notes 用 | 分隔多条
        int idx = 1;
        size_t start = 0;
        for(;;)
        {
            size_t p = notes.find('|', start);
            string item = (p == string::npos) ? notes.substr(start) : notes.substr(start, p - start);
            item = trim(item);
            if(!item.empty())
            {
                cout<<idx<<"."<<item<<'\n';
                idx++;
            }
            if(p == string::npos) break;
            start = p + 1;
        }
    }
    cout<<'\n';
    cout<<Z("按 U 更新，按 E 拒绝，按 Y 打开官网","Press U to update, E to skip, Y to open the website")<<'\n';
    return PressTest("U E Y");
}

//从下载链接的文件名里找形如 x.y.z 的版本号(找不到返回空串)
//用途: 官网 version.txt 的 version 和 file 曾经不同步过(提示 1.1.2 却下 1.1.3), 拿它做个提醒
static string versionFromFileName(const string& fileUrl)
{
    string name = fileUrl;
    size_t q = name.find('?');
    if(q != string::npos) name = name.substr(0, q);
    size_t slash = name.find_last_of('/');
    if(slash != string::npos) name = name.substr(slash + 1);
    string found = "";
    size_t i = 0;
    while(i < name.size())
    {
        if(name[i] < '0' || name[i] > '9')
        {
            i++;
            continue;
        }
        size_t j = i;
        int parts = 0;
        while(j < name.size() && parts < 3)
        {
            size_t st = j;
            while(j < name.size() && name[j] >= '0' && name[j] <= '9') j++;
            if(j == st) break;
            parts++;
            if(parts < 3)
            {
                if(j < name.size() && name[j] == '.') j++;
                else { parts = 0; break; }
            }
        }
        if(parts == 3)
        {
            found = name.substr(i, j - i);
            i = j;
        }
        else
        {
            i++;
        }
    }
    return found;
}

//下载安装包
static void doDownload(const map<string,string>& kv)
{
    string fileUrl = "";
    string pageUrl = DOWNLOAD_PAGE;
    if(kv.count("file")) fileUrl = kv.at("file");
    if(kv.count("url") && !kv.at("url").empty()) pageUrl = kv.at("url");

    //没有直链就退回到打开官网
    if(fileUrl.empty())
    {
        clearScreen();
        cout<<Z("暂无直接下载地址，正在为您打开官网...","No direct download link. Opening the website for you...")<<'\n';
        Sleep(1500);
        string cmd = "start \"\" \"" + pageUrl + "\"";
        system(cmd.c_str());
        return;
    }

    //防呆: 文件名里能认出另一个版本号时先问一声, 免得白下一个旧包
    //(官网的 version 和 file 两行曾经出现过不同步)
    string verInName = versionFromFileName(fileUrl);
    if(!verInName.empty() && kv.count("version") && verInName != kv.at("version"))
    {
        clearScreen();
        cout<<Z("注意: 下载链接里的版本(","Note: the download link is for version ")<<verInName
            <<Z(")与官网提示的新版本(","), but the site announces ")<<kv.at("version")<<Z(")不一致。",".")<<'\n';
        cout<<Z("可能是官网的更新信息还没同步, 仍要下载吗? (Y/N): ","The site info may be out of sync. Download anyway? (Y/N): ");
        string yn = PressTest("Y N");
        if(yn != "Y" && yn != "y")
        {
            return;
        }
    }

    //从 URL 里取出文件名
    string name = fileUrl;
    size_t q = name.find('?');
    if(q != string::npos) name = name.substr(0, q);
    size_t slash = name.find_last_of('/');
    if(slash != string::npos) name = name.substr(slash + 1);
    if(name.empty()) name = "update.exe";

    string dir = getUpdateDir();
    CreateDirectoryA(dir.c_str(), NULL);   //已存在会失败, 忽略即可
    string savePath = dir + "\\" + name;

    clearScreen();
    cout<<Z("正在下载新版本...","Downloading the new version...")<<'\n';
    cout<<Z("请稍候，下载期间请不要关闭本窗口。","Please wait and do not close this window while downloading.")<<'\n';

    string dlErr;
    if(DlDownloadFile(fileUrl, savePath, dlErr))
    {
        clearScreen();
        cout<<Z("下载完成！","Download complete!")<<'\n';
        cout<<'\n';
        cout<<Z("安装包已保存到：","Installer saved to: ")<<'\n';
        cout<<savePath<<'\n';
        cout<<'\n';
        cout<<Z("请关闭本程序后运行该安装包完成更新。","Close this program, then run the installer to finish updating.")<<'\n';
        cout<<'\n';
        cout<<Z("按任意键继续...","Press any key to continue...")<<'\n';
        PressTest("ALL");
    }
    else
    {
        clearScreen();
        cout<<Z("下载失败。","Download failed.")<<'\n';
        cout<<Z("您可以前往官网手动下载：","You can download it manually from the website: ")<<'\n';
        cout<<pageUrl<<'\n';
        cout<<'\n';
        cout<<Z("按任意键继续...","Press any key to continue...")<<'\n';
        PressTest("ALL");
    }
}

//=================== 主流程 ===================
static void doCheck(bool ignoreCache, bool ignoreSkip)
{
    //1. 24 小时内不重复检查
    long long now = (long long)time(NULL);
    //上次检查时间从 settings.ini 读; 没检查过时是 0, 一定会走下面的网络请求
    if(!ignoreCache && now - atoll(GetSetting("update","last_check","0").c_str()) < CHECK_INTERVAL)
    {
        return;
    }

    //2. 请求官网 (任何失败都静默返回)
    string text;
    string netErr;
    if(!HttpGetText(UPDATE_URL, text, netErr)) return;

    //3. 只有请求成功才记录时间
    SetSetting("update","last_check",to_string(now));

    //4. 解析
    map<string,string> kv;
    parseVersionInfo(text, kv);
    string remote = "";
    if(kv.count("version")) remote = kv.at("version");
    if(remote.empty()) return;

    //5. 比较版本
    if(!isNewerVersion(remote, APP_VERSION)) return;

    //6. 这个版本被拒绝过就跳过 (手动检查时忽略)
    if(!ignoreSkip && GetSetting("update","skip_version","") == remote) return;

    //7. 提示
    string notes = "";
    if(kv.count("notes")) notes = kv.at("notes");
    string key = showUpdatePrompt(remote, notes);

    if(key == "U")
    {
        doDownload(kv);
    }
    else if(key == "E")
    {
        SetSetting("update","skip_version",remote);   //记下被拒绝的版本
    }
    else if(key == "Y")
    {
        string url = DOWNLOAD_PAGE;
        if(kv.count("url") && !kv.at("url").empty()) url = kv.at("url");
        string cmd = "start \"\" \"" + url + "\"";
        system(cmd.c_str());
    }

    clearScreen();
}

void checkUpdate()
{
    doCheck(false, false);
}

void checkUpdateManually()
{
    doCheck(true, true);
}

//=================== 缓存重置 ===================
//初始化时调用: 把"上次检查时间"和"用户选择跳过的版本"都清掉,
//这样重新初始化后, 一启动就会重新检查更新
void ResetUpdateCache()
{
    //两个值恢复默认: 下次启动会立刻重新问一次官网
    SetSetting("update","last_check","0");
    SetSetting("update","skip_version","");
}
