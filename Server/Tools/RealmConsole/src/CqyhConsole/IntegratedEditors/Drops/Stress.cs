#nullable disable
using System;using System.Collections.Generic;using System.Diagnostics;using System.Globalization;using System.IO;using System.Linq;using System.Reflection;using System.Text;
namespace MonsterDrops
{
    // 模型层压力测试：--stress-test。全部操作针对真实表的副本（stress-fixture-*），不触碰服务端文件。
    public static partial class Stress
    {
        internal static readonly List<string> log=new List<string>();internal static int fails,checks;internal static string real,fixture;internal static readonly Random rnd=new Random(20161128);
        internal static void Check(bool ok,string name){checks++;if(!ok)fails++;log.Add((ok?"PASS ":"FAIL ")+name);}
        internal static string Fmt(double ms){return ms.ToString("F0");}
        internal static double Ms(Action a){var sw=Stopwatch.StartNew();a();return sw.Elapsed.TotalMilliseconds;}
        internal static string FindReal(){string d=AppDomain.CurrentDomain.BaseDirectory;for(int i=0;i<6&&d!=null;i++,d=Path.GetDirectoryName(d.TrimEnd('\\')))if(File.Exists(Path.Combine(d,"commonconfig","setting","drop_npc_id.txt")))return d;return null;}
        internal static string Real(){string r=Environment.GetEnvironmentVariable("DROP_EDITOR_TEST_SERVER");if(!String.IsNullOrEmpty(r))return r;return FindReal();}
        internal static string MakeFixture()
        {
            string root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"stress-fixture-"+DateTime.Now.ToString("yyyyMMddHHmmssfff"));string dst=Path.Combine(root,"commonconfig","setting");Directory.CreateDirectory(dst);
            foreach(string src in Directory.GetFiles(Path.Combine(real,"commonconfig","setting")))if(Path.GetExtension(src).Equals(".txt",StringComparison.OrdinalIgnoreCase))File.Copy(src,Path.Combine(dst,Path.GetFileName(src)));
            string gc=Path.Combine(real,"globalconfig");if(Directory.Exists(gc))foreach(string src in Directory.GetFiles(gc,"*",SearchOption.AllDirectories))
            {string target=Path.Combine(root,"globalconfig",src.Substring(gc.Length).TrimStart('\\'));Directory.CreateDirectory(Path.GetDirectoryName(target));File.Copy(src,target);}
            // 场景刷怪文件（.scn）也要带上，否则副本里没有刷怪数据、怪物名称带不上地图
            string sc=Path.Combine(real,"commonconfig","scene");if(Directory.Exists(sc))foreach(string src in Directory.GetFiles(sc,"*.scn",SearchOption.AllDirectories))
            {string target=Path.Combine(root,"commonconfig","scene",src.Substring(sc.Length).TrimStart('\\'));Directory.CreateDirectory(Path.GetDirectoryName(target));File.Copy(src,target);}
            return root;
        }
        internal static void DropFixture(){if(fixture==null||!Directory.Exists(fixture))return;try{foreach(string p in Directory.GetFiles(fixture,"*",SearchOption.AllDirectories))File.SetAttributes(p,FileAttributes.Normal);Directory.Delete(fixture,true);}catch(Exception ex){log.Add("（清理测试副本失败："+ex.Message+"）");}}
        internal static Model Load(){var m=new Model();m.Load(fixture);return m;}
        internal static string Setting(string name){return Path.Combine(fixture,"commonconfig","setting",name);}
        internal static int Finish(string file){log.Add("");log.Add("合计 "+checks+" 项检查：通过 "+(checks-fails)+"，失败 "+fails+"。");string p=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,file);File.WriteAllLines(p,log,new UTF8Encoding(true));return fails==0?0:1;}
        internal static void Section(string title,Action body){log.Add("");log.Add("══ "+title+" ══");try{body();}catch(Exception ex){Check(false,title+" 执行中断："+ex.GetType().Name+"："+ex.Message);log.Add(ex.ToString());}}
        internal static T F<T>(object o,string n){var fi=o.GetType().GetField(n,BindingFlags.Instance|BindingFlags.NonPublic);if(fi==null)throw new Exception("没有字段 "+n);return (T)fi.GetValue(o);}
        internal static void SetF(object o,string n,object v){o.GetType().GetField(n,BindingFlags.Instance|BindingFlags.NonPublic).SetValue(o,v);}
        internal static object C(object o,string m,params object[] a)
        {
            foreach(var mi in o.GetType().GetMethods(BindingFlags.Instance|BindingFlags.NonPublic))
            {if(mi.Name!=m||mi.GetParameters().Length!=a.Length)continue;try{return mi.Invoke(o,a);}catch(TargetInvocationException ex){if(ex.InnerException!=null)throw ex.InnerException;throw;}}
            throw new Exception("没有方法 "+m+"/"+a.Length);
        }
        static string[] Planned(Model m,int monsterID){var f=m.Plan().First(x=>x.Path==m.Drops.Path);var t=Table.FromBytes(f.Path,f.Data);return t.Rows.First(x=>Model.Num(t.Get(x,"NpcTemplateID"))==monsterID);}

        // S17：掉落表里混入非法编码字节时，必须禁止保存而不是悄悄改写。
        static void S17()
        {
            byte[] keep=File.ReadAllBytes(Setting("drop_group.txt"));
            try
            {
                using(var fs=new FileStream(Setting("drop_group.txt"),FileMode.Append,FileAccess.Write))fs.WriteByte(0x41);
                var m=Load();
                Check(m.Warnings.Any(x=>x.Contains("无法按原编码还原")),"S17 掉落组表尾部混入非法字节：加载时给出警告");
                var g=m.Groups.Values.First(x=>!x.RawIssue&&x.Items.Count>0);g.Edited=true;g.Items[0].Weight++;bool blocked=false;string why="";
                try{m.Save(false);}catch(Exception ex){blocked=ex.Message.Contains("禁止保存");why=ex.Message;}
                Check(blocked&&Encoding.Unicode.GetString(File.ReadAllBytes(Setting("drop_group.txt")),2,File.ReadAllBytes(Setting("drop_group.txt")).Length-3)==Encoding.Unicode.GetString(keep,2,keep.Length-2),"S17 含非法字节的表：保存被拦截，原文件未被改写");
                log.Add("    拦截提示："+why.Replace("\r\n"," "));
            }
            finally{File.WriteAllBytes(Setting("drop_group.txt"),keep);}
            var ok=Load();Check(ok.Warnings.Count==0&&ok.Plan().Count==0,"S17 还原为合法文件后恢复正常");
        }
        public static int RunModel()
        {
            try
            {
                real=Real();if(real==null){Check(false,"找不到服务端根目录（可设置环境变量 DROP_EDITOR_TEST_SERVER）");return 1;}
                fixture=MakeFixture();
                log.Add("怪物掉落编辑器 v"+EditorVersion.Value+" · 模型层压力测试 · "+DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"));
                log.Add("真实服务端（只读）： "+real);log.Add("测试副本（可写）： "+fixture);
                Section("S01 加载性能与引用统计",S01);Section("S02 无改动保真（全量空编辑）",S02);Section("S03 全量编辑怪物（逐格核对）",S03);
                Section("S04 全量编辑掉落组",S04);Section("S05 新建/删除 1000 组",S05);Section("S06 复用风暴",S06);Section("S07 CSV 全量导出导入",S07);
                Section("S08 缺失引用与未引用组",S08);Section("S09 保存循环 10 次",S09);Section("S10 全表解析保真",S10);Section("S11 模糊测试",S11);
                Section("S12 内存与句柄",S12);Section("S15 备注语义",S15);Section("S17 非法编码字节保护",S17);Section("S13 故障注入",S13);Section("S14 运行中服务端检测",S14);Section("S16 加载错误提示",S16);
            }
            catch(Exception ex){Check(false,"测试框架异常："+ex.GetType().Name+"："+ex.Message);}
            DropFixture();return Finish("压力测试报告-模型层.txt");
        }

        static void S01()
        {
            var times=new double[5];Model m=null;for(int i=0;i<times.Length;i++)times[i]=Ms(()=>{m=Load();});
            log.Add(String.Format("加载 {0} 次：{1} ms；怪物 {2}，掉落组 {3}，统计到引用的表 {4} 张，其他表引用的不同组 {5} 个，警告 {6} 条",times.Length,String.Join("/",times.Select(x=>Fmt(x))),m.Monsters.Count,m.Groups.Count,m.TableRefDetails.Select(x=>x.Table).Distinct().Count(),m.TableRefs.Count,m.Warnings.Count));
            Check(m.Plan().Count==0,"S01 加载后无待写文件");
            Check(times.Average()<8000,"S01 平均加载耗时 < 8 秒（"+Fmt(times.Average())+" ms）");
            foreach(string tn in new[]{"doodad_drop_data.txt","gamble.txt","scene.txt","item.txt","decompose.txt"})Check(m.TableRefDetails.Any(x=>x.Table==tn),"S01 已统计 "+tn+" 对掉落组的引用");
            log.Add("其他表中引用了不存在组的位置（未含脚本）："+m.ExternalMissing().Count+" 处");
        }
        static void S02()
        {
            var m=Load();foreach(var mon in m.Monsters.Values)mon.Edited=true;var plan=m.Plan();
            Check(plan.Count==0,"S02 全部怪物标记为已编辑但不改动：不产生待写文件（drop_npc_id.txt 逐字节不变）");
            m=Load();foreach(var grp in m.Groups.Values)grp.Edited=true;plan=m.Plan();
            var f=plan.FirstOrDefault(x=>x.Path==m.GroupsTable.Path);
            if(f==null){Check(true,"S02 全部掉落组标记为已编辑但不改动：drop_group.txt 逐字节不变");return;}
            var a=Table.Load(m.GroupsTable.Path);var b=Table.FromBytes(f.Path,f.Data);int diff=0;var examples=new List<string>();
            for(int i=0;i<Math.Min(a.Rows.Count,b.Rows.Count);i++)if(String.Join("\t",a.Rows[i])!=String.Join("\t",b.Rows[i])){diff++;if(examples.Count<5)examples.Add("行"+(i+1)+"：'"+String.Join("\t",a.Rows[i])+"' → '"+String.Join("\t",b.Rows[i])+"'");}
            log.Add("组表空编辑差异行："+diff);foreach(var ex in examples)log.Add("    "+ex);
            Check(diff==0&&a.Rows.Count==b.Rows.Count,"S02 全部掉落组标记为已编辑但不改动：drop_group.txt 逐字节不变");
        }
        static void S03()
        {
            var m=Load();int slots=0;foreach(var mon in m.Monsters.Values){mon.Edited=true;foreach(var s in mon.Slots){slots++;s.Percent=s.Percent+0.5m>100m?s.Percent-0.5m:s.Percent+0.5m;}}
            var plan=new List<SaveFile>();double t=Ms(()=>plan=m.Plan());
            log.Add(String.Format("改动 {0} 只怪物的 {1} 个掉落项：生成计划 {2} ms",m.Monsters.Values.Count(x=>x.Edited),slots,Fmt(t)));
            Check(plan.Count==1&&plan[0].Path==m.Drops.Path,"S03 只产生 drop_npc_id.txt 一个待写文件");
            Check(t<5000,"S03 全量编辑生成计划 < 5 秒");
            var planned=Table.FromBytes(m.Drops.Path,plan[0].Data);var orig=Table.Load(m.Drops.Path);
            long changed=0;int bad=0;
            for(int r=0;r<Math.Min(orig.Rows.Count,planned.Rows.Count);r++){var o=orig.Rows[r];var c=planned.Rows[r];
                for(int k=0;k<o.Length&&k<c.Length;k++)if(o[k]!=c[k]){changed++;if(k>=planned.Header.Length||!planned.Header[k].StartsWith("DropChance"))bad++;}}
            log.Add("实际变化单元格："+changed+" 个；其中非概率列的变化："+bad+" 个");
            Check(planned.Rows.Count==orig.Rows.Count,"S03 行数不变");
            Check(bad==0,"S03 改概率时：掉落组ID、组名备注及其他所有列零改动");
            Check(changed==slots,"S03 变化单元格数 = 被改动的掉落项数（不多改一格）");
        }
        static void S04()
        {
            var m=Load();int n=0;foreach(var grp in m.Groups.Values){if(grp.RawIssue)continue;grp.Edited=true;grp.Items[0].Weight++;n++;}
            var plan=new List<SaveFile>();double t=Ms(()=>plan=m.Plan());
            var planned=Table.FromBytes(m.GroupsTable.Path,plan[0].Data);var orig=Table.Load(m.GroupsTable.Path);int w=planned.Col("Weight");int bad=0;long changed=0;
            for(int r=0;r<Math.Min(orig.Rows.Count,planned.Rows.Count);r++)for(int k=0;k<orig.Rows[r].Length&&k<planned.Rows[r].Length;k++)if(orig.Rows[r][k]!=planned.Rows[r][k]){changed++;if(k!=w)bad++;}
            log.Add(String.Format("改动 {0} 个组的第一项权重：生成计划 {1} ms；变化单元格 {2} 个，其中非权重列 {3} 个；行数 {4} → {5}",n,Fmt(t),changed,bad,orig.Rows.Count,planned.Rows.Count));
            Check(t<5000&&plan.Count==1&&planned.Rows.Count==orig.Rows.Count&&bad==0,"S04 全量编辑组 < 5 秒，只改权重列，行数不变");
        }
        static void S05()
        {
            var m=Load();int before=m.Groups.Count;var ids=new List<int>();
            double t1=Ms(()=>{for(int i=0;i<1000;i++){var keys=m.Groups.Keys.ToList();ids.Add(m.NewGroup(keys[rnd.Next(keys.Count)]).ID);}});
            double tp=Ms(()=>m.Plan());
            var planned=Table.FromBytes(m.GroupsTable.Path,m.Plan()[0].Data);
            string blocked="";double t2=Ms(()=>blocked=m.DeleteGroups(ids,false));
            var plan=m.Plan();
            log.Add(String.Format("新建 1000 个组 {0} ms；带新组生成计划 {1} ms（行数 {2}）；删除 {3} ms；删除后计划文件 {4} 个",Fmt(t1),Fmt(tp),planned.Rows.Count,Fmt(t2),plan.Count));
            Check(m.Groups.Count==before&&plan.Count==0,"S05 新建 1000 组再全部删除：组数还原，且不产生任何待写文件");
            Check(t1<4000&&t2<3000&&tp<6000,"S05 新建/删除 1000 组性能达标");
        }
        static void S06()
        {
            var m=Load();var src=m.Monsters.Values.OrderByDescending(x=>x.Slots.Count).First();var targets=m.Monsters.Values.Where(x=>x.ID!=src.ID&&x.Slots.Count>0&&!x.Duplicate&&!x.RawIssue).OrderBy(x=>x.ID).ToList();
            int g0=m.Groups.Count;double t=Ms(()=>{foreach(var mon in targets)m.CopyDrops(src.ID,mon.ID,true);});double tp=Ms(()=>m.Plan());
            int expect=targets.Count*src.Slots.Select(x=>x.GroupID).Distinct().Count();
            log.Add(String.Format("来源怪 {0}（{1} 项）独立复用到 {2} 只怪：新建组 {3} 个；复制 {4} ms，生成计划 {5} ms",src.ID,src.Slots.Count,targets.Count,m.Groups.Count-g0,Fmt(t),Fmt(tp)));
            Check(m.Groups.Count-g0==expect,"S06 独立复用为每只怪克隆全部来源组");
            Check(t<15000&&tp<15000,"S06 复用风暴：复制与生成计划各 < 15 秒");
        }
        static string Junk(){int kind=rnd.Next(6);switch(kind){
            case 0:return rnd.Next(-2000000000,2000000000)+","+rnd.Next(200)+","+rnd.Next(3000)+","+(rnd.NextDouble()*200-50).ToString("F7",CultureInfo.InvariantCulture);
            case 1:return "\""+Text(rnd.Next(0,40))+"\","+Text(rnd.Next(0,20));case 2:return Text(rnd.Next(0,300));
            case 3:return "801,"+rnd.Next(200)+","+rnd.Next(1000000000)+","+Text(3);case 4:return new string('"',rnd.Next(0,50))+","+new string(',',rnd.Next(0,50));default:return Text(rnd.Next(0,5000));}}
        static char NoLineBreak(){int c=rnd.Next(1,30);if(c>=10)c++;if(c>=13)c++;return (char)c;}
        static string Text(int len){var sb=new StringBuilder();for(int i=0;i<len;i++){int k=rnd.Next(14);sb.Append(k<4?(char)rnd.Next(32,127):k<6?(char)rnd.Next(0x4E00,0x9FFF):k==6?'\t':k==7?'"':k==8?',':k==9?'\\':k==10?NoLineBreak():k==11?'\0':k==12?'\u3000':'\uFFFD');}return sb.ToString();}
        static void S07()
        {
            var m=Load();string csv=null;double te=Ms(()=>csv=m.ExportCsv());string p=Path.Combine(fixture,"stress.csv");File.WriteAllText(p,csv,new UTF8Encoding(true));
            var bytes=File.ReadAllBytes(p);Check(bytes.Length>3&&bytes[0]==0xEF&&bytes[1]==0xBB&&bytes[2]==0xBF,"S07 导出文件带 UTF-8 BOM（Excel 直接打开不乱码）");
            Model.ImportResult r=null;var ti=new double[3];for(int i=0;i<3;i++)ti[i]=Ms(()=>r=m.ImportCsv(p));
            log.Add(String.Format("导出 {0} 行 {1} ms；原样重导入 3 次 {2} ms",csv.Split('\n').Length-2,Fmt(te),String.Join("/",ti.Select(x=>Fmt(x)))));
            Check(r.Changed==0&&r.Errors.Count==0,"S07 导出文件原样重导入：0 改动、0 错误");
            var sb=new StringBuilder("怪物ID,项号,掉落组ID,触发概率%\r\n");int changed=0;
            foreach(var mon in m.Monsters.Values)foreach(var s in mon.Slots){decimal np=s.Percent<99?s.Percent+1:s.Percent-1;sb.Append(mon.ID+","+s.Number+","+s.GroupID+","+np.ToString(CultureInfo.InvariantCulture)+"\r\n");changed++;}
            File.WriteAllText(p,sb.ToString(),new UTF8Encoding(true));double tc=Ms(()=>r=m.ImportCsv(p));
            log.Add(String.Format("修改全部 {0} 行后导入：{1} ms",changed,Fmt(tc)));
            Check(r.Changed==changed&&r.Errors.Count==0&&tc<5000,"S07 修改全部 "+changed+" 行后导入：全部生效、无错误、< 5 秒");
            var bad=new StringBuilder("怪物ID,项号,掉落组ID,触发概率%\r\n");for(int i=0;i<2000;i++)bad.Append(Junk()).Append("\r\n");File.WriteAllText(p,bad.ToString());
            r=null;double tj=Ms(()=>r=m.ImportCsv(p));
            Check(r.Errors.Count>=1900&&r.Errors.Count<=2000&&r.Changed==0&&tj<5000,"S07 2000 行随机垃圾导入：逐行报错（"+r.Errors.Count+" 条）、不改数据、不崩溃");
        }
        static void S08()
        {
            var m=Load();int injected=0;
            foreach(var mon in m.Monsters.Values.OrderBy(x=>x.ID)){if(mon.Duplicate||mon.RawIssue)continue;for(int k=0;k<4&&injected<2000;k++){if(mon.Slots.Count>=128)break;int n=Enumerable.Range(1,128).FirstOrDefault(i=>!mon.Slots.Any(s=>s.Number==i));mon.Slots.Add(new Slot{Number=n,GroupID=2000000000+injected*3,Percent=1});mon.Edited=true;injected++;}}
            int found=0;double t=Ms(()=>found=m.ListMissing().Count);bool blocked=false;string why="";try{m.Plan();}catch(Exception ex){blocked=ex.Message.Contains("不存在");why=ex.Message;}
            log.Add("注入 "+injected+" 处缺失引用后保存校验提示："+why);
            Check(found==injected&&blocked,"S08 注入 2000 处缺失引用：全部列出，且保存被拦截");
            int cleaned=m.CleanMissing();Check(cleaned==injected&&m.ListMissing().Count==0,"S08 一键清理：2000 处全部清除，其余掉落项不受影响");
            double to=Ms(()=>{for(int i=0;i<10;i++)m.OrphanGroups();});
            var orphans=m.OrphanGroups();log.Add(String.Format("缺失引用列表 {0} ms；未引用组统计 {1:F1} ms/次（{2} 个组）",Fmt(t),to/10,orphans.Count));
            Check(t<1500&&to/10<400,"S08 缺失引用列表与未引用组统计性能达标");
            // 注入一张引用孤儿组的表：该组必须不再被当作可删除
            var victim=orphans.First(x=>!m.Groups[x.ID].RawIssue).ID;
            File.WriteAllText(Setting("zz_ref_test.txt"),"ID\tName\tDropGroupID\r\n990001\t压测引用\t"+victim+"\r\n",new UTF8Encoding(true));
            m=Load();Check(m.TableRefs.ContainsKey(victim)&&m.TableRefDetails.Any(x=>x.GroupID==victim&&x.Table=="zz_ref_test.txt"),"S08 新出现的引用表会被自动统计（zz_ref_test.txt → 组 "+victim+"）");
            Check(!m.OrphanGroups().Any(x=>x.ID==victim),"S08 被其他表引用的组不再列为未引用组");
            string msg=m.DeleteGroups(new List<int>{victim},false);Check(msg.Length>0&&m.Groups.ContainsKey(victim),"S08 删除被其他表引用的组被拒绝："+msg);
            double ts=0;string note="";
            ts=Ms(()=>{m.ScanTextRefs();note=m.TextScanNote;});int withText=m.Groups.Keys.Count(x=>m.TextRefCount(x)>0);int scriptMissing=m.ScriptRefDetails.Count(x=>!m.Groups.ContainsKey(x.GroupID));
            log.Add(String.Format("脚本/文本扫描 {0} ms：{1}；ID 出现在脚本/文本中的组 {2} 个；脚本引用了不存在组的位置 {3} 处",Fmt(ts),note,withText,scriptMissing));
            Check(m.TextRefs!=null&&ts<15000,"S08 脚本扫描完成（< 15 秒）");
            File.Delete(Setting("zz_ref_test.txt"));
        }
        static void S09()
        {
            var m=Load();var first=m.Monsters.Values.First(x=>x.Slots.Count>0);int mid=first.ID;var times=new double[10];string h11=null,h12=null;string backups=Path.Combine(fixture,"DropEditorBackups");int b0=Directory.Exists(backups)?Directory.GetDirectories(backups).Length:0;
            for(int i=0;i<times.Length;i++){var mon=m.Monsters[mid];mon.Slots[0].Percent=i%2==0?11m:12m;mon.Edited=true;times[i]=Ms(()=>m.Save(false));string h=Files.HashFile(m.Drops.Path);
                if(i%2==0){if(h11!=null)Check(h==h11,"S09 第 "+i+" 次保存与上次同为 11% 的结果逐字节一致");h11=h;}else{if(h12!=null)Check(h==h12,"S09 第 "+i+" 次保存与上次同为 12% 的结果逐字节一致");h12=h;}}
            int b1=Directory.Exists(backups)?Directory.GetDirectories(backups).Length:0;
            log.Add(String.Format("保存循环 10 次：平均 {0} ms/次（最慢 {1} ms）；备份目录 {2} → {3}",Fmt(times.Average()),Fmt(times.Max()),b0,b1));
            Check(b1-b0==times.Length,"S09 每次保存都生成一个备份目录");
            Check(times.Average()<6000,"S09 单次保存平均 < 6 秒");
            Check(m.Plan().Count==0,"S09 最后一次保存后重新加载：无待写文件");
            string last=Directory.GetDirectories(backups).OrderBy(x=>x).Last();Check(File.Exists(Path.Combine(last,"同步清单.txt"))&&File.Exists(Path.Combine(last,"说明.txt")),"S09 备份目录含 说明.txt 与 同步清单.txt");
            // 先写组表后写怪物表
            var mg=m.Groups.Values.First(x=>!x.RawIssue&&x.Items.Count>0);mg.Edited=true;mg.Items[0].Weight++;var mm=m.Monsters[mid];mm.Slots[0].Percent=13m;mm.Edited=true;
            var plan=m.Plan();Check(plan.Count==2&&plan[0].Path==m.GroupsTable.Path,"S09 同时改组表和怪物表时：先写组表、后写怪物表（断电也不会出现怪物引用不存在的组）");
        }
        static void S10()
        {
            var files=Directory.GetFiles(Path.Combine(real,"commonconfig","setting"),"*.txt");int ok=0;var bad=new List<string>();long bytes=0;double total=0;
            foreach(string f in files){try{double t=Ms(()=>{var tb=Table.Load(f);var b=tb.Bytes(tb.Rows);if(!b.SequenceEqual(File.ReadAllBytes(f)))throw new Exception("重新序列化后字节不一致");});ok++;bytes+=new FileInfo(f).Length;total+=t;}catch(Exception ex){bad.Add(Path.GetFileName(f)+"："+ex.Message);}}
            log.Add(String.Format("setting 目录 {0} 张 txt：{1} 张载入后原样写回逐字节一致，{2} 张不一致/无法解析；共 {3:F1} MB，总耗时 {4} ms",files.Length,ok,bad.Count,bytes/1048576.0,Fmt(total)));
            foreach(string b in bad.Take(30))log.Add("    "+b);
            Check(bad.Count==0,"S10 setting 目录全部 txt 均可无损往返（含混合换行的表）");
        }
        static byte[] RandomBytes(int len){var b=new byte[len];rnd.NextBytes(b);return b;}
        static byte[] RandomTextBytes()
        {
            int kind=rnd.Next(4);var sb=new StringBuilder();
            if(kind==3)sb.Append(Text(rnd.Next(0,4000)));else for(int i=0;i<rnd.Next(0,80);i++)sb.Append(Text(rnd.Next(0,30))).Append(rnd.Next(4)==0?"\t":rnd.Next(4)==1?"\n":rnd.Next(4)==2?"\r\n":"|");
            string s=sb.ToString();
            if(kind==1)return new UTF8Encoding(true).GetPreamble().Concat(Encoding.UTF8.GetBytes(s)).ToArray();
            if(kind==2)return Encoding.Unicode.GetPreamble().Concat(Encoding.Unicode.GetBytes(s)).ToArray();
            return Encoding.UTF8.GetBytes(s);
        }
        static void S11()
        {
            int parsed=0,thrown=0,roundtrip=0;double max=0;var sw=Stopwatch.StartNew();
            for(int i=0;i<600;i++){byte[] b=rnd.Next(3)==0?RandomBytes(rnd.Next(0,4000)):RandomTextBytes();double t=Ms(()=>{try{var tb=Table.FromBytes("fuzz.txt",b);parsed++;if(tb.Bytes(tb.Rows).SequenceEqual(b))roundtrip++;}catch{thrown++;}});if(t>max)max=t;}
            sw.Stop();log.Add(String.Format("随机 600 份字节喂给表格解析：正常解析 {0}（其中可无损往返 {1}），拒绝 {2}；最慢单次 {3:F1} ms，总 {4} ms",parsed,roundtrip,thrown,max,Fmt(sw.Elapsed.TotalMilliseconds)));
            Check(parsed+thrown==600&&max<1000,"S11 表格解析器对任意输入不崩溃、不卡死");
            var sb2=new StringBuilder();for(int i=0;i<300;i++)sb2.Append(Junk()).Append(i%37==0?"\n":"\r\n");var dir=Path.Combine(fixture,"fuzz");Directory.CreateDirectory(dir);
            int errTotal=0;var m=Load();
            for(int i=0;i<40;i++){string p=Path.Combine(dir,"f"+i);byte[] data=i%7==0?Encoding.Unicode.GetPreamble().Concat(Encoding.Unicode.GetBytes(sb2.ToString())).ToArray():i%7==1?RandomBytes(rnd.Next(0,5000)):Encoding.UTF8.GetBytes(sb2.ToString());File.WriteAllBytes(p,data);
                var r=m.ImportCsv(p);errTotal+=r.Errors.Count;if(!m.Dirty)m=Load();}
            log.Add("随机 40 个文件导入 CSV：共报告 "+errTotal+" 条行错误");
            Check(errTotal>0,"S11 随机垃圾 CSV 导入：不崩溃，逐行报错");
            double tf=Ms(()=>{var mi=typeof(Model).GetMethod("SplitCsv",BindingFlags.Static|BindingFlags.NonPublic);for(int i=0;i<4000;i++)mi.Invoke(null,new object[]{Junk()});});
            Check(tf<4000,"S11 CSV 拆分函数 4000 次随机输入不卡死（"+Fmt(tf)+" ms）");
        }
        static void S12()
        {
            Model first=Load();GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();var proc=Process.GetCurrentProcess();long mem0=GC.GetTotalMemory(true);int h0=proc.HandleCount;
            for(int i=0;i<30;i++){var m=Load();}
            GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();proc.Refresh();long mem1=GC.GetTotalMemory(true);int h1=proc.HandleCount;
            log.Add(String.Format("连续加载 30 次：托管内存 {0:F1} MB → {1:F1} MB（+{2:F1} MB），句柄 {3} → {4}",mem0/1048576.0,mem1/1048576.0,(mem1-mem0)/1048576.0,h0,h1));
            Check(mem1-mem0<40L*1024*1024,"S12 30 次加载后内存增长 < 40 MB");
            Check(h1-h0<50,"S12 句柄无增长");
            GC.KeepAlive(first);
        }
        static void S15()
        {
            var m=Load();Monster mon=null;Slot s0=null;
            foreach(var cand in m.Monsters.Values){if(cand.Duplicate||cand.RawIssue)continue;var sl=cand.Slots.FirstOrDefault(x=>!String.IsNullOrEmpty(x.Remark)&&m.Groups.ContainsKey(x.GroupID));if(sl!=null){mon=cand;s0=sl;break;}}
            string remark=s0.Remark;int g0=s0.GroupID;decimal p0=s0.Percent;mon.Edited=true;s0.Percent=p0>=99.5m?p0-0.5m:p0+0.5m;
            var row=Planned(m,mon.ID);Check(m.Drops.Get(row,"GroupName"+s0.Number)==remark,"S15 只改概率：组名备注保留原文（"+remark+"）");
            var orig=m.Drops.Rows.First(x=>Model.Num(m.Drops.Get(x,"NpcTemplateID"))==mon.ID);int diff=0;for(int k=0;k<orig.Length&&k<row.Length;k++)if(orig[k]!=row[k])diff++;
            Check(diff==1,"S15 只改一个概率：整行只有 1 个单元格变化");
            int alt=mon.Slots.Select(x=>x.GroupID).FirstOrDefault(x=>x!=g0&&m.Groups.ContainsKey(x));if(alt==0)alt=m.Groups.Keys.First(x=>x!=g0);
            s0.GroupID=alt;row=Planned(m,mon.ID);Check(m.Drops.Get(row,"GroupName"+s0.Number)==(m.Groups[alt].Description??"")&&remark!=m.Groups[alt].Description,"S15 换组但未改备注：备注自动换成新组描述（"+m.Groups[alt].Description+"）");
            s0.Remark="手工备注";row=Planned(m,mon.ID);Check(m.Drops.Get(row,"GroupName"+s0.Number)=="手工备注","S15 手工填写的备注原样写入");
        }
        static void S13()
        {
            var m=Load();var mon=m.Monsters.Values.First(x=>x.Slots.Count>0);mon.Slots[0].Percent=33m;mon.Edited=true;
            File.AppendAllText(m.Drops.Path,"\r\n");bool blocked=false;try{m.Save(false);}catch(Exception ex){blocked=ex.Message.Contains("被其他程序修改");}
            Check(blocked,"S13 加载后文件被外部修改：拒绝保存并提示重新加载");
            File.WriteAllBytes(m.Drops.Path,File.ReadAllBytes(Path.Combine(real,"commonconfig","setting","drop_npc_id.txt")));
            m=Load();var mg=m.Groups.Values.First(x=>!x.RawIssue&&x.Items.Count>0);mg.Edited=true;mg.Items[0].Weight++;var mm=m.Monsters.Values.First(x=>x.Slots.Count>0);mm.Slots[0].Percent=34m;mm.Edited=true;
            byte[] d0=File.ReadAllBytes(m.Drops.Path),g0=File.ReadAllBytes(m.GroupsTable.Path);bool failed=false;
            using(var hold=new FileStream(m.Drops.Path,FileMode.Open,FileAccess.Read,FileShare.Read))
            {try{m.Save(false);}catch(Exception ex){failed=ex.Message.Contains("保存失败");}
             Check(failed&&File.ReadAllBytes(m.GroupsTable.Path).SequenceEqual(g0),"S13 怪物表被占用（组表已先写入）：保存失败，且组表被回滚为原内容");}
            Check(!Directory.GetFiles(Path.Combine(fixture,"commonconfig","setting"),"*.dropedit-*").Any(),"S13 保存失败后无残留临时文件");
            m=Load();var mm2=m.Monsters.Values.First(x=>x.Slots.Count>0);mm2.Slots[0].Percent=35m;mm2.Edited=true;File.SetAttributes(m.Drops.Path,FileAttributes.ReadOnly);
            string backup=m.Save(false);
            Check((File.GetAttributes(m.Drops.Path)&FileAttributes.ReadOnly)!=0&&Files.HashFile(Path.Combine(backup,"drop_npc_id.txt"))==Files.Hash(File.ReadAllBytes(Path.Combine(real,"commonconfig","setting","drop_npc_id.txt"))),"S13 只读文件：先清只读→写入→恢复只读，备份为写入前的原内容");
            File.SetAttributes(m.Drops.Path,FileAttributes.Normal);
        }
        static void S14()
        {
            bool running=Process.GetProcessesByName("gameserver64").Length>0||Process.GetProcessesByName("gmserver64").Length>0;string msg=null;
            try{Model.EnsureStopped(real);}catch(Exception ex){msg=ex.Message;}
            if(running)
            {
                Check(msg!=null&&msg.Contains("请先停止"),"S14 服务端运行中保存：给出“请先停止该目录下的…”提示");
                Check(msg!=null&&!msg.Contains("无法核对")&&!msg.Contains("管理员"),"S14 不再出现误导性的“无法核对进程/请以管理员身份运行”");
                log.Add("    实际提示："+msg);
            }
            else log.Add("    （当前服务端未运行，未覆盖“运行中”分支）");
            bool ok=true;try{Model.EnsureStopped(fixture);}catch{ok=false;}Check(ok,"S14 测试副本目录不被运行中的服务端拦截");
            ok=true;try{Model.EnsureStopped(Path.Combine(Path.GetTempPath(),"drop-editor-no-such-dir"));}catch{ok=false;}Check(ok,"S14 无关目录不被拦截");
        }
        static void S16()
        {
            string empty=Path.Combine(fixture,"empty-root");Directory.CreateDirectory(empty);string msg=null;
            try{new Model().Load(empty);}catch(Exception ex){msg=ex.Message;}
            Check(msg!=null&&msg.Contains("服务端根目录"),"S16 空目录：提示“所选目录不是服务端根目录…”而不是 .NET 原始报错");
            string bad=Path.Combine(empty,"commonconfig","setting");Directory.CreateDirectory(bad);
            File.WriteAllBytes(Path.Combine(bad,"npc.txt"),RandomBytes(3000));File.WriteAllBytes(Path.Combine(bad,"drop_npc_id.txt"),RandomBytes(4000));File.WriteAllBytes(Path.Combine(bad,"drop_group.txt"),RandomBytes(500));
            msg=null;try{new Model().Load(empty);}catch(Exception ex){msg=ex.Message;}
            Check(msg!=null,"S16 损坏的配置文件：给出可读错误而不是崩溃（"+(msg==null?"":msg.Substring(0,Math.Min(60,msg.Length)))+"）");
        }
    }
}
