#nullable disable
using System;using System.Collections.Generic;using System.IO;using System.Linq;using System.Text;using System.Text.RegularExpressions;

namespace MonsterDrops
{
    // 某怪物模板在一张地图上的刷怪情况
    public class SpawnPlace{public int SceneID;public string Scene,Map;public int Count,Groups;}

    // 解析 commonconfig/scene/<场景目录>/*.scn，统计每个怪物模板刷在哪些地图。
    // .scn 结构：'necs' | 版本 | 4 | (类型,长度,偏移)×4
    //   第 1 节：[数量][N 条 × 148 字节]，记录开头是模板ID（定点放置的 NPC）
    //   第 2 节：刷怪组，每条 112 字节，第 2 个 int 起是 (模板ID,数量) 对，最多 4 对，以 (0,0) 结束
    //   第 3 节：变长记录（与刷怪无关）
    //   第 4 节：[数量][N 条 × 32 字节]，模板ID在第 24 字节（BOSS、稀有怪的单独放置点）
    public static class SceneSpawns
    {
        static readonly Regex TestScene=new Regex("测试|程序员");
        public class Result{public Dictionary<int,List<SpawnPlace>> ByMonster=new Dictionary<int,List<SpawnPlace>>();public int Files,Scenes,Templates;public string Note;}
        static bool Pair(byte[] b,int q,int end,HashSet<int> ids)
        {
            if(q+8>end)return false;int id=BitConverter.ToInt32(b,q),c=BitConverter.ToInt32(b,q+4);return id>0&&c>=1&&c<=500&&ids.Contains(id);
        }
        static void Add(Dictionary<int,List<SpawnPlace>> by,int id,int sid,string scene,string map,int count)
        {
            List<SpawnPlace> list;SpawnPlace p;if(!by.TryGetValue(id,out list))by[id]=list=new List<SpawnPlace>();
            p=list.FirstOrDefault(x=>x.Map==map);
            if(p==null){p=new SpawnPlace{SceneID=sid,Scene=scene,Map=map};list.Add(p);}
            p.Count+=count;p.Groups++;
        }
        static void Parse(byte[] b,HashSet<int> ids,Action<int,int> add)
        {
            if(b.Length<16||b[0]!=0x6E||b[1]!=0x65||b[2]!=0x63||b[3]!=0x73)return;   // 'necs'
            int n=BitConverter.ToInt32(b,8);if(n<0||n>32)return;
            for(int e=0;e<n&&12+e*12+12<=b.Length;e++)
            {
                int type=BitConverter.ToInt32(b,12+e*12),len=BitConverter.ToInt32(b,16+e*12),off=BitConverter.ToInt32(b,20+e*12);
                if(off<0||len<0||(long)off+len>b.Length)continue;
                if(type==1)
                {
                    if(len<4)continue;int cnt=BitConverter.ToInt32(b,off);if(cnt<0||(long)off+4+(long)cnt*148L>b.Length)continue;
                    for(int r=0;r<cnt;r++){int id=BitConverter.ToInt32(b,off+4+r*148);if(id>0&&ids.Contains(id))add(id,1);}
                }
                else if(type==2)
                {
                    int end=off+len,q=off;var runs=new List<Tuple<int,int>>();
                    while(q+8<=end){if(Pair(b,q,end,ids)){int st=q;while(Pair(b,q,end,ids)&&q-st<8*8)q+=8;runs.Add(Tuple.Create(st,q));}else q+=4;}
                    // 连续 2 对以上直接信任；单对要求其前 4 字节是坐标层掩码特征值，否则视为数值巧合
                    var ctx=new HashSet<int>{2046,2047,0,1,15700273};for(int k=32750;k<=32767;k++)ctx.Add(k);
                    foreach(var r in runs)if(r.Item2-r.Item1>=16&&r.Item1>=off+4)ctx.Add(BitConverter.ToInt32(b,r.Item1-4));
                    foreach(var r in runs)
                    {
                        int pairs=r.Item2-r.Item1;bool keep=(pairs>=16&&pairs<=64)||(pairs==8&&r.Item1>=off+4&&ctx.Contains(BitConverter.ToInt32(b,r.Item1-4)));
                        if(!keep)continue;
                        for(int pk=r.Item1;pk<r.Item2;pk+=8)add(BitConverter.ToInt32(b,pk),BitConverter.ToInt32(b,pk+4));
                    }
                }
                else if(type==4)
                {
                    // 第 4 节：BOSS、稀有怪的单独放置点。全部场景文件校准：记录 32 字节、模板ID在第 24 字节时命中率最高。
                    if(len<4)continue;int cnt=BitConverter.ToInt32(b,off);if(cnt<0||(long)off+4+(long)cnt*32L>b.Length)continue;
                    for(int r=0;r<cnt;r++){int id=BitConverter.ToInt32(b,off+4+r*32+24);if(id>0&&ids.Contains(id))add(id,1);}
                }
            }
        }
        public static Result Load(string root,HashSet<int> npcIds)
        {
            var r=new Result();string setting=Path.Combine(root,"commonconfig","setting"),sceneDir=Path.Combine(root,"commonconfig","scene"),sceneFile=Path.Combine(setting,"scene.txt");
            if(!File.Exists(sceneFile)||!Directory.Exists(sceneDir)){r.Note="未找到 commonconfig/scene 或 scene.txt，无法附加刷怪地图";return r;}
            var t=Table.Load(sceneFile);int cEx=t.ColOpt("ExportMapName"),cName=t.ColOpt("MapDisplayName");if(cEx<0||cName<0){r.Note="scene.txt 缺少 ExportMapName / MapDisplayName 列";return r;}
            var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach(var row in t.Rows)
            {
                int sid=Model.Num(t.Get(row,"SceneID"));string ex=t.Get(row,"ExportMapName").Trim(),name=t.Get(row,"MapDisplayName").Trim();
                if(sid<=0||ex.Length==0||name.Length==0||TestScene.IsMatch(name)||!seen.Add(ex))continue;   // 跳过测试场景与重复场景目录
                string dir=Path.Combine(sceneDir,ex);if(!Directory.Exists(dir))continue;
                string[] files;try{files=Directory.GetFiles(dir,"*.scn");}catch{continue;}
                bool any=false;
                foreach(string f in files)
                {
                    byte[] b;try{b=File.ReadAllBytes(f);}catch{continue;}
                    r.Files++;any=true;
                    try{Parse(b,npcIds,(id,count)=>Add(r.ByMonster,id,sid,ex,name,count));}
                    catch(Exception ex2){Files.LogError(new Exception("解析场景刷怪文件失败："+f+" "+ex2.Message));}
                }
                if(any)r.Scenes++;
            }
            foreach(var list in r.ByMonster.Values)list.Sort((a,b2)=>b2.Count!=a.Count?b2.Count.CompareTo(a.Count):string.CompareOrdinal(a.Map,b2.Map));
            r.Templates=r.ByMonster.Count;
            r.Note=r.Files==0?"场景目录下没有 .scn 文件，无法附加刷怪地图":String.Format("刷怪数据：{0} 个场景、{1} 个 .scn 文件，{2} 种怪物有刷怪记录",r.Scenes,r.Files,r.Templates);
            return r;
        }
    }

    // 怪物显示名：游戏内显示名（去掉末尾编号）+（刷怪地图）
    public class MonsterLabel{public string Text,Numbered,Base,MapText,NumberedBase;public int Number=-1;public bool Elite;}
    // 怪物列表的一行：同一张地图（或同一区域）上同名的怪物模板合并成一行，名称为“地图 怪物 层数”。
    // 模板（如 僵尸01～05）只是外观不同的同一个怪物，游戏里显示名相同，所以算一行；修改时同步到全部模板。
    // 全部用属性而不是字段：表格绑定只认属性，字段绑上去是空白列。
    public class MonsterRow
    {
        public List<Monster> Monsters{get;set;}
        public Monster Monster{get{return Monsters[0];}}
        public SpawnPlace Place{get;set;}public string Name{get;set;}public string SearchKey{get;set;}public string MapBase{get;set;}public int SceneID{get;set;}public int Floor{get;set;}
        // 没有场景记录时的区域（来自 drop_npc_id.txt 的 npcmap 列或怪物图鉴）
        public string Area{get;set;}
        // 工具自动生成的名称；Name 是别名（用户改过）或自动名称
        public string AutoName{get;set;}public bool IsAlias{get;set;}
        // 这一行包含多个模板且掉落配置不一致：右侧只编辑选中的那个模板
        public bool InSync{get;set;}
        // 没有中文名、也没有被任何场景放置的怪物（服务端里残留的其他版本数据），默认不显示
        public bool Hidden{get;set;}
        public int ID{get{return Monster.ID;}}public int Level{get{return Monster.Level;}}
        public string TemplateList{get{return String.Join("、",Monsters.Select(x=>x.ID.ToString()));}}
        public override string ToString(){return ID+" "+Name;}
    }
    public static class MonsterNames
    {
        static readonly Regex TailNumber=new Regex(@"(\d+)$"),MapFloor=new Regex(@"^(.+?)([一二三四五六七八九十]+|\d+)层$"),Spaces=new Regex(@"[\s\u3000]+");
        static readonly string DigitChars="零一二三四五六七八九";
        public static string Cn(int n)
        {
            if(n<10)return DigitChars[Math.Max(0,n)].ToString();if(n<20)return "十"+(n%10==0?"":DigitChars[n%10].ToString());if(n<100)return DigitChars[n/10]+"十"+(n%10==0?"":DigitChars[n%10].ToString());
            return n.ToString();
        }
        public static int ParseFloor(string s)
        {
            if(s.All(char.IsDigit)){int v;return Int32.TryParse(s,out v)?v:-1;}
            int value=0;foreach(char c in s){if(c=='十')value=(value==0?1:value)*10;else{int d=DigitChars.IndexOf(c);if(d<0)return -1;value+=d;}}
            return value;
        }
        public static string Normalize(string s)
        {
            if(s==null)return "";var sb=new StringBuilder();bool space=false;
            foreach(char c in s.Trim()){if(Char.IsWhiteSpace(c)||c=='\u3000'){space=sb.Length>0;}else{if(space)sb.Append(' ');space=false;sb.Append(c);}}
            return sb.ToString();
        }
        class Group{public string Base,Map;public List<int> Floors=new List<int>();public int Total;}
        static string GroupText(Group g,bool withFloors)
        {
            if(!withFloors)return g.Floors.Count>0?g.Base:g.Map;
            if(g.Floors.Count==0)return g.Map;if(g.Floors.Count==1)return g.Base+Cn(g.Floors[0])+"层";
            g.Floors.Sort();bool contiguous=g.Floors[g.Floors.Count-1]-g.Floors[0]==g.Floors.Count-1;
            if(contiguous&&g.Floors.Count>=3)return g.Base+Cn(g.Floors[0])+"~"+Cn(g.Floors[g.Floors.Count-1])+"层";
            return g.Base+String.Join("、",g.Floors.Select(Cn))+"层";
        }
        // 把刷怪地图压缩成短文本：同一副本的连续层合并（如“石墓一~五层”），过长时省略层数或截断为“等N图”
        public static string MapText(List<SpawnPlace> maps,int limit)
        {
            if(maps==null||maps.Count==0)return "";
            var groups=new List<Group>();
            foreach(var p in maps)
            {
                var g=new Group{Map=p.Map};var m=MapFloor.Match(p.Map);
                if(m.Success&&m.Groups[1].Value.Length>0){int floor=ParseFloor(m.Groups[2].Value);if(floor>0){g.Base=m.Groups[1].Value;g.Floors.Add(floor);}}
                string key=g.Floors.Count>0?g.Base:g.Map;var same=groups.FirstOrDefault(other=>(other.Floors.Count>0?other.Base:other.Map)==key);
                if(same==null){g.Total=p.Count;groups.Add(g);}else{same.Total+=p.Count;if(g.Floors.Count>0&&!same.Floors.Contains(g.Floors[0]))same.Floors.Add(g.Floors[0]);}
            }
            var ordered=groups.OrderByDescending(gr=>gr.Total).ToList();
            string text=String.Join("·",ordered.Select(gr=>GroupText(gr,true)));
            if(text.Length<=limit)return text;
            text=String.Join("·",ordered.Select(gr=>GroupText(gr,false)));
            if(text.Length<=limit)return text;
            int total=maps.Select(pl=>pl.Map).Distinct().Count(),used=0;var sb=new StringBuilder();
            foreach(var g in ordered)
            {
                string piece=GroupText(g,false);int extra=(sb.Length>0?1:0)+piece.Length;
                if(sb.Length>0&&sb.Length+extra+("等"+total+"图").Length>limit)break;
                if(sb.Length>0)sb.Append('·');sb.Append(piece);used++;
            }
            if(used<groups.Count)sb.Append("等").Append(total).Append("图");
            return sb.ToString();
        }
        // 地图明细：最多列出 max 张，其余汇总为数量
        public static string MapsDetail(List<SpawnPlace> maps,int max=60)
        {
            if(maps==null||maps.Count==0)return "（场景数据中未找到刷怪记录）";
            string shown=String.Join("、",maps.Take(max).Select(p=>p.Map+" ×"+p.Count));
            return maps.Count>max?shown+" …（共 "+maps.Count+" 张地图，完整列表见悬浮提示）":shown;
        }
        public static MonsterLabel Build(string inGame,string dev,string serverName,int quality,List<SpawnPlace> maps,int devFloor)
        {
            string src=Normalize(inGame);if(src.Length==0)src=Normalize(dev);if(src.Length==0)src=Normalize(serverName);
            string text,numbered=null,mapText=null;int number=-1;
            var m=TailNumber.Match(src);string core=src;
            if(m.Success&&m.Index>0)
            {
                number=Int32.TryParse(m.Groups[1].Value,out number)?number:-1;if(number>=0)core=src.Substring(0,m.Index).TrimEnd();
            }
            // “天狼蜘蛛99”这类两位数编号 + 内部名带“精英/稀有”（或品质为精英） → 精英；英文兜底名里的数字是模板编号，不适用
            bool elite=number>=90&&number<=99&&(dev!=null&&(dev.Contains("精英")||dev.Contains("稀有"))||quality==6);
            if(elite)core+="精英";
            if(maps==null||maps.Count==0){text=core;if(m.Success&&m.Index>0&&!elite)numbered=src;}
            else
            {
                var use=maps;
                if(maps.Count==1&&!MapFloor.IsMatch(maps[0].Map)&&devFloor>0)use=new List<SpawnPlace>{new SpawnPlace{Map=maps[0].Map+Cn(devFloor)+"层",Count=maps[0].Count}};
                mapText=MapText(use,18);
                text=core+"（"+mapText+"）";if(m.Success&&m.Index>0&&!elite)numbered=src+"（"+mapText+"）";
            }
            return new MonsterLabel{Text=text,Numbered=numbered,Base=core,MapText=mapText??"",Number=number,Elite=elite,NumberedBase=(m.Success&&m.Index>0&&!elite)?src:core};
        }
        // 解析地图名的层数：“石墓三层” → 基名“石墓”、第 3 层；“石墓阵” → 无层数
        public static bool TryFloor(string map,out string baseName,out int floor)
        {
            baseName=map??"";floor=0;var m=MapFloor.Match(map??"");
            if(!m.Success||m.Groups[1].Value.Length==0)return false;
            int n=ParseFloor(m.Groups[2].Value);if(n<=0)return false;
            baseName=m.Groups[1].Value;floor=n;return true;
        }
        // 行标签：有层数的地图为“地图 怪物 层数”（石墓 黑野猪 三层），否则为“地图 怪物”（石墓阵 黑野猪）
        public static string RowLabel(string core,string mapBase,int floor,string mapName)
        {
            return floor>0?mapBase+" "+core+" "+Cn(floor)+"层":(mapName??"")+" "+core;
        }
    }
}
