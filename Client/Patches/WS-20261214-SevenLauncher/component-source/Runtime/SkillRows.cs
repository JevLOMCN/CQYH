using System.Buffers.Binary;
using System.Text;

// Read-only projection for the original Scaleform list. No character identifiers,
// input commands or currency. Only the world can change skill levels.
sealed class SkillRows : IDisposable {
    readonly record struct Skill(int Id,int Book,string Name,string Description,string Icon,string BookIcon);
    static readonly Skill[] data=[new(1132,38001,"强化攻杀剑术","触发攻杀剑术后提升下一击的命中概率与伤害。","MMO_UIIcon.Formal_SkillIcon.War_PowerSlash","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(1135,38002,"强化野蛮冲撞","野蛮冲撞造成额外的伤害，并短时间内提升角色移动速度。","MMO_UIIcon.Formal_SkillIcon.Warrior_DashNew","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(2738,38004,"强化瞬息移动","使用任意技能时，有概率沟通虚空之力，提升角色移动速度、敏捷、魔法闪避。","MMO_UIIcon.Formal_SkillIcon.Mage_DefenseRing","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(2741,38003,"强化诱惑之光","拥有3名宠物时，提升所有宠物造成的伤害。","MMO_UIIcon.Formal_SkillIcon.Mag_Thunder","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(1732,38007,"强化潜行术","必定隐身一秒，概率移除战术标记效果，并短时间内提升角色抗性","MMO_UIIcon.Formal_SkillIcon.Assassin_new_Sneak","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(1733,38008,"强化致残毒药","提升对致残敌人造成的伤害，并降低致残后对手的缓回药物恢复效果。","MMO_UIIcon.Formal_SkillIcon.Assassin_new_Poison","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(2143,38009,"强化二连射","二连射攻击目标时有概率降低目标护甲","MMO_UIIcon.Formal_SkillIcon.Archer_DoubleShot","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(2144,38010,"强化战术标记","攻击被战术标记的目标，有概率提升角色射箭速度。","MMO_UIIcon.Formal_SkillIcon.Archer_AimTarget","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(3101,38005,"强化精神力战法","调用精神力释放技能时，有概率增加自身与宠物的属性。","MMO_UIIcon.Formal_SkillIcon.Tao_SpiritTactic","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(3104,38006,"强化施毒术","击杀被施毒的目标时，目标剩余毒素发生爆炸，对目标周围敌人造成伤害。","MMO_UIIcon.Formal_SkillIcon.Tao_Poison","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(1304,38011,"强化狂飙突刺","突刺命中目标敌人后，短时间内降低目标物理防御。","MMO_UIIcon.Formal_SkillIcon.Spear_Lunge","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(1305,38012,"强化钩镰枪法","触发钩镰流血效果时，有概率一次叠加两层撕裂效果，攻击有五层撕裂效果的目标时，有概率增加对其造成的伤害。","MMO_UIIcon.Formal_SkillIcon.Spear_BarbSpear","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(3303,38013,"强化驭魂咒","宠物造成伤害时，主人恢复一定数量的生命值。","MMO_UIIcon.Formal_SkillIcon.Sorcerer_BattleSoul","MMO_ItemIcon_SkillBook.SkillBookCK2"),
new(3304,38014,"强化妖能化晶","消耗妖能化晶时，为自身增加一层吸伤护盾。","MMO_UIIcon.Formal_SkillIcon.Sorcerer_GhostCrystal","MMO_ItemIcon_SkillBook.SkillBookCK2")];
    const string StoneIcon="MMO_ItemIcon_Supplies.med_ore4";
    readonly int[] level=new int[2];
    readonly bool[] active=new bool[2];
    string? folder;
    FileStream? lease;
    int job=-1;
    bool published;
    const string Unavailable="等待同步";
    public bool Ready=>published && Single();
    public void Begin(string root){
        try{
            folder=Path.Combine(root,"MMOGame","LocalSkillPreview");
            Directory.CreateDirectory(folder);
            lease=new FileStream(Path.Combine(folder,Guid.NewGuid().ToString("N")+".lease"),FileMode.CreateNew,FileAccess.Write,FileShare.Read,1,FileOptions.DeleteOnClose);
            Clear();
        }catch(Exception e) when(e is IOException or UnauthorizedAccessException){published=false;}
    }
    bool Single(){
        try{return folder!=null&&lease!=null&&Directory.EnumerateFiles(folder,"*.lease").Take(2).Count()==1;}
        catch(Exception e) when(e is IOException or UnauthorizedAccessException){return false;}
    }
    void Save(string text){
        published=false;
        if(folder==null||lease==null)return;
        var target=Path.Combine(folder,"rows.txt");
        var temp=lease.Name+".tmp";
        try{
            File.WriteAllText(temp,text,new UTF8Encoding(false));
            if(text!=Unavailable&&!Single())File.WriteAllText(temp,Unavailable);
            File.Move(temp,target,true);
            published=text!=Unavailable&&Single();
        }catch(Exception e) when(e is IOException or UnauthorizedAccessException){published=false;}
    }
    public void Clear(){job=-1;Array.Clear(level);Array.Clear(active);Save(Unavailable);}
    public void Dispose(){if(lease!=null){Clear();lease.Dispose();lease=null;}}
    public void Feed(int cls,int op,ReadOnlySpan<byte> b){
        if(op==435){Array.Clear(level);Array.Clear(active);job=cls;}
        if(job!=cls||job is <0 or >6)return;
        for(int pos=op==435?8:2;pos<b.Length;pos+=6){
            int idx=BinaryPrimitives.ReadUInt16LittleEndian(b[pos..])-1;
            level[idx]=BinaryPrimitives.ReadUInt16LittleEndian(b[(pos+2)..]);
            active[idx]=BinaryPrimitives.ReadUInt16LittleEndian(b[(pos+4)..])==1;
        }
        var fields=new List<string>{"N28",active.Count(x=>x)+"/2"};
        for(int i=0;i<2;i++){
            var s=data[job*2+i];int lv=level[i];
            string state=lv==0?"未习得":active[i]?"已激活":"未激活";
            string desc=s.Description+(lv==0?" 40级后，右键使用本职业强化技能书学习。":lv==3?" 已满级。":$" 升级消耗同名技能书1本、砺心石{500*lv}个。");
            // The stock click handlers look up SpellID -> ID in strengthen_skill.
            // They send the mapped slot to the server, not this display key.
            fields.AddRange([s.Id.ToString(),s.Name,s.Icon,s.Book.ToString(),s.BookIcon,lv.ToString(),
                active[i]?"1":"0",state,desc,((s.Id<<16)+(Math.Max(lv,1)<<8)).ToString(),StoneIcon,(500*lv).ToString()]);
        }
        Save(string.Join('|',fields));
    }
}
