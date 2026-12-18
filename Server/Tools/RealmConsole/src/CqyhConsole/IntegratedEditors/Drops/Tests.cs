#nullable disable
using System;using System.IO;using System.Linq;using System.Collections.Generic;using System.Text;using System.Reflection;
namespace MonsterDrops
{
 public static class Tests
 {
  static List<string> log=new List<string>();static void Check(bool b,string name){if(!b)throw new Exception("FAIL "+name);log.Add("PASS "+name);}static void Throws(Action a,string n){bool yes=false;try{a();}catch{yes=true;}Check(yes,n);}
  public static int Run()
  {
   string root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"test-fixture-"+DateTime.Now.ToString("yyyyMMddHHmmssfff"));Directory.CreateDirectory(root);
   try{
    string actual=Environment.GetEnvironmentVariable("DROP_EDITOR_TEST_SERVER");if(String.IsNullOrEmpty(actual))throw new Exception("Set DROP_EDITOR_TEST_SERVER to the server root for read-only fixture import.");
    var real=new Model();using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("npc.names"))using(var r=new StreamReader(s))real.ReadNames(r.ReadToEnd());real.Load(actual);
    Check(real.Monsters.Count>1000,"read full actual NPC table");Check(real.Monsters.ContainsKey(1092)&&real.Monsters[1092].BaseName=="月魔蜘蛛","verified Chinese mapping by template ID");Check(real.ItemNames[301].Contains("金创"),"actual item catalog including Chinese names");Check(real.Plan().Count==0,"loading and preview do not normalize or rewrite files");
    // ---- 显示名与列表行：客户端游戏名 + 刷怪地图；同图同层同名的模板合并成一行，名称为“地图 怪物 层数” ----
    Func<int,string> rowsOf=id=>String.Join(" | ",real.Rows.Where(r=>r.Monsters.Any(x=>x.ID==id)).Select(r=>r.Name));
    Check(real.Monsters[1092].InGame=="月魔蜘蛛01"&&real.Monsters[1092].DevName=="月魔蜘蛛"&&real.Monsters[1092].BaseName=="月魔蜘蛛","display name comes from client DisplayName");
    Check(real.SpawnNote!=null&&real.SpawnNote.Contains("场景")&&real.SpawnMaps.Count>100,"spawn data scanned from scene files: "+real.SpawnNote);
    Check(rowsOf(901)=="矿区 僵尸 一层 | 矿区 僵尸 二层"&&rowsOf(902)=="矿区 僵尸 一层 | 矿区 僵尸 二层 | 矿区 僵尸 三层","zombie templates share one row per mine floor and lose their numbers: "+rowsOf(901));
    var zombieRow=real.Rows.First(r=>r.Name=="矿区 僵尸 一层");
    Check(zombieRow.Monsters.Select(x=>x.ID).SequenceEqual(new[]{901,902,903,904})&&zombieRow.InSync,"same-name templates on one floor are merged into one row and start in sync: "+zombieRow.TemplateList);
    Check(rowsOf(1033)=="石墓 黑野猪 一层 | 石墓 黑野猪 二层 | 石墓 黑野猪 三层 | 石墓 黑野猪 四层 | 石墓 黑野猪 五层 | 石墓阵 黑野猪 | 虹魔教坛 黑野猪","black boar rows read map + monster + floor in order: "+rowsOf(1033));
    Check(real.Monsters[3118].Maps.Count==1&&real.Monsters[3118].Maps[0].Map=="尸王殿"&&real.Monsters[3118].Maps[0].Count==4,"corpse king hall boss placement parsed");
    Check(real.Monsters[1035].Maps.Any(z=>z.Map=="石墓一层")&&real.Monsters[1035].Maps.First(z=>z.Map=="石墓一层").Count==7,"boss spawn groups with count 1 parsed");
    Check(real.Monsters[3060].Maps.Any(z=>z.Map=="比奇省")&&real.Monsters[3063].Maps.Any(z=>z.Map=="比奇省"),"section 4 single placements parsed (rare monsters placed in Bichon Province)");
    Check(rowsOf(1114)=="右回廊 天狼蜘蛛精英 | 左回廊 天狼蜘蛛精英 | 赤月峡谷广场 天狼蜘蛛精英","hidden elite 9x numbered monster becomes elite: "+rowsOf(1114));
    Check(rowsOf(2119)=="九层妖塔 饥饿僵尸 一层","tower floor taken from internal name: "+rowsOf(2119));
    var boarRow=real.Rows.First(r=>r.Name=="九层妖塔 红猪妖 七层");
    Check(boarRow.Monsters.Select(x=>x.ID).SequenceEqual(new[]{2131,2155})&&!boarRow.InSync,"templates of one name whose drops differ are merged into one row but flagged out of sync");
    Check(real.Monsters.Values.Where(z=>z.InGame.Length>0&&z.Slots.Count>0).All(z=>!z.BaseName.Contains("全局")&&!z.BaseName.Contains("洞口区域")),"internal name noise never leaks into display names");
    // 没有场景放置记录的怪：区域取自 drop_npc_id.txt 的 npcmap 列
    var bossRow=real.Rows.First(r=>r.Name=="沃玛寺庙 沃玛教主");
    Check(rowsOf(950)=="沃玛寺庙 沃玛教主"&&rowsOf(1034)=="石墓 白野猪"&&rowsOf(1075)=="祖玛寺庙 蝙蝠"&&bossRow.Place==null&&bossRow.Area=="沃玛寺庙"&&bossRow.Floor==0,"monsters without scene placement get their area from the npcmap column: "+rowsOf(950));
    // 没有中文名、也没有被场景放置的怪（其他版本残留的数据）默认隐藏；其余行一定有中文名或被场景放置
    Check(real.Rows.Where(r=>r.Hidden).All(r=>r.Monsters.All(x=>x.InGame.Length==0&&x.Maps.Count==0))&&real.Rows.Count(r=>r.Hidden)>100&&real.Rows.Where(r=>!r.Hidden).All(r=>r.Monsters.Any(x=>x.InGame.Length>0||x.Maps.Count>0)),"unplaced monsters without a Chinese name are hidden, and only those ("+real.Rows.Count(r=>r.Hidden)+" rows)");
    log.Add("INFO hidden rows that still have drop rows: "+real.Rows.Count(r=>r.Hidden&&r.Monsters.Any(x=>x.OriginalRow!=null))+" (the 136 unplaced English-named drop rows were removed from the live table on 2026-11-28)");
    // ---- 行的结构 ----
    Check(real.Monsters.Values.All(z=>real.Rows.Count(r=>r.Monsters.Contains(z))==(z.Maps.Count>0?z.Maps.Select(p=>p.Map).Distinct().Count():1)),"every monster appears in exactly one row per distinct map, or one row without scenes");
    Check(real.Rows.Where(r=>r.Place!=null).All(r=>r.Floor>0?r.Name.StartsWith(r.MapBase+" ")&&r.Name.EndsWith(" "+MonsterNames.Cn(r.Floor)+"层"):r.Name.StartsWith(r.Place.Map+" "))&&real.Rows.Where(r=>r.Place==null&&r.Area.Length>0).All(r=>r.Name.StartsWith(r.Area+" "))&&real.Rows.Where(r=>r.Place==null&&r.Area.Length==0).All(r=>r.Name==r.Monster.BaseName),"every row label reads map, monster, floor");
    Func<MonsterRow,int> tier=r=>r.Place!=null?0:(r.Area.Length==0?2:1);
    Check(Enumerable.Range(1,real.Rows.Count-1).All(i=>{var a=real.Rows[i-1];var b=real.Rows[i];int c=tier(a)-tier(b);if(c!=0)return c<0;c=String.CompareOrdinal(a.MapBase,b.MapBase);if(c!=0)return c<0;c=String.CompareOrdinal(a.Monster.BaseName,b.Monster.BaseName);if(c!=0)return c<0;return a.Floor!=b.Floor?a.Floor<b.Floor:a.ID<=b.ID;}),"rows sorted by area tier, map, monster, floor and id");
    Check(real.Rows.Select(r=>Model.RowKey(r)).Distinct().Count()==real.Rows.Count&&real.Rows.All(r=>r.Monsters.All(x=>x.BaseName==r.Monster.BaseName)),"each map + name pair is exactly one row and all its templates share the name");
    Check(real.Rows.Count(r=>r.Monsters.Any(x=>x.ID==1033)&&r.SearchKey.Contains("石墓三层"))==1&&real.Rows.Count(r=>r.Monsters.Any(x=>x.ID==901)&&r.SearchKey.Contains("矿区一层"))==1&&real.Rows.Any(r=>r.Monsters.Any(x=>x.ID==903)&&r.SearchKey.Contains("903")),"search key contains the full map name with floor and every template id");
    string floorBase;int floorNo;Check(MonsterNames.TryFloor("石墓三层",out floorBase,out floorNo)&&floorBase=="石墓"&&floorNo==3&&!MonsterNames.TryFloor("石墓阵",out floorBase,out floorNo)&&floorBase=="石墓阵"&&MonsterNames.Cn(10)=="十"&&MonsterNames.Cn(21)=="二十一","floor number parsed from map display names");
    log.Add("INFO list rows: "+real.Rows.Count+" ("+real.Rows.Count(r=>r.Place!=null)+" with map, "+real.Rows.Count(r=>r.Floor>0)+" with floor, "+real.Rows.Count(r=>r.Place==null&&r.Area.Length>0)+" area only, "+real.Rows.Count(r=>r.Monsters.Any(x=>x.Slots.Count>0))+" with drop); merged rows "+real.Rows.Count(r=>r.Monsters.Count>1)+", out of sync "+real.Rows.Count(r=>r.Monsters.Count>1&&!r.InSync)+", hidden "+real.Rows.Count(r=>r.Hidden));
    log.Add("INFO drop monsters with spawn map: "+real.Monsters.Values.Count(z=>z.Slots.Count>0&&z.Maps.Count>0)+"/"+real.Monsters.Values.Count(z=>z.Slots.Count>0)+"; distinct display names: "+real.Monsters.Values.Where(z=>z.Slots.Count>0).Select(z=>z.Name).Distinct().Count());
    Func<string[],List<SpawnPlace>> mapsOf=names=>new List<SpawnPlace>(names.Select(nm=>new SpawnPlace{Map=nm,Count=1}));
    Func<string,string,string,int,List<SpawnPlace>,int,MonsterLabel> build=MonsterNames.Build;
    Check(build("僵尸01","僵尸1爬行全局","Zombie 01",3,mapsOf(new[]{"矿区一层","矿区二层"}),0).Text=="僵尸（矿区一、二层）"&&build("僵尸01","僵尸1爬行全局","Zombie 01",3,mapsOf(new[]{"矿区一层","矿区二层"}),0).Numbered=="僵尸01（矿区一、二层）","naming strips trailing number and appends compressed floors");
    Check(build("饥饿僵尸01","1层高塔僵尸01","",3,mapsOf(new[]{"九层妖塔"}),1).Text=="饥饿僵尸（九层妖塔一层）","naming takes floor from internal name when the scene has no floor suffix");
    Check(build("稻草人 符命","稀有稻草人01","",6,mapsOf(new[]{"边界村"}),0).Text=="稻草人 符命（边界村）"&&build("虹魔蝎卫  鬼藏 ","","",6,mapsOf(new[]{"石墓阵"}),0).Text=="虹魔蝎卫 鬼藏（石墓阵）","nicknamed monsters keep their names and whitespace is normalized");
    Check(build("红野猪02","红野猪02","Red Boar 02",3,null,0).Text=="红野猪"&&build("","Lava Demon 2587","",6,null,0).Text=="Lava Demon","monsters without spawn data or client names fall back cleanly");
    Check(build("天狼蜘蛛99","隐藏精英天狼蜘蛛","",3,mapsOf(new[]{"左回廊"}),0).Text=="天狼蜘蛛精英（左回廊）","two digit 9x number with elite internal name becomes elite");
    Check(MonsterNames.MapText(mapsOf(new[]{"石墓一层","石墓二层","石墓三层","石墓四层","石墓五层","石墓阵"}),18)=="石墓一~五层·石墓阵"&&MonsterNames.MapText(mapsOf(new[]{"死亡峡谷一层","死亡峡谷三层"}),18)=="死亡峡谷一、三层","floor compression for contiguous and split floors");
    Check(MonsterNames.MapText(mapsOf(new[]{"沃玛寺庙一层","沃玛寺庙二层","沃玛寺庙三层","沃玛回廊","祭祀回廊","幽闭通道一层","幽闭通道二层","幽闭通道三层","幽闭通道四层","暗影通道一层","暗影通道二层","暗影通道三层","暗影通道四层"}),18)=="幽闭通道·暗影通道·沃玛寺庙等13图","long map lists are shortened with the total map count: "+MonsterNames.MapText(mapsOf(new[]{"沃玛寺庙一层","沃玛寺庙二层","沃玛寺庙三层","沃玛回廊","祭祀回廊","幽闭通道一层","幽闭通道二层","幽闭通道三层","幽闭通道四层","暗影通道一层","暗影通道二层","暗影通道三层","暗影通道四层"}),18));
    Check(MonsterNames.ParseFloor("十二")==12&&MonsterNames.ParseFloor("二十一")==21&&MonsterNames.ParseFloor("十")==10&&MonsterNames.ParseFloor("6")==6,"chinese and arabic floor numbers parsed");
    var legacyModel=new Model();legacyModel.ReadNames("ID\tName\r\n801\t稻草人02\r\n");Check(legacyModel.Names[801]=="稻草人02"&&!legacyModel.DevNames.ContainsKey(801),"legacy two column name files still load");
    Check(real.ListMissing().Count==0,"live server has no undefined drop group references");Check(real.DoodadRefs.Count>0,"doodad drop references loaded from live server");
    LootGroup resolved;string notice;int groupCount=real.Groups.Count;
    Check(!real.TryGroup(0,out resolved,out notice)&&resolved==null&&notice.Contains("尚未选择"),"zero group produces actionable notice without exception");
    Check(!real.TryGroup(Int32.MaxValue,out resolved,out notice)&&resolved==null&&notice.Contains(Int32.MaxValue.ToString()),"missing group reports exact ID without exception");
    Check(real.TryGroup(301,out resolved,out notice)&&Object.ReferenceEquals(resolved,real.Groups[301]),"existing group resolves unchanged");
    Check(real.Groups.Count==groupCount&&real.Plan().Count==0,"failed navigation neither creates groups nor edits tables");
    var actualMissing=real.Monsters.Values.SelectMany(monsterRow=>monsterRow.Slots).Where(s=>s.GroupID>0&&!real.Groups.ContainsKey(s.GroupID)).ToList();
    Check(actualMissing.All(s=>!real.TryGroup(s.GroupID,out resolved,out notice)),"all actual missing references are handled without exception");
    File.WriteAllLines(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"缺失掉落组引用.txt"),new[]{"MonsterID\tName\tSlot\tMissingGroupID\tTriggerPercent"}.Concat(real.Monsters.Values.OrderBy(monsterEntry=>monsterEntry.ID).SelectMany(monsterEntry=>monsterEntry.Slots.Where(entry=>entry.GroupID>0&&!real.Groups.ContainsKey(entry.GroupID)).Select(entry=>monsterEntry.ID+"\t"+monsterEntry.Name+"\t"+entry.Number+"\t"+entry.GroupID+"\t"+entry.Percent.ToString(System.Globalization.CultureInfo.InvariantCulture)))),Files.Utf8);
    string folder=Path.Combine(root,"commonconfig","setting");Directory.CreateDirectory(folder);foreach(string f in new[]{"npc.txt","drop_npc_id.txt","drop_group.txt","item.txt","item_armor.txt"})File.Copy(Path.Combine(actual,"commonconfig","setting",f),Path.Combine(folder,f));
    var m=new Model();foreach(var p in real.Names)m.Names[p.Key]=p.Value;m.Load(root);Check(m.Plan().Count==0,"fixture load plans no writes");
    // 同名模板同步：改主模板的掉落后，其他模板跟着变，且只改动概率单元格
    var syncRow=m.Rows.First(r=>r.Monsters.Count>=2&&r.InSync&&r.Monsters.All(z=>z.Slots.Count>0));
    Check(syncRow.InSync&&syncRow.Monsters.All(z=>z.Slots.Count>0),"fixture: same-name templates are in sync before editing: "+syncRow.TemplateList);
    var syncPrimary=syncRow.Monster;var syncSlot=syncPrimary.Slots.First(s=>s.GroupID>0);decimal syncOld=syncSlot.Percent;syncSlot.Percent=12m;syncPrimary.Edited=true;
    Check(!m.RowInSync(syncRow),"editing the primary template makes the row out of sync until it is synced");
    m.SyncRow(syncRow);
    Check(m.RowInSync(syncRow)&&syncRow.Monsters.All(z=>z.Edited&&z.Slots.First(s=>s.Number==syncSlot.Number).Percent==12m),"SyncRow copies the primary's drops to every template");
    {
        var syncFile=m.Plan().First(q=>q.Path==m.Drops.Path);var syncTable=Table.FromBytes(syncFile.Path,syncFile.Data);int syncDiff=0;
        foreach(var z in syncRow.Monsters)
        {
            var newRow=syncTable.Rows.First(rw=>Model.Num(syncTable.Get(rw,"NpcTemplateID"))==z.ID);var oldRow=m.Drops.Rows.First(rw=>Model.Num(m.Drops.Get(rw,"NpcTemplateID"))==z.ID);
            for(int k=0;k<Math.Min(newRow.Length,oldRow.Length);k++)if(newRow[k]!=oldRow[k]){syncDiff++;if(!m.Drops.Header[k].StartsWith("DropChance"))throw new Exception("sync changed a cell outside the probability columns: "+m.Drops.Header[k]);}
        }
        Check(syncDiff==syncRow.Monsters.Count,"sync touches exactly one probability cell per template and leaves remarks untouched");
    }
    syncSlot.Percent=syncOld;m.SyncRow(syncRow);
    Check(m.Plan().Count==0,"restoring the value and syncing again leaves nothing to save (bytes identical)");
    // 改名（别名）：只影响工具里的显示，不进服务端文件
    var aliasRow=m.Rows.First(r=>r.Name=="矿区 僵尸");
    m.SetAlias(aliasRow,"矿区 小僵尸",false);
    Check(aliasRow.Name=="矿区 小僵尸"&&aliasRow.IsAlias&&aliasRow.SearchKey.Contains("矿区 小僵尸")&&m.Plan().Count==0,"an alias renames the row, is searchable and does not touch server data");
    m.ApplyNames();
    var aliasAgain=m.Rows.First(r=>r.Name=="矿区 小僵尸");
    Check(aliasAgain.IsAlias&&aliasAgain.Monsters.Count==aliasRow.Monsters.Count,"alias survives rebuilding the rows");
    m.SetAlias(aliasAgain,null,false);
    Check(m.Rows.Any(r=>r.Name=="矿区 僵尸")&&m.Rows.All(r=>!r.IsAlias),"clearing the alias restores the automatic name");
    var monster=m.Monsters[801];var originalMonsterRows=m.Drops.Rows.Select(r=>String.Join("\t",r)).ToList();var slot=monster.Slots.First(s=>s.GroupID==301);Check(slot.Percent==Model.Num(m.Drops.Get(monster.OriginalRow,"DropChance"+slot.Number))/10000m&&slot.Percent>0,"millionths convert to percent exactly (slot "+slot.Number+" of monster 801 = "+slot.Percent+"%)");
    int shared=slot.GroupID;var clone=m.NewGroup(shared);Check(clone.ID!=shared&&clone.Items[0].ItemID==301,"clone shared drop group with new ID");clone.Items[0].Min=3;clone.Items[0].Max=5;slot.GroupID=clone.ID;slot.Percent=50m;monster.Edited=true;
    string sourceDescription=m.Groups[shared].Description;var groupView=new GroupView{Group=clone};groupView.Summary="稻草人专属测试掉落";
    Check(clone.Description=="稻草人专属测试掉落"&&clone.Edited&&clone.Items[0].Description==m.Groups[shared].Items[0].Description,"group-list description becomes the group's own note and leaves the first item's description alone");
    Check(m.Groups[shared].Description==sourceDescription,"renaming independent group preserves source description");
    clone.Items.Add(new LootItem{ItemID=321,ItemName=m.ItemName(321),Description="次条物品描述保留",Weight=0,Min=1,Max=1});
    clone.Description="错误\t描述";Throws(()=>m.Plan(),"reject tab separators inside description");clone.Description="稻草人专属测试掉落";
    var plan=m.Plan();Check(plan.Count==2,"combined monster/group changes plan two files");Check(m.Groups[shared].Items[0].Min==1,"cloning leaves shared group unchanged");
    byte[] beforeNpc=File.ReadAllBytes(m.Npc.Path),beforeDrop=File.ReadAllBytes(m.Drops.Path),beforeGroups=File.ReadAllBytes(m.GroupsTable.Path);
    var planned=Table.FromBytes(m.Drops.Path,plan.Single(f=>f.Path==m.Drops.Path).Data);var changed=planned.Rows.Single(r=>Model.Num(planned.Get(r,"NpcTemplateID"))==801);Check(planned.Get(changed,"DropChance"+slot.Number)=="500000","percent serializes to exact millionths");
    Check(m.Drops.Rows.Where(r=>Model.Num(m.Drops.Get(r,"NpcTemplateID"))!=801).All(row=>planned.Rows.Any(x=>String.Join("\t",x)==String.Join("\t",row))),"preserve all unrelated monster and metadata rows");
    Check(File.ReadAllBytes(m.Drops.Path).SequenceEqual(beforeDrop),"preview has no file mutations");
    File.SetAttributes(m.Drops.Path,FileAttributes.ReadOnly|FileAttributes.Archive);string backup=m.Save(false);Check(File.Exists(Path.Combine(backup,"drop_npc_id.txt"))&&File.Exists(Path.Combine(backup,"drop_group.txt")),"both originals backed up");Check(File.Exists(Path.Combine(backup,"同步清单.txt")),"sync checklist written beside backup");
    Check(File.ReadAllBytes(Path.Combine(backup,"drop_npc_id.txt")).SequenceEqual(beforeDrop),"backup matches exact original bytes");Check((File.GetAttributes(m.Drops.Path)&FileAttributes.ReadOnly)!=0,"read-only attributes retained");Check(m.Plan().Count==0,"saved model reload is clean");
    Check(m.Monsters[801].Slots.Any(s=>s.GroupID==clone.ID&&s.Percent==50m),"saved monster drop relation reloads");Check(m.Groups[clone.ID].Items[0].Min==3&&m.Groups[clone.ID].Items[0].Max==5,"saved quantity range reloads");Check(File.ReadAllBytes(m.Npc.Path).SequenceEqual(beforeNpc),"NPC definition itself is never edited");
    Check(m.Groups[clone.ID].Description=="稻草人专属测试打落".Replace("打落","掉落"),"custom group description survives file save and reload");
    Check(m.Groups[clone.ID].Items[0].Description==m.Groups[shared].Items[0].Description,"group description is not written into drop_group.txt: the first item keeps its own desc after save and reload");
    {
        // 组描述文件：工具旁的 组描述.txt，按组ID读取
        var noteModel=new Model();foreach(var np in real.Names)noteModel.Names[np.Key]=np.Value;noteModel.ReadGroupNotes(clone.ID+"\t测试组描述\r\n");noteModel.Load(root);
        Check(noteModel.Groups[clone.ID].Description=="测试组描述"&&noteModel.GroupNoteText().Contains(clone.ID+"\t测试组描述"),"group notes load from the tool-side file and round trip");
    }
    Check(m.Groups[clone.ID].Items[1].Description=="次条物品描述保留","other item descriptions remain independent");
    Check(m.Drops.Get(m.Monsters[801].OriginalRow,"GroupName"+slot.Number)=="稻草人专属测试掉落","edited monster remark uses custom group description");
    monster=m.Monsters[801];slot=monster.Slots.First();decimal saved=slot.Percent;monster.Edited=true;slot.Percent=100.0001m;Throws(()=>m.Plan(),"reject probability above 100 percent");slot.Percent=0.00001m;Throws(()=>m.Plan(),"reject unrepresentable probability precision");slot.Percent=saved;int gid=slot.GroupID;slot.GroupID=Int32.MaxValue;Throws(()=>m.Plan(),"reject missing group reference");slot.GroupID=gid;
    var g=m.Groups[clone.ID];g.Edited=true;int weight=g.Items[0].Weight;g.Items[0].Weight=0;Throws(()=>m.Plan(),"reject zero total weight");g.Items[0].Weight=weight;int max=g.Items[0].Max;g.Items[0].Max=0;Throws(()=>m.Plan(),"reject invalid count range");g.Items[0].Max=max;int item=g.Items[0].ItemID;g.Items[0].ItemID=Int32.MaxValue;Throws(()=>m.Plan(),"reject unknown item ID");g.Items[0].ItemID=item;
    slot.Percent=12.5m;File.SetAttributes(m.Drops.Path,FileAttributes.Normal);File.AppendAllText(m.Drops.Path,"; edited externally\r\n",Encoding.Unicode);Throws(()=>m.Save(false),"reject concurrent external edits");
    m.Load(root);monster=m.Monsters[801];monster.Edited=true;monster.Slots.First().Percent=22m;g=m.Groups[clone.ID];g.Edited=true;g.Items[0].Weight++;
    byte[] rollbackDrop=File.ReadAllBytes(m.Drops.Path),rollbackGroup=File.ReadAllBytes(m.GroupsTable.Path);
    using(var hold=new FileStream(m.GroupsTable.Path,FileMode.Open,FileAccess.Read,FileShare.Read)){Throws(()=>m.Save(false),"locked second target reports transaction failure");}
    Check(File.ReadAllBytes(m.Drops.Path).SequenceEqual(rollbackDrop)&&File.ReadAllBytes(m.GroupsTable.Path).SequenceEqual(rollbackGroup),"failed two-file save restores both original contents");
    var reuse=new Model();reuse.Load(root);var reuseSource=reuse.Monsters[801];var reuseTarget=reuse.Monsters[1092];
    string sourceSignature=String.Join(";",reuseSource.Slots.Select(reuseEntry=>reuseEntry.Number+":"+reuseEntry.GroupID+":"+reuseEntry.Percent));int oldGroupCount=reuse.Groups.Count;byte[] reuseDisk=File.ReadAllBytes(reuse.Drops.Path);
    reuse.CopyDrops(801,1092,false);
    Check(String.Join(";",reuseTarget.Slots.Select(reuseEntry=>reuseEntry.Number+":"+reuseEntry.GroupID+":"+reuseEntry.Percent))==sourceSignature,"reuse copies every source group and probability");
    Check(reuse.Groups.Count==oldGroupCount&&reuse.Plan().Count==1,"shared reuse creates no groups and plans only monster table");
    Check(!Object.ReferenceEquals(reuseSource.Slots[0],reuseTarget.Slots[0]),"copied probabilities are independent slot objects");
    reuseTarget.Slots[0].Percent=99m;Check(reuseSource.Slots[0].Percent!=99m,"editing target probability preserves source");reuseTarget.Slots[0].Percent=reuseSource.Slots[0].Percent;
    Check(File.ReadAllBytes(reuse.Drops.Path).SequenceEqual(reuseDisk),"reuse waits for explicit save");
    Throws(()=>reuse.CopyDrops(801,801,false),"reject reuse onto same monster");
   var pollute=reuse.Monsters.Values.First(x=>x.ID!=801&&x.ID!=1092&&x.Slots.Count>0);pollute.Slots.Add(new Slot{Number=99,GroupID=123456789,Percent=1m});
   int missingSource=pollute.ID;
   Throws(()=>reuse.CopyDrops(missingSource,1092,true),"reject missing source groups before cloning");Check(reuse.Groups.Count==oldGroupCount&&reuseTarget.Slots.Count==reuseSource.Slots.Count,"failed reuse leaves destination and groups intact");
    reuse.Save(false);Check(String.Join(";",reuse.Monsters[1092].Slots.Select(reuseEntry=>reuseEntry.Number+":"+reuseEntry.GroupID+":"+reuseEntry.Percent))==sourceSignature,"shared reuse survives save and reload");
    reuseSource=reuse.Monsters[801];int distinctSource=reuseSource.Slots.Select(reuseEntry=>reuseEntry.GroupID).Distinct().Count();reuse.CopyDrops(801,1092,true);reuseTarget=reuse.Monsters[1092];
    Check(reuse.Groups.Count==oldGroupCount+distinctSource&&reuseTarget.Slots.All(reuseEntry=>!reuseSource.Slots.Any(sourceEntry=>sourceEntry.GroupID==reuseEntry.GroupID)),"independent reuse clones source groups with new IDs");
    Check(reuseSource.Slots.Zip(reuseTarget.Slots,(sourceEntry,targetEntry)=>reuse.Groups[sourceEntry.GroupID].Items.Zip(reuse.Groups[targetEntry.GroupID].Items,(sourceItem,targetItem)=>sourceItem.ItemID==targetItem.ItemID&&sourceItem.Weight==targetItem.Weight&&sourceItem.Min==targetItem.Min&&sourceItem.Max==targetItem.Max&&sourceItem.Description==targetItem.Description).All(equal=>equal)).All(equal=>equal),"independent reuse preserves items weights quantities and descriptions");
    Check(reuse.Plan().Count==2,"independent reuse plans monster and group tables");reuse.Save(false);Check(reuse.Monsters[1092].Slots.Count==reuse.Monsters[801].Slots.Count&&reuse.Plan().Count==0,"independent reuse saves and reloads cleanly");
   var t2=new Model();foreach(var p in real.Names)t2.Names[p.Key]=p.Value;t2.Load(root);
   var probeSlot=t2.Monsters[801].Slots.First();int probeGroup=probeSlot.GroupID;int probeItem=t2.Groups[probeGroup].Items[0].ItemID;
   Check(t2.GroupsForItem(probeItem).Any(x=>x.ID==probeGroup),"reverse lookup locates groups containing an item");
   Check(t2.MonstersForGroup(probeGroup).Any(mon=>mon.ID==801),"reverse lookup locates monsters referencing a group");
   var orphans=t2.OrphanGroups();Check(orphans.Count>0,"orphan groups enumerated");
   int orphanId=orphans[0].ID;int orphanRows=t2.GroupsTable.Rows.Count(rw=>Model.Num(t2.GroupsTable.Get(rw,"DropGroupID"))==orphanId);int probeRows=t2.GroupsTable.Rows.Count(rw=>Model.Num(t2.GroupsTable.Get(rw,"DropGroupID"))==probeGroup);
   Check(t2.DeleteGroups(new List<int>{probeGroup}).Length>0&&t2.Groups.ContainsKey(probeGroup),"deleting a referenced group is refused");
   Check(t2.DeleteGroups(new List<int>{orphanId}).Length==0&&!t2.Groups.ContainsKey(orphanId)&&t2.DeletedGroups.Contains(orphanId),"orphan group deletion recorded");
   var planOrphan=t2.Plan().Single(f=>f.Path==t2.GroupsTable.Path);var plannedGroups=Table.FromBytes(t2.GroupsTable.Path,planOrphan.Data);
   Check(plannedGroups.Rows.Count(rw=>Model.Num(plannedGroups.Get(rw,"DropGroupID"))==orphanId)==0,"planned group file drops deleted group rows");
   Check(plannedGroups.Rows.Count(rw=>Model.Num(plannedGroups.Get(rw,"DropGroupID"))==probeGroup)==probeRows,"planned group file keeps referenced group rows");
   var mm=t2.Monsters[1092];int mmSlots=mm.Slots.Count;mm.Slots.Add(new Slot{Number=90,GroupID=123456789,Percent=5m});mm.Edited=true;
   var missList=t2.ListMissing();Check(missList.Count==1&&missList[0].MonsterID==1092&&missList[0].GroupID==123456789,"missing reference list enumerates offending slot");
   Throws(()=>t2.Plan(),"plan rejects missing reference until cleaned");
   Check(t2.CleanMissing()==1&&mm.Slots.Count==mmSlots,"clean missing removes only the offending slot");
   t2.Plan();
   string csvPath=Path.Combine(root,"drops.csv");File.WriteAllText(csvPath,t2.ExportCsv(),Files.Utf8);
   var imp1=t2.ImportCsv(csvPath);Check(imp1.Errors.Count==0&&imp1.Changed==0,"csv self reimport reports no errors and no changes");
   var s801=t2.Monsters[801].Slots.OrderBy(x=>x.Number).First();
   File.WriteAllText(csvPath,"怪物ID,项号,掉落组ID,触发概率%\r\n801,"+s801.Number+","+s801.GroupID+",77.7\r\n",Files.Utf8);
   var imp2=t2.ImportCsv(csvPath);Check(imp2.Changed==1&&t2.Monsters[801].Slots.First(x=>x.Number==s801.Number).Percent==77.7m,"csv import applies a percent change");
   File.WriteAllText(csvPath,"怪物ID,项号,掉落组ID,触发概率%\r\n801,999,999999999,5\r\n",Files.Utf8);
   var imp3=t2.ImportCsv(csvPath);Check(imp3.Changed==0&&imp3.Errors.Count==1,"csv import rejects unknown group id");
   File.WriteAllText(csvPath,"怪物ID,项号,掉落组ID,触发概率%\r\n801,60,"+s801.GroupID+",10\r\n",Files.Utf8);
   var imp4=t2.ImportCsv(csvPath);Check(imp4.Added==1&&t2.Monsters[801].Slots.Any(x=>x.Number==60),"csv import adds a new slot");
   File.WriteAllText(csvPath,"怪物ID,项号,掉落组ID,触发概率%\r\n801,60,0,0\r\n",Files.Utf8);
   var imp5=t2.ImportCsv(csvPath);Check(imp5.Removed==1&&!t2.Monsters[801].Slots.Any(x=>x.Number==60),"csv import removes a slot when group id is zero");
   string dupRoot=Path.Combine(root,"dup-server");string dupFolder=Path.Combine(dupRoot,"commonconfig","setting");Directory.CreateDirectory(dupFolder);
   foreach(string f in new[]{"npc.txt","drop_npc_id.txt","drop_group.txt","item.txt","item_armor.txt"})File.Copy(Path.Combine(root,"commonconfig","setting",f),Path.Combine(dupFolder,f),true);
   string dupPath=Path.Combine(dupFolder,"drop_npc_id.txt");var dupTable=Table.Load(dupPath);var row801=dupTable.Rows.First(rw=>Model.Num(dupTable.Get(rw,"NpcTemplateID"))==801);dupTable.Rows.Add((string[])row801.Clone());File.WriteAllBytes(dupPath,dupTable.Bytes(dupTable.Rows));
   var dup=new Model();foreach(var p in real.Names)dup.Names[p.Key]=p.Value;dup.Load(dupRoot);
   Check(dup.Monsters[801].Duplicate&&dup.Warnings.Count>0,"duplicate monster row downgraded to warning");
   dup.Monsters[801].Edited=true;Throws(()=>dup.Plan(),"editing duplicate monster row is blocked");
   dup.Monsters[801].Edited=false;Check(dup.Plan().Count==0,"unmodified duplicate model plans nothing");
    foreach(var encoding in new[]{Encoding.Unicode,Encoding.BigEndianUnicode,Encoding.GetEncoding(936),new UTF8Encoding(false)}){byte[] b=encoding.GetPreamble().Concat(encoding.GetBytes("ID\tName\r\n1\t中文\r\n")).ToArray();var t=Table.FromBytes("codec.txt",b);Check(t.Bytes(t.Rows).SequenceEqual(b),"preserve table encoding "+encoding.CodePage);}
    // ---- v1.6 稳定性与准确性 ----
    byte[] mixed=Encoding.UTF8.GetBytes("ID\tName\r\n1\t甲\n2\t乙\r\n");var mtab=Table.FromBytes("mixed.txt",mixed);Check(mtab.Bytes(mtab.Rows).SequenceEqual(mixed),"preserve mixed line endings byte for byte");
    var li=new LootItem();int raised=0;li.PropertyChanged+=(o3,a3)=>raised++;li.Share=1m;li.ItemName="x";Check(raised==2,"loot items raise property change notifications");
    var em=new Model();foreach(var p in real.Names)em.Names[p.Key]=p.Value;em.Load(root);Check(em.Drops.RoundTrip&&em.GroupsTable.RoundTrip,"tables written by the tool are verified to round trip on load");
    byte[] grpKeep=File.ReadAllBytes(em.GroupsTable.Path);using(var fs=new FileStream(em.GroupsTable.Path,FileMode.Append,FileAccess.Write))fs.WriteByte(0x41);
    em.Load(root);bool badWarn=em.Warnings.Any(z=>z.Contains("无法按原编码还原"));em.Groups.Values.First(z=>!z.RawIssue).Edited=true;Throws(()=>em.Plan(),"refuse to save a table with undecodable bytes");
    File.WriteAllBytes(em.GroupsTable.Path,grpKeep);Check(badWarn,"undecodable bytes produce a load warning");
    var fm=new Model();fm.Load(root);Monster pm=null;Slot ps=null;foreach(var cand in fm.Monsters.Values){if(cand.Duplicate||cand.RawIssue)continue;var sl=cand.Slots.FirstOrDefault(z=>!String.IsNullOrEmpty(z.Remark));if(sl!=null){pm=cand;ps=sl;break;}}
    string rm=ps.Remark;pm.Edited=true;ps.Percent=ps.Percent>=99.5m?ps.Percent-0.5m:ps.Percent+0.5m;
    var fp=fm.Plan().First(z=>z.Path==fm.Drops.Path);var ft=Table.FromBytes(fp.Path,fp.Data);var fr=ft.Rows.First(rw=>Model.Num(ft.Get(rw,"NpcTemplateID"))==pm.ID);
    Check(fm.Drops.Get(fr,"GroupName"+ps.Number)==rm&&ft.Get(fr,"DropGroupID"+ps.Number)==ps.GroupID.ToString(),"changing only a percent keeps the original GroupName remark and group id");
    var orow=fm.Drops.Rows.First(rw=>Model.Num(fm.Drops.Get(rw,"NpcTemplateID"))==pm.ID);int ndiff=0;for(int k=0;k<orow.Length&&k<fr.Length;k++)if(orow[k]!=fr[k])ndiff++;Check(ndiff==1,"changing one percent touches exactly one cell");
    var tm=new Model();tm.Load(root);int vid=tm.OrphanGroups().First(z=>!tm.Groups[z.ID].RawIssue).ID;string refFile=Path.Combine(root,"commonconfig","setting","zz_ref_test.txt");
    File.WriteAllText(refFile,"ID\tDropGroupID\r\n990001\t"+vid+"\r\n",Files.Utf8);tm.Load(root);
    Check(tm.TableRefs.ContainsKey(vid)&&!tm.OrphanGroups().Any(z=>z.ID==vid),"a new table referencing a group removes it from the unreferenced list");
    Check(tm.DeleteGroups(new List<int>{vid}).Length>0&&tm.Groups.ContainsKey(vid),"deleting a group referenced by another table is refused");File.Delete(refFile);
    using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("crypto.key"))using(var r=new StreamReader(s))ClientNames.Key=r.ReadToEnd().Trim();string client=Environment.GetEnvironmentVariable("DROP_EDITOR_TEST_CLIENT");if(!String.IsNullOrEmpty(client)){string pak=Path.Combine(client,"MMOGame","Config","00000.pak");string map=ClientNames.Read(pak);Check(map.Contains("1092\t月魔蜘蛛01\t月魔蜘蛛"),"actual read-only MPQ decode and name import");
    var crep=ClientCheck.Run(real,pak);Check(crep.MissingItems==0&&crep.EmptyIcons==0,"every server drop item exists in client pak with a display icon");}
    // ---- v1.9 客户端自动查找与“修改”对话框 ----
    Check(!ClientLocator.Valid(null)&&!ClientLocator.Valid(@"C:\")&&!ClientLocator.Valid(Path.Combine(actual,"commonconfig")),"client locator rejects directories without MMOGame\\Config\\00000.pak");
    if(!String.IsNullOrEmpty(client))
    {
     Check(ClientLocator.Valid(client),"client locator accepts the real client root");
     var hits=new List<ClientLocator.Hit>();string how;string savedOverride=ClientLocator.Override;
     ClientLocator.Override=client;Check(ClientLocator.Locate(AppDomain.CurrentDomain.BaseDirectory,hits,out how)==client,"locator returns the test override without scanning");
     ClientLocator.Override=@"C:\no-such-client";Check(ClientLocator.Locate(AppDomain.CurrentDomain.BaseDirectory,hits,out how)==null,"locator reports nothing when the override is invalid");ClientLocator.Override=savedOverride;
     var scanHits=ClientLocator.Scan(AppDomain.CurrentDomain.BaseDirectory);
     log.Add("INFO client disk scan: "+scanHits.Count+" candidate(s)"+(scanHits.Count>0?" → "+String.Join("; ",scanHits.Select(h=>h.Dir+" ("+h.How+")")):""));
     Check(scanHits.All(h=>ClientLocator.Valid(h.Dir)),"every disk scan candidate really contains the client pak");
    }
    using(var d=new SlotEditDialog(real,"test",301,30m,"备注"))
    {
     string error;Check(d.TryApply(out error)&&d.GroupID==301&&d.Percent==30m&&!d.RemarkEdited,"slot dialog accepts valid input unchanged");
     d.Fill("0","30","备注");Check(!d.TryApply(out error),"slot dialog rejects group 0");
     d.Fill("99999999","30","");Check(!d.TryApply(out error),"slot dialog rejects an unknown group");
     d.Fill("301","100.00001","");Check(!d.TryApply(out error),"slot dialog rejects more than four decimals");
     d.Fill("301","100.5","");Check(!d.TryApply(out error),"slot dialog rejects probability above 100");
     d.Fill("301","50","x\ty");Check(!d.TryApply(out error),"slot dialog rejects tab in remark");
     d.Fill("301","0.0001","新备注");Check(d.TryApply(out error)&&d.Percent==0.0001m&&d.RemarkEdited&&d.Remark=="新备注","slot dialog accepts four decimals and flags an edited remark");
    }
    using(var d=new ItemEditDialog(real,"test",301,1,1,1,"金创药"))
    {
     string error;Check(d.TryApply(out error)&&d.ItemID==301&&d.Min==1&&d.Max==1,"item dialog accepts valid input unchanged");
     d.Fill("301","-1","1","1","");Check(!d.TryApply(out error),"item dialog rejects negative weight");
     d.Fill("301","5","0","1","");Check(!d.TryApply(out error),"item dialog rejects zero count");
     d.Fill("301","5","3","2","");Check(!d.TryApply(out error),"item dialog rejects max below min");
     d.Fill("2147483647","5","1","1","");Check(!d.TryApply(out error),"item dialog rejects an unknown item");
     d.Fill("321","5","2","4","desc");Check(d.TryApply(out error)&&d.ItemID==321&&d.Min==2&&d.Max==4&&d.Description=="desc","item dialog accepts a changed item");
    }
    var ge=new LootGroup{ID=990099,Enabled=true,ByLevel=true};ge.Items.Add(new LootItem{ItemID=301,ItemName=real.ItemName(301),Weight=1,Min=1,Max=1,Description="a"});ge.Items.Add(new LootItem{ItemID=321,ItemName=real.ItemName(321),Weight=0,Min=1,Max=1,Description="b"});
    using(var d=new GroupEditDialog(real,ge))
    {
     string error;Check(d.TryFinish(out error)&&ge.Description=="a","group dialog accepts a valid group");
     ge.Items[0].Weight=0;Check(!d.TryFinish(out error),"group dialog rejects zero total weight");ge.Items[0].Weight=1;
     ge.Items[1].Min=0;Check(!d.TryFinish(out error),"group dialog rejects zero count");ge.Items[1].Min=1;
     d.FillGroup("新描述",true,false,true);Check(d.TryFinish(out error)&&ge.Description=="新描述"&&ge.Enabled&&!ge.ByLevel&&ge.RandomDur,"group dialog writes description and switches back to the group");
    }
    using(var d=new GroupPickerDialog(real,301)){Check(d.RowCount>2000,"group picker lists all drop groups: "+d.RowCount);}
    log.Add("TOTAL PASS "+log.Count);File.WriteAllLines(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"test-results.txt"),log,Files.Utf8);return 0;
   }catch(Exception ex){log.Add(ex.ToString());File.WriteAllLines(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"test-results.txt"),log,Files.Utf8);return 1;}
   finally{try{foreach(string p in Directory.GetFiles(root,"*",SearchOption.AllDirectories))File.SetAttributes(p,FileAttributes.Normal);Directory.Delete(root,true);}catch{}}
  }
 }
}
