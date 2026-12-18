#nullable disable
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Data;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace MonsterDrops
{
    [System.ComponentModel.EditorBrowsable(System.ComponentModel.EditorBrowsableState.Never)]
    public static class EditorVersion { public const string Value="1.11"; }
    public static class Files
    {
        public static Encoding Utf8 = new UTF8Encoding(false);
        public static string ErrorLog=Path.Combine(Path.GetTempPath(),"CQYH-drop-editor-error.log");
        public static string Hash(byte[] b) { using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(b)).Replace("-",""); }
        public static string HashFile(string p){return File.Exists(p)?Hash(File.ReadAllBytes(p)):"missing";}
        public static void LogError(Exception ex){try{File.AppendAllText(ErrorLog,DateTime.Now.ToString("o")+"\r\n"+ex+"\r\n",Utf8);}catch{}}
        public static string Decode(byte[] b)
        {
            if(b.Length>1&&b[0]==255&&b[1]==254)return Encoding.Unicode.GetString(b,2,b.Length-2);
            if(b.Length>1&&b[0]==254&&b[1]==255)return Encoding.BigEndianUnicode.GetString(b,2,b.Length-2);
            try{return new UTF8Encoding(false,true).GetString(b).TrimStart('\ufeff');}catch(DecoderFallbackException){return Encoding.GetEncoding(936).GetString(b);}
        }
        // 只读表头行：用于判断某张表是否含有掉落组引用列，避免为统计引用而完整解析所有表。
        public static string ReadHeader(string p)
        {
            using(var fs=File.OpenRead(p))
            {
                byte[] buf=new byte[(int)Math.Min(fs.Length,8192L)];int n=fs.Read(buf,0,buf.Length);string s;
                if(n>1&&buf[0]==255&&buf[1]==254)s=Encoding.Unicode.GetString(buf,2,n-2);else if(n>1&&buf[0]==254&&buf[1]==255)s=Encoding.BigEndianUnicode.GetString(buf,2,n-2);else s=Encoding.UTF8.GetString(buf,0,n);
                s=s.TrimStart('\ufeff');int i=s.IndexOf('\n');return i>=0?s.Substring(0,i).TrimEnd('\r'):s;
            }
        }
        // 按单字节编码读全文：只关心其中的 ASCII 数字（脚本按 ID 引用掉落组），中文内容不参与判断。
        public static string ReadTextLoose(string p)
        {
            byte[] b=File.ReadAllBytes(p);
            if(b.Length>1&&b[0]==255&&b[1]==254)return Encoding.Unicode.GetString(b,2,b.Length-2);
            if(b.Length>1&&b[0]==254&&b[1]==255)return Encoding.BigEndianUnicode.GetString(b,2,b.Length-2);
            return Encoding.GetEncoding(28591).GetString(b);
        }
        public static void Atomic(string p,byte[] b)
        {
            string dir=Path.GetDirectoryName(p);if(!String.IsNullOrEmpty(dir))Directory.CreateDirectory(dir);string tmp=p+".dropedit-"+Guid.NewGuid().ToString("N");
            FileAttributes? attrs=File.Exists(p)?(FileAttributes?)File.GetAttributes(p):null;
            try
            {
                using(var fs=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){fs.Write(b,0,b.Length);fs.Flush(true);}
                if(attrs.HasValue){File.SetAttributes(p,attrs.Value&~FileAttributes.ReadOnly);File.Replace(tmp,p,null);}else File.Move(tmp,p);
            }
            finally
            {
                if(File.Exists(tmp)){try{File.Delete(tmp);}catch{}}
                if(attrs.HasValue&&File.Exists(p))File.SetAttributes(p,attrs.Value);
            }
        }
    }
    public class Table
    {
        public string Path,OriginalHash,Newline="\r\n";public bool EndsNewline;public Encoding Encoding;public byte[] Preamble=new byte[0];
        public string[] Header;public List<string[]> Rows=new List<string[]>();Dictionary<string,int> cache;public List<string> LineEnds=new List<string>();
        // 原文件能否无损重新写出。含非法编码字节的表写回时会被改写，这类表禁止保存（Validate 中拦截）。
        public bool RoundTrip=true;
        public static Table Load(string path)
        {
            var t=FromBytes(path,File.ReadAllBytes(path));
            try{t.RoundTrip=Files.Hash(t.Bytes(t.Rows))==t.OriginalHash;}catch{t.RoundTrip=false;}
            return t;
        }
        public static Table FromBytes(string path,byte[] bytes)
        {
            if(bytes==null||bytes.Length==0)throw new Exception("表格为空："+path);
            string text=Files.Decode(bytes);var t=new Table{Path=path,OriginalHash=Files.Hash(bytes),Encoding=Files.Utf8,EndsNewline=text.EndsWith("\n")};
            if(bytes.Length>1&&bytes[0]==255&&bytes[1]==254){t.Encoding=Encoding.Unicode;t.Preamble=new byte[]{255,254};}
            else if(bytes.Length>1&&bytes[0]==254&&bytes[1]==255){t.Encoding=Encoding.BigEndianUnicode;t.Preamble=new byte[]{254,255};}
            else{try{new UTF8Encoding(false,true).GetString(bytes);if(bytes.Length>2&&bytes[0]==239&&bytes[1]==187&&bytes[2]==191)t.Preamble=new byte[]{239,187,191};}catch{t.Encoding=Encoding.GetEncoding(936);}}
            t.Newline=text.Contains("\r\n")?"\r\n":"\n";
            // 逐行记录各自的换行符：CRLF 与 LF 混用的表也能逐字节往返，不会在首次保存时被统一改写。
            var lines=new List<string>();var ends=new List<string>();int pos=0;
            while(pos<text.Length)
            {
                int nl=text.IndexOf('\n',pos);if(nl<0){lines.Add(text.Substring(pos));ends.Add("");break;}
                string line=text.Substring(pos,nl-pos),end="\n";if(line.EndsWith("\r")){line=line.Substring(0,line.Length-1);end="\r\n";}
                lines.Add(line);ends.Add(end);pos=nl+1;
            }
            if(lines.Count==0)throw new Exception("表格为空："+path);
            t.LineEnds=ends;t.Header=lines[0].Split('\t');if(t.Header.Distinct().Count()!=t.Header.Length)throw new Exception("表头重复："+path);
            for(int i=1;i<lines.Count;i++)t.Rows.Add(lines[i].Split('\t'));return t;
        }
        // 列号缓存：drop_npc_id.txt 有 388 列，全量编辑时避免每次取值都线性扫描表头。
        public int Col(string key)
        {
            int n;if(cache!=null&&cache.TryGetValue(key,out n))return n;
            n=Array.IndexOf(Header,key);if(n<0)throw new Exception(System.IO.Path.GetFileName(Path)+" 缺少字段 "+key);
            if(cache==null)cache=new Dictionary<string,int>();cache[key]=n;return n;
        }
        public int ColOpt(string key){return Array.IndexOf(Header,key);}
        public string Get(string[] row,string key){int n=Col(key);return n<row.Length?row[n]:"";}
        public void Set(string[] row,string key,string value){row[Col(key)]=value;}
        public string[] Pad(string[] row){var r=new string[Math.Max(Header.Length,row.Length)];Array.Copy(row,r,row.Length);for(int i=0;i<r.Length;i++)if(r[i]==null)r[i]="";return r;}
        public string Eol(int row){return LineEnds!=null&&row<LineEnds.Count?LineEnds[row]:Newline;}
        // 每行使用它原来的换行符；eols 可显式指定（行序被重排时使用）。新增行使用文件的主换行符。
        public byte[] Bytes(IEnumerable<string[]> rows,List<string> eols=null)
        {
            var list=rows.ToList();var sb=new StringBuilder();sb.Append(String.Join("\t",Header)).Append(Eol(0));
            for(int i=0;i<list.Count;i++)
            {
                sb.Append(String.Join("\t",list[i]));string end=eols!=null&&eols.Count==list.Count?eols[i]:Eol(i+1);
                if(end.Length==0&&i<list.Count-1)end=Newline;sb.Append(end);
            }
            string text=sb.ToString();
            if(Encoding.CodePage==936&&Encoding.GetString(Encoding.GetBytes(text))!=text)throw new Exception("保存内容含 GBK 不支持的字符，请去掉 emoji 等字符。");
            return Preamble.Concat(Encoding.GetBytes(text)).ToArray();
        }
    }
    public class Slot:INotifyPropertyChanged
    {
        int number,group;decimal percent;string remark,remarkLoaded;
        public int Number{get{return number;}set{number=value;Raise("Number");}}
        public int GroupID{get{return group;}set{group=value;Raise("GroupID");}}
        public decimal Percent{get{return percent;}set{percent=value;Raise("Percent");}}
        public string Remark{get{return remark;}set{remark=value;Raise("Remark");}}
        // 从文件读入时的备注原文；用于保存时判断备注是否被用户改过。
        public string RemarkLoaded{get{return remarkLoaded;}set{remarkLoaded=value;}}
        // 备注是否被用户在修改框里手动改过（同步到同名的其他模板时，只有手动改过的才复制）
        public bool RemarkEdited;
        public event PropertyChangedEventHandler PropertyChanged;
        void Raise(string n){var h=PropertyChanged;if(h!=null)h(this,new PropertyChangedEventArgs(n));}
    }
    public class Monster
    {
        public int ID{get;set;}public string Name{get;set;}public string OriginalName{get;set;}public string Map{get;set;}public int Level{get;set;}
        // 名称来源与刷怪地图：Name = 游戏显示名（去编号）+（刷怪地图）
        public string InGame="",DevName="",BaseName="",MapText="",SearchKey="";public int Quality;public List<SpawnPlace> Maps=new List<SpawnPlace>();
        public bool Edited,Duplicate,RawIssue;public string[] OriginalRow;public BindingList<Slot> Slots=new BindingList<Slot>();
        public string MapsDetail{get{return MonsterNames.MapsDetail(Maps);}}
        public override string ToString(){return ID+" "+Name;}
    }
    public class LootItem:INotifyPropertyChanged
    {
        int itemID,weight,min,max;string itemName,description;decimal share;
        public int ItemID{get{return itemID;}set{itemID=value;Raise("ItemID");}}
        public string ItemName{get{return itemName;}set{itemName=value;Raise("ItemName");}}
        public string Description{get{return description;}set{description=value;Raise("Description");}}
        public int Weight{get{return weight;}set{weight=value;Raise("Weight");}}
        public int Min{get{return min;}set{min=value;Raise("Min");}}
        public int Max{get{return max;}set{max=value;Raise("Max");}}
        public decimal Share{get{return share;}set{share=value;Raise("Share");}}
        public string[] OriginalRow;
        public event PropertyChangedEventHandler PropertyChanged;
        void Raise(string n){var h=PropertyChanged;if(h!=null)h(this,new PropertyChangedEventArgs(n));}
    }
    public class LootGroup
    {
        public int ID;public bool Enabled,ByLevel,RandomDur,Edited,RawIssue;public BindingList<LootItem> Items=new BindingList<LootItem>();
        // 组描述由工具自己记录（drop_group.txt 没有组级的描述列），与首行条目的 desc 互相独立；没记录过时回落到首行条目描述
        public string Note;
        public string Description{get{return Note??(Items.Count>0?Items[0].Description??"":"");}set{Note=value??"";}}
    }
    public class GroupView
    {
        public LootGroup Group;public int RefCount,DoodadRef;
        public int ID{get{return Group.ID;}}
        public string Summary{get{return Group.Description;}set{Group.Description=value;Group.Edited=true;}}
        public string RefText{get{return RefCount+"+"+DoodadRef;}}
        public int ItemCount{get{return Group.Items.Count;}}
    }
    public class SaveFile {public string Path,Hash,Label;public byte[] Data;}
    public class ExtRef{public int GroupID;public string Table,Column,Row,Where;}
    public class Model
    {
        public string Root;public Table Npc,Drops,GroupsTable;public Dictionary<int,Monster> Monsters=new Dictionary<int,Monster>();
        public Dictionary<int,LootGroup> Groups=new Dictionary<int,LootGroup>();public Dictionary<int,string> ItemNames=new Dictionary<int,string>();public Dictionary<int,string> Names=new Dictionary<int,string>();public Dictionary<int,string> DevNames=new Dictionary<int,string>();
        public Dictionary<int,List<SpawnPlace>> SpawnMaps=new Dictionary<int,List<SpawnPlace>>();public string SpawnNote="";
        // 掉落组的其他引用来源：setting 目录下所有带掉落组列的表（物件、赌博、场景挖矿、道具使用、分解、公会副本等）。
        public Dictionary<int,Dictionary<string,int>> TableRefs=new Dictionary<int,Dictionary<string,int>>();public List<ExtRef> TableRefDetails=new List<ExtRef>(),ScriptRefDetails=new List<ExtRef>();
        public Dictionary<int,int> DoodadRefs=new Dictionary<int,int>();public Dictionary<int,List<string>> TextRefs;public string TextScanNote="";
        public HashSet<int> DeletedGroups=new HashSet<int>();public List<string> Warnings=new List<string>();
        public static int Num(string s){int n;return Int32.TryParse(s,out n)?n:0;}
        static bool IsInt(string s){int n;return Int32.TryParse(s,out n);}
        public static bool IsGroupColumn(string name)
        {
            string b=name??"";while(b.Length>0&&Char.IsDigit(b[b.Length-1]))b=b.Substring(0,b.Length-1);
            return b.IndexOf("DropGroup",StringComparison.OrdinalIgnoreCase)>=0||b.Equals("BossGroupID",StringComparison.OrdinalIgnoreCase)||b.Equals("WorldGroup",StringComparison.OrdinalIgnoreCase);
        }
        public string ItemName(int id){string n;return ItemNames.TryGetValue(id,out n)?n:"[未找到道具]";}
        public bool Dirty{get{return Monsters.Values.Any(m=>m.Edited)||Groups.Values.Any(g=>g.Edited)||DeletedGroups.Count>0;}}
        // 名称映射文件：ID \t 游戏显示名(DisplayName) \t 内部名(NameID)；兼容旧的两列格式
        public void ReadNames(string text)
        {
            foreach(var line in text.Split('\n'))
            {
                var p=line.TrimEnd('\r').Split('\t');int id;if(p.Length<2||!Int32.TryParse(p[0],out id)||id<=0)continue;
                if(!String.IsNullOrWhiteSpace(p[1]))Names[id]=p[1].Trim();
                if(p.Length>=3&&!String.IsNullOrWhiteSpace(p[2]))DevNames[id]=p[2].Trim();
            }
        }
        public static readonly Regex DevFloor=new Regex(@"^(\d+)层");
        // ---- 怪物列表的行 ----
        // 一行 = 同一张地图（或同一区域）上同名的全部怪物模板，名称为“地图 怪物 层数”，按 地区 → 地图 → 怪物 → 层数 排序。
        // ---- 怪物列表的行 ----
        // 一行 = 同一张地图（或同一区域）上同名的全部怪物模板，名称为“地图 怪物 层数”，按 地区 → 地图 → 怪物 → 层数 排序。
        // ---- 怪物列表的行 ----
        // 一行 = 同一张地图（或同一区域）上同名的全部怪物模板，名称为“地图 怪物 层数”，按 地区 → 地图 → 怪物 → 层数 排序。
        // ---- 怪物列表的行 ----
        // 一行 = 同一张地图（或同一区域）上同名的全部怪物模板，名称为“地图 怪物 层数”，按 地区 → 地图 → 怪物 → 层数 排序。
        // 模板（僵尸01～05）只是外观不同、游戏里显示名相同的同一个怪物，所以算一行。
        public List<MonsterRow> Rows=new List<MonsterRow>();
        // 用户改过的行名称：键 = 行关键字（地图/区域 + 怪物基名），值 = 显示名称。保存在工具旁的 monster_aliases.txt。
        public Dictionary<string,string> Aliases=new Dictionary<string,string>();
        // 怪物图鉴（handbook.txt）里记录的怪物所在地图：没有场景记录、npcmap 也没有时的最后一道来源
        public Dictionary<int,string> HandbookMaps=new Dictionary<int,string>();
        // drop_npc_id.txt 的 npcmap 列是策划记录的怪物所在区域；服务端文本被机翻成了英文，这里对照回中文（取与场景地图名一致的说法）
        public static readonly Dictionary<string,string> AreaNames=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase){
            {"Bichon Mining Area","矿区"},{"Bichon Province","比奇省"},{"Border Village","边界村"},{"Death Valley","死亡峡谷"},{"Fugui Temple","富贵神殿"},{"Guild Territory","公会属地"},{"Mongchon","盟重省"},{"Mongchon Province","盟重省"},
            {"Netherworld Sea One","幽冥海一层"},{"Netherworld Sea Two","幽冥海二层"},{"Netherworld Sea Three","幽冥海三层"},{"Netherworld Sea Four","幽冥海四层"},{"Netherworld Sea One Two Three Four","幽冥海一二三四层"},
            {"Nine-Layer Demon Tower","九层妖塔"},{"Rainbow Demon Altar","虹魔教坛"},{"Red Moon Canyon","赤月峡谷"},{"Stone Tomb","石墓"},{"Woma Forest","沃玛森林"},{"Woma Temple","沃玛寺庙"},{"Zuma Temple","祖玛寺庙"},{"Demon Worm Cave","魔虫窟"}};
        public string AreaOf(Monster m)
        {
            string zh;if(AreaNames.TryGetValue((m.Map??"").Trim(),out zh))return zh;
            string hb;return HandbookMaps.TryGetValue(m.ID,out hb)?hb:"";
        }
        // 掉落配置签名：项号、掉落组、概率。同一行里各模板签名相同才算“同一个怪物”。
        public static string Signature(Monster m){return String.Join(";",m.Slots.OrderBy(s=>s.Number).Select(s=>s.Number+":"+s.GroupID+":"+s.Percent.ToString(CultureInfo.InvariantCulture)));}
        public static string RowKey(MonsterRow r){return (r.Place!=null?"S|"+r.Place.Map:"A|"+(r.Area??""))+"|"+r.Monster.BaseName;}
        public bool RowInSync(MonsterRow r){string sig=Signature(r.Monster);return r.Monsters.All(x=>Signature(x)==sig);}
        public void ReadAliases(string text)
        {
            foreach(var line in (text??"").Split('\n'))
            {
                var p=line.TrimEnd('\r').Split('\t');if(p.Length>=2&&p[0].Trim().Length>0&&p[1].Trim().Length>0)Aliases[p[0]]=p[1];
            }
        }
        public string AliasText()
        {
            var lines=new List<string>();
            foreach(var kv in Aliases.OrderBy(x=>x.Key,StringComparer.Ordinal))
                if(kv.Key.IndexOf('\t')<0&&kv.Value.IndexOf('\t')<0&&kv.Value.IndexOf('\r')<0&&kv.Value.IndexOf('\n')<0)lines.Add(kv.Key+"\t"+kv.Value);
            return String.Join("\r\n",lines)+"\r\n";
        }
        public void ReadHandbook(string path)
        {
            if(!File.Exists(path))return;
            try
            {
                var t=Table.Load(path);int cId=t.ColOpt("ID"),cMap=t.ColOpt("Text1");if(cId<0||cMap<0)return;
                foreach(var row in t.Rows)
                {
                    if(row.Length<=Math.Max(cId,cMap))continue;string maps=row[cMap].Trim();if(maps.Length==0)continue;
                    string first=maps.Split('、',',','，')[0].Trim();if(first.Length==0)continue;
                    foreach(string part in row[cId].Replace("\"","").Split(',')){int id;if(Int32.TryParse(part.Trim(),out id)&&id>0&&!HandbookMaps.ContainsKey(id))HandbookMaps[id]=first;}
                }
            }
            catch(Exception ex){Files.LogError(ex);}
        }
        public static string AliasPath{get{return Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"monster_aliases.txt");}}
        // ---- 组描述：工具自己的记录（drop_group.txt 没有组级的描述列），保存在工具旁的“组描述.txt”，不写进服务端文件 ----
        public Dictionary<int,string> GroupNotes=new Dictionary<int,string>();
        public static string GroupNotePath{get{return Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"组描述.txt");}}
        public void ReadGroupNotes(string text)
        {
            foreach(var line in (text??"").Split('\n'))
            {
                var p=line.TrimEnd('\r').Split('\t');int id;if(p.Length>=2&&Int32.TryParse(p[0].Trim(),out id))GroupNotes[id]=String.Join("\t",p.Skip(1));
            }
        }
        public void ApplyGroupNotes(){foreach(var kv in GroupNotes){LootGroup g;if(Groups.TryGetValue(kv.Key,out g))g.Note=kv.Value;}}
        public string GroupNoteText()
        {
            // 已加载的组以内存为准；没加载组时不能动已有记录
            if(Groups.Count>0)foreach(var g in Groups.Values){if(g.Note!=null)GroupNotes[g.ID]=g.Note;else GroupNotes.Remove(g.ID);}
            var lines=new List<string>();foreach(var kv in GroupNotes.OrderBy(x=>x.Key))if(kv.Value!=null&&kv.Value.IndexOf('\t')<0&&kv.Value.IndexOf('\r')<0&&kv.Value.IndexOf('\n')<0)lines.Add(kv.Key+"\t"+kv.Value);
            return String.Join("\r\n",lines)+"\r\n";
        }
        public void SaveGroupNotes(){try{Files.Atomic(GroupNotePath,Files.Utf8.GetBytes(GroupNoteText()));}catch(Exception ex){Files.LogError(ex);}}
        public void SetAlias(MonsterRow row,string name,bool persist)
        {
            string key=RowKey(row);if(name==null||name.Trim().Length==0)Aliases.Remove(key);else Aliases[key]=name.Trim();
            string saved;row.IsAlias=Aliases.TryGetValue(key,out saved);row.Name=row.IsAlias?saved:row.AutoName;row.SearchKey=BuildSearchKey(row);
            if(!persist)return;
            try{Files.Atomic(AliasPath,Files.Utf8.GetBytes(AliasText()));}catch(Exception ex){Files.LogError(ex);}
        }
        static string BuildSearchKey(MonsterRow r)
        {
            string full=r.Floor>0?r.MapBase+MonsterNames.Cn(r.Floor)+"层":(r.Place!=null?r.Place.Map:(r.Area??""));
            var words=r.Monsters.SelectMany(x=>new[]{x.ID.ToString(),x.InGame,x.DevName,x.OriginalName,x.Map}).Where(s=>s!=null&&s.Length>0).Distinct();
            return String.Join(" ",words)+" "+r.Name+" "+r.AutoName+" "+full+" "+r.MapBase;
        }
        // 把主模板的掉落项同步到这一行的其他模板（同名怪物保持同一份掉落）。
        // 备注保留各模板自己的原文，除非主模板的备注被手动改过；这样没变化的槽位保存时逐字节不变。
        public List<string> SyncRow(MonsterRow row)
        {
            var skipped=new List<string>();var primary=row.Monster;
            foreach(var other in row.Monsters.Where(x=>!ReferenceEquals(x,primary)))
            {
                if(other.Duplicate||other.RawIssue){skipped.Add(other.ID+"（原始行重复或含无法解析的数值，未同步）");continue;}
                var staged=new List<Slot>();
                foreach(var s in primary.Slots)
                {
                    string loaded=null;
                    if(other.OriginalRow!=null){int g0=Num(Drops.Get(other.OriginalRow,"DropGroupID"+s.Number)),c0=Num(Drops.Get(other.OriginalRow,"DropChance"+s.Number));if(g0!=0||c0!=0)loaded=Drops.Get(other.OriginalRow,"GroupName"+s.Number);}
                    staged.Add(new Slot{Number=s.Number,GroupID=s.GroupID,Percent=s.Percent,Remark=s.RemarkEdited?s.Remark:loaded,RemarkLoaded=loaded,RemarkEdited=s.RemarkEdited});
                }
                other.Slots.RaiseListChangedEvents=false;try{other.Slots.Clear();foreach(var x in staged)other.Slots.Add(x);}finally{other.Slots.RaiseListChangedEvents=true;other.Slots.ResetBindings();}
                other.Edited=true;
            }
            row.InSync=RowInSync(row);return skipped;
        }
        // 依据客户端显示名、内部名和刷怪数据生成列表行
        public void ApplyNames()
        {
            var labels=new Dictionary<Monster,MonsterLabel>();var devFloors=new Dictionary<Monster,int>();
            foreach(var m in Monsters.Values)
            {
                string inGame,dev;Names.TryGetValue(m.ID,out inGame);DevNames.TryGetValue(m.ID,out dev);
                m.InGame=inGame??"";m.DevName=dev??"";
                List<SpawnPlace> maps;if(!SpawnMaps.TryGetValue(m.ID,out maps))maps=new List<SpawnPlace>();m.Maps=maps;
                int floor=0;var fm=DevFloor.Match(m.DevName);if(fm.Success)Int32.TryParse(fm.Groups[1].Value,out floor);
                var label=MonsterNames.Build(m.InGame,m.DevName,m.OriginalName,m.Quality,m.Maps,floor);
                m.BaseName=label.Base;m.MapText=label.MapText;labels[m]=label;devFloors[m]=floor;
            }
            // 分组：有场景记录的按“场景地图名 + 怪物基名”分组；没有的按“npcmap / 图鉴区域 + 怪物基名”分组
            var groups=new Dictionary<string,Dictionary<string,List<Monster>>>();
            Action<string,Monster> addTo=(map,m)=>
            {
                string b=labels[m].Base;Dictionary<string,List<Monster>> byBase;List<Monster> l;
                if(!groups.TryGetValue(map,out byBase))groups[map]=byBase=new Dictionary<string,List<Monster>>();
                if(!byBase.TryGetValue(b,out l))byBase[b]=l=new List<Monster>();if(!l.Contains(m))l.Add(m);
            };
            foreach(var m in Monsters.Values.OrderBy(x=>x.ID))
            {
                if(m.Maps.Count>0){foreach(var p in m.Maps)addTo("S|"+p.Map,m);}
                else addTo("A|"+AreaOf(m),m);
            }
            var rows=new List<MonsterRow>();
            foreach(var pair in groups)foreach(var kv in pair.Value)
            {
                var list=kv.Value;var primary=list[0];string core=kv.Key,map=pair.Key.Substring(2);bool placed=pair.Key.StartsWith("S|",StringComparison.Ordinal);
                var r=new MonsterRow{Monsters=list,Area=placed?null:map,MapBase=map};
                if(placed)
                {
                    var p=primary.Maps.First(x=>x.Map==map);r.Place=p;r.SceneID=p.SceneID;
                    string mapBase;int floor;MonsterNames.TryFloor(p.Map,out mapBase,out floor);
                    // 九层妖塔整座塔是一个场景：层数取自内部名里的“N层高塔”
                    if(floor==0&&primary.Maps.Count==1&&devFloors[primary]>0){mapBase=p.Map;floor=devFloors[primary];}
                    r.MapBase=mapBase;r.Floor=floor;r.AutoName=MonsterNames.RowLabel(core,mapBase,floor,p.Map);
                }
                else r.AutoName=(map.Length>0?map+" ":"")+core;
                r.InSync=list.All(x=>Signature(x)==Signature(primary));
                // 没有中文名、也没有被任何场景放置：服务端里残留的其他版本怪物，默认不显示
                r.Hidden=list.All(x=>x.InGame.Length==0&&x.Maps.Count==0);
                string alias;if(Aliases.TryGetValue(RowKey(r),out alias)&&alias.Trim().Length>0){r.Name=alias.Trim();r.IsAlias=true;}else r.Name=r.AutoName;
                r.SearchKey=BuildSearchKey(r);rows.Add(r);
            }
            Rows=rows.OrderBy(rw=>rw.Place==null?(rw.Area.Length==0?2:1):0).ThenBy(rw=>rw.MapBase,StringComparer.Ordinal).ThenBy(rw=>rw.Monster.BaseName,StringComparer.Ordinal).ThenBy(rw=>rw.Floor).ThenBy(rw=>rw.ID).ToList();
            foreach(var m in Monsters.Values)
            {
                var mine=Rows.Where(r=>r.Monsters.Contains(m)).ToList();
                m.Name=mine.Count>0?mine[0].Name+(mine.Count>1?"（共"+mine.Count+"图）":""):m.BaseName;
                m.SearchKey=m.ID+" "+m.Name+" "+m.OriginalName+" "+m.InGame+" "+m.DevName+" "+m.Map+" "+String.Join(" ",m.Maps.Select(p=>p.Map))+" "+String.Join(" ",mine.Select(r=>r.Name));
            }
        }
        public void Load(string root)
        {
            Root=Path.GetFullPath(root);string folder=Path.Combine(Root,"commonconfig","setting");
            Warnings.Clear();DoodadRefs.Clear();DeletedGroups.Clear();TableRefs.Clear();TableRefDetails.Clear();ScriptRefDetails.Clear();TextRefs=null;TextScanNote="";
            // 重新加载前先记下内存里的组描述，加载后再套回去（组描述是工具自己的记录，不在服务端文件里）
            foreach(var g in Groups.Values)if(g.Note!=null)GroupNotes[g.ID]=g.Note;
            foreach(string f in new[]{"npc.txt","drop_npc_id.txt","drop_group.txt"})if(!File.Exists(Path.Combine(folder,f)))throw new Exception("所选目录不是服务端根目录：缺少 commonconfig\\setting\\"+f+"。请选择含 commonconfig 文件夹的目录。");
            Npc=Table.Load(Path.Combine(folder,"npc.txt"));Drops=Table.Load(Path.Combine(folder,"drop_npc_id.txt"));GroupsTable=Table.Load(Path.Combine(folder,"drop_group.txt"));
            foreach(var t in new[]{Drops,GroupsTable})if(!t.RoundTrip)Warnings.Add(System.IO.Path.GetFileName(t.Path)+" 含无法按原编码还原的字节，保存已被禁止；请先把该文件另存为 UTF-16 或带 BOM 的 UTF-8。");
            Monsters.Clear();Groups.Clear();ItemNames.Clear();
            foreach(string f in new[]{"item.txt","item_armor.txt"})
            {string p=Path.Combine(folder,f);if(!File.Exists(p))continue;var t=Table.Load(p);foreach(var row in t.Rows){int id=Num(t.Get(row,"ID"));if(id>0)ItemNames[id]=t.Get(row,"Name");}}
            foreach(var row in Npc.Rows)
            {int id=Num(Npc.Get(row,"TemplateID"));if(id<=0)continue;
             if(Monsters.ContainsKey(id)){Warnings.Add("npc.txt 模板ID重复，已忽略后出现的行："+id+" "+Npc.Get(row,"NameID"));continue;}
             Monsters[id]=new Monster{ID=id,OriginalName=Npc.Get(row,"NameID"),Name=Names.ContainsKey(id)?Names[id]:Npc.Get(row,"NameID"),Map="",Level=Num(Npc.Get(row,"Level")),Quality=Num(Npc.Get(row,"Quality"))};}
            foreach(var row in Drops.Rows)
            {
                int id=Num(Drops.Get(row,"NpcTemplateID"));if(id<=0)continue;Monster m;
                if(!Monsters.TryGetValue(id,out m)){m=new Monster{ID=id,Name=Names.ContainsKey(id)?Names[id]:Drops.Get(row,"npcname"),OriginalName=Drops.Get(row,"npcname"),Map=""};Monsters[id]=m;}
                if(m.OriginalRow!=null){m.Duplicate=true;Warnings.Add("drop_npc_id.txt 怪物ID重复，仅第一行可编辑："+id+" "+m.Name+"，建议修正表后重新加载。");continue;}
                m.OriginalRow=row;m.Map=Drops.Get(row,"npcmap");
                for(int i=1;i<=128;i++)
                {
                    string gs=Drops.Get(row,"DropGroupID"+i),cs=Drops.Get(row,"DropChance"+i);int group=Num(gs),chance=Num(cs);
                    // 含无法解析/负数数值的行禁止编辑，避免保存时把原值静默改成 0。
                    if((gs.Trim().Length>0&&(!IsInt(gs)||group<0))||(cs.Trim().Length>0&&(!IsInt(cs)||chance<0))){m.RawIssue=true;Warnings.Add("drop_npc_id.txt 怪物 "+id+" 槽"+i+" 含无法解析的数值（组='"+gs+"' 概率='"+cs+"'），该怪物禁止编辑。");continue;}
                    if(group!=0||chance!=0)m.Slots.Add(new Slot{Number=i,GroupID=group,Percent=chance/10000m,Remark=Drops.Get(row,"GroupName"+i),RemarkLoaded=Drops.Get(row,"GroupName"+i)});
                }
            }
            foreach(var row in GroupsTable.Rows)
            {
                int id=Num(GroupsTable.Get(row,"DropGroupID"));if(id<=0)continue;LootGroup g;
                if(!Groups.TryGetValue(id,out g)){g=new LootGroup{ID=id,Enabled=Num(GroupsTable.Get(row,"Enabled"))!=0,ByLevel=Num(GroupsTable.Get(row,"ModChanceByLevel"))!=0,RandomDur=Num(GroupsTable.Get(row,"RandomDur"))!=0};Groups[id]=g;}
                var it=new LootItem{ItemID=Num(GroupsTable.Get(row,"Item")),Weight=Num(GroupsTable.Get(row,"Weight")),Min=Num(GroupsTable.Get(row,"CountMin")),Max=Num(GroupsTable.Get(row,"CountMax")),Description=GroupsTable.Get(row,"desc"),OriginalRow=row};
                it.ItemName=ItemName(it.ItemID);g.Items.Add(it);
                if(!IsInt(GroupsTable.Get(row,"Item"))||it.ItemID<0||!IsInt(GroupsTable.Get(row,"Weight"))||it.Weight<0||!IsInt(GroupsTable.Get(row,"CountMin"))||it.Min<0||!IsInt(GroupsTable.Get(row,"CountMax"))||it.Max<0){g.RawIssue=true;Warnings.Add("drop_group.txt 组 "+id+" 含无法解析或为负的数值（物品/权重/数量），该组禁止编辑。");}
            }
            ScanTableRefs(folder);
            try
            {
                var ids=new HashSet<int>(Monsters.Keys);var spawns=SceneSpawns.Load(Root,ids);
                SpawnMaps=spawns.ByMonster;SpawnNote=spawns.Note;
            }
            catch(Exception ex){SpawnMaps=new Dictionary<int,List<SpawnPlace>>();SpawnNote="读取刷怪数据失败："+ex.Message;Files.LogError(ex);}
            try{ReadHandbook(Path.Combine(folder,"handbook.txt"));}catch(Exception ex){Files.LogError(ex);}
            ApplyNames();ApplyGroupNotes();
        }
        void ScanTableRefs(string folder)
        {
            var skip=new HashSet<string>(StringComparer.OrdinalIgnoreCase){Path.Combine(folder,"drop_group.txt"),Path.Combine(folder,"drop_npc_id.txt")};
            try
            {
                foreach(string file in Directory.GetFiles(folder,"*.txt"))
                {
                    if(skip.Contains(file)||!Path.GetExtension(file).Equals(".txt",StringComparison.OrdinalIgnoreCase))continue;string header;try{header=Files.ReadHeader(file);}catch{continue;}
                    if(header==null||!header.Split('\t').Any(IsGroupColumn))continue;string tn=Path.GetFileName(file);
                    try
                    {
                        var t=Table.Load(file);var cols=new List<int>();for(int i=0;i<t.Header.Length;i++)if(IsGroupColumn(t.Header[i]))cols.Add(i);
                        for(int r=0;r<t.Rows.Count;r++)foreach(int c in cols)
                        {
                            var row=t.Rows[r];if(c>=row.Length)continue;string v=row[c].Trim();if(!IsInt(v))continue;int g=Num(v);if(g<=0)continue;
                            Dictionary<string,int> d;if(!TableRefs.TryGetValue(g,out d))TableRefs[g]=d=new Dictionary<string,int>();int n;d.TryGetValue(tn,out n);d[tn]=n+1;
                            TableRefDetails.Add(new ExtRef{GroupID=g,Table=tn,Column=t.Header[c],Row=row.Length>0?row[0]:"",Where="第"+(r+2)+"行"});
                        }
                    }
                    catch(Exception ex){Warnings.Add("统计 "+tn+" 对掉落组的引用失败："+ex.Message);}
                }
            }
            catch(Exception ex){Warnings.Add("扫描其他表的掉落组引用失败："+ex.Message);}
            foreach(var r in TableRefDetails)if(r.Table.Equals("doodad_drop_data.txt",StringComparison.OrdinalIgnoreCase)){int n;DoodadRefs.TryGetValue(r.GroupID,out n);DoodadRefs[r.GroupID]=n+1;}
        }
        // 扫描 commonconfig/globalconfig 下的脚本与文本：统计已定义掉落组 ID 作为独立数字出现的文件；并记录脚本中 "DropGroup" 相关行的引用。
        public void ScanTextRefs()
        {
            var sw=Stopwatch.StartNew();var found=new Dictionary<int,List<string>>();var script=new List<ExtRef>();int notes=0,scanned=0;long bytes=0;
            string folder=Path.Combine(Root,"commonconfig","setting");var skip=new HashSet<string>(StringComparer.OrdinalIgnoreCase){Path.Combine(folder,"drop_group.txt"),Path.Combine(folder,"drop_npc_id.txt")};var tables=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            try{foreach(string file in Directory.GetFiles(folder,"*.txt")){if(skip.Contains(file)||!Path.GetExtension(file).Equals(".txt",StringComparison.OrdinalIgnoreCase))continue;string header=null;try{header=Files.ReadHeader(file);}catch{}if(header!=null&&header.Split('\t').Any(IsGroupColumn))tables.Add(file);}}catch{notes++;}
            var defined=new HashSet<int>(Groups.Keys);
            var re=new Regex(@"(?<![0-9A-Za-z_.])([0-9]{3,10})(?![0-9A-Za-z_.])",RegexOptions.Compiled);var scriptLine=new Regex("DropGroup",RegexOptions.IgnoreCase|RegexOptions.Compiled);
            foreach(string rootDir in new[]{Path.Combine(Root,"commonconfig"),Path.Combine(Root,"globalconfig")})
            {
                if(!Directory.Exists(rootDir))continue;string[] list;try{list=Directory.GetFiles(rootDir,"*",SearchOption.AllDirectories);}catch{notes++;continue;}
                foreach(string file in list)
                {
                    string ext=Path.GetExtension(file).ToLowerInvariant();if(ext!=".lua"&&ext!=".txt"&&ext!=".xml"&&ext!=".ini"&&ext!=".json"&&ext!=".csv")continue;
                    if(skip.Contains(file)||tables.Contains(file))continue;
                    long len;try{len=new FileInfo(file).Length;}catch{continue;}if(len>80*1024*1024){notes++;continue;}
                    string text;try{text=Files.ReadTextLoose(file);}catch{notes++;continue;}
                    scanned++;bytes+=len;var hit=new HashSet<int>();
                    foreach(Match m in re.Matches(text)){int v;if(Int32.TryParse(m.Groups[1].Value,out v)&&defined.Contains(v))hit.Add(v);}
                    string rel=file.Substring(Root.Length).TrimStart('\\');foreach(int v in hit){List<string> l;if(!found.TryGetValue(v,out l))found[v]=l=new List<string>();l.Add(rel);}
                    if(ext!=".lua"&&ext!=".ini"&&ext!=".xml")continue;
                    int ln=0;foreach(string raw in text.Split('\n'))
                    {
                        ln++;if(!scriptLine.IsMatch(raw))continue;
                        foreach(Match m in re.Matches(raw)){int v;if(Int32.TryParse(m.Groups[1].Value,out v)&&v>=100)script.Add(new ExtRef{GroupID=v,Table=Path.GetFileName(file),Column="脚本",Row=raw.Trim(),Where="第"+ln+"行"});}
                    }
                }
            }
            TextRefs=found;ScriptRefDetails=script;sw.Stop();
            TextScanNote=String.Format("脚本/文本扫描 {0} 个文件 {1:F1}MB 用时 {2:F1}s",scanned,bytes/1048576.0,sw.Elapsed.TotalSeconds)+(notes>0?"；"+notes+" 项未能扫描":"");
        }
        public LootGroup NewGroup(int cloneID)
        {
            long next=Groups.Count==0?100000L:(long)Groups.Keys.Max()+1L;int id=next>Int32.MaxValue-1000?Int32.MaxValue-1000:(int)next;while(Groups.ContainsKey(id))id++;
            var g=new LootGroup{ID=id,Enabled=true,ByLevel=true,Edited=true};LootGroup old;
            if(Groups.TryGetValue(cloneID,out old)){g.Enabled=old.Enabled;g.ByLevel=old.ByLevel;g.RandomDur=old.RandomDur;foreach(var x in old.Items)g.Items.Add(new LootItem{ItemID=x.ItemID,ItemName=x.ItemName,Description=x.Description,Weight=x.Weight,Min=x.Min,Max=x.Max,OriginalRow=x.OriginalRow==null?null:(string[])x.OriginalRow.Clone()});}
            else{int item=301;if(!ItemNames.ContainsKey(301)){item=0;foreach(int k in ItemNames.Keys)if(k>100&&(item==0||k<item))item=k;}
                var first=new LootItem{ItemID=item,Weight=1,Min=1,Max=1};first.ItemName=ItemName(item);first.Description=ItemName(item);g.Items.Add(first);}
            Groups[id]=g;return g;
        }
        public int ReferenceCount(int id){return Monsters.Values.Count(m=>m.Slots.Any(s=>s.GroupID==id));}
        public int DoodadCount(int id){int n;return DoodadRefs.TryGetValue(id,out n)?n:0;}
        public int RefTotal(int id){return ReferenceCount(id)+DoodadCount(id);}
        public int TextRefCount(int id){List<string> l;return TextRefs!=null&&TextRefs.TryGetValue(id,out l)?l.Count:0;}
        public string RefSource(int id)
        {
            var parts=new List<string>();int mon=ReferenceCount(id);if(mon>0)parts.Add("怪物 "+mon+" 只");int dd=DoodadCount(id);if(dd>0)parts.Add("物件 "+dd+" 处");
            Dictionary<string,int> d;if(TableRefs.TryGetValue(id,out d))foreach(var kv in d)parts.Add(kv.Key+" "+kv.Value+" 处");int tx=TextRefCount(id);if(tx>0)parts.Add("脚本/文本 "+tx+" 个文件");
            return parts.Count==0?"无引用":String.Join("，",parts);
        }
        public class MissingRef{public int MonsterID;public string MonsterName;public int Slot;public int GroupID;public decimal Percent;}
        public List<MissingRef> ListMissing(){var list=new List<MissingRef>();foreach(var m in Monsters.Values)foreach(var s in m.Slots)if(s.GroupID>0&&!Groups.ContainsKey(s.GroupID))list.Add(new MissingRef{MonsterID=m.ID,MonsterName=m.Name,Slot=s.Number,GroupID=s.GroupID,Percent=s.Percent});list.Sort((a,b)=>a.MonsterID!=b.MonsterID?a.MonsterID.CompareTo(b.MonsterID):a.Slot.CompareTo(b.Slot));return list;}
        public int CleanMissing(){int n=0;foreach(var m in Monsters.Values){if(m.Duplicate||m.RawIssue)continue;var bad=m.Slots.Where(s=>s.GroupID>0&&!Groups.ContainsKey(s.GroupID)).ToList();if(bad.Count==0)continue;m.Slots.RaiseListChangedEvents=false;try{foreach(var s in bad)m.Slots.Remove(s);}finally{m.Slots.RaiseListChangedEvents=true;m.Slots.ResetBindings();}m.Edited=true;n+=bad.Count;}return n;}
        public List<ExtRef> ExternalMissing(){var list=new List<ExtRef>();foreach(var r in TableRefDetails)if(!Groups.ContainsKey(r.GroupID))list.Add(r);foreach(var r in ScriptRefDetails)if(!Groups.ContainsKey(r.GroupID))list.Add(r);return list;}
        public List<Monster> MonstersForGroup(int id){return Monsters.Values.Where(m=>m.Slots.Any(s=>s.GroupID==id)).OrderBy(m=>m.ID).ToList();}
        public List<LootGroup> GroupsForItem(int item){return Groups.Values.Where(g=>g.Items.Any(x=>x.ItemID==item)).OrderBy(g=>g.ID).ToList();}
        // 未引用组：没有怪物、物件，也没有 setting 目录下任何其他表引用。
        public List<LootGroup> OrphanGroups(){var used=new HashSet<int>(TableRefs.Keys);foreach(var m in Monsters.Values)foreach(var s in m.Slots)if(s.GroupID>0)used.Add(s.GroupID);return Groups.Values.Where(g=>!used.Contains(g.ID)).OrderBy(g=>g.ID).ToList();}
        public string DeleteGroups(List<int> ids,bool ignoreText)
        {
            var blocked=new List<string>();
            foreach(int id in ids.Distinct())
            {
                LootGroup g;if(!Groups.TryGetValue(id,out g))continue;
                if(RefTotal(id)>0||TableRefs.ContainsKey(id)){blocked.Add(id+"（被怪物/物件/其他表引用）");continue;}
                if(!ignoreText&&TextRefCount(id)>0){blocked.Add(id+"（ID 出现在 "+TextRefCount(id)+" 个脚本/文本文件中）");continue;}
                Groups.Remove(id);DeletedGroups.Add(id);
            }
            return blocked.Count>0?"未删除："+String.Join("、",blocked):"";
        }
        public string DeleteGroups(List<int> ids){return DeleteGroups(ids,false);}
        public string ExportCsv()
        {
            var sb=new StringBuilder("怪物ID,怪物名称,游戏显示名,内部名,项号,掉落组ID,触发概率%,组描述,组名备注,组内物品（ID:名称 权重 数量）\r\n");
            foreach(var m in Monsters.Values.OrderBy(x=>x.ID))foreach(var s in m.Slots.OrderBy(x=>x.Number))
            {LootGroup g;bool has=Groups.TryGetValue(s.GroupID,out g);string desc=has?(g.Description??""):"",its=has?String.Join("；",g.Items.Select(x=>x.ItemID+":"+ItemName(x.ItemID)+" "+x.Weight+" "+x.Min+"~"+x.Max)):"";
             sb.Append(m.ID+","+Csv(m.Name)+","+Csv(m.InGame)+","+Csv(m.DevName)+","+s.Number+","+s.GroupID+","+s.Percent.ToString("0.####",CultureInfo.InvariantCulture)+","+Csv(desc)+","+Csv(s.Remark)+","+Csv(its)+"\r\n");}
            return sb.ToString();
        }
        // 单元格若以 = + - @ 开头，Excel 会当作公式执行；前置制表符避免。重新导入时只取 ID/概率列，不受影响。
        static string Csv(string s){s=s??"";if(s.Length>0&&"=+-@".IndexOf(s[0])>=0)s="\t"+s;return s.Contains(",")||s.Contains("\"")||s.Contains("\r")||s.Contains("\n")?"\""+s.Replace("\"","\"\"")+"\"":s;}
        internal static List<string> SplitCsv(string line){var parts=new List<string>();var sb=new StringBuilder();bool q=false;for(int i=0;i<line.Length;i++){char c=line[i];if(q){if(c=='\"'){if(i+1<line.Length&&line[i+1]=='\"'){sb.Append('\"');i++;}else q=false;}else sb.Append(c);}else{if(c=='\"')q=true;else if(c==','){parts.Add(sb.ToString());sb.Length=0;}else sb.Append(c);}}parts.Add(sb.ToString());return parts;}
        public class ImportResult{public int Changed,Added,Removed;public List<string> Errors=new List<string>();}
        public ImportResult ImportCsv(string path)
        {
            var r=new ImportResult();string text=Files.Decode(File.ReadAllBytes(path)).Replace("\r\n","\n").Replace('\r','\n');var lines=text.Split('\n');if(text.EndsWith("\n"))lines=lines.Take(lines.Length-1).ToArray();
            int cMid=0,cSlot=1,cGroup=2,cPct=3,cRemark=-1;bool headerSeen=false;
            if(lines.Length>0){var first=SplitCsv(lines[0]);bool isHeader=false;foreach(var c in first)if(c.Trim()=="怪物ID"){isHeader=true;break;}
                if(isHeader){headerSeen=true;for(int i=0;i<first.Count;i++){var name=first[i].Trim();if(name=="怪物ID")cMid=i;else if(name=="项号")cSlot=i;else if(name=="掉落组ID")cGroup=i;else if(name=="组名备注")cRemark=i;else if(cPct==3&&name.Contains("概率"))cPct=i;}}}
            for(int li=headerSeen?1:0;li<lines.Length;li++)
            {string line=lines[li];if(line.Trim().Length==0)continue;List<string> p;try{p=SplitCsv(line);}catch{r.Errors.Add("第"+(li+1)+"行无法解析。");continue;}
             if(p.Count<=cPct){r.Errors.Add("第"+(li+1)+"行列数不足。");continue;}
             int mid,slotNo,gid;
             if(!Int32.TryParse(p[cMid].Trim(),out mid)||!Int32.TryParse(p[cSlot].Trim(),out slotNo)){r.Errors.Add("第"+(li+1)+"行怪物ID或项号无效。");continue;}
             Monster m;if(!Monsters.TryGetValue(mid,out m)){r.Errors.Add("第"+(li+1)+"行怪物不存在："+mid);continue;}
             if(m.Duplicate){r.Errors.Add("第"+(li+1)+"行怪物存在重复行，禁止修改："+mid);continue;}
             if(m.RawIssue){r.Errors.Add("第"+(li+1)+"行怪物原始数据含无法解析的数值，禁止修改："+mid);continue;}
             if(!Int32.TryParse(p[cGroup].Trim(),out gid)||gid<0){r.Errors.Add("第"+(li+1)+"行掉落组ID无效。");continue;}
             if(gid>0&&!Groups.ContainsKey(gid)){r.Errors.Add("第"+(li+1)+"行掉落组不存在："+gid);continue;}
             decimal pct;if(!Decimal.TryParse(p[cPct].Trim(),NumberStyles.Float,CultureInfo.InvariantCulture,out pct)||pct<0||pct>100||pct*10000m!=Decimal.Truncate(pct*10000m)){r.Errors.Add("第"+(li+1)+"行概率无效（0~100，最多4位小数）。");continue;}
             string remark=cRemark>=0&&p.Count>cRemark?p[cRemark].TrimStart('\t'):null;
             var s=m.Slots.FirstOrDefault(x=>x.Number==slotNo);
             if(gid==0){if(s==null){r.Errors.Add("第"+(li+1)+"行项号不存在，无法删除："+mid+" 槽"+slotNo);continue;}m.Slots.Remove(s);m.Edited=true;r.Removed++;r.Changed++;continue;}
             if(s==null){if(slotNo<1||slotNo>128||m.Slots.Any(x=>x.Number==slotNo)){r.Errors.Add("第"+(li+1)+"行项号无效："+slotNo);continue;}m.Slots.Add(new Slot{Number=slotNo,GroupID=gid,Percent=pct,Remark=remark});m.Edited=true;r.Added++;r.Changed++;continue;}
             if(s.GroupID!=gid||s.Percent!=pct){s.GroupID=gid;s.Percent=pct;if(remark!=null)s.Remark=remark;m.Edited=true;r.Changed++;}
             else if(remark!=null&&remark!=s.Remark){s.Remark=remark;m.Edited=true;r.Changed++;}
            }
            return r;
        }
        public void CopyDrops(int sourceID,int targetID,bool independent)
        {
            Monster source,target;
            if(!Monsters.TryGetValue(sourceID,out source)||!Monsters.TryGetValue(targetID,out target))throw new Exception("来源或目标怪物不存在。");
            if(sourceID==targetID)throw new Exception("来源与目标不能是同一个怪物。");
            if(target.Duplicate||target.RawIssue)throw new Exception("目标怪物的原始行存在重复或无法解析的数值，禁止修改，请先修正表。");
            if(source.Slots.Count==0)throw new Exception("来源怪物尚未设置掉落，请选择已有掉落设置的怪物。");
            if(source.Slots.Count>128||source.Slots.Select(entry=>entry.Number).Distinct().Count()!=source.Slots.Count)throw new Exception("来源掉落项重复或超过128项。");
            var missing=source.Slots.Where(entry=>!Groups.ContainsKey(entry.GroupID)).Select(entry=>entry.GroupID).Distinct().ToList();
            if(missing.Count>0)throw new Exception("来源怪物引用了未定义的组，请先修复再复用："+String.Join("、",missing));
            if(source.Slots.Any(entry=>entry.Number<1||entry.Number>128||entry.Percent<0||entry.Percent>100||entry.Percent*10000m!=Decimal.Truncate(entry.Percent*10000m)))throw new Exception("来源怪物存在无效概率或项号，请先修正。");
            var map=new Dictionary<int,int>();var created=new List<int>();var staged=new List<Slot>();
            try
            {
                foreach(var entry in source.Slots)
                {
                    int id=entry.GroupID;
                    if(independent){if(!map.ContainsKey(id)){var clone=NewGroup(id);created.Add(clone.ID);map[id]=clone.ID;}id=map[id];}
                    staged.Add(new Slot{Number=entry.Number,GroupID=id,Percent=entry.Percent,Remark=entry.Remark,RemarkLoaded=entry.Remark});
                }
            }
            catch{foreach(int id in created)Groups.Remove(id);throw;}
            target.Slots.RaiseListChangedEvents=false;
            try{target.Slots.Clear();foreach(var entry in staged)target.Slots.Add(entry);target.Edited=true;}
            finally{target.Slots.RaiseListChangedEvents=true;target.Slots.ResetBindings();}
        }
        public bool TryGroup(int id,out LootGroup group,out string message)
        {
            group=null;message="";
            if(id<=0){message="当前项尚未选择掉落组。请先在「全部掉落组」中新建一个组，再将新组ID填到当前项。";return false;}
            if(!Groups.TryGetValue(id,out group)){message="掉落组 "+id+" 在 drop_group.txt 中没有定义。\r\n这可能是原表中的缺失引用，或是刚填写的ID。\r\n请改为已有组ID，或在「全部掉落组」新建组后填写新ID。工具不会自动补造物品。";return false;}
            return true;
        }
        public int MissingReferences(){return Monsters.Values.Sum(m=>m.Slots.Count(s=>s.GroupID>0&&!Groups.ContainsKey(s.GroupID)));}
        public void Validate()
        {
            foreach(var t in new[]{Drops,GroupsTable})
                if(t!=null&&!t.RoundTrip)throw new Exception(System.IO.Path.GetFileName(t.Path)+" 含无法按原编码还原的字节，写回时会被改写。为避免破坏原文件，已禁止保存。\r\n请先用文本编辑器把该文件另存为 UTF-16 或带 BOM 的 UTF-8，再重新加载。");
            foreach(var m in Monsters.Values.Where(m=>m.Edited))
            {
                if(m.Duplicate)throw new Exception("怪物 "+m.ID+" 在 drop_npc_id.txt 中有重复行，不能保存；请先修正表。");
                if(m.RawIssue)throw new Exception("怪物 "+m.ID+" 的原始行含无法解析的数值，不能保存；请先手工修正 drop_npc_id.txt。");
                if(m.Slots.Count>128||m.Slots.Select(s=>s.Number).Distinct().Count()!=m.Slots.Count)throw new Exception("怪物 "+m.ID+" 掉落项重复或超出128项。");
                foreach(var s in m.Slots){if(s.Number<1||s.Number>128||s.Percent<0||s.Percent>100||s.Percent*10000m!=Decimal.Truncate(s.Percent*10000m))throw new Exception("怪物 "+m.ID+" 的概率应为0~100%，最多4位小数。");if(s.GroupID<=0||!Groups.ContainsKey(s.GroupID))throw new Exception("怪物 "+m.ID+" 的掉落组 "+s.GroupID+" 不存在。请新建组或删除这条空项。");if(s.Remark!=null&&(s.Remark.IndexOf('\t')>=0||s.Remark.IndexOf('\r')>=0||s.Remark.IndexOf('\n')>=0))throw new Exception("怪物 "+m.ID+" 的组名备注不能含制表符或换行。");}
            }
            foreach(var g in Groups.Values.Where(g=>g.Edited))
            {
                if(g.RawIssue)throw new Exception("掉落组 "+g.ID+" 的原始行含无法解析的数值，不能保存；请先手工修正 drop_group.txt。");
                // 组描述会作为新掉落项的备注写进怪物表，所以必须是单行
                if((g.Note??"").IndexOfAny(new[]{'\t','\r','\n'})>=0)throw new Exception("掉落组 "+g.ID+" 的组描述不能含制表符或换行。");
                if(g.Items.Count<1||g.Items.Count>64)throw new Exception("掉落组 "+g.ID+" 需有1~64项，停止掉落可取消启用。");
                long total=0;foreach(var x in g.Items){if((x.Description??"").IndexOfAny(new[]{'\t','\r','\n'})>=0)throw new Exception("描述不能含制表符或换行。");if(!ItemNames.ContainsKey(x.ItemID))throw new Exception("组 "+g.ID+" 的物品ID不存在："+x.ItemID);if(x.Weight<0||x.Min<1||x.Max<x.Min)throw new Exception("组 "+g.ID+" 的权重须非负、数量至少1，最大数量不能小于最小数量。");total+=x.Weight;}
                if(total<=0||total>Int32.MaxValue)throw new Exception("组 "+g.ID+" 权重总和须大于0且不超过2147483647。");
            }
        }
        public List<SaveFile> Plan()
        {
            Validate();var files=new List<SaveFile>();
            if(Groups.Values.Any(g=>g.Edited)||DeletedGroups.Count>0)
            {
                var rows=new List<string[]>();var eols=new List<string>();var done=new HashSet<int>();
                for(int ri=0;ri<GroupsTable.Rows.Count;ri++)
                {
                    var row=GroupsTable.Rows[ri];int id=Num(GroupsTable.Get(row,"DropGroupID"));string eol=GroupsTable.Eol(ri+1);if(DeletedGroups.Contains(id))continue;LootGroup g;
                    if(Groups.TryGetValue(id,out g)&&g.Edited){if(done.Add(id))foreach(var gr in GroupRows(g)){rows.Add(gr);eols.Add(eol);}}
                    else{rows.Add(row);eols.Add(eol);}
                }
                foreach(var g in Groups.Values.Where(g=>g.Edited&&!done.Contains(g.ID)))foreach(var gr in GroupRows(g)){rows.Add(gr);eols.Add(GroupsTable.Newline);}
                if(rows.Count==0)throw new Exception("不能删除全部掉落组。");
                byte[] b=GroupsTable.Bytes(rows,eols);if(Files.Hash(b)!=GroupsTable.OriginalHash)files.Add(new SaveFile{Path=GroupsTable.Path,Hash=GroupsTable.OriginalHash,Data=b,Label="掉落组物品、数量及权重"});
            }
            if(Monsters.Values.Any(m=>m.Edited))
            {
                var rows=Drops.Rows.Select(r=>(string[])r.Clone()).ToList();
                foreach(var m in Monsters.Values.Where(m=>m.Edited))
                {
                    int idx=Drops.Rows.FindIndex(r=>Num(Drops.Get(r,"NpcTemplateID"))==m.ID);var row=idx>=0?Drops.Pad(rows[idx]):new string[Drops.Header.Length];if(idx>=0)rows[idx]=row;
                    var original=m.OriginalRow;
                    if(original==null){for(int i=0;i<row.Length;i++)row[i]="0";Drops.Set(row,"NpcTemplateID",m.ID.ToString());Drops.Set(row,"npcname",m.OriginalName??"");Drops.Set(row,"npcmap",m.Map??"");}
                    // 只改写发生变化的槽位：未变的槽位（含组名备注）保留原始单元格，保证无变化的编辑逐字节不变。
                    var old=new Dictionary<int,string[]>();
                    if(original!=null)for(int i=1;i<=128;i++){string g0=Drops.Get(original,"DropGroupID"+i),c0=Drops.Get(original,"DropChance"+i);if(Num(g0)!=0||Num(c0)!=0)old[i]=new[]{g0,c0,Drops.Get(original,"GroupName"+i)};}
                    var kept=new HashSet<int>();
                    foreach(var s in m.Slots)
                    {
                        string[] o;kept.Add(s.Number);string chance=Decimal.ToInt32(s.Percent*10000m).ToString();
                        if(original!=null&&old.TryGetValue(s.Number,out o)&&Num(o[0])==s.GroupID&&o[1].Trim()==chance&&s.Remark==s.RemarkLoaded)continue;
                        Drops.Set(row,"DropChance"+s.Number,chance);Drops.Set(row,"DropGroupID"+s.Number,s.GroupID.ToString());
                        // 备注未被改动却换了组：换成新组的描述；用户填写过的备注原样写入。
                        string remark=s.Remark;if(remark==null||(remark==s.RemarkLoaded&&original!=null&&(!old.TryGetValue(s.Number,out o)||Num(o[0])!=s.GroupID)))remark=Groups[s.GroupID].Description??"";
                        Drops.Set(row,"GroupName"+s.Number,remark);
                    }
                    foreach(int n0 in old.Keys)if(!kept.Contains(n0)){Drops.Set(row,"DropChance"+n0,"0");Drops.Set(row,"DropGroupID"+n0,"0");Drops.Set(row,"GroupName"+n0,"0");}
                }
                byte[] b=Drops.Bytes(rows);if(Files.Hash(b)!=Drops.OriginalHash)files.Add(new SaveFile{Path=Drops.Path,Hash=Drops.OriginalHash,Data=b,Label="怪物掉落关联与概率"});
            }
            return files;
        }
        IEnumerable<string[]> GroupRows(LootGroup g)
        {
            foreach(var x in g.Items)
            {
                var r=GroupsTable.Pad(x.OriginalRow??Enumerable.Repeat("0",GroupsTable.Header.Length).ToArray());
                foreach(var p in new Dictionary<string,string>{{"DropGroupID",g.ID.ToString()},{"Enabled",g.Enabled?"1":"0"},{"ModChanceByLevel",g.ByLevel?"1":"0"},{"RandomDur",g.RandomDur?"1":"0"},{"Item",x.ItemID.ToString()},{"Weight",x.Weight.ToString()},{"CountMin",x.Min.ToString()},{"CountMax",x.Max.ToString()},{"desc",x.Description??""}})GroupsTable.Set(r,p.Key,p.Value);yield return r;
            }
        }
        [DllImport("kernel32.dll",SetLastError=true)]static extern IntPtr OpenProcess(uint access,bool inherit,int pid);
        [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]static extern bool QueryFullProcessImageName(IntPtr h,int flags,StringBuilder name,ref int size);
        [DllImport("kernel32.dll")]static extern bool CloseHandle(IntPtr h);
        // 工具是 32 位，读不了 64 位服务端进程的 MainModule；改用可跨位数读取的 API。
        internal static string ProcessPath(Process p)
        {
            try{return p.MainModule.FileName;}catch{}
            IntPtr h=OpenProcess(0x1000,false,p.Id);if(h==IntPtr.Zero)return null;
            try{var sb=new StringBuilder(1024);int n=sb.Capacity;return QueryFullProcessImageName(h,0,sb,ref n)?sb.ToString(0,n):null;}finally{CloseHandle(h);}
        }
        public static void EnsureStopped(string root)
        {
            string prefix=Path.GetFullPath(root).TrimEnd('\\')+"\\";
            foreach(string n in new[]{"gameserver64","gameserver64_d","gmserver64","gmserver64_d","gameserver","gmserver"})
            {
                var list=Process.GetProcessesByName(n);
                foreach(var p in list)using(p)
                {
                    string exe=ProcessPath(p);
                    if(exe==null)continue;
                    if(exe.StartsWith(prefix,StringComparison.OrdinalIgnoreCase))throw new Exception("请先停止该目录下的 "+n+"，再保存配置；工具不会自动停服。");
                }
            }
        }
        public string Save(bool checkProcesses)
        {
            var plan=Plan();if(plan.Count==0)return "";if(checkProcesses)EnsureStopped(Root);
            // 先写掉落组表、后写怪物表：即使中途断电，也不会出现“怪物引用了不存在的组”。
            plan=plan.OrderBy(f=>f.Path.Equals(GroupsTable.Path,StringComparison.OrdinalIgnoreCase)?0:1).ToList();
            foreach(var f in plan)if(Files.HashFile(f.Path)!=f.Hash)throw new Exception("文件被其他程序修改，请保留当前修改记录并重新加载："+f.Path);
            string backup=Path.Combine(Root,"DropEditorBackups",DateTime.Now.ToString("yyyyMMdd-HHmmss-fff")+"-"+Guid.NewGuid().ToString("N").Substring(0,5));Directory.CreateDirectory(backup);
            var originals=plan.ToDictionary(f=>f.Path,f=>File.ReadAllBytes(f.Path));
            foreach(var f in plan){File.WriteAllBytes(Path.Combine(backup,Path.GetFileName(f.Path)),originals[f.Path]);if(Files.HashFile(f.Path)!=f.Hash)throw new Exception("备份期间文件发生变化，尚未写入："+f.Path);}
            var touched=new List<SaveFile>();
            try
            {
                foreach(var f in plan){touched.Add(f);Files.Atomic(f.Path,f.Data);if(Files.HashFile(f.Path)!=Files.Hash(f.Data))throw new Exception("写入后回读校验不一致："+f.Path);}
                File.WriteAllLines(Path.Combine(backup,"说明.txt"),plan.Select(f=>f.Path+"\t旧SHA256="+f.Hash+"\t新SHA256="+Files.Hash(f.Data)),new UTF8Encoding(true));
                File.WriteAllLines(Path.Combine(backup,"同步清单.txt"),new[]{"保存时间："+DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"),"把下列已修改文件复制到云服务器相同路径，完整重启服务端后生效：",""}.Concat(plan.Select(f=>Path.GetFileName(f.Path)+"\r\n  相对路径："+f.Path.Substring(Root.Length).TrimStart('\\')+"\r\n  新SHA256="+Files.Hash(f.Data))),new UTF8Encoding(true));
            }
            catch(Exception ex)
            {
                var errors=new List<string>();foreach(var f in touched.AsEnumerable().Reverse())try{if(Files.HashFile(f.Path)!=Files.Hash(originals[f.Path]))Files.Atomic(f.Path,originals[f.Path]);}catch(Exception e){errors.Add(e.Message);}
                throw new Exception("保存失败："+ex.Message+(errors.Count==0?"；已回滚本次写入。":"；部分恢复失败："+String.Join("；",errors))+"\r\n备份："+backup);
            }
            Load(Root);return backup;
        }
    }
    public static class ClientNames
    {
        [DllImport("StormLib.dll",CharSet=CharSet.Ansi,SetLastError=true)]static extern bool SFileOpenArchive(string path,uint priority,uint flags,out IntPtr h);
        [DllImport("StormLib.dll",CharSet=CharSet.Ansi,SetLastError=true)]static extern bool SFileOpenFileEx(IntPtr a,string name,uint scope,out IntPtr f);
        [DllImport("StormLib.dll",SetLastError=true)]static extern uint SFileGetFileSize(IntPtr f,IntPtr hi);
        [DllImport("StormLib.dll",SetLastError=true)]static extern bool SFileReadFile(IntPtr f,byte[] b,uint count,out uint read,IntPtr overlap);
        [DllImport("StormLib.dll")]static extern bool SFileCloseFile(IntPtr f);
        [DllImport("StormLib.dll")]static extern bool SFileCloseArchive(IntPtr a);
        public static string Key;
        static byte[] ReadRaw(string path,string name)
        {
            IntPtr archive;
            if(!SFileOpenArchive(path,0,0x100,out archive))
            {
                int err=Marshal.GetLastWin32Error();
                if(err==32)
                {
                    string copy=Path.Combine(Path.GetTempPath(),"dropeditor-pak-copy.pak");
                    try{File.Copy(path,copy,true);}catch(Exception ex){throw new Exception("客户端配置包被其他程序占用，且复制到临时目录失败："+ex.Message);}
                    if(!SFileOpenArchive(copy,0,0x100,out archive))throw new Exception("无法以只读方式打开客户端配置包副本："+Marshal.GetLastWin32Error());
                }
                else throw new Exception("无法以只读方式打开客户端配置包："+err);
            }
            byte[] b;try{IntPtr file;if(!SFileOpenFileEx(archive,name,0,out file))throw new Exception("配置包中没有 "+name+"。");try{uint n=SFileGetFileSize(file,IntPtr.Zero),read;if(n>32*1024*1024)throw new Exception("客户端表 "+name+" 过大，停止读取。");b=new byte[n];if(!SFileReadFile(file,b,n,out read,IntPtr.Zero)||read!=n)throw new Exception("读取客户端表 "+name+" 失败。");}finally{SFileCloseFile(file);}}finally{SFileCloseArchive(archive);}
            return b;
        }
        public static string ReadText(string path,string name,params string[] prefixes)
        {
            byte[] b=ReadRaw(path,name);string text=Files.Decode(b);bool ok=false;foreach(var p in prefixes)if(text.StartsWith(p)){ok=true;break;}
            if(!ok){byte[] encode=Convert.FromBase64String(Key),decode=new byte[256];for(int i=0;i<256;i++)decode[encode[i]]=(byte)i;for(int i=0;i<b.Length;i++)b[i]=decode[b[i]];text=Files.Decode(b);foreach(var p in prefixes)if(text.StartsWith(p)){ok=true;break;}}
            if(!ok)throw new Exception("客户端表 "+name+" 结构不受支持，读取中止。");
            return text;
        }
        // 从客户端 npc.txt 生成名称映射：ID \t 游戏显示名(DisplayName) \t 内部名(NameID)。
        // DisplayName 是玩家在游戏里看到的名字（如“僵尸01”“暗夜舞者”），NameID 是策划内部名（如“僵尸1爬行全局”）。
        public static string Read(string path)
        {
            var table=Table.FromBytes("client-npc.txt",Files.Utf8.GetBytes(ReadText(path,"npc.txt","Index\t","TemplateID\t")));
            // 按模板ID排序输出：同一客户端每次生成的文件完全相同，便于比对
            var lines=new List<KeyValuePair<int,string>>();int cDisp=table.ColOpt("DisplayName");
            foreach(var row in table.Rows)
            {
                int id=Model.Num(table.Get(row,"TemplateID"));string dev=table.Get(row,"NameID").Trim(),disp=cDisp>=0?table.Get(row,"DisplayName").Trim():"";
                if(id>0&&!String.IsNullOrWhiteSpace(dev))lines.Add(new KeyValuePair<int,string>(id,id+"\t"+(disp.Length>0?disp:dev)+"\t"+dev));
            }
            if(lines.Count<2)throw new Exception("客户端表结构不受支持，未生成名称映射。");return "ID\tDisplayName\tNameID\r\n"+String.Join("\r\n",lines.OrderBy(x=>x.Key).Select(x=>x.Value))+"\r\n";
        }
    }
    public static class ClientCheck
    {
        public class Report{public int MissingItems,EmptyIcons,MissingGroups,DiffGroups,ServerOnlyGroups,ClientOnlyGroups;public List<string> Lines=new List<string>();}
        public static Report Run(Model m,string pakPath)
        {
            var rep=new Report();var items=new Dictionary<int,string>();var icons=new Dictionary<int,string>();
            foreach(string tbl in new[]{"item.txt","item_armor.txt"})
            {var t=Table.FromBytes(tbl,Files.Utf8.GetBytes(ClientNames.ReadText(pakPath,tbl,"ID\t")));int ic=t.ColOpt("DisplayIcon");
             foreach(var row in t.Rows){int id=Model.Num(t.Get(row,"ID"));if(id<=0||items.ContainsKey(id))continue;items[id]=t.Get(row,"Name");if(ic>=0)icons[id]=t.Get(row,"DisplayIcon");}}
            var cgroups=new Dictionary<int,HashSet<int>>();
            var gt=Table.FromBytes("client-drop_group.txt",Files.Utf8.GetBytes(ClientNames.ReadText(pakPath,"drop_group.txt","DropGroupID\t")));
            foreach(var row in gt.Rows){int gid=Model.Num(gt.Get(row,"DropGroupID"));if(gid<=0)continue;HashSet<int> s;if(!cgroups.TryGetValue(gid,out s))cgroups[gid]=s=new HashSet<int>();s.Add(Model.Num(gt.Get(row,"Item")));}
            foreach(var g in m.Groups.Values)foreach(var x in g.Items)
            {if(!items.ContainsKey(x.ItemID)){rep.MissingItems++;rep.Lines.Add("掉落组 "+g.ID+" 的物品 "+x.ItemID+"（"+m.ItemName(x.ItemID)+"）在客户端物品表中不存在；掉落后客户端无法显示。");}
             else if(icons.ContainsKey(x.ItemID)&&String.IsNullOrWhiteSpace(icons[x.ItemID])){rep.EmptyIcons++;rep.Lines.Add("掉落组 "+g.ID+" 的物品 "+x.ItemID+"（"+items[x.ItemID]+"）客户端图标为空。");}}
            var refGroups=new HashSet<int>();foreach(var mon in m.Monsters.Values)foreach(var s in mon.Slots)if(s.GroupID>0)refGroups.Add(s.GroupID);
            foreach(int gid in refGroups)if(!cgroups.ContainsKey(gid)){rep.MissingGroups++;rep.Lines.Add("组 "+gid+" 被引用，但客户端掉落表副本没有该组；仅影响客户端本地预览/图鉴显示。");}
            foreach(var g in m.Groups.Values.Where(x=>cgroups.ContainsKey(x.ID)))
            {HashSet<int> c=cgroups[g.ID];var onlyS=g.Items.Select(x=>x.ItemID).Where(i=>!c.Contains(i)).ToList();var onlyC=c.Where(i=>!g.Items.Any(x=>x.ItemID==i)).ToList();
             if(onlyS.Count+onlyC.Count>0){rep.DiffGroups++;rep.Lines.Add("组 "+g.ID+" 两端物品清单不一致：服务端独有["+String.Join(",",onlyS)+"]，客户端独有["+String.Join(",",onlyC)+"]；仅影响客户端本地预览/图鉴显示。");}}
            foreach(var g in m.Groups.Values)if(!cgroups.ContainsKey(g.ID))rep.ServerOnlyGroups++;
            foreach(int gid in cgroups.Keys)if(!m.Groups.ContainsKey(gid))rep.ClientOnlyGroups++;
            return rep;
        }
    }
    public class OrphanRow{public int GroupID{get;set;}public string Summary{get;set;}public int Items{get;set;}public string Tables{get;set;}public int Text{get;set;}public string Can{get;set;}}
    public class ExtRow{public int GroupID{get;set;}public string Table{get;set;}public string Column{get;set;}public string Row{get;set;}public string Where{get;set;}}
    // 输入无效时由 Commit 抛出：DataError 已给出过提示，调用方不再重复弹窗。
    public class SilentException:Exception{}
    // 所有提示/确认的统一出口：正常运行时即 MessageBox；自动化测试模式下只记录不弹窗。
    public static class Msg
    {
        public static bool Auto;public static DialogResult AutoResult=DialogResult.Yes;public static string ForceFolder,ForceSave,ForceOpen,LastText="",LastExport;public static readonly List<string> Log=new List<string>();public static int Dialogs,Errors;
        public static DialogResult Show(IWin32Window o,string text,string caption,MessageBoxButtons buttons,MessageBoxIcon icon)
        {
            if(Auto){Dialogs++;if(icon==MessageBoxIcon.Warning||icon==MessageBoxIcon.Error)Errors++;Log.Add(caption+" | "+(text??"").Replace("\r"," ").Replace("\n"," "));return buttons==MessageBoxButtons.YesNo||buttons==MessageBoxButtons.YesNoCancel?AutoResult:DialogResult.OK;}
            return MessageBox.Show(o,text,caption,buttons,icon);
        }
        public static DialogResult Ask(IWin32Window o,string text,string caption){return Show(o,text,caption,MessageBoxButtons.YesNo,MessageBoxIcon.Question);}
        public static void Info(IWin32Window o,string text,string caption){Show(o,text,caption,MessageBoxButtons.OK,MessageBoxIcon.Information);}
    }
    public partial class EditorForm:Form
    {
        TextBox groupDescription=new TextBox{Width=430};
        Model model=new Model();TextBox rootBox=new TextBox{Width=420},search=new TextBox{Width=220},groupSearch=new TextBox{Width=110};
        DataGridView monsters=Grid(),slots=Grid(),items=Grid(),groupList=Grid();Label state=new Label{Dock=DockStyle.Bottom,AutoSize=true,Padding=new Padding(8,6,8,6)},groupInfo=new Label{AutoSize=true,MaximumSize=new Size(700,0)},odds=new Label{AutoSize=true,MaximumSize=new Size(700,0)};
        DataGridView missingGrid=Grid(),extMissingGrid=Grid(),orphanGrid=Grid(),revGroups=Grid(),revMonsters=Grid();
        ComboBox groupFilter=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList};TextBox revSearch=new TextBox{Width=190};
        Label missingLabel=new Label{AutoSize=true,Margin=new Padding(3,9,3,0)},extMissingLabel=new Label{AutoSize=true,Margin=new Padding(3,9,3,0)},orphanLabel=new Label{AutoSize=true,Margin=new Padding(3,3,3,0),MaximumSize=new Size(1000,0)};
        int groupFilterLast=1,dataErrorAt=int.MinValue;
        CheckBox onlyDrop=new CheckBox{Text="仅显示有掉落的怪物",AutoSize=true,Checked=true},enabled=new CheckBox{Text="启用该组",AutoSize=true},byLevel=new CheckBox{Text="受等级差修正",AutoSize=true},random=new CheckBox{Text="随机耐久",AutoSize=true};
        // 没有中文名、也没有被任何场景放置的怪物（服务端里残留的其他版本数据）默认不显示
        CheckBox showUnplaced=new CheckBox{Text="显示未放置的英文名怪物",AutoSize=true,Checked=false};
        // “地图·怪物·层数”描述框：显示左侧选中行的名称；直接修改它就是给左侧那一行改名
        TextBox nameBox=new TextBox{Dock=DockStyle.Fill};ComboBox templateBox=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList,Width=330};Button unifyBtn;Label syncLabel=new Label{AutoSize=true,ForeColor=Color.DarkOrange,MaximumSize=new Size(1000,0)};FlowLayoutPanel syncPanel;
        // 选中怪物时显示：游戏名 / 内部名 / 服务端名 / 刷怪地图（含数量）
        Label monsterInfo=new Label{AutoSize=true,MaximumSize=new Size(1000,0),Padding=new Padding(5,2,5,3),ForeColor=Color.DarkSlateGray};
        bool binding,dirty;Monster currentMonster;MonsterRow currentRow;LootGroup currentGroup;TabControl tabs,innerTabs;string lastExport;ToolTip tips;Button clientBtn;static readonly string ToolDir=AppDomain.CurrentDomain.BaseDirectory;
        // 编辑入口：正常运行弹出对话框；自动化测试替换成直接写值的委托。返回 true 表示模型有变化。
        internal Func<Monster,Slot,bool> SlotEditor;internal Func<LootGroup,LootItem,bool> ItemEditor;internal Func<LootGroup,bool> GroupEditor;
        internal Func<MonsterRow,string> NameEditor;
        // 多模板行掉落不一致时，下拉框里的一项：显示“模板ID + 掉落摘要”
        class TemplateChoice{public Monster Monster;public MonsterRow Row;public override string ToString(){return Monster.ID+"  ｜  "+Monster.Slots.Count+" 项"+(Monster.Slots.Count>0?"："+String.Join("，",Monster.Slots.OrderBy(s=>s.Number).Take(3).Select(s=>"组"+s.GroupID+" "+s.Percent.ToString("0.####")+"%"))+(Monster.Slots.Count>3?"…":""):"");}}
        bool IsDirty{get{return dirty||model.Dirty;}}
        static DataGridView Grid()
        {
            // 所有表格：行高列宽固定，不可拖动调整
            var g=new DataGridView{Dock=DockStyle.Fill,AutoGenerateColumns=false,AllowUserToAddRows=false,AllowUserToDeleteRows=false,AllowUserToResizeColumns=false,AllowUserToResizeRows=false,SelectionMode=DataGridViewSelectionMode.FullRowSelect,MultiSelect=false,RowHeadersVisible=false,BackgroundColor=Color.White,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill};
            typeof(DataGridView).GetProperty("DoubleBuffered",BindingFlags.Instance|BindingFlags.NonPublic).SetValue(g,true,null);return g;
        }
        public EditorForm(string selectedRoot = null)
        {
            SlotEditor=DefaultSlotEditor;ItemEditor=DefaultItemEditor;GroupEditor=DefaultGroupEditor;NameEditor=DefaultNameEditor;
            Text="传永 · 怪物掉落编辑器 v"+EditorVersion.Value;Size=new Size(1250,850);MinimumSize=new Size(1050,700);StartPosition=FormStartPosition.CenterScreen;Font=new Font("Microsoft YaHei UI",9);AutoScaleMode=AutoScaleMode.Dpi;
            using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("crypto.key"))using(var r=new StreamReader(s))ClientNames.Key=r.ReadToEnd().Trim();
            var top=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(7)};top.Controls.Add(new Label{Text="服务端目录",AutoSize=true,Margin=new Padding(2,8,2,0)});top.Controls.Add(rootBox);
            Btn(top,"选择目录",()=>{string p;if(PickFolder("选择服务端根目录",rootBox.Text,out p))rootBox.Text=p;});Btn(top,"加载",LoadData);
            // 客户端目录自动查找，不用手动选文件夹；找错时用「客户端目录…」手动指定
            tips=new ToolTip{AutoPopDelay=20000};var importBtn=Btn(top,"读取客户端中文名",ImportClient);tips.SetToolTip(importBtn,"自动查找客户端目录（上次位置 → 桌面/开始菜单快捷方式 → 正在运行的客户端 → 注册表 → 磁盘扫描），\r\n读取 MMOGame\\Config\\00000.pak 里的怪物中文名");
            clientBtn=Btn(top,"客户端目录…",ChooseClientRoot);tips.SetToolTip(clientBtn,"自动查找找错时，点这里手动指定客户端根目录（含 MMOGame 文件夹）");
            Btn(top,"预览修改",Preview);Btn(top,"备份并保存",Save);Btn(top,"使用说明",()=>Msg.Info(this,Help,"使用说明"));
            tabs=new TabControl{Dock=DockStyle.Fill};var tab=new TabPage("怪物掉落");var groupsTab=new TabPage("全部掉落组");var toolsTab=new TabPage("检查与工具");tabs.TabPages.Add(tab);tabs.TabPages.Add(groupsTab);tabs.TabPages.Add(toolsTab);
            // ---- 怪物掉落页 ----
            var split=new SplitContainer{Size=new Size(1200,700),Dock=DockStyle.Fill,SplitterDistance=470,FixedPanel=FixedPanel.Panel1,Panel1MinSize=300,Panel2MinSize=380};tab.Controls.Add(split);
            var filter=new TableLayoutPanel{Dock=DockStyle.Top,AutoSize=true,ColumnCount=1,Padding=new Padding(3,3,3,0)};filter.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            filter.Controls.Add(new Label{Text="搜索名称 / 地图 / ID",AutoSize=true,Margin=new Padding(3,3,3,0)});
            search.Anchor=AnchorStyles.Left|AnchorStyles.Right;search.Margin=new Padding(3,1,3,1);filter.Controls.Add(search);
            onlyDrop.Margin=new Padding(3,1,3,1);filter.Controls.Add(onlyDrop);
            showUnplaced.Margin=new Padding(9,1,3,1);tips.SetToolTip(showUnplaced,"没有中文名、也没有被任何场景文件放置的怪物（服务端里残留的其他版本数据，如 Party Demon Tower、Frost King），默认不显示");filter.Controls.Add(showUnplaced);
            split.Panel1.Controls.Add(monsters);split.Panel1.Controls.Add(filter);
            // 名称 = “地图 怪物 层数”：同一张地图上同名的怪物模板合并成一行；游戏名、内部名放在悬浮提示和下方详情里
            Columns(monsters,new[]{"ID","Name","Level"},new[]{"怪物ID","地图 · 怪物 · 层数","等级"},new[]{true,true,true});
            monsters.Columns[0].FillWeight=58;monsters.Columns[1].FillWeight=330;monsters.Columns[2].FillWeight=42;
            monsters.ShowCellToolTips=true;
            monsters.CellToolTipTextNeeded+=(s,e)=>{if(e.RowIndex<0)return;var tr=monsters.Rows[e.RowIndex].DataBoundItem as MonsterRow;if(tr==null)return;var tm=tr.Monster;
                e.ToolTipText="显示："+tr.Name+(tr.IsAlias?"（自定义名称，右键可恢复）":"")+"\r\n游戏名："+(tm.InGame.Length>0?tm.InGame:"（客户端表中没有，暂用服务端名）")+(tm.DevName.Length>0?"\r\n内部名："+tm.DevName:"")+"\r\n服务端："+tm.OriginalName+"  ｜  等级 "+tm.Level+(tm.Quality>0?"  ｜  品质 "+tm.Quality:"")
                    +(tr.Monsters.Count>1?"\r\n同名模板 "+tr.Monsters.Count+" 个："+tr.TemplateList+(tr.InSync?"（掉落配置相同，修改同时生效）":"（掉落配置不一致）"):"")
                    +(tr.Place!=null?"\r\n刷怪地图："+tm.MapsDetail:tr.Area.Length>0?"\r\n所在区域："+tr.Area+"（来自掉落表的 npcmap 列；场景文件里没有这只怪的放置记录）":"\r\n场景文件里没有刷怪记录，也没有区域记录");};
            var right=new TableLayoutPanel{Dock=DockStyle.Fill,ColumnCount=1,RowCount=5};right.RowStyles.Add(new RowStyle(SizeType.AutoSize));right.RowStyles.Add(new RowStyle(SizeType.AutoSize));right.RowStyles.Add(new RowStyle(SizeType.Percent,100));right.RowStyles.Add(new RowStyle(SizeType.AutoSize));right.RowStyles.Add(new RowStyle(SizeType.AutoSize));split.Panel2.Controls.Add(right);
            // 按钮布局：第一行 修改/新增/删除/编辑组；第二行 复用 | 复制独立组并关联（对齐“新增掉落项”）| 地图·怪物·层数
            var tools=new TableLayoutPanel{AutoSize=true,Anchor=AnchorStyles.Left|AnchorStyles.Right|AnchorStyles.Top,ColumnCount=4,RowCount=2,Padding=new Padding(3)};
            tools.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));tools.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));tools.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));tools.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            Btn(tools,"修改所选项",EditSlot,0,0);Btn(tools,"新增掉落项",AddSlot,1,0);Btn(tools,"删除所选项",DeleteSlot,2,0);Btn(tools,"编辑所选掉落组",ShowSelectedGroup,3,0);Btn(tools,"复用其他怪物掉落",ReuseMonsterDrops,0,1);Btn(tools,"复制独立组并关联",CloneSlotGroup,1,1);
            var namePanel=new TableLayoutPanel{AutoSize=true,Anchor=AnchorStyles.Left|AnchorStyles.Right|AnchorStyles.Top,ColumnCount=2,Margin=new Padding(3)};namePanel.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));namePanel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            namePanel.Controls.Add(new Label{Text="地图·怪物·层数",AutoSize=true,Margin=new Padding(3,7,3,3)});nameBox.Margin=new Padding(3,3,3,3);namePanel.Controls.Add(nameBox);tools.Controls.Add(namePanel,2,1);tools.SetColumnSpan(namePanel,2);
            tips.SetToolTip(nameBox,"左侧选中行的“地图·怪物·层数”。直接修改这里（回车生效）或右键「修改名称…」，就是给左侧那一行改名；名称保存在工具旁的 monster_aliases.txt。");right.Controls.Add(tools,0,0);
            // 多模板行：各模板掉落一致时提示“修改同时生效”；不一致时可以下拉选择要编辑的模板，或一键统一
            syncPanel=new FlowLayoutPanel{AutoSize=true,Padding=new Padding(3,0,3,0),Visible=false};syncPanel.Controls.Add(syncLabel);syncPanel.SetFlowBreak(syncLabel,true);syncPanel.Controls.Add(templateBox);unifyBtn=Btn(syncPanel,"统一成当前显示的配置",UnifyRow);right.Controls.Add(syncPanel,0,1);
            nameBox.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter){e.Handled=true;e.SuppressKeyPress=true;Safe(ApplyNameBox);}};
            nameBox.Leave+=(s,e)=>Soft(ApplyNameBox);
            templateBox.SelectedIndexChanged+=(s,e)=>{if(binding||currentRow==null)return;var choice=templateBox.SelectedItem as TemplateChoice;if(choice==null||ReferenceEquals(choice.Monster,currentMonster))return;currentMonster=choice.Monster;Bound(()=>slots.DataSource=currentMonster.Slots);ShowMonsterInfo();Status();};
            // 掉落项表格只读、行列固定：修改一律走「修改所选项」对话框（按钮或右键），不再双击单元格
            Columns(slots,new[]{"Number","GroupID","Percent","Remark"},new[]{"项号","掉落组ID","触发概率（%）","组名备注"},new[]{true,true,true,true});
            slots.Columns[0].FillWeight=36;slots.Columns[1].FillWeight=62;slots.Columns[2].FillWeight=74;slots.Columns[3].FillWeight=140;
            slots.Columns[2].DefaultCellStyle.Format="0.####";right.Controls.Add(slots,0,2);
            var statusCol=new DataGridViewTextBoxColumn{Name="GroupStatus",HeaderText="组内容 / 状态",ReadOnly=true,SortMode=DataGridViewColumnSortMode.NotSortable,FillWeight=150};slots.Columns.Add(statusCol);
            int cGroup=slots.Columns["GroupID"].Index,cStatus=statusCol.Index;
            slots.CellFormatting+=(s,e)=>{if(e.RowIndex<0)return;var entry=slots.Rows[e.RowIndex].DataBoundItem as Slot;if(entry==null)return;LootGroup g;bool found=model.Groups.TryGetValue(entry.GroupID,out g);
                if(e.ColumnIndex==cStatus){e.Value=found?String.Join(" / ",g.Items.Take(2).Select(x=>model.ItemName(x.ItemID))):(entry.GroupID<=0?"未选择掉落组":"组不存在："+entry.GroupID);e.FormattingApplied=true;}
                if(!found&&(e.ColumnIndex==cGroup||e.ColumnIndex==cStatus))e.CellStyle.BackColor=Color.MistyRose;};
            right.Controls.Add(new Label{AutoSize=true,Padding=new Padding(5,2,5,2),ForeColor=Color.DarkSlateGray,Text="每项独立抽取，触发概率 0~100%。右键或点「修改所选项」编辑；换组且未改动备注时自动换成新组描述。\r\n只保存服务端 TXT，不同步 XLSX；服务端重启后生效。"},0,3);
            right.Controls.Add(monsterInfo,0,4);
            Action fitInfo=()=>{monsterInfo.MaximumSize=new Size(Math.Max(300,right.ClientSize.Width-12),0);};right.SizeChanged+=(s,e)=>fitInfo();
            // ---- 全部掉落组页 ----
            var gs=new SplitContainer{Size=new Size(1200,700),Dock=DockStyle.Fill,SplitterDistance=350,FixedPanel=FixedPanel.Panel1,Panel1MinSize=280,Panel2MinSize=380};groupsTab.Controls.Add(gs);
            var gf=new TableLayoutPanel{Dock=DockStyle.Top,AutoSize=true,ColumnCount=2,RowCount=2,Padding=new Padding(3,5,3,3)};gf.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));gf.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            gf.Controls.Add(new Label{Text="组ID/描述",AutoSize=true,Margin=new Padding(3,5,3,3)},0,0);
            groupSearch.Anchor=AnchorStyles.Left|AnchorStyles.Right;groupSearch.Margin=new Padding(3,1,3,1);gf.Controls.Add(groupSearch,1,0);
            gf.Controls.Add(new Label{Text="显示范围",AutoSize=true,Margin=new Padding(3,5,3,3)},0,1);
            groupFilter.Items.AddRange(new object[]{"＋新建组","全部组","仅被怪物引用","仅被物件/其他表引用","仅未引用（孤儿）"});groupFilter.SelectedIndex=1;groupFilter.Anchor=AnchorStyles.Left|AnchorStyles.Right;groupFilter.Margin=new Padding(3,1,3,1);gf.Controls.Add(groupFilter,1,1);
            gs.Panel1.Controls.Add(groupList);gs.Panel1.Controls.Add(gf);Columns(groupList,new[]{"ID","Summary","RefText","ItemCount"},new[]{"组ID","组描述","引用数","项数"},new[]{true,true,true,true});groupList.Columns[0].FillWeight=56;groupList.Columns[1].FillWeight=150;groupList.Columns[2].FillWeight=68;groupList.Columns[3].FillWeight=52;
            var detail=new TableLayoutPanel{Dock=DockStyle.Fill,ColumnCount=1,RowCount=4};detail.RowStyles.Add(new RowStyle(SizeType.AutoSize));detail.RowStyles.Add(new RowStyle(SizeType.Percent,100));detail.RowStyles.Add(new RowStyle(SizeType.AutoSize));detail.RowStyles.Add(new RowStyle(SizeType.AutoSize));gs.Panel2.Controls.Add(detail);
            var flags=new TableLayoutPanel{AutoSize=true,ColumnCount=5,RowCount=2,Padding=new Padding(3)};groupInfo.Margin=new Padding(3,3,3,0);flags.Controls.Add(groupInfo,0,0);flags.SetColumnSpan(groupInfo,5);
            flags.Controls.Add(enabled,0,1);flags.Controls.Add(byLevel,1,1);flags.Controls.Add(random,2,1);flags.Controls.Add(new Label{Text="组描述",AutoSize=true,Margin=new Padding(6,6,3,3)},3,1);groupDescription.Margin=new Padding(3,0,3,3);flags.Controls.Add(groupDescription,4,1);detail.Controls.Add(flags,0,0);
            // 物品表格只读、行列固定：增删改走右键菜单或下方按钮的对话框
            Columns(items,new[]{"ItemID","ItemName","Weight","Min","Max","Share","Description"},new[]{"物品ID","名称","权重","最少数量","最多数量","组内概率%","条目描述（desc）"},new[]{true,true,true,true,true,true,true});items.Columns[6].FillWeight=150;items.Columns[5].DefaultCellStyle.Format="0.####";detail.Controls.Add(items,0,1);
            var itools=new FlowLayoutPanel{AutoSize=true,Padding=new Padding(3)};Btn(itools,"修改所选物品",EditItem);Btn(itools,"添加物品",AddItem);Btn(itools,"删除所选物品",DeleteItem);Btn(itools,"搜索选择物品",PickItem);detail.Controls.Add(itools,0,2);odds.Margin=new Padding(5,0,3,3);detail.Controls.Add(odds,0,3);
            // ---- 检查与工具页 ----
            var toolsPanel=new TableLayoutPanel{Dock=DockStyle.Fill,ColumnCount=1,RowCount=2};toolsPanel.RowStyles.Add(new RowStyle(SizeType.AutoSize));toolsPanel.RowStyles.Add(new RowStyle(SizeType.Percent,100));toolsTab.Controls.Add(toolsPanel);
            var tbar=new FlowLayoutPanel{AutoSize=true,Padding=new Padding(3)};Btn(tbar,"客户端一致性校验",CheckClient);Btn(tbar,"导出掉落CSV",ExportCsvFile);Btn(tbar,"导入CSV修改",ImportCsvFile);toolsPanel.Controls.Add(tbar,0,0);
            var inner=new TabControl{Dock=DockStyle.Fill};var pMissing=new TabPage("缺失掉落组引用");var pOrphan=new TabPage("未引用的掉落组");var pRev=new TabPage("物品反查");inner.TabPages.Add(pMissing);inner.TabPages.Add(pOrphan);inner.TabPages.Add(pRev);toolsPanel.Controls.Add(inner,0,1);innerTabs=inner;
            // 上下堆叠的表格高度固定：分隔条不可拖动，窗口变高时多出的高度都给下面的表格。
            var ms=new SplitContainer{Size=new Size(1200,700),Dock=DockStyle.Fill,Orientation=Orientation.Horizontal,SplitterDistance=250,IsSplitterFixed=true,SplitterWidth=3,TabStop=false};
            var mBar=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(3)};mBar.Controls.Add(missingLabel);Btn(mBar,"刷新列表",RefreshMissing);Btn(mBar,"一键清理怪物表缺失引用",CleanMissingRefs);
            Columns(missingGrid,new[]{"MonsterID","Name","Slot","GroupID","Percent"},new[]{"怪物ID","名称","项号","缺失组ID","概率%"},new[]{true,true,true,true,true});ms.Panel1.Controls.Add(missingGrid);ms.Panel1.Controls.Add(mBar);
            var eBar=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(3)};eBar.Controls.Add(extMissingLabel);Btn(eBar,"复制清单",CopyExtMissing);
            Columns(extMissingGrid,new[]{"GroupID","Table","Column","Where","Row"},new[]{"缺失组ID","来源表/脚本","列","位置","行首/脚本行"},new[]{true,true,true,true,true});ms.Panel2.Controls.Add(extMissingGrid);ms.Panel2.Controls.Add(eBar);pMissing.Controls.Add(ms);
            var oBar=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(3)};Btn(oBar,"删除所选（仅可删的）",()=>DeleteOrphans(false));Btn(oBar,"忽略文本引用强制删除所选",()=>DeleteOrphans(true));Btn(oBar,"刷新（含脚本扫描）",()=>RefreshOrphans(true));oBar.SetFlowBreak(oBar.Controls[oBar.Controls.Count-1],true);oBar.Controls.Add(orphanLabel);
            pOrphan.Controls.Add(orphanGrid);pOrphan.Controls.Add(oBar);orphanGrid.MultiSelect=true;Columns(orphanGrid,new[]{"GroupID","Summary","Items","Tables","Text","Can"},new[]{"组ID","组描述","条目数","其他表引用","脚本/文本出现(文件数)","可删除"},new[]{true,true,true,true,true,true});
            var rBar=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(3)};rBar.Controls.Add(new Label{Text="物品ID或中文名",AutoSize=true,Margin=new Padding(3,6,3,3)});revSearch.Margin=new Padding(3,0,3,3);rBar.Controls.Add(revSearch);Btn(rBar,"查询",ReverseLookup);
            var revSplit=new SplitContainer{Size=new Size(1200,700),Dock=DockStyle.Fill,Orientation=Orientation.Horizontal,SplitterDistance=230,IsSplitterFixed=true,SplitterWidth=3,TabStop=false};revSplit.Panel1.Controls.Add(revGroups);revSplit.Panel2.Controls.Add(revMonsters);pRev.Controls.Add(revSplit);pRev.Controls.Add(rBar);
            Columns(revGroups,new[]{"GroupID","ItemID","ItemName","Summary","Weight"},new[]{"组ID","物品ID","物品名","组描述","权重"},new[]{true,true,true,true,true});Columns(revMonsters,new[]{"MonsterID","Name","Slot","Percent"},new[]{"怪物ID","名称","项号","触发概率%"},new[]{true,true,true,true});
            revGroups.SelectionChanged+=(s,e)=>{if(binding||revGroups.CurrentRow==null)return;ShowRevMonsters((int)revGroups.CurrentRow.Cells[0].Value);};
            Controls.Add(tabs);Controls.Add(top);Controls.Add(state);
            // ---- 事件接线：被动处理器一律走 Soft（不把异常抛进消息循环） ----
            search.TextChanged+=(s,e)=>Soft(RefreshMonsters);onlyDrop.CheckedChanged+=(s,e)=>Soft(RefreshMonsters);showUnplaced.CheckedChanged+=(s,e)=>Soft(RefreshMonsters);groupSearch.TextChanged+=(s,e)=>Soft(RefreshGroups);
            groupFilter.SelectedIndexChanged+=(s,e)=>{if(binding)return;if(groupFilter.SelectedIndex==0){binding=true;try{groupFilter.SelectedIndex=groupFilterLast;}finally{binding=false;}Safe(NewGroup);}else{groupFilterLast=groupFilter.SelectedIndex;Soft(RefreshGroups);}};
            // 右键菜单：每个列表第一项都是“修改”，对应条目直接弹出修改框
            RightClick(monsters,CtxMenu(Tuple.Create("修改名称…",(Action)RenameRow),Tuple.Create("恢复自动名称",(Action)ResetRowName),Tuple.Create("新建掉落项",(Action)AddSlot),Tuple.Create("删除：清空该怪物全部掉落",(Action)ClearSlots),Tuple.Create("复用其他怪物掉落…",(Action)ReuseMonsterDrops)));
            RightClick(slots,CtxMenu(Tuple.Create("修改所选项…",(Action)EditSlot),Tuple.Create("新建掉落项",(Action)AddSlot),Tuple.Create("删除所选项",(Action)DeleteSlot),Tuple.Create("编辑所选掉落组",(Action)ShowSelectedGroup),Tuple.Create("复制独立组并关联",(Action)CloneSlotGroup),Tuple.Create("复用其他怪物掉落…",(Action)ReuseMonsterDrops)));
            RightClick(groupList,CtxMenu(Tuple.Create("修改该组…",(Action)EditGroup),Tuple.Create("新建掉落组",(Action)NewGroup),Tuple.Create("查看引用情况…",(Action)ShowGroupRefs),Tuple.Create("删除该组",(Action)DeleteSelectedGroup)));
            RightClick(items,CtxMenu(Tuple.Create("修改所选物品…",(Action)EditItem),Tuple.Create("添加物品…",(Action)AddItem),Tuple.Create("搜索选择物品…",(Action)PickItem),Tuple.Create("删除所选物品",(Action)DeleteItem)));
            RightClick(missingGrid,CtxMenu(Tuple.Create("修改该掉落项…",(Action)EditMissingSlot),Tuple.Create("复制所选行",(Action)(()=>CopyRows(missingGrid)))));
            RightClick(extMissingGrid,CtxMenu(Tuple.Create("复制所选行",(Action)(()=>CopyRows(extMissingGrid)))));
            RightClick(orphanGrid,CtxMenu(Tuple.Create("修改该组…",(Action)EditOrphanGroup),Tuple.Create("查看引用情况…",(Action)ShowOrphanRefs),Tuple.Create("删除所选（仅可删的）",(Action)(()=>DeleteOrphans(false))),Tuple.Create("复制所选行",(Action)(()=>CopyRows(orphanGrid)))));
            RightClick(revGroups,CtxMenu(Tuple.Create("修改该物品条目…",(Action)EditRevItem),Tuple.Create("复制所选行",(Action)(()=>CopyRows(revGroups)))));
            RightClick(revMonsters,CtxMenu(Tuple.Create("修改该掉落项…",(Action)EditRevSlot),Tuple.Create("复制所选行",(Action)(()=>CopyRows(revMonsters)))));
            // 用 RowEnter 而不是 SelectionChanged：后者的触发固定滞后一步，会让右侧面板显示上一条的数据。
            monsters.RowEnter+=(s,e)=>{if(binding||e.RowIndex<0||e.RowIndex>=monsters.Rows.Count)return;var tr=monsters.Rows[e.RowIndex].DataBoundItem as MonsterRow;var m=tr==null?null:tr.Monster;
                if(ReferenceEquals(tr,currentRow)){return;}
                if(!TryCommit()){RestoreMonsterSelection();return;}currentMonster=m;currentRow=tr;if(tr!=null)tr.InSync=model.RowInSync(tr);Bound(()=>slots.DataSource=m==null?null:m.Slots);ShowMonsterInfo();UpdateRowPanel();Status();};
            groupList.RowEnter+=(s,e)=>{if(binding||e.RowIndex<0||e.RowIndex>=groupList.Rows.Count)return;var v=groupList.Rows[e.RowIndex].DataBoundItem as GroupView;var target=v==null?null:v.Group;if(ReferenceEquals(target,currentGroup))return;
                if(!TryCommit()){RestoreGroupSelection();return;}if(target!=null)SetGroup(target);};
            // 组描述只改工具自己的记录，不动首行条目的 desc；左侧组列表的“组描述”列随之联动
            groupDescription.TextChanged+=(s,e)=>{if(!binding&&currentGroup!=null){currentGroup.Description=groupDescription.Text;MarkGroup();Safe(()=>model.SaveGroupNotes());}};
            foreach(var c in new[]{enabled,byLevel,random})c.CheckedChanged+=(s,e)=>{if(!binding&&currentGroup!=null){currentGroup.Enabled=enabled.Checked;currentGroup.ByLevel=byLevel.Checked;currentGroup.RandomDur=random.Checked;MarkGroup();}};
            foreach(var grid in new[]{slots,items,groupList})grid.DataError+=OnDataError;
            FormClosing+=(s,e)=>{try{Commit();}catch(SilentException){Msg.Show(this,"当前单元格的输入无效，请先修正再退出。","未保存",MessageBoxButtons.OK,MessageBoxIcon.Warning);e.Cancel=true;return;}catch(Exception ex){e.Cancel=true;Safe(()=>{throw ex;});return;}
                if(IsDirty&&Msg.Ask(this,"有未保存的修改，直接退出？","未保存")!=DialogResult.Yes)e.Cancel=true;};
            string dir=AppDomain.CurrentDomain.BaseDirectory;for(int i=0;i<5&&dir!=null;i++,dir=Path.GetDirectoryName(dir.TrimEnd('\\')))if(File.Exists(Path.Combine(dir,"commonconfig/setting/drop_npc_id.txt"))){rootBox.Text=dir;break;}
            if (!String.IsNullOrWhiteSpace(selectedRoot)) rootBox.Text = selectedRoot;
            Shown+=(s,e)=>{if(Environment.GetEnvironmentVariable("DROP_EDITOR_NO_AUTOLOAD")=="1"){state.Text="已关闭自动加载。";return;}if(rootBox.Text.Length>0)Safe(LoadData);else state.Text="请选择服务端根目录（含 commonconfig 文件夹）。";};
            BuildSourceSyncTab();
            tabs.SelectedIndexChanged+=(s,e)=>Soft(()=>{Commit();if(tabs.SelectedIndex==1)RefreshGroups();if(tabs.SelectedIndex==2){RefreshMissing();if(orphanGrid.Rows.Count==0)RefreshOrphans(false);}});
        }
        static void Columns(DataGridView g,string[] names,string[] labels,bool[] read){for(int i=0;i<names.Length;i++)g.Columns.Add(new DataGridViewTextBoxColumn{Name=names[i],DataPropertyName=names[i],HeaderText=labels[i],ReadOnly=read[i],SortMode=DataGridViewColumnSortMode.NotSortable});}
        Button Btn(FlowLayoutPanel p,string text,Action a){var b=new Button{Text=text,AutoSize=true,Height=30,Margin=new Padding(3)};b.Click+=(s,e)=>Safe(a);p.Controls.Add(b);return b;}
        Button Btn(TableLayoutPanel p,string text,Action a,int col,int row){var b=new Button{Text=text,AutoSize=true,MinimumSize=new Size(108,30),Margin=new Padding(3)};b.Click+=(s,e)=>Safe(a);p.Controls.Add(b,col,row);return b;}
        // 统一的异常出口：复位 binding（防止一次异常后界面永久失去响应）、记录日志、单次弹窗。
        void Safe(Action a){try{a();}catch(SilentException){}catch(Exception ex){binding=false;Files.LogError(ex);Msg.Show(this,ex.Message,"操作未完成",MessageBoxButtons.OK,MessageBoxIcon.Warning);}}
        // 被动事件处理器使用：输入未完成时静默中止，其余异常经 Safe 提示，绝不抛回消息循环。
        void Soft(Action a){try{a();}catch(SilentException){}catch(Exception ex){Safe(()=>{throw ex;});}}
        void Bound(Action a){binding=true;try{a();}finally{binding=false;}}
        void OnDataError(object s,DataGridViewDataErrorEventArgs e)
        {
            e.ThrowException=false;e.Cancel=true;dataErrorAt=Environment.TickCount;
            var g=(DataGridView)s;string col=e.ColumnIndex>=0&&e.ColumnIndex<g.Columns.Count?g.Columns[e.ColumnIndex].HeaderText:"";
            string typed=g.EditingControl is TextBox?((TextBox)g.EditingControl).Text:(g.CurrentCell==null?"":Convert.ToString(g.CurrentCell.EditedFormattedValue));
            string msg="「"+col+"」不能填 '"+(typed??"")+"'。"+(g==slots&&e.ColumnIndex==slots.Columns["Percent"].Index?"请填 0~100 的数字，例如 30 或 0.5。":"请填整数。");
            if(Msg.Auto){Msg.Dialogs++;Msg.Errors++;Msg.Log.Add("输入无效 | "+msg);}else MessageBox.Show(this,msg,"输入无效",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        void Commit()
        {
            bool ok=false;try{ok=Validate()&&slots.EndEdit()&&items.EndEdit()&&groupList.EndEdit();}catch(SilentException){throw;}catch(Exception ex){Files.LogError(ex);}
            if(!ok){if(Environment.TickCount-dataErrorAt<3000)throw new SilentException();throw new Exception("当前单元格的输入无效，请先修正再继续。");}
            if(slots.DataSource!=null)BindingContext[slots.DataSource].EndCurrentEdit();if(items.DataSource!=null)BindingContext[items.DataSource].EndCurrentEdit();if(groupList.DataSource!=null)BindingContext[groupList.DataSource].EndCurrentEdit();
        }
        bool TryCommit(){try{Commit();return true;}catch(SilentException){return false;}catch(Exception ex){Safe(()=>{throw ex;});return false;}}
        // 提交失败时把高亮行拉回当前正在编辑的对象，避免“高亮的是A、右侧显示的是B”。
        void RestoreMonsterSelection(){Bound(()=>{if(currentMonster==null){monsters.ClearSelection();return;}int first=-1;for(int i=0;i<monsters.Rows.Count;i++){var tr=monsters.Rows[i].DataBoundItem as MonsterRow;if(tr==null||!tr.Monsters.Contains(currentMonster))continue;if(first<0)first=i;if(ReferenceEquals(tr,currentRow)){monsters.CurrentCell=monsters.Rows[i].Cells[0];return;}}if(first>=0)monsters.CurrentCell=monsters.Rows[first].Cells[0];else monsters.ClearSelection();});}
        void RestoreGroupSelection(){Bound(()=>{if(currentGroup==null){groupList.ClearSelection();return;}for(int i=0;i<groupList.Rows.Count;i++){var v=groupList.Rows[i].DataBoundItem as GroupView;if(v!=null&&ReferenceEquals(v.Group,currentGroup)){groupList.CurrentCell=groupList.Rows[i].Cells[0];return;}}});}
        bool PickFolder(string desc,string current,out string path){path=null;if(Msg.Auto){path=Msg.ForceFolder;return path!=null;}using(var d=new FolderBrowserDialog{Description=desc}){if(Directory.Exists(current))d.SelectedPath=current;path=d.SelectedPath;return d.ShowDialog(this)==DialogResult.OK;}}
        bool PickOpen(out string path){path=null;if(Msg.Auto){path=Msg.ForceOpen;return path!=null;}string dir=DefaultExportDir();using(var d=new OpenFileDialog{Filter="CSV文件|*.csv",Title="选择导入CSV（怪物ID,项号,掉落组ID,概率%）",InitialDirectory=Directory.Exists(dir)?dir:null}){path=d.FileName;return d.ShowDialog(this)==DialogResult.OK;}}
        // 导出的默认位置：工具所在目录下的“导出”文件夹（可用环境变量 DROP_EDITOR_EXPORT_DIR 指定）。
        public static string DefaultExportDir()
        {
            string env=Environment.GetEnvironmentVariable("DROP_EDITOR_EXPORT_DIR");if(!String.IsNullOrEmpty(env)){Directory.CreateDirectory(env);return env;}
            return Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"导出");
        }
        public void RenderPreview(string path,float scale)
        {
            if(scale!=1f){Font=new Font(Font.FontFamily,Font.Size*scale);Size=new Size((int)(Size.Width*scale),(int)(Size.Height*scale));MinimumSize=new Size((int)(MinimumSize.Width*scale),(int)(MinimumSize.Height*scale));}
            Action<string,string> shot=(file,suffix)=>{Application.DoEvents();using(var b=new Bitmap(Width,Height)){DrawToBitmap(b,new Rectangle(0,0,Width,Height));b.Save(System.IO.Path.Combine(System.IO.Path.GetDirectoryName(file),System.IO.Path.GetFileNameWithoutExtension(file)+suffix+".png"));}};
            Show();shot(path,"");
            tabs.SelectedIndex=3;shot(path,"-sync");tabs.SelectedIndex=0;
            search.Text="矿区";shot(path,"-mine");search.Text="矿区 僵尸 ";shot(path,"-zombie");search.Text="红猪妖 七层";shot(path,"-redboar");search.Text="石墓";shot(path,"-tomb");search.Text="801";
            var pvTabs=tabs;pvTabs.SelectedIndex=1;shot(path,"-groups");SelectGroup(301);shot(path,"-group301");
            pvTabs.SelectedIndex=2;RefreshMissing();RefreshOrphans(true);shot(path,"-tools");
            innerTabs.SelectedIndex=1;shot(path,"-orphans");innerTabs.SelectedIndex=2;shot(path,"-reverse");
            pvTabs.SelectedIndex=0;search.Text="";onlyDrop.Checked=false;shot(path,"-all");
            // 对话框各自截图：核对布局（按钮是否可见、表格是否被遮挡）
            Action<Form,string> shotForm=(window,suffix)=>{Application.DoEvents();using(var b=new Bitmap(window.Width,window.Height)){window.DrawToBitmap(b,new Rectangle(0,0,window.Width,window.Height));b.Save(System.IO.Path.Combine(System.IO.Path.GetDirectoryName(path),System.IO.Path.GetFileNameWithoutExtension(path)+suffix+".png"));}};
            using(var dialog=new ReuseDialog(model,model.Monsters[1092])){dialog.Show(this);shotForm(dialog,"-reuse-dialog");dialog.Close();}
            var demoMonster=model.Monsters.Values.First(x=>x.Slots.Count>0);var demoSlot=demoMonster.Slots.First(x=>x.GroupID>0);
            using(var dialog=new SlotEditDialog(model,demoMonster.Name+"  槽"+demoSlot.Number,demoSlot.GroupID,demoSlot.Percent,demoSlot.Remark??"")){dialog.Show(this);shotForm(dialog,"-slot-dialog");dialog.Close();}
            using(var dialog=new SlotEditDialog(model,demoMonster.Name+"  槽9",0,0m,"")){dialog.Show(this);shotForm(dialog,"-slot-dialog-new");dialog.Close();}
            using(var dialog=new ItemEditDialog(model,"组 301",301,1,1,1,model.Groups[301].Description)){dialog.Show(this);shotForm(dialog,"-item-dialog");dialog.Close();}
            using(var dialog=new GroupEditDialog(model,model.Groups[301])){dialog.Show(this);shotForm(dialog,"-group-dialog");dialog.Close();}
            using(var dialog=new GroupPickerDialog(model,301)){dialog.Show(this);shotForm(dialog,"-group-picker");dialog.Close();}
            using(var dialog=new ClientPickerDialog(new List<ClientLocator.Hit>{new ClientLocator.Hit{Dir=@"D:\应用\传奇永恒\CQYH",How="快捷方式「复古传永」"}},ToolDir)){dialog.Show(this);shotForm(dialog,"-client-picker");dialog.Close();}
            using(var exported=new ExportResultForm(System.IO.Path.Combine(DefaultExportDir(),"怪物掉落_示例.csv"),model.ExportCsv())){exported.Show(this);Application.DoEvents();using(var b=new Bitmap(exported.Width,exported.Height)){exported.DrawToBitmap(b,new Rectangle(0,0,exported.Width,exported.Height));b.Save(System.IO.Path.Combine(System.IO.Path.GetDirectoryName(path),System.IO.Path.GetFileNameWithoutExtension(path)+"-export.png"));}exported.Close();}
            Close();
        }
        void Status(){state.Text=(IsDirty?"有未保存修改 · ":"")+(model.Root??"")+"  怪物 "+model.Monsters.Count+" · 掉落组 "+model.Groups.Count+(model.DeletedGroups.Count>0?"（待删除 "+model.DeletedGroups.Count+"）":"")+" · 缺失组引用 "+model.MissingReferences()+(model.Warnings.Count>0?" · 加载警告 "+model.Warnings.Count:"")+(currentMonster==null?"":" · 当前 "+currentMonster.ID+" "+(currentRow==null?currentMonster.Name:currentRow.Name))+(lastExport==null?"":"  ·  最近导出："+lastExport);}
        void ShowMonsterInfo()
        {
            var m=currentMonster;
            monsterInfo.MaximumSize=new Size(Math.Max(300,monsterInfo.Parent==null?900:monsterInfo.Parent.ClientSize.Width-12),0);
            if(m==null){monsterInfo.Text=model.SpawnNote??"";return;}
            string head="游戏名："+(m.InGame.Length>0?m.InGame:"（客户端表中没有，暂用服务端名）")+(m.DevName.Length>0?"  ｜  内部名："+m.DevName:"")+"  ｜  服务端："+(m.OriginalName??"")+"  ｜  等级 "+m.Level+(m.Quality>0?"  ｜  品质 "+m.Quality:"");
            string where;
            if(currentRow!=null&&currentRow.Place==null&&currentRow.Area.Length>0)where="所在区域："+currentRow.Area+"（场景文件里没有这只怪的放置记录，区域取自掉落表的 npcmap 列）";
            else if(m.Maps.Count>0)where="刷怪地图（同一怪物每张地图一行"+(m.Maps.Count>1?"，共 "+m.Maps.Count+" 张":"")+"）："+MonsterNames.MapsDetail(m.Maps,14);
            else where="场景文件里没有刷怪记录，也没有区域记录";
            string templates=currentRow!=null&&currentRow.Monsters.Count>1?"\r\n同名模板 "+currentRow.Monsters.Count+" 个："+currentRow.TemplateList+(currentRow.InSync?"（掉落配置相同，修改同时生效）":"（掉落配置不一致）"):"";
            monsterInfo.Text=head+templates+"\r\n"+where;
        }
        void MarkMonster(){if(currentMonster!=null)currentMonster.Edited=true;dirty=true;Status();}
        void MarkGroup(){if(currentGroup!=null)currentGroup.Edited=true;dirty=true;UpdateOdds();SyncItemsGrid();items.Invalidate();groupList.Invalidate();slots.Invalidate();Status();}
        // DataGridView 会缓存绑定单元格的值，属性通知不会让它重新读取；计算列（名称、组内概率）在这里显式写回。
        void SyncItemsGrid()
        {
            if(currentGroup==null||binding)return;var list=currentGroup.Items;int cName=items.Columns["ItemName"].Index,cShare=items.Columns["Share"].Index;
            for(int i=0;i<items.Rows.Count&&i<list.Count;i++)
            {
                var x=list[i];var row=items.Rows[i];if(!ReferenceEquals(row.DataBoundItem,x))continue;
                if(!Equals(row.Cells[cName].Value,x.ItemName))row.Cells[cName].Value=x.ItemName;
                if(!Equals(row.Cells[cShare].Value,x.Share))row.Cells[cShare].Value=x.Share;
            }
        }
        void ClearEditors()
        {
            dirty=false;currentMonster=null;currentRow=null;currentGroup=null;
            Bound(()=>{slots.DataSource=null;items.DataSource=null;groupDescription.Text="";enabled.Checked=false;byLevel.Checked=false;random.Checked=false;});
            groupInfo.Text="";odds.Text="";monsterInfo.Text=model.SpawnNote??"";UpdateRowPanel();
        }
        void LoadData()
        {
            if(IsDirty&&Msg.Ask(this,"重新加载将放弃未保存的修改，继续？","重新加载")!=DialogResult.Yes)return;
            if(!Directory.Exists(rootBox.Text.Trim()))throw new Exception("服务端目录不存在："+rootBox.Text.Trim());
            var m=new Model();using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("npc.names"))using(var r=new StreamReader(s))m.ReadNames(r.ReadToEnd());
            string names=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"npc_names.tsv");if(File.Exists(names))m.ReadNames(Files.Decode(File.ReadAllBytes(names)));
            // 工具自己的记录：改过的行名称、组描述（都不在服务端文件里）
            if(File.Exists(Model.AliasPath))try{m.ReadAliases(Files.Decode(File.ReadAllBytes(Model.AliasPath)));}catch(Exception ex){Files.LogError(ex);}
            if(File.Exists(Model.GroupNotePath))try{m.ReadGroupNotes(Files.Decode(File.ReadAllBytes(Model.GroupNotePath)));}catch(Exception ex){Files.LogError(ex);}
            Cursor old=Cursor;UseWaitCursor=true;try{Application.DoEvents();m.Load(rootBox.Text.Trim());}finally{Cursor=old;UseWaitCursor=false;}
            m.ApplyGroupNotes();
            model=m;ClearEditors();RefreshMonsters();RefreshGroups();RefreshMissing();RefreshOrphans(false);Status();
            if(model.Warnings.Count>0)Msg.Show(this,"加载完成，但有 "+model.Warnings.Count+" 条警告：\r\n"+String.Join("\r\n",model.Warnings.Take(30))+(model.Warnings.Count>30?"\r\n…":"")+"\r\n受影响的怪物/组禁止编辑，建议修正表后重新加载。","加载警告",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        // 列表重绑前的位置：首行滚动位置、当前行号、当前行关键字（重绑后用来找回同一行）
        class Pos{public int First=-1,Index=-1;public object Key;}
        static Pos Keep(DataGridView g,Func<DataGridViewRow,object> keyOf)
        {
            var p=new Pos();try{p.First=g.FirstDisplayedScrollingRowIndex;if(g.CurrentRow!=null){p.Index=g.CurrentRow.Index;p.Key=keyOf==null?g.CurrentRow.DataBoundItem:keyOf(g.CurrentRow);}}catch{}return p;
        }
        // 重绑后回到原位置：原来那一行还在就回到它（行号可能已变），不在就停在原来的行号，不跳回顶部
        static void Back(DataGridView g,Pos p,Func<DataGridViewRow,object> keyOf)
        {
            if(p==null||g.Rows.Count==0)return;int index=-1;
            if(p.Key!=null)for(int i=0;i<g.Rows.Count;i++){object k=keyOf==null?g.Rows[i].DataBoundItem:keyOf(g.Rows[i]);if(k!=null&&k.Equals(p.Key)){index=i;break;}}
            if(index<0)index=Math.Max(0,Math.Min(p.Index,g.Rows.Count-1));
            try{g.CurrentCell=g.Rows[index].Cells[0];if(p.First>=0&&p.First<g.Rows.Count)g.FirstDisplayedScrollingRowIndex=p.First;}catch{}
        }
        // 行的位置标识：主模板ID + 地图/区域（与显示名称无关，改名后仍能找回同一行）
        static object RowKey(DataGridViewRow row){var r=row.DataBoundItem as MonsterRow;return r==null?null:r.ID+"|"+(r.Place!=null?r.Place.Map:(r.Area??""));}
        static object GroupKey(DataGridViewRow row){var v=row.DataBoundItem as GroupView;if(v==null)return null;return v.ID;}
        static object OrphanKey(DataGridViewRow row){var v=row.DataBoundItem as OrphanRow;if(v==null)return null;return v.GroupID;}
        void RefreshMonsters()
        {
            if(model.Monsters.Count==0)return;if(!TryCommit())return;string q=search.Text.Trim();
            // 一行 = 同一张地图（或区域）上同名的全部怪物模板；未放置的英文名怪物默认不显示，但搜索时一并显示
            var pos=Keep(monsters,RowKey);
            var list=model.Rows.Where(r=>(!onlyDrop.Checked||r.Monsters.Any(x=>x.Slots.Count>0))&&(!r.Hidden||showUnplaced.Checked||q.Length>0)&&(q.Length==0||r.SearchKey.IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0)).ToList();
            binding=true;try{monsters.DataSource=list;Back(monsters,pos,RowKey);}finally{binding=false;}
            var tr=monsters.CurrentRow==null?null:monsters.CurrentRow.DataBoundItem as MonsterRow;
            if(tr!=null&&ReferenceEquals(tr,currentRow))return;   // 还是原来那一行：保持正在显示的模板和状态
            currentRow=tr;currentMonster=tr==null?null:tr.Monster;if(tr!=null)tr.InSync=model.RowInSync(tr);
            Bound(()=>slots.DataSource=currentMonster==null?null:currentMonster.Slots);ShowMonsterInfo();UpdateRowPanel();Status();
        }
        void RefreshGroups()
        {
            if(model.Groups.Count==0)return;string q=groupSearch.Text.Trim();var pos=Keep(groupList,GroupKey);
            var counts=new Dictionary<int,int>();foreach(var mon in model.Monsters.Values){var seen=new HashSet<int>();foreach(var s in mon.Slots)if(seen.Add(s.GroupID)){int c;if(!counts.TryGetValue(s.GroupID,out c))counts[s.GroupID]=0;counts[s.GroupID]++;}}
            IEnumerable<LootGroup> src=model.Groups.Values;
            if(groupFilter.SelectedIndex==2)src=src.Where(g=>counts.ContainsKey(g.ID));
            else if(groupFilter.SelectedIndex==3)src=src.Where(g=>model.TableRefs.ContainsKey(g.ID));
            else if(groupFilter.SelectedIndex==4)src=src.Where(g=>!counts.ContainsKey(g.ID)&&!model.TableRefs.ContainsKey(g.ID));
            binding=true;try{groupList.DataSource=src.Where(g=>q.Length==0||(g.ID+" "+g.Description).IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0).OrderBy(g=>g.ID).Select(g=>new GroupView{Group=g,RefCount=counts.ContainsKey(g.ID)?counts[g.ID]:0,DoodadRef=model.DoodadCount(g.ID)}).ToList();Back(groupList,pos,GroupKey);}finally{binding=false;}
            // 重绑后右侧编辑器跟随高亮行，避免“高亮的是A、显示的是B”；列表本身停在原位置（删除某组后停在相邻的一行，不跳回顶部）。
            var cur=groupList.CurrentRow==null?null:groupList.CurrentRow.DataBoundItem as GroupView;
            if(cur!=null&&!ReferenceEquals(cur.Group,currentGroup))SetGroup(cur.Group);
        }
        Slot SelectedSlot(){return slots.CurrentRow==null?null:slots.CurrentRow.DataBoundItem as Slot;}
        LootItem SelectedItem(){return items.CurrentRow==null?null:items.CurrentRow.DataBoundItem as LootItem;}
        void GuardMonster(Monster m,string action){if(m==null)throw new Exception("先选择怪物，再"+action+"。");if(m.Duplicate)throw new Exception("怪物 "+m.ID+" 在 drop_npc_id.txt 中有重复行，禁止修改。");if(m.RawIssue)throw new Exception("怪物 "+m.ID+" 的原始行含无法解析的数值，禁止修改；请先手工修正表。");}
        void GuardGroup(LootGroup g,string action){if(g==null)throw new Exception("先选择掉落组，再"+action+"。");if(g.RawIssue)throw new Exception("掉落组 "+g.ID+" 的原始行含无法解析的数值，禁止修改；请先手工修正表。");}
        // ---- 修改入口：对话框只负责收集输入，写回、标记和刷新统一在这里 ----
        bool DefaultSlotEditor(Monster m,Slot s)
        {
            if(Msg.Auto)return false;
            LootGroup g;string remark=s.Remark;if(remark==null&&model.Groups.TryGetValue(s.GroupID,out g))remark=g.Description;
            using(var d=new SlotEditDialog(model,m.Name+"  槽"+s.Number,s.GroupID,s.Percent,remark))
            {
                if(d.ShowDialog(this)!=DialogResult.OK)return false;
                if(d.DeleteRequested){m.Slots.Remove(s);return true;}
                bool changed=s.GroupID!=d.GroupID||s.Percent!=d.Percent||(d.RemarkEdited&&s.Remark!=d.Remark);
                s.GroupID=d.GroupID;s.Percent=d.Percent;if(d.RemarkEdited){s.Remark=d.Remark;s.RemarkEdited=true;}return changed;
            }
        }
        bool DefaultItemEditor(LootGroup g,LootItem x)
        {
            if(Msg.Auto)return false;
            using(var d=new ItemEditDialog(model,"组 "+g.ID,x.ItemID,x.Weight,x.Min,x.Max,x.Description))
            {
                if(d.ShowDialog(this)!=DialogResult.OK)return false;
                bool changed=x.ItemID!=d.ItemID||x.Weight!=d.Weight||x.Min!=d.Min||x.Max!=d.Max||x.Description!=d.Description;d.ApplyTo(x);return changed;
            }
        }
        bool DefaultGroupEditor(LootGroup g){if(Msg.Auto)return false;using(var d=new GroupEditDialog(model,g))return d.ShowDialog(this)==DialogResult.OK;}
        void AfterSlotChange(Monster m)
        {
            m.Edited=true;dirty=true;
            // 同名模板掉落一致的行：把主模板的改动同步到其他模板，保持“同一个怪物同一份掉落”
            if(currentRow!=null&&currentRow.Monsters.Count>1&&currentRow.InSync&&ReferenceEquals(m,currentRow.Monster))
            {
                var skipped=model.SyncRow(currentRow);
                if(skipped.Count>0)Msg.Show(this,"这一行的部分模板未能同步：\r\n"+String.Join("\r\n",skipped),"同步到同名模板",MessageBoxButtons.OK,MessageBoxIcon.Warning);
            }
            // 绑定表格会缓存单元格值，显式刷新；其余列表引用数可能变化，一并重绑（各自停在原位置）
            if(ReferenceEquals(m,currentMonster)){if(slots.DataSource!=null)((CurrencyManager)BindingContext[slots.DataSource]).Refresh();slots.Refresh();}
            groupList.Invalidate();RefreshGroups();RefreshMissing();UpdateRowPanel();Status();
        }
        // 右侧“地图·怪物·层数”与多模板提示：随左侧选中行变化
        void UpdateRowPanel()
        {
            var row=currentRow;binding=true;try{nameBox.Text=row==null?"":row.Name;nameBox.ReadOnly=row==null;}finally{binding=false;}
            bool multi=row!=null&&row.Monsters.Count>1;if(syncPanel!=null)syncPanel.Visible=multi;
            if(!multi)return;
            // 提示占满一整行（按右侧面板宽度自动换行），下拉框和按钮在下一行
            syncLabel.MaximumSize=new Size(Math.Max(300,(syncPanel.Parent==null?900:syncPanel.Parent.ClientSize.Width)-16),0);
            syncLabel.Visible=true;
            if(row.InSync)
            {
                templateBox.Visible=false;unifyBtn.Visible=false;
                syncLabel.Text="这一行包含 "+row.Monsters.Count+" 个同名模板（"+row.TemplateList+"），掉落配置相同：右侧的修改会同时作用于全部模板。";
            }
            else
            {
                binding=true;try{templateBox.Items.Clear();foreach(var x in row.Monsters)templateBox.Items.Add(new TemplateChoice{Monster=x,Row=row});templateBox.SelectedIndex=Math.Max(0,row.Monsters.IndexOf(currentMonster));}finally{binding=false;}
                templateBox.Visible=true;unifyBtn.Visible=true;
                syncLabel.Text="这一行包含 "+row.Monsters.Count+" 个同名模板，但掉落配置不一致。右侧显示下拉框选中的模板，修改只作用于它；点「统一成当前显示的配置」把其他模板改成与它相同。";
            }
        }
        // 描述框里的名称被改了：给左侧这一行改名（空名称忽略）
        void ApplyNameBox()
        {
            if(binding||currentRow==null)return;string text=nameBox.Text.Trim();
            if(text.Length==0||text==currentRow.Name){UpdateRowPanel();return;}
            if(text.IndexOfAny(new[]{'\t','\r','\n'})>=0)throw new Exception("名称里不能有制表符或换行。");
            model.SetAlias(currentRow,text,true);RefreshMonsters();UpdateRowPanel();Status();
        }
        void RenameRow(){Commit();if(currentRow==null)throw new Exception("先在左侧选择要改名的怪物。");string name=NameEditor(currentRow);if(name==null)return;name=name.Trim();if(name.Length==0)throw new Exception("名称不能为空；想恢复自动名称请用「恢复自动名称」。");if(name.IndexOfAny(new[]{'\t','\r','\n'})>=0)throw new Exception("名称里不能有制表符或换行。");model.SetAlias(currentRow,name,true);RefreshMonsters();UpdateRowPanel();Status();}
        void ResetRowName(){Commit();if(currentRow==null)throw new Exception("先在左侧选择要恢复名称的怪物。");model.SetAlias(currentRow,null,true);RefreshMonsters();UpdateRowPanel();Status();}
        string DefaultNameEditor(MonsterRow row)
        {
            if(Msg.Auto)return null;
            using(var d=new TextPromptDialog("修改名称 — 地图·怪物·层数","直接显示在左侧列表里的名称：",row.Name))return d.ShowDialog(this)==DialogResult.OK?d.Value:null;
        }
        // 掉落不一致的多模板行：把其他模板统一成当前显示的模板的配置
        void UnifyRow()
        {
            Commit();if(currentRow==null||currentRow.Monsters.Count<2)throw new Exception("这一行只有一个模板，不需要统一。");
            var source=currentMonster;var target=currentRow;   // 以当前显示的模板为准
            if(Msg.Ask(this,"把「"+target.Name+"」的 "+target.Monsters.Count+" 个模板统一成模板 "+source.ID+" 的掉落配置？\r\n其他模板原有的掉落会被覆盖（保存前可重新加载放弃）。","统一同名模板的掉落")!=DialogResult.Yes)return;
            if(!ReferenceEquals(target.Monster,source))
            {
                // SyncRow 以主模板为准：先把当前显示的模板换到首位
                var order=new List<Monster>();order.Add(source);foreach(var x in target.Monsters)if(!ReferenceEquals(x,source))order.Add(x);target.Monsters=order;
            }
            var skipped=model.SyncRow(target);
            AfterSlotChange(target.Monster);
            if(skipped.Count>0)Msg.Show(this,"部分模板未能统一：\r\n"+String.Join("\r\n",skipped),"统一同名模板的掉落",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        void AfterItemChange(LootGroup g)
        {
            g.Edited=true;dirty=true;
            if(ReferenceEquals(g,currentGroup))
            {
                string d=g.Description;binding=true;try{groupDescription.Text=d;}finally{binding=false;}
                if(items.DataSource!=null)((CurrencyManager)BindingContext[items.DataSource]).Refresh();UpdateOdds();SyncItemsGrid();
            }
            groupList.Invalidate();slots.Invalidate();RefreshGroups();Status();
        }
        void AfterGroupEdit(LootGroup g){g.Edited=true;dirty=true;if(ReferenceEquals(g,currentGroup))SetGroup(g);RefreshGroups();Status();}
        void SelectSlot(Slot s){if(s==null)return;for(int i=0;i<slots.Rows.Count;i++)if(ReferenceEquals(slots.Rows[i].DataBoundItem,s)){slots.CurrentCell=slots.Rows[i].Cells[slots.Columns["GroupID"].Index];return;}}
        void EditSlot(){Commit();GuardMonster(currentMonster,"修改掉落项");var s=SelectedSlot();if(s==null)throw new Exception("先选择一条要修改的掉落项。");if(SlotEditor(currentMonster,s)){AfterSlotChange(currentMonster);SelectSlot(s);}}
        // 检查页按怪物ID + 项号定位掉落项
        void EditSlotAt(int mid,int slotNo)
        {
            Commit();Monster m;if(!model.Monsters.TryGetValue(mid,out m))throw new Exception("怪物 "+mid+" 已不存在，请刷新列表。");GuardMonster(m,"修改掉落项");
            var s=m.Slots.FirstOrDefault(x=>x.Number==slotNo);if(s==null)throw new Exception("怪物 "+mid+" 的槽"+slotNo+" 已不存在，请刷新列表。");
            if(SlotEditor(m,s))AfterSlotChange(m);
        }
        void EditMissingSlot(){Commit();var row=missingGrid.CurrentRow;if(row==null)throw new Exception("先选择一条缺失引用。");EditSlotAt((int)row.Cells[0].Value,(int)row.Cells[2].Value);}
        void EditRevSlot(){Commit();var row=revMonsters.CurrentRow;if(row==null)throw new Exception("先选择一条掉落项。");EditSlotAt((int)row.Cells[0].Value,(int)row.Cells[2].Value);}
        void EditItem(){Commit();GuardGroup(currentGroup,"修改物品");var x=SelectedItem();if(x==null)throw new Exception("先选择一条要修改的物品。");if(ItemEditor(currentGroup,x))AfterItemChange(currentGroup);}
        void EditGroup(){Commit();var v=groupList.CurrentRow==null?null:groupList.CurrentRow.DataBoundItem as GroupView;if(v==null)throw new Exception("先选择要修改的掉落组。");GuardGroup(v.Group,"修改");if(GroupEditor(v.Group))AfterGroupEdit(v.Group);}
        void EditOrphanGroup()
        {
            Commit();var r=orphanGrid.CurrentRow==null?null:orphanGrid.CurrentRow.DataBoundItem as OrphanRow;if(r==null)throw new Exception("先选择要修改的掉落组。");
            LootGroup g;if(!model.Groups.TryGetValue(r.GroupID,out g))throw new Exception("组 "+r.GroupID+" 已不存在，请刷新列表。");GuardGroup(g,"修改");
            if(GroupEditor(g)){AfterGroupEdit(g);RefreshOrphans(false);}
        }
        void ShowOrphanRefs(){Commit();var r=orphanGrid.CurrentRow==null?null:orphanGrid.CurrentRow.DataBoundItem as OrphanRow;if(r==null)throw new Exception("先选择要查看的掉落组。");ShowRefs(r.GroupID);}
        void EditRevItem()
        {
            Commit();var row=revGroups.CurrentRow;if(row==null)throw new Exception("先选择一条物品条目。");int gid=(int)row.Cells[0].Value,iid=(int)row.Cells[1].Value;
            LootGroup g;if(!model.Groups.TryGetValue(gid,out g))throw new Exception("组 "+gid+" 已不存在，请重新查询。");GuardGroup(g,"修改物品");
            var x=g.Items.FirstOrDefault(i=>i.ItemID==iid);if(x==null)throw new Exception("该条目已不存在，请重新查询。");
            if(ItemEditor(g,x)){AfterItemChange(g);ReverseLookup();}
        }
        // 复制表格里选中的行（没选中就是当前行）到剪贴板，带表头，可直接粘进 Excel
        void CopyRows(DataGridView g)
        {
            if(g.Rows.Count==0)throw new Exception("列表为空，没有可复制的内容。");
            var rows=g.SelectedRows.Count>0?g.SelectedRows.Cast<DataGridViewRow>().OrderBy(r=>r.Index).ToList():(g.CurrentRow==null?new List<DataGridViewRow>():new List<DataGridViewRow>{g.CurrentRow});
            var lines=new List<string>{String.Join("\t",g.Columns.Cast<DataGridViewColumn>().Select(c=>c.HeaderText))};
            foreach(var r in rows)lines.Add(String.Join("\t",r.Cells.Cast<DataGridViewCell>().Select(c=>Convert.ToString(c.Value)??"")));
            string text=String.Join("\r\n",lines);
            if(Msg.Auto){Msg.LastText=text;Msg.Log.Add("复制 | "+rows.Count+" 行");return;}
            try{Clipboard.SetText(text);}catch(Exception ex){throw new Exception("复制到剪贴板失败："+ex.Message);}
            state.Text="已复制 "+rows.Count+" 行到剪贴板，可直接粘贴到 Excel。 ｜  "+model.Root;
        }
        // 新增项先以空行进入列表并弹出修改框；取消就撤掉这条空项，不留“未选择掉落组”的无效项
        void AddSlot()
        {
            Commit();GuardMonster(currentMonster,"新增掉落项");int n=Enumerable.Range(1,128).FirstOrDefault(i=>!currentMonster.Slots.Any(x=>x.Number==i));if(n==0)throw new Exception("怪物 "+currentMonster.ID+" 已有128项，不能再新增。");
            var s=new Slot{Number=n,GroupID=0,Percent=0};currentMonster.Slots.Add(s);
            bool ok=false;try{ok=SlotEditor(currentMonster,s);}finally{if(!ok&&currentMonster.Slots.Contains(s))currentMonster.Slots.Remove(s);}
            if(ok){AfterSlotChange(currentMonster);SelectSlot(s);}
        }
        void DeleteSlot(){Commit();GuardMonster(currentMonster,"删除掉落项");var s=SelectedSlot();if(s==null)throw new Exception("先选择一条要删除的掉落项。");currentMonster.Slots.Remove(s);AfterSlotChange(currentMonster);}
        void DeleteItem(){Commit();GuardGroup(currentGroup,"删除物品");var x=SelectedItem();if(x==null)throw new Exception("先选择一条要删除的物品。");currentGroup.Items.Remove(x);string d=currentGroup.Description;binding=true;try{groupDescription.Text=d;}finally{binding=false;}MarkGroup();}
        void NewGroup(){Commit();var created=model.NewGroup(0);dirty=true;SelectGroup(created.ID);}
        void ClearSlots()
        {
            Commit();GuardMonster(currentMonster,"清空掉落");if(currentMonster.Slots.Count==0){Msg.Info(this,"该怪物当前没有掉落项。","清空怪物掉落");return;}
            if(Msg.Ask(this,"将清空 "+currentMonster.ID+" "+currentMonster.Name+" 的全部 "+currentMonster.Slots.Count+" 个掉落项。\r\n保存并重启服务端后，该怪物不再掉落任何物品。继续？","清空怪物掉落")!=DialogResult.Yes)return;
            currentMonster.Slots.RaiseListChangedEvents=false;try{currentMonster.Slots.Clear();}finally{currentMonster.Slots.RaiseListChangedEvents=true;currentMonster.Slots.ResetBindings();}AfterSlotChange(currentMonster);
        }
        void ShowGroupRefs(){Commit();var row=groupList.CurrentRow;if(row==null)throw new Exception("先选择掉落组。");ShowRefs((int)row.Cells[0].Value);}
        void ShowRefs(int id)
        {
            var text=new List<string>{"掉落组 "+id+"  ·  "+model.RefSource(id),"",
                "引用它的怪物："};
            int n=0;foreach(var mon in model.MonstersForGroup(id)){n++;if(n<=400)foreach(var sl in mon.Slots.Where(x=>x.GroupID==id))text.Add(mon.ID+" "+mon.Name+"  槽"+sl.Number+"  "+sl.Percent.ToString("0.####")+"%"+(sl.Remark!=null&&sl.Remark!=""?"  备注："+sl.Remark:""));}
            if(n==0)text.Add("（无）");if(n>400)text.Add("…共 "+n+" 只，仅列出前 400 只");
            text.Add("");text.Add("其他表：");var any=false;foreach(var r in model.TableRefDetails)if(r.GroupID==id&&r.Table!="doodad_drop_data.txt"){any=true;text.Add("  "+r.Table+"  "+r.Column+"  "+r.Where+"  行首="+r.Row);}
            if(!any)text.Add("（无）");
            text.Add("");text.Add("脚本/文本：");List<string> files;if(model.TextRefCount(id)>0&&model.TextRefs.TryGetValue(id,out files)){foreach(var f in files.Take(60))text.Add("  "+f);if(files.Count>60)text.Add("…共 "+files.Count+" 个文件");}else text.Add(model.TextRefs==null?"（尚未扫描）":"（无）");
            ShowText("组引用情况",String.Join("\r\n",text));
        }
        void AfterGroupRemoval()
        {
            if(currentGroup!=null&&!model.Groups.ContainsKey(currentGroup.ID)){Bound(()=>{items.DataSource=null;groupDescription.Text="";});currentGroup=null;groupInfo.Text="";odds.Text="";}
        }
        void DeleteSelectedGroup()
        {
            Commit();var row=groupList.CurrentRow;if(row==null)throw new Exception("先选择要删除的组。");int id=(int)row.Cells[0].Value;string source=model.RefSource(id);
            if(model.RefTotal(id)>0||model.TableRefs.ContainsKey(id)){Msg.Show(this,"组 "+id+" 不能删除：被引用（"+source+"）。","删除掉落组",MessageBoxButtons.OK,MessageBoxIcon.Information);return;}
            if(model.TextRefCount(id)>0){Msg.Show(this,"组 "+id+" 的 ID 出现在 "+model.TextRefCount(id)+" 个脚本/文本文件中，可能被脚本按 ID 引用，这里不删除。\r\n如确认无关，请到「检查与工具 → 未引用的掉落组」用强制删除。","删除掉落组",MessageBoxButtons.OK,MessageBoxIcon.Information);return;}
            if(Msg.Ask(this,"删除未引用的掉落组 "+id+"（"+(model.Groups[id].Description??"")+"）？\r\n仅修改编辑状态，需「备份并保存」写盘；保存前可重新加载放弃。","删除掉落组")!=DialogResult.Yes)return;
            string blocked=model.DeleteGroups(new List<int>{id},false);dirty=true;AfterGroupRemoval();RefreshGroups();Status();Msg.Info(this,blocked.Length==0?"已删除组 "+id+"，请点击「备份并保存」。":blocked,"删除掉落组");
        }
        ContextMenuStrip CtxMenu(params Tuple<string,Action>[] entries){var m=new ContextMenuStrip();foreach(var p in entries){var a=p.Item2;var it=new ToolStripMenuItem(p.Item1){AutoSize=true};it.Click+=(s,e)=>Safe(a);m.Items.Add(it);}return m;}
        // 右键按下即选中光标下的那一行（多选表格先清掉其他行），菜单项作用于这一行
        static void RightClick(DataGridView g,ContextMenuStrip m){g.CellMouseDown+=(s,e)=>{if(e.Button!=MouseButtons.Right||e.RowIndex<0)return;try{if(!g.Rows[e.RowIndex].Selected){g.ClearSelection();g.Rows[e.RowIndex].Selected=true;}g.CurrentCell=g.Rows[e.RowIndex].Cells[e.ColumnIndex>=0?e.ColumnIndex:0];}catch{g.Rows[e.RowIndex].Selected=true;}};g.ContextMenuStrip=m;}
        void ReuseMonsterDrops()
        {
            Commit();GuardMonster(currentMonster,"复用掉落");
            using(var d=new ReuseDialog(model,currentMonster))
            {
                if(d.ShowDialog(this)!=DialogResult.OK)return;
                Bound(()=>model.CopyDrops(d.SourceID,currentMonster.ID,d.Independent));
                AfterSlotChange(currentMonster);
                Msg.Info(this,"已复制 "+currentMonster.Slots.Count+" 项到 "+currentMonster.ID+" "+currentMonster.Name+"。\r\n"+(d.Independent?"已创建独立掉落组，改物品不影响来源组。":"复用原掉落组；以后改组内物品会影响共享者。")+"\r\n当前仅为未保存修改，请检查后点击「备份并保存」。","复用完成");
            }
        }
        void ShowSelectedGroup(){Commit();GuardMonster(currentMonster,"编辑掉落组");var s=SelectedSlot();if(s==null)throw new Exception("先选择一条怪物掉落项。");SelectGroup(s.GroupID);}
        void SelectGroup(int id)
        {
            LootGroup g;string message;if(!model.TryGroup(id,out g,out message)){Msg.Show(this,message,"掉落组未定义",MessageBoxButtons.OK,MessageBoxIcon.Information);return;}
            tabs.SelectedIndex=1;if(groupFilter.SelectedIndex==4){binding=true;try{groupFilter.SelectedIndex=1;}finally{binding=false;}}groupFilterLast=groupFilter.SelectedIndex;
            if(groupSearch.Text!="")Bound(()=>groupSearch.Text="");RefreshGroups();
            for(int i=0;i<groupList.Rows.Count;i++)if((int)groupList.Rows[i].Cells[0].Value==id){binding=true;try{groupList.CurrentCell=groupList.Rows[i].Cells[0];}finally{binding=false;}break;}
            SetGroup(g);
        }
        void SetGroup(LootGroup g)
        {
            Bound(()=>{currentGroup=g;enabled.Checked=g.Enabled;byLevel.Checked=g.ByLevel;random.Checked=g.RandomDur;groupDescription.Text=g.Description;items.DataSource=g.Items;});
            groupInfo.Text="组ID："+g.ID+"  ·  "+model.RefSource(g.ID)+(g.RawIssue?"  ·  ⚠ 原始行含无法解析的数值，禁止编辑":"")+"。共享组修改会影响全部引用者。";UpdateOdds();
        }
        void CloneSlotGroup(){Commit();GuardMonster(currentMonster,"复制独立组");var s=SelectedSlot();if(s==null)throw new Exception("先选择怪物和要独立配置的掉落项。");if(!model.Groups.ContainsKey(s.GroupID))throw new Exception("原组不存在，请先在全部掉落组页新建组。");var g=model.NewGroup(s.GroupID);s.GroupID=g.ID;s.Remark=null;s.RemarkEdited=false;AfterSlotChange(currentMonster);SelectGroup(g.ID);}
        // 新增物品先弹出修改框；取消就撤掉这条默认物品
        void AddItem()
        {
            Commit();GuardGroup(currentGroup,"添加物品");if(currentGroup.Items.Count>=64)throw new Exception("组 "+currentGroup.ID+" 已有64项，不能再添加。");
            var x=new LootItem{ItemID=301,Weight=1,Min=1,Max=1};x.ItemName=model.ItemName(301);x.Description=x.ItemName;currentGroup.Items.Add(x);
            bool ok=false;try{ok=ItemEditor(currentGroup,x);}finally{if(!ok)currentGroup.Items.Remove(x);}
            if(ok)AfterItemChange(currentGroup);
        }
        void PickItem(){Commit();GuardGroup(currentGroup,"选择物品");using(var d=new ItemDialog(model.ItemNames)){if(d.ShowDialog(this)!=DialogResult.OK)return;var x=SelectedItem();if(x==null){if(currentGroup.Items.Count>=64)throw new Exception("组 "+currentGroup.ID+" 已有64项，不能再添加。");x=new LootItem{Weight=1,Min=1,Max=1};currentGroup.Items.Add(x);}x.ItemID=d.SelectedID;x.ItemName=model.ItemName(x.ItemID);if(String.IsNullOrEmpty(x.Description))x.Description=x.ItemName;MarkGroup();}}
        void UpdateOdds(){if(currentGroup==null)return;long total=currentGroup.Items.Sum(x=>(long)x.Weight);foreach(var x in currentGroup.Items)x.Share=total>0?100m*x.Weight/total:0;odds.Text="组内每次抽一个条目；组内概率 = 权重 ÷ 总权重。总权重："+total+"\r\n"+String.Join("；",currentGroup.Items.Take(7).Select(x=>model.ItemName(x.ItemID)+" "+x.Share.ToString("0.####")+"%"))+(currentGroup.Items.Count>7?"…":"")+"\r\n最终掉落还受怪物组触发率、等级修正、限量及开服时间等规则影响。";items.Invalidate();}
        void ShowText(string title,string text){if(Msg.Auto){Msg.LastText=text??"";Msg.Log.Add(title+" | 文本 "+(text??"").Length+" 字符");return;}
            using(var d=new Form{Text=title,Size=new Size(900,640),MinimumSize=new Size(500,300),StartPosition=FormStartPosition.CenterParent,Font=new Font("Microsoft YaHei UI",9),ShowInTaskbar=false})
            {var tb=new TextBox{Dock=DockStyle.Fill,Multiline=true,ReadOnly=true,ScrollBars=ScrollBars.Both,WordWrap=false,Text=text??""};d.Controls.Add(tb);d.ShowDialog(this);}}
        void Preview()
        {
            Commit();var p=model.Plan();var text=new List<string>();
            foreach(var f in p)text.Add(f.Label+" → "+f.Path);
            var origG=new HashSet<int>(model.GroupsTable.Rows.Select(r=>Model.Num(model.GroupsTable.Get(r,"DropGroupID"))));
            text.Add("共 "+p.Count+" 个文件。修改怪物 "+model.Monsters.Values.Count(m=>m.Edited)+"；修改/新建组 "+model.Groups.Values.Count(g=>g.Edited)+"；删除组 "+model.DeletedGroups.Count+"。");
            var used=new HashSet<int>();foreach(var m in model.Monsters.Values)foreach(var s in m.Slots)used.Add(s.GroupID);
            var fresh=model.Groups.Values.Where(g=>g.Edited&&!origG.Contains(g.ID)&&!used.Contains(g.ID)&&!model.TableRefs.ContainsKey(g.ID)).OrderBy(g=>g.ID).Select(g=>g.ID).ToList();
            if(fresh.Count>0)text.Add("注意："+fresh.Count+" 个新建组尚未被任何怪物引用，保存后会成为未引用组："+String.Join(",",fresh.Take(40))+(fresh.Count>40?"…":""));
            foreach(var m in model.Monsters.Values.Where(x=>x.Edited).OrderBy(x=>x.ID))
            {
                var old=new Dictionary<int,Slot>();
                if(m.OriginalRow!=null)for(int i=1;i<=128;i++){int g=Model.Num(model.Drops.Get(m.OriginalRow,"DropGroupID"+i)),c=Model.Num(model.Drops.Get(m.OriginalRow,"DropChance"+i));if(g!=0||c!=0)old[i]=new Slot{Number=i,GroupID=g,Percent=c/10000m,Remark=model.Drops.Get(m.OriginalRow,"GroupName"+i)};}
                var changes=new List<string>();
                foreach(var s in m.Slots){Slot o;if(!old.TryGetValue(s.Number,out o))changes.Add("槽"+s.Number+" 新增 → 组"+s.GroupID+" "+s.Percent.ToString("0.####")+"%");
                    else{var diff=new List<string>();if(o.GroupID!=s.GroupID)diff.Add("组"+o.GroupID+"→组"+s.GroupID);if(o.Percent!=s.Percent)diff.Add(o.Percent.ToString("0.####")+"%→"+s.Percent.ToString("0.####")+"%");if(s.Remark!=null&&s.Remark!=o.Remark)diff.Add("备注→'"+s.Remark+"'");if(diff.Count>0)changes.Add("槽"+s.Number+"："+String.Join("，",diff));}}
                foreach(var o in old.Values)if(!m.Slots.Any(s=>s.Number==o.Number))changes.Add("槽"+o.Number+" 删除（原组"+o.GroupID+"）");
                text.Add("怪物 "+m.ID+" "+m.Name+"："+old.Count+"项 → "+m.Slots.Count+"项"+(changes.Count>0?"\r\n    "+String.Join("；",changes):""));
            }
            foreach(var g in model.Groups.Values.Where(x=>x.Edited).OrderBy(x=>x.ID))text.Add("组 "+g.ID+(origG.Contains(g.ID)?" 修改":" 新建")+"："+g.Items.Count+" 项，权重和 "+g.Items.Sum(x=>(long)x.Weight)+(used.Contains(g.ID)?"":"（未被怪物引用）"));
            foreach(int id in model.DeletedGroups)text.Add("组 "+id+" 删除。");
            ShowText("保存预览（未写盘）",String.Join("\r\n",text)+"\r\n\r\n保存会自动备份原文件（先写组表、后写怪物表并回读校验）；不会改 XLSX、客户端或自动重启。");
        }
        void RefreshMissing()
        {
            if(model.Root==null)return;var list=model.ListMissing();missingLabel.Text="怪物表缺失引用："+list.Count+" 处（保存时会被拦截，可一键清零）";
            // 重绑后保持位置：改完一条后高亮停在相邻的下一条，方便连续处理
            var posM=Keep(missingGrid,null);var posE=Keep(extMissingGrid,null);
            Bound(()=>{missingGrid.DataSource=list.Select(r=>new{MonsterID=r.MonsterID,Name=r.MonsterName,Slot=r.Slot,GroupID=r.GroupID,Percent=r.Percent}).ToList();Back(missingGrid,posM,null);});
            var ext=model.ExternalMissing();extMissingLabel.Text="其他表/脚本引用了不存在的掉落组："+ext.Count+" 处（工具不修改这些表，仅提示）";
            Bound(()=>{extMissingGrid.DataSource=ext.Select(r=>new ExtRow{GroupID=r.GroupID,Table=r.Table,Column=r.Column,Where=r.Where,Row=r.Row}).ToList();Back(extMissingGrid,posE,null);});
        }
        void CopyExtMissing(){var rows=model.ExternalMissing();if(rows.Count==0){Msg.Info(this,"没有其他表/脚本的缺失引用。","复制清单");return;}
            string text="来源\t位置\t列\t缺失组ID\t行首/脚本行\r\n"+String.Join("\r\n",rows.Select(r=>r.Table+"\t"+r.Where+"\t"+r.Column+"\t"+r.GroupID+"\t"+r.Row));
            try{Clipboard.SetText(text);}catch(Exception ex){throw new Exception("复制到剪贴板失败："+ex.Message);}Msg.Info(this,"已复制 "+rows.Count+" 行到剪贴板，可直接粘贴到 Excel。","复制清单");}
        void CleanMissingRefs()
        {
            Commit();var list=model.ListMissing();if(list.Count==0){Msg.Info(this,"怪物表中没有缺失引用。","清理缺失引用");return;}
            if(Msg.Ask(this,"将清除怪物表中 "+list.Count+" 处对未定义掉落组的引用（对应槽位清零）。\r\n只修改编辑状态，仍需点击「备份并保存」。继续？","清理缺失引用")!=DialogResult.Yes)return;
            int n=model.CleanMissing();dirty=true;slots.Refresh();RefreshMonsters();RefreshGroups();RefreshMissing();Status();Msg.Info(this,"已清除 "+n+" 处缺失引用。请检查后点击「备份并保存」。","清理完成");
        }
        void RefreshOrphans(bool scan)
        {
            if(model.Groups.Count==0)return;
            if(scan&&model.TextRefs==null)
            {
                state.Text="正在扫描 commonconfig / globalconfig 中的脚本与文本引用…";Cursor old=Cursor;UseWaitCursor=true;Application.DoEvents();
                try{model.ScanTextRefs();}catch(Exception ex){model.TextScanNote="脚本扫描失败："+ex.Message;}finally{Cursor=old;UseWaitCursor=false;}
            }
            var orphans=model.OrphanGroups();
            var rows=orphans.Select(g=>{bool table=model.TableRefs.ContainsKey(g.ID);int text=model.TextRefCount(g.ID);
                return new OrphanRow{GroupID=g.ID,Summary=g.Description,Items=g.Items.Count,Tables=table?String.Join(",",model.TableRefs[g.ID].Keys):"",Text=text,
                    Can=table?"否：其他表引用":(model.TextRefs==null?"待扫描":text>0?"否：脚本/文本中出现":"是")};}).ToList();
            var pos=Keep(orphanGrid,OrphanKey);Bound(()=>{orphanGrid.DataSource=rows;Back(orphanGrid,pos,OrphanKey);});
            orphanLabel.Text="未被任何怪物、物件或其他表引用的掉落组："+orphans.Count+" 个，其中可直接删除 "+rows.Count(r=>r.Can=="是")+" 个。"+(model.TextRefs==null?"（脚本引用尚未扫描，点「刷新」扫描）":"")+(String.IsNullOrEmpty(model.TextScanNote)?"":"  "+model.TextScanNote)
                +"  “脚本/文本出现”表示该 ID 作为独立数字出现在某个脚本或文本文件中，可能是同号的其他含义，需人工确认。";
            Status();
        }
        void DeleteOrphans(bool ignoreText)
        {
            if(model.TextRefs==null){Msg.Info(this,"请先点击「刷新（含脚本扫描）」，确认脚本引用后再删除。","删除未引用组");return;}
            var sel=new List<OrphanRow>();foreach(DataGridViewRow row in orphanGrid.SelectedRows){var r=row.DataBoundItem as OrphanRow;if(r!=null)sel.Add(r);}
            if(sel.Count==0){Msg.Info(this,"先在列表中选择要删除的组（可按 Ctrl+A 全选）。","删除未引用组");return;}
            var targets=sel.Where(r=>r.Can=="是"||(ignoreText&&r.Can.StartsWith("否：脚本"))).ToList();
            if(targets.Count==0){Msg.Info(this,"所选的 "+sel.Count+" 个组都不能删除：\r\n"+String.Join("\r\n",sel.Select(r=>r.GroupID+"（"+r.Can+"）").Take(30)),"删除未引用组");return;}
            string msg="将删除 "+targets.Count+" 个未引用掉落组"+(ignoreText?"（忽略脚本/文本引用。若这些组被 Lua 脚本按 ID 引用，对应功能会失效）":"（被其他表或脚本引用的会自动跳过）")+"。\r\n仅修改编辑状态，需「备份并保存」写盘；保存前可重新加载放弃。继续？";
            if(Msg.Show(this,msg,"删除未引用组",MessageBoxButtons.YesNo,ignoreText?MessageBoxIcon.Warning:MessageBoxIcon.Question)!=DialogResult.Yes)return;
            int before=model.DeletedGroups.Count;string blocked=model.DeleteGroups(targets.Select(r=>r.GroupID).ToList(),ignoreText);dirty=true;AfterGroupRemoval();RefreshGroups();RefreshOrphans(false);Status();
            Msg.Info(this,"本次标记删除 "+(model.DeletedGroups.Count-before)+" 个组，累计 "+model.DeletedGroups.Count+" 个。"+(blocked.Length>0?"\r\n"+blocked:"")+"\r\n请点击「备份并保存」。","删除未引用组");
        }
        void ReverseLookup()
        {
            string q=revSearch.Text.Trim();if(q.Length==0){Msg.Info(this,"输入物品ID或中文名片段再查询。","物品反查");return;}
            var ids=model.ItemNames.Where(p=>(p.Key+" "+p.Value).IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0).Select(p=>p.Key).ToList();
            if(ids.Count==0){Msg.Info(this,"没有匹配的物品。","物品反查");return;}
            // 查询结果默认选中第一组：直接带出它的怪物列表（列表重绑时的选中变化不触发事件，否则右侧一直是空的）
            var rows=ids.SelectMany(id=>model.GroupsForItem(id).SelectMany(g=>g.Items.Where(x=>x.ItemID==id).Select(x=>new{GroupID=g.ID,ItemID=id,ItemName=model.ItemName(id),Summary=g.Description,Weight=x.Weight}))).ToList();
            if(rows.Count==0){Msg.Info(this,"物品存在，但没有任何掉落组包含它：\r\n"+String.Join("\r\n",ids.Take(10).Select(i=>i+" "+model.ItemName(i))),"物品反查");return;}
            Bound(()=>{revGroups.DataSource=rows;ShowRevMonsters(rows[0].GroupID);});
        }
        void ShowRevMonsters(int gid){revMonsters.DataSource=model.MonstersForGroup(gid).SelectMany(m=>m.Slots.Where(x=>x.GroupID==gid).Select(x=>new{MonsterID=m.ID,Name=m.Name,Slot=x.Number,Percent=x.Percent})).ToList();}
        void CheckClient()
        {
            Commit();string croot=FindClient();if(croot==null)return;string pak=Path.Combine(croot,"MMOGame","Config","00000.pak");if(!File.Exists(pak))throw new Exception("目录 "+croot+" 下没有 MMOGame\\Config\\00000.pak，不是客户端根目录。");
            var rep=ClientCheck.Run(model,pak);
            string report="客户端一致性校验  "+DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss")+"\r\n校验包："+pak+"\r\n\r\n"+
                "掉落物品在客户端缺失："+rep.MissingItems+" 处（影响可用性，需处理）\r\n"+
                "掉落物品客户端图标为空："+rep.EmptyIcons+" 处（影响可用性，需处理）\r\n"+
                "被怪物引用的组在客户端掉落表缺失："+rep.MissingGroups+" 处（仅影响客户端本地预览/图鉴）\r\n"+
                "两端同组ID物品清单不一致："+rep.DiffGroups+" 组（仅影响客户端本地预览/图鉴）\r\n"+
                "服务端独有组总数："+rep.ServerOnlyGroups+"；客户端独有组总数："+rep.ClientOnlyGroups+"\r\n\r\n"+String.Join("\r\n",rep.Lines);
            string file=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"客户端校验报告.txt");Files.Atomic(file,new UTF8Encoding(true).GetPreamble().Concat(Files.Utf8.GetBytes(report+"\r\n")).ToArray());
            ShowText("客户端一致性校验",report+"\r\n\r\n报告已保存："+file);
        }
        void ExportCsvFile()
        {
            Commit();string csv=model.ExportCsv(),name="怪物掉落_"+DateTime.Now.ToString("yyyyMMdd_HHmmss")+".csv",path;
            if(Msg.Auto&&Msg.ForceSave!=null){path=Msg.ForceSave;File.WriteAllText(path,csv,new UTF8Encoding(true));Msg.LastExport=path;return;}
            path=Path.Combine(DefaultExportDir(),name);
            try{Directory.CreateDirectory(DefaultExportDir());File.WriteAllText(path,csv,new UTF8Encoding(true));}
            catch(Exception ex)
            {
                // 工具目录不可写（例如放在 Program Files 下）时，改存到“文档”文件夹
                Files.LogError(ex);string docs=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"怪物掉落导出");path=Path.Combine(docs,name);
                Directory.CreateDirectory(docs);File.WriteAllText(path,csv,new UTF8Encoding(true));
            }
            lastExport=path;Status();
            if(Msg.Auto){Msg.LastExport=path;Msg.Log.Add("导出完成 | "+path);return;}
            using(var result=new ExportResultForm(path,csv))result.ShowDialog(this);
        }
        void ImportCsvFile()
        {
            Commit();string path;if(!PickOpen(out path))return;var r=model.ImportCsv(path);
            if(r.Changed>0){dirty=true;RefreshMonsters();RefreshGroups();RefreshMissing();Status();}
            string msg="已应用修改："+r.Changed+" 行（新增项 "+r.Added+"，删除项 "+r.Removed+"）"+(r.Errors.Count>0?"\r\n错误 "+r.Errors.Count+" 条：\r\n"+String.Join("\r\n",r.Errors.Take(30))+(r.Errors.Count>30?"\r\n…":""):"");
            ShowText("导入结果",msg+(r.Changed>0?"\r\n\r\n导入仅修改编辑状态，请用「预览修改」核对后点击「备份并保存」。":"\r\n\r\n没有产生修改。"));
        }
        void Save()
        {
            Commit();var origG=new HashSet<int>(model.GroupsTable.Rows.Select(r=>Model.Num(model.GroupsTable.Get(r,"DropGroupID"))));var used=new HashSet<int>();foreach(var m in model.Monsters.Values)foreach(var s in m.Slots)used.Add(s.GroupID);
            var fresh=model.Groups.Values.Where(g=>g.Edited&&!origG.Contains(g.ID)&&!used.Contains(g.ID)&&!model.TableRefs.ContainsKey(g.ID)).OrderBy(g=>g.ID).Select(g=>g.ID).ToList();
            if(fresh.Count>0&&Msg.Ask(this,"有 "+fresh.Count+" 个新建的掉落组尚未被任何怪物引用："+String.Join(",",fresh.Take(20))+(fresh.Count>20?"…":"")+"\r\n它们仍会写入 drop_group.txt（成为未引用组）。确定保存吗？","保存确认")!=DialogResult.Yes)return;
            string backup=model.Save(true);ClearEditors();RefreshMonsters();RefreshGroups();RefreshMissing();Status();
            Msg.Info(this,backup.Length==0?"没有需要保存的变化。":"已保存并回读校验通过。备份：\r\n"+backup+"\r\n请启动/重启服务端并测试掉落。","保存结果");
        }
        // 自动查找客户端目录：上次位置 → 桌面/开始菜单快捷方式 → 正在运行的客户端 → 注册表 → 磁盘扫描。
        // 唯一候选直接用；多个候选弹窗让用户选；一个都没有才提示并退回手动选择。
        string FindClient()
        {
            if(Msg.Auto)return ClientLocator.Override??Msg.ForceFolder;
            var hits=new List<ClientLocator.Hit>();string dir=null,how="";
            Cursor old=Cursor;UseWaitCursor=true;state.Text="正在查找客户端目录（上次位置 → 快捷方式 → 运行中的客户端 → 注册表 → 磁盘扫描）…";Application.DoEvents();
            try{dir=ClientLocator.Locate(ToolDir,hits,out how);}catch(Exception ex){Files.LogError(ex);}finally{Cursor=old;UseWaitCursor=false;}
            if(dir!=null){RememberClient(dir,how);return dir;}
            if(hits.Count>0)
            {
                using(var d=new ClientPickerDialog(hits,ToolDir))
                {
                    if(d.ShowDialog(this)!=DialogResult.OK||String.IsNullOrEmpty(d.Selected))return null;
                    RememberClient(d.Selected,"从多个候选中选择");return d.Selected;
                }
            }
            Status();
            Msg.Show(this,"没有自动找到客户端。已查找：上次使用的位置、桌面/开始菜单快捷方式、正在运行的客户端、注册表、各磁盘前 4 层目录。\r\n请手动选择客户端根目录（含 MMOGame 文件夹）。","查找客户端",MessageBoxButtons.OK,MessageBoxIcon.Information);
            string p;if(PickFolder("选择含 MMOGame 的客户端根目录",null,out p))return p;
            return null;
        }
        // 记住客户端目录，下次直接用；来源显示在「客户端目录…」按钮的悬浮提示上
        void RememberClient(string dir,string how)
        {
            try{Files.Atomic(ClientLocator.SavedPath(ToolDir),Files.Utf8.GetBytes(dir));}catch(Exception ex){Files.LogError(ex);}
            if(clientBtn!=null&&tips!=null)tips.SetToolTip(clientBtn,"当前客户端目录："+dir+"\r\n来源："+how+"\r\n自动查找找错时，点这里手动指定");
        }
        void ChooseClientRoot()
        {
            string last=File.Exists(ClientLocator.SavedPath(ToolDir))?Files.Decode(File.ReadAllBytes(ClientLocator.SavedPath(ToolDir))).Trim():null,p;
            if(!PickFolder("选择客户端根目录（含 MMOGame 文件夹）",last,out p)||String.IsNullOrEmpty(p))return;
            if(!ClientLocator.Valid(p))throw new Exception("所选目录下没有 MMOGame\\Config\\00000.pak，不是客户端根目录。");
            RememberClient(p,"手动指定");Msg.Info(this,"已记录客户端目录：\r\n"+p+"\r\n「读取客户端中文名」「客户端一致性校验」会直接使用它。","客户端目录");
        }
        void ImportClient()
        {
            string croot=FindClient();if(croot==null)return;string p=Path.Combine(croot,"MMOGame","Config","00000.pak");if(!File.Exists(p))throw new Exception("目录 "+croot+" 下没有 MMOGame\\Config\\00000.pak，不是客户端根目录。");
            string map=ClientNames.Read(p);Files.Atomic(Path.Combine(ToolDir,"npc_names.tsv"),Files.Utf8.GetBytes(map));model.ReadNames(map);
            model.ApplyNames();RefreshMonsters();
            Msg.Info(this,"客户端目录："+croot+"\r\n已按模板ID导入客户端名称（游戏显示名 + 内部名），怪物列表按“地图 · 怪物 · 层数”重新排列。\r\n仅更新本工具旁的名称映射文件，不修改服务端和客户端。","导入完成");
        }
        const string Help="1. 在服务端根目录运行会自动加载，也可手动选择含 commonconfig 的目录。\r\n"
            +"2. 怪物列表一行 = “地图 怪物 层数”（如“矿区 僵尸 一层”“石墓 黑野猪 三层”“石墓阵 黑野猪”）：同一只怪物刷在几张地图就占几行，改任何一行改的都是同一只怪物。同一张地图上同名的模板（僵尸01～05 这类只是外观不同的同一个怪物）合并成一行，不再显示编号；掉落配置一致时修改同时作用于全部模板，不一致时会提示，可下拉选择模板或一键统一。\r\n"
            +"   名称取自客户端怪物表的 DisplayName，层数取自服务端场景刷怪文件（含 BOSS、稀有怪的单独放置点）。没有场景放置记录的怪物（沃玛教主、白野猪等）显示掉落表 npcmap 列记录的区域，如“沃玛寺庙 沃玛教主”，不带层数。\r\n"
            +"   没有中文名、也没有被任何场景放置的怪物（服务端里残留的其他版本数据，如 Party Demon Tower、Frost King）默认不显示；搜索时会一并显示，或勾选“显示未放置的英文名怪物”。\r\n"
            +"   右键列表行 →「修改名称…」，或直接改右侧“地图·怪物·层数”描述框（回车生效），可以给这一行改名；名称保存在工具旁的 monster_aliases.txt，不写进服务端文件。\r\n"
            +"3. 所有表格的行高列宽固定，单元格不可直接编辑，统一用右键菜单或按钮修改：\r\n"
            +"   · 怪物掉落页：右键掉落项 →「修改所选项…」改掉落组、触发概率、备注（框内也可删除）；「新增掉落项」先弹出修改框，取消则不留空项。\r\n"
            +"   · 全部掉落组页：右键组 →「修改该组…」改组描述、启用开关和组内物品；右侧物品表右键「修改所选物品…」。\r\n"
            +"   · 检查与工具页：右键缺失引用 → 直接改成有效掉落组；右键未引用组 → 修改 / 查看引用 / 删除；物品反查结果右键可改物品或掉落项。\r\n"
            +"4. 只改一只怪物时，先用「复制独立组并关联」，避免影响共用同一组的其他怪物。\r\n"
            +"5. 新建组：组页下拉框第一项「＋新建组」或组列表右键；再回到怪物掉落项，右键「修改所选项…」选中新组。0%表示不触发。\r\n"
            +"6. 权重不是独立爆率：两项权重1和3，组内分别为25%和75%。每个掉落项独立抽取一个组。\r\n"
            +"7. 组名备注（GroupName）随槽位保存：没改动的槽位逐字节保留；换了组且没改备注时自动换成新组描述。\r\n"
            +"8. 组列表可按「被怪物引用/被其他表引用/未引用」过滤；右键可查看引用情况、删除未被引用的组。删除后列表停在相邻的一行，不会跳回顶部。\r\n"
            +"   组描述是工具自己记录的（工具旁的 组描述.txt），与首行条目的描述互相独立：改组描述不会改动物品的“条目描述”，左侧组列表的“组描述”列与之联动。\r\n"
            +"9. 「未引用」会统计怪物、物件、赌博、场景挖矿、道具使用、分解、公会副本等所有表；删除前还会扫描脚本是否按 ID 引用。\r\n"
            +"10. 「检查与工具」页：怪物表缺失引用可一键清零；其他表/脚本的缺失引用只提示不修改；物品反查可查 物品→组→怪物。\r\n"
            +"11. 客户端目录自动查找，不用手选文件夹：上次位置 → 桌面/开始菜单快捷方式 → 正在运行的客户端 → 注册表 → 磁盘扫描。找到多个会弹窗让你选，找不到才需要手动选；找错时点「客户端目录…」重新指定。\r\n"
            +"12. 「读取客户端中文名」「客户端一致性校验」都只读客户端 MMOGame/Config/00000.pak（被占用时自动用临时副本），不改客户端；校验会核对掉落物品是否存在、图标是否为空，并报告两端掉落组差异。\r\n"
            +"13. CSV：一键导出到工具目录下的“导出”文件夹，完成后弹出结果窗口显示完整路径，可打开文件/所在文件夹并直接预览表格；导入按表头自动识别列，掉落组ID填0表示删除该项，无效行逐条报错。\r\n"
            +"14. 「检查与工具」页上下堆叠的表格高度固定，分隔条不可拖动。\r\n"
            +"15. 保存前停掉对应游戏服和GMServer。保存顺序为先组表后怪物表，写入后回读校验，失败自动回滚；备份目录另有 同步清单.txt。\r\n"
            +"16. 仅修改 drop_npc_id.txt、drop_group.txt。XLSX不自动同步，再次导出旧Excel会覆盖TXT。\r\n"
            +"17. 同步到云服务器后完整重启服务端验证；不改客户端、不需要编译。\r\n"
            +"18. 回滚时停服，把对应备份目录的TXT复制回 commonconfig/setting，重启。\r\n"
            +"19. 重复ID、无法解析的数值不再阻止加载，只提示警告；受影响的怪物/组禁止编辑，避免保存时把原值改成0。\r\n";
    }
    // 导出完成后的结果窗口：明确显示文件位置，可一键打开文件/所在文件夹，并在工具内直接预览导出的表格。
    public class ExportResultForm:Form
    {
        public ExportResultForm(string path,string csv)
        {
            Text="导出完成 · 怪物掉落 CSV";Size=new Size(1000,680);MinimumSize=new Size(720,440);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",9);ShowInTaskbar=false;
            var bar=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(8,0,8,6)};
            var top=new TableLayoutPanel{Dock=DockStyle.Top,AutoSize=true,ColumnCount=3,Padding=new Padding(8,8,8,4)};top.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));top.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));top.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            top.Controls.Add(new Label{Text="已导出到：",AutoSize=true,Margin=new Padding(3,6,3,3)});
            var box=new TextBox{ReadOnly=true,Text=path,Anchor=AnchorStyles.Left|AnchorStyles.Right,Margin=new Padding(3,3,3,3),BackColor=Color.White};top.Controls.Add(box,1,0);
            var copy=new Button{Text="复制路径",AutoSize=true,Margin=new Padding(3)};copy.Click+=(s,e)=>{try{Clipboard.SetText(path);copy.Text="已复制";}catch(Exception ex){Msg.Show(this,"复制失败："+ex.Message,"复制路径",MessageBoxButtons.OK,MessageBoxIcon.Warning);}};top.Controls.Add(copy,2,0);
            var open=new Button{Text="打开文件",AutoSize=true};var folder=new Button{Text="打开所在文件夹",AutoSize=true};var saveAs=new Button{Text="另存为…",AutoSize=true};var close=new Button{Text="关闭",AutoSize=true,DialogResult=DialogResult.Cancel};
            bar.Controls.Add(open);bar.Controls.Add(folder);bar.Controls.Add(saveAs);bar.Controls.Add(close);AcceptButton=close;CancelButton=close;
            open.Click+=(s,e)=>OpenWith(path);folder.Click+=(s,e)=>OpenWith(Path.GetDirectoryName(path));
            saveAs.Click+=(s,e)=>{using(var d=new SaveFileDialog{Filter="CSV文件|*.csv",FileName=Path.GetFileName(path)}){if(d.ShowDialog(this)!=DialogResult.OK)return;
                try{File.Copy(path,d.FileName,true);Msg.Info(this,"已另存到：\r\n"+d.FileName,"另存为");}catch(Exception ex){Msg.Show(this,"另存失败："+ex.Message,"另存为",MessageBoxButtons.OK,MessageBoxIcon.Warning);}}};
            var table=CsvToTable(csv);
            var grid=new DataGridView{Dock=DockStyle.Fill,ReadOnly=true,AllowUserToAddRows=false,AllowUserToDeleteRows=false,AllowUserToResizeColumns=false,AllowUserToResizeRows=false,RowHeadersVisible=false,BackgroundColor=Color.White,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill,MultiSelect=true,ClipboardCopyMode=DataGridViewClipboardCopyMode.EnableAlwaysIncludeHeaderText};
            typeof(DataGridView).GetProperty("DoubleBuffered",BindingFlags.Instance|BindingFlags.NonPublic).SetValue(grid,true,null);grid.DataSource=table;
            // 列宽按内容比例固定分配，不可拖动
            var widths=new Dictionary<string,int>{{"怪物ID",58},{"怪物名称",210},{"游戏显示名",100},{"内部名",140},{"项号",44},{"掉落组ID",66},{"触发概率%",66},{"组描述",140},{"组名备注",120},{"组内物品（ID:名称 权重 数量）",300}};
            foreach(DataGridViewColumn col in grid.Columns)if(widths.ContainsKey(col.Name))col.FillWeight=widths[col.Name];
            // 停靠顺序：后添加的先停靠。必须先加表格(Fill)，最后加路径行，否则表格会盖住顶部的路径和按钮。
            Controls.Add(grid);
            Controls.Add(new Label{Dock=DockStyle.Bottom,AutoSize=true,Padding=new Padding(8,2,8,6),ForeColor=Color.DarkSlateGray,Text="共 "+table.Rows.Count+" 行。可直接 Ctrl+A、Ctrl+C 粘贴到 Excel；用 Excel 改过后可经「导入CSV修改」批量应用。默认导出位置：工具所在目录下的“导出”文件夹。"});
            Controls.Add(bar);Controls.Add(top);
        }
        void OpenWith(string target)
        {
            if(String.IsNullOrEmpty(target)||(!File.Exists(target)&&!Directory.Exists(target))){Msg.Show(this,"位置不存在："+target,"打开",MessageBoxButtons.OK,MessageBoxIcon.Warning);return;}
            try{Process.Start(new ProcessStartInfo(target){UseShellExecute=true});}
            catch(Exception ex){Msg.Show(this,"无法打开："+ex.Message+"\r\n文件位置："+target,"打开",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
        }
        // 把导出的 CSV 文本还原成表格：ID/概率列按数字类型呈现，便于对齐和排序。
        public static DataTable CsvToTable(string csv)
        {
            var lines=(csv??"").Replace("\r\n","\n").Split('\n');var table=new DataTable();var rows=new List<string[]>();
            foreach(string line in lines)if(line.Length>0)rows.Add(Model.SplitCsv(line).ToArray());
            if(rows.Count==0)return table;
            var header=rows[0];var typed=new Dictionary<int,Type>();
            for(int k=0;k<header.Length;k++)
            {
                string name=header[k].TrimStart('\t');Type type=null;
                if(name=="怪物ID"||name=="项号"||name=="掉落组ID")type=typeof(long);else if(name.Contains("概率"))type=typeof(decimal);
                if(type==null)continue;bool ok=true;
                for(int i=1;i<rows.Count&&ok;i++){string value=k<rows[i].Length?rows[i][k].TrimStart('\t'):"";long whole;decimal part;if(type==typeof(long)){if(!Int64.TryParse(value,out whole))ok=false;}else if(!Decimal.TryParse(value,NumberStyles.Float,CultureInfo.InvariantCulture,out part))ok=false;}
                if(ok)typed[k]=type;
            }
            for(int k=0;k<header.Length;k++)table.Columns.Add(header[k].TrimStart('\t'),typed.ContainsKey(k)?typed[k]:typeof(string));
            for(int i=1;i<rows.Count;i++)
            {
                var row=table.NewRow();
                for(int k=0;k<table.Columns.Count;k++){string value=k<rows[i].Length?rows[i][k].TrimStart('\t'):"";row[k]=typed.ContainsKey(k)?Convert.ChangeType(value,typed[k],CultureInfo.InvariantCulture):(object)value;}
                table.Rows.Add(row);
            }
            return table;
        }
    }
    public class ReuseDialog:Form
    {
        public int SourceID;public bool Independent;
        readonly Model model;readonly Monster target;readonly TextBox search=new TextBox{Dock=DockStyle.Top};
        readonly DataGridView list=new DataGridView{Dock=DockStyle.Fill,ReadOnly=true,AllowUserToAddRows=false,AllowUserToResizeColumns=false,AllowUserToResizeRows=false,RowHeadersVisible=false,SelectionMode=DataGridViewSelectionMode.FullRowSelect,MultiSelect=false,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill};
        readonly CheckBox independent=new CheckBox{Text="复制为独立掉落组（之后修改物品不影响来源怪物）",AutoSize=true};
        public ReuseDialog(Model data,Monster destination)
        {
            model=data;target=destination;Text="复用怪物掉落 → "+target.ID+" "+target.Name;Size=new Size(850,630);MinimumSize=new Size(720,500);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);
            var header=new Panel{Dock=DockStyle.Top,Height=95};var note=new Label{Dock=DockStyle.Top,Height=65,Text="目标："+target.ID+" "+target.Name+"（当前 "+target.Slots.Count+" 项）\r\n搜索来源怪物的中文名 / 英文名 / ID，选择后应用。会替换目标的全部掉落项。\r\n默认复用原掉落组；若希望后续各自调整物品，请勾选下方独立复制。"};header.Controls.Add(search);header.Controls.Add(note);search.Dock=DockStyle.Bottom;
            var footer=new FlowLayoutPanel{Dock=DockStyle.Bottom,Height=82,Padding=new Padding(6)};footer.Controls.Add(independent);footer.SetFlowBreak(independent,true);
            var apply=new Button{Text="应用到目标怪物",AutoSize=true};var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};footer.Controls.Add(apply);footer.Controls.Add(cancel);CancelButton=cancel;
            Controls.Add(list);Controls.Add(header);Controls.Add(footer);search.TextChanged+=(s,e)=>RefreshRows();apply.Click+=(s,e)=>ApplySelection();list.CellDoubleClick+=(s,e)=>{if(e.RowIndex>=0)ApplySelection();};RefreshRows();
        }
        void RefreshRows(){string q=search.Text.Trim();list.DataSource=model.Monsters.Values.Where(monsterEntry=>monsterEntry.ID!=target.ID&&monsterEntry.Slots.Count>0&&(monsterEntry.ID+" "+monsterEntry.Name+" "+monsterEntry.OriginalName).IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0).OrderBy(monsterEntry=>monsterEntry.ID).Select(monsterEntry=>new{ID=monsterEntry.ID,名称=monsterEntry.BaseName+(monsterEntry.MapText.Length>0?"（"+monsterEntry.MapText+"）":""),原名称=monsterEntry.OriginalName,掉落项=monsterEntry.Slots.Count,缺失组=monsterEntry.Slots.Count(entry=>!model.Groups.ContainsKey(entry.GroupID))}).ToList();}
        void ApplySelection(){if(list.CurrentRow==null){MessageBox.Show(this,"请先选择来源怪物。");return;}SourceID=Convert.ToInt32(list.CurrentRow.Cells[0].Value);Independent=independent.Checked;DialogResult=DialogResult.OK;}
    }
    public class ItemDialog:Form
    {
        public int SelectedID;DataGridView list;TextBox search=new TextBox{Dock=DockStyle.Top};Dictionary<int,string> names;
        public ItemDialog(Dictionary<int,string> items){names=items;Text="搜索道具（双击选择）";Size=new Size(650,600);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);list=new DataGridView{Dock=DockStyle.Fill,ReadOnly=true,AllowUserToAddRows=false,AllowUserToResizeColumns=false,AllowUserToResizeRows=false,RowHeadersVisible=false,SelectionMode=DataGridViewSelectionMode.FullRowSelect,MultiSelect=false,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill};Controls.Add(list);Controls.Add(search);search.TextChanged+=(s,e)=>RefreshList();list.CellDoubleClick+=(s,e)=>{if(e.RowIndex<0)return;SelectedID=Convert.ToInt32(list.Rows[e.RowIndex].Cells[0].Value);DialogResult=DialogResult.OK;};RefreshList();}
        void RefreshList(){string q=search.Text.Trim();list.DataSource=names.Where(p=>(p.Key+" "+p.Value).IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0).OrderBy(p=>p.Key).Select(p=>new{ID=p.Key,名称=p.Value}).ToList();}
    }
    static class Program
    {
        [STAThread]static int Main(string[] args)
        {
            if(args.Length>0&&args[0]=="--self-test")return Tests.Run();
            if(args.Length>0&&args[0]=="--sync-self-check")return SourceSyncEngine.SelfCheck();
            if(args.Length>0&&args[0]=="--sync-batch")return SourceSyncEngine.RunBatch(args);
            if(args.Length>0&&args[0]=="--stress-test")return Stress.RunModel();
            if(args.Length>0&&args[0]=="--ui-stress")return Stress.RunUi();
            if(args.Length==2&&(args[0]=="--render-ui"||args[0]=="--render-ui-dpi")){Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);using(var form=new EditorForm())form.RenderPreview(args[1],args[0]=="--render-ui-dpi"?1.5f:1f);return 0;}
            Application.SetUnhandledExceptionMode(UnhandledExceptionMode.CatchException);
            Application.ThreadException+=(s,e)=>{Files.LogError(e.Exception);Msg.Show(null,"界面操作未完成："+e.Exception.Message+"\r\n未自动保存。请记录修改后重新加载；错误日志：\r\n"+Files.ErrorLog,"掉落编辑器",MessageBoxButtons.OK,MessageBoxIcon.Warning);};
            Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
            AppDomain.CurrentDomain.UnhandledException+=(s,e)=>{try{Files.LogError(e.ExceptionObject as Exception??new Exception(Convert.ToString(e.ExceptionObject)));}catch{}};
            Application.Run(new EditorForm());return 0;
        }
    }
}
