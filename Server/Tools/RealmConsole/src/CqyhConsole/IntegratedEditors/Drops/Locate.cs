#nullable disable
using System;using System.Collections.Generic;using System.Diagnostics;using System.IO;using System.Linq;using System.Reflection;using System.Runtime.InteropServices;using System.Text.RegularExpressions;using Microsoft.Win32;

namespace MonsterDrops
{
    // 自动查找客户端根目录（标志：目录下有 MMOGame\Config\00000.pak）。
    // 顺序：工具自身位置 → 上次记录 → 桌面/开始菜单快捷方式 → 正在运行的客户端 → 注册表 → 磁盘扫描。
    // 只做只读探测，不改动任何文件；找到多个候选时交给调用方让用户选择。
    public static class ClientLocator
    {
        public static string Override;   // 自动化测试用：直接指定客户端目录
        public class Hit{public string Dir,How;}
        static readonly string[] Skip={"$RECYCLE.BIN","System Volume Information","Windows","ProgramData","PerfLogs","Recovery","Boot","Config.Msi","MSOCache"};
        static readonly Regex GameName=new Regex("传奇|传永|盛大|shanda|cqyh|mir\\d|热血|沙巴克|血战|龙",RegexOptions.IgnoreCase|RegexOptions.Compiled);
        public static bool Valid(string dir)
        {
            if(String.IsNullOrEmpty(dir)||dir.Trim().Length<3)return false;
            try{return File.Exists(Path.Combine(dir,"MMOGame","Config","00000.pak"));}catch{return false;}
        }
        public static string SavedPath(string toolDir){return Path.Combine(toolDir,"client_root.txt");}
        public static string Locate(string toolDir,List<Hit> hits,out string how)
        {
            how="";hits.Clear();
            if(Override!=null){how="测试指定";if(Valid(Override))return Override;return null;}
            if(Valid(toolDir)){how="工具所在目录";return toolDir;}
            string saved=null;try{saved=File.Exists(SavedPath(toolDir))?Files.Decode(File.ReadAllBytes(SavedPath(toolDir))).Trim():null;}catch{}
            if(Valid(saved)){how="上次使用的位置";return saved;}
            foreach(var h in ShortcutHits())Add(hits,h);
            foreach(var h in ProcessHits())Add(hits,h);
            foreach(var h in RegistryHits())Add(hits,h);
            if(hits.Count==1){how=hits[0].How;return hits[0].Dir;}
            foreach(var h in Scan(toolDir))Add(hits,h);
            if(hits.Count==1){how=hits[0].How;return hits[0].Dir;}
            return null;
        }
        // 候选按目录去重，优先保留先找到的来源
        static void Add(List<Hit> hits,Hit h)
        {
            if(!Valid(h.Dir))return;
            if(hits.Any(x=>String.Equals(x.Dir,h.Dir,StringComparison.OrdinalIgnoreCase)))return;
            h.Dir=h.Dir.TrimEnd('\\');hits.Add(h);
        }
        // dir 本身不是客户端时，再看它的一级子目录（注册表常记到上一级）
        static void Probe(List<Hit> hits,string dir,string how)
        {
            if(String.IsNullOrWhiteSpace(dir))return;
            dir=dir.Trim().Trim('"');Add(hits,new Hit{Dir=dir,How=how});
            if(!Directory.Exists(dir))return;
            string[] subs;try{subs=Directory.GetDirectories(dir);}catch{return;}
            foreach(var sub in subs.Take(300))Add(hits,new Hit{Dir=sub,How=how+"（下一级目录）"});
        }
        static string ShortcutTarget(object shell,string file)
        {
            try
            {
                var sc=shell.GetType().InvokeMember("CreateShortcut",BindingFlags.InvokeMethod,null,shell,new object[]{file});
                return sc.GetType().InvokeMember("TargetPath",BindingFlags.GetProperty,null,sc,null) as string;
            }
            catch{return null;}
        }
        static List<Hit> ShortcutHits()
        {
            var hits=new List<Hit>();var folders=new List<string>();
            try
            {
                folders.Add(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory));folders.Add(Environment.GetFolderPath(Environment.SpecialFolder.CommonDesktopDirectory));
                folders.Add(Environment.GetFolderPath(Environment.SpecialFolder.Programs));folders.Add(Environment.GetFolderPath(Environment.SpecialFolder.CommonPrograms));
                folders.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),@"Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar"));
            }
            catch{}
            var files=new List<string>();
            foreach(var folder in folders.Distinct(StringComparer.OrdinalIgnoreCase))
            {
                if(!Directory.Exists(folder))continue;
                try{files.AddRange(Directory.GetFiles(folder,"*.lnk"));foreach(var sub in Directory.GetDirectories(folder).Take(80))files.AddRange(Directory.GetFiles(sub,"*.lnk"));}catch{}
            }
            if(files.Count==0)return hits;
            object shell=null;
            try
            {
                var type=Type.GetTypeFromProgID("WScript.Shell");if(type!=null)
                {
                    shell=Activator.CreateInstance(type);
                    foreach(var file in files)
                    {
                        string target=ShortcutTarget(shell,file);if(String.IsNullOrEmpty(target))continue;
                        Add(hits,new Hit{Dir=Path.GetDirectoryName(target),How="快捷方式「"+Path.GetFileNameWithoutExtension(file)+"」"});
                    }
                }
            }
            catch(Exception ex){Files.LogError(ex);}
            finally
            {
                if(shell!=null&&Marshal.IsComObject(shell))try{Marshal.FinalReleaseComObject(shell);}catch{}
            }
            return hits;
        }
        static List<Hit> ProcessHits()
        {
            var hits=new List<Hit>();var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            try
            {
                foreach(var p in Process.GetProcesses())
                {
                    using(p)
                    {
                        string exe=Model.ProcessPath(p);if(String.IsNullOrEmpty(exe))continue;string dir=Path.GetDirectoryName(exe);
                        if(dir!=null&&seen.Add(dir)&&Valid(dir))hits.Add(new Hit{Dir=dir,How="正在运行的客户端 "+Path.GetFileName(exe)});
                    }
                }
            }
            catch(Exception ex){Files.LogError(ex);}
            return hits;
        }
        static List<Hit> RegistryHits()
        {
            var hits=new List<Hit>();
            try
            {
                foreach(var path in new[]{@"SOFTWARE\WOW6432Node\shandagames", @"SOFTWARE\shandagames"})
                foreach(var hive in new[]{Registry.LocalMachine,Registry.CurrentUser})
                {
                    using(var root=hive.OpenSubKey(path))
                    {
                        if(root==null)continue;
                        foreach(var name in root.GetSubKeyNames())
                        {
                            using(var key=root.OpenSubKey(name))
                            {
                                if(key==null)continue;
                                foreach(var value in new[]{"Path","InstallPath","InstallDir","InstallLocation","GamePath"})Probe(hits,Convert.ToString(key.GetValue(value)),"注册表 shandagames\\"+name);
                            }
                        }
                    }
                }
            }
            catch(Exception ex){Files.LogError(ex);}
            try
            {
                // 卸载项很多：只探测名字像这个游戏的条目，避免逐个访问硬盘
                foreach(var path in new[]{@"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall", @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall"})
                foreach(var hive in new[]{Registry.LocalMachine,Registry.CurrentUser})
                {
                    using(var root=hive.OpenSubKey(path))
                    {
                        if(root==null)continue;
                        foreach(var name in root.GetSubKeyNames())
                        {
                            using(var key=root.OpenSubKey(name))
                            {
                                if(key==null)continue;
                                string title=Convert.ToString(key.GetValue("DisplayName")),publisher=Convert.ToString(key.GetValue("Publisher")),location=Convert.ToString(key.GetValue("InstallLocation"));
                                if(!GameName.IsMatch(title+" "+publisher+" "+location))continue;
                                string icon=Convert.ToString(key.GetValue("DisplayIcon"));if(icon.Length>0)icon=icon.Split(',')[0].Trim().Trim('"');
                                Probe(hits,location,"注册表卸载项 "+title);Probe(hits,icon=="."||icon.Length==0?null:Path.GetDirectoryName(icon),"注册表卸载项 "+title);
                            }
                        }
                    }
                }
            }
            catch(Exception ex){Files.LogError(ex);}
            return hits;
        }
        // 磁盘扫描：各固定磁盘逐层广度优先，最多看到第 4 层目录；某一层找到后不再深入。工具所在磁盘优先。
        public static List<Hit> Scan(string preferRoot)
        {
            var hits=new List<Hit>();var sw=Stopwatch.StartNew();string prefer=null;
            try{prefer=Path.GetPathRoot(Path.GetFullPath(preferRoot??""));}catch{}
            var drives=new List<string>();
            try{drives=DriveInfo.GetDrives().Where(d=>{try{return d.DriveType==DriveType.Fixed&&d.IsReady;}catch{return false;}}).Select(d=>d.RootDirectory.FullName).ToList();}catch{}
            drives=drives.OrderBy(d=>String.Equals(d,prefer,StringComparison.OrdinalIgnoreCase)?0:1).ToList();
            var queue=new Queue<string>();foreach(var d in drives)queue.Enqueue(d);
            for(int depth=0;depth<4&&queue.Count>0;depth++)
            {
                int count=queue.Count;
                for(int i=0;i<count;i++)
                {
                    string dir=queue.Dequeue();if(sw.ElapsedMilliseconds>15000)return hits;
                    string[] subs;try{subs=Directory.GetDirectories(dir);}catch{continue;}
                    foreach(var sub in subs)
                    {
                        string name=Path.GetFileName(sub);if(Skip.Any(s=>String.Equals(s,name,StringComparison.OrdinalIgnoreCase)))continue;
                        try{if((File.GetAttributes(sub)&FileAttributes.ReparsePoint)!=0)continue;}catch{continue;}   // 跳过目录联接，避免绕圈
                        if(Valid(sub))hits.Add(new Hit{Dir=sub,How="磁盘扫描"});else if(depth<3)queue.Enqueue(sub);
                    }
                }
                if(hits.Count>0)break;
            }
            return hits;
        }
    }
}
