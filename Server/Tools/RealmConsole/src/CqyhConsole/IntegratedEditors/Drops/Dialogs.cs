#nullable disable
using System;using System.Collections.Generic;using System.Drawing;using System.Globalization;using System.Linq;using System.Windows.Forms;

namespace MonsterDrops
{
    // 对话框里的表格：只读、整行选择，行高列宽固定不可拖动
    static class DialogGrid
    {
        public static DataGridView Make()
        {
            return new DataGridView{Dock=DockStyle.Fill,AutoGenerateColumns=false,ReadOnly=true,AllowUserToAddRows=false,AllowUserToDeleteRows=false,AllowUserToResizeColumns=false,AllowUserToResizeRows=false,RowHeadersVisible=false,SelectionMode=DataGridViewSelectionMode.FullRowSelect,MultiSelect=false,AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill,BackgroundColor=Color.White};
        }
        public static void Columns(DataGridView g,string[] names,string[] labels)
        {
            for(int i=0;i<names.Length;i++)g.Columns.Add(new DataGridViewTextBoxColumn{Name=names[i],DataPropertyName=names[i],HeaderText=labels[i],ReadOnly=true,SortMode=DataGridViewColumnSortMode.NotSortable});
        }
        public static void Warn(IWin32Window owner,string message,string title){MessageBox.Show(owner,message,title,MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    }

    // 选择掉落组：按组ID、描述或物品名搜索，双击或回车确认
    public class GroupPickerDialog:Form
    {
        public int SelectedID{get;set;}readonly Model model;readonly DataGridView list=DialogGrid.Make();readonly TextBox search=new TextBox{Width=280};readonly Dictionary<int,string> keys=new Dictionary<int,string>();
        internal int RowCount{get{return list.Rows.Count;}}
        public GroupPickerDialog(Model model,int current)
        {
            this.model=model;Text="选择掉落组";Size=new Size(860,620);MinimumSize=new Size(640,420);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);ShowInTaskbar=false;
            var top=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(8)};top.Controls.Add(new Label{Text="搜索组ID / 描述 / 物品名",AutoSize=true,Margin=new Padding(3,7,3,3)});top.Controls.Add(search);
            var bottom=new FlowLayoutPanel{Dock=DockStyle.Bottom,AutoSize=true,Padding=new Padding(8),FlowDirection=FlowDirection.RightToLeft};
            var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};var ok=new Button{Text="使用所选组",AutoSize=true};bottom.Controls.Add(cancel);bottom.Controls.Add(ok);AcceptButton=ok;CancelButton=cancel;
            DialogGrid.Columns(list,new[]{"ID","Desc","Ref","Items"},new[]{"组ID","组描述","引用数","组内物品"});
            list.Columns[0].FillWeight=70;list.Columns[1].FillWeight=150;list.Columns[2].FillWeight=64;list.Columns[3].FillWeight=280;
            Controls.Add(list);Controls.Add(top);Controls.Add(bottom);
            // 搜索关键字只算一次，输入时不重复拼接几万个组的物品名
            foreach(var g in model.Groups.Values)keys[g.ID]=g.ID+" "+(g.Description??"")+" "+String.Join(" ",g.Items.Select(x=>model.ItemName(x.ItemID)));
            search.TextChanged+=(s,e)=>RefreshList(current);list.CellDoubleClick+=(s,e)=>{if(e.RowIndex>=0)Pick();};ok.Click+=(s,e)=>Pick();
            RefreshList(current);
        }
        void RefreshList(int current)
        {
            string q=search.Text.Trim();
            var rows=model.Groups.Values.Where(g=>q.Length==0||keys[g.ID].IndexOf(q,StringComparison.OrdinalIgnoreCase)>=0).OrderBy(g=>g.ID)
                .Select(g=>new{ID=g.ID,Desc=g.Description,Ref=model.RefTotal(g.ID),Items=String.Join(" / ",g.Items.Take(4).Select(x=>model.ItemName(x.ItemID)))+(g.Items.Count>4?"…":"")}).ToList();
            list.DataSource=rows;
            int index=rows.FindIndex(r=>r.ID==current);if(index>=0)list.CurrentCell=list.Rows[index].Cells[0];
        }
        void Pick(){if(list.CurrentRow==null){DialogGrid.Warn(this,"先选择一个掉落组。","选择掉落组");return;}SelectedID=Convert.ToInt32(list.CurrentRow.Cells[0].Value);DialogResult=DialogResult.OK;}
    }

    // 修改掉落项：掉落组ID、触发概率、组名备注。只负责收集输入，写回由调用方完成。
    public class SlotEditDialog:Form
    {
        public int GroupID;public decimal Percent;public string Remark;public bool RemarkEdited,DeleteRequested;
        readonly Model model;readonly TextBox groupText=new TextBox{Width=130},percentText=new TextBox{Width=110},remarkText=new TextBox{Width=452};readonly Label info=new Label{AutoSize=true,MaximumSize=new Size(640,0),Margin=new Padding(3,2,3,6)};string initialRemark;
        public SlotEditDialog(Model model,string title,int groupID,decimal percent,string remark)
        {
            this.model=model;Text="修改掉落项 — "+title;
            AutoSize=true;AutoSizeMode=AutoSizeMode.GrowAndShrink;MinimumSize=new Size(680,0);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;MinimizeBox=false;ShowInTaskbar=false;
            var table=new TableLayoutPanel{AutoSize=true,ColumnCount=3};for(int i=0;i<3;i++)table.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            table.Controls.Add(new Label{Text="掉落组ID",AutoSize=true,Margin=new Padding(3,7,3,3)});table.Controls.Add(groupText);
            var pick=new Button{Text="选择掉落组…",AutoSize=true};pick.Click+=(s,e)=>{using(var d=new GroupPickerDialog(model,CurrentGroup()))if(d.ShowDialog(this)==DialogResult.OK)groupText.Text=d.SelectedID.ToString();};table.Controls.Add(pick);
            table.SetColumnSpan(info,3);table.Controls.Add(info);
            table.Controls.Add(new Label{Text="触发概率(%)",AutoSize=true,Margin=new Padding(3,7,3,3)});table.Controls.Add(percentText);
            var hint=new Label{AutoSize=true,ForeColor=Color.DarkSlateGray,Margin=new Padding(9,7,3,3),Text="0~100，最多4位小数；100 = 每次必掉"};table.Controls.Add(hint);
            table.Controls.Add(new Label{Text="组名备注",AutoSize=true,Margin=new Padding(3,7,3,3)});table.SetColumnSpan(remarkText,2);table.Controls.Add(remarkText);
            var bottom=new FlowLayoutPanel{AutoSize=true,Margin=new Padding(0,8,0,0),FlowDirection=FlowDirection.RightToLeft};
            var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};var ok=new Button{Text="确定",AutoSize=true};var delete=new Button{Text="删除此项",AutoSize=true};
            bottom.Controls.Add(cancel);bottom.Controls.Add(ok);bottom.Controls.Add(delete);
            var root=new TableLayoutPanel{AutoSize=true,ColumnCount=1,Padding=new Padding(12)};root.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));root.Controls.Add(table);root.Controls.Add(bottom);
            Controls.Add(root);AcceptButton=ok;CancelButton=cancel;
            groupText.Text=groupID>0?groupID.ToString():"";percentText.Text=percent.ToString("0.####",CultureInfo.InvariantCulture);remarkText.Text=remark??"";initialRemark=remarkText.Text;
            groupText.TextChanged+=(s,e)=>UpdateInfo();percentText.TextChanged+=(s,e)=>UpdateInfo();UpdateInfo();
            ok.Click+=(s,e)=>{string error;if(TryApply(out error))DialogResult=DialogResult.OK;else DialogGrid.Warn(this,error,"输入无效");};
            delete.Click+=(s,e)=>{if(MessageBox.Show(this,"删除这一条掉落项？\r\n仅修改编辑状态，保存前可重新加载放弃。","删除掉落项",MessageBoxButtons.YesNo,MessageBoxIcon.Question)==DialogResult.Yes){DeleteRequested=true;DialogResult=DialogResult.OK;}};
        }
        int CurrentGroup(){int g;return Int32.TryParse(groupText.Text.Trim(),out g)?g:0;}
        // 自动化测试用：直接填入三个输入框
        internal void Fill(string group,string percent,string remark){groupText.Text=group??"";percentText.Text=percent??"";remarkText.Text=remark??"";}
        void UpdateInfo()
        {
            int g=CurrentGroup();LootGroup grp;decimal p;
            if(g<=0){info.Text="尚未选择掉落组；不知道填什么可点“选择掉落组…”。";return;}
            if(!model.Groups.TryGetValue(g,out grp)){info.Text="掉落组 "+g+" 不存在。";return;}
            info.Text=String.Format("组内容：{0}（{1} 项，被 {2} 只怪物引用）",String.Join(" / ",grp.Items.Take(5).Select(x=>model.ItemName(x.ItemID)))+(grp.Items.Count>5?"…":""),grp.Items.Count,model.ReferenceCount(g))
                +(Decimal.TryParse(percentText.Text.Trim(),NumberStyles.Float,CultureInfo.InvariantCulture,out p)&&p==0?"\r\n注意：当前概率为 0%，这一项永远不会触发。":"");
        }
        public bool TryApply(out string error)
        {
            error="";int g;decimal p;
            if(!Int32.TryParse(groupText.Text.Trim(),out g)||g<=0){error="掉落组ID必须是正整数；不知道填什么可点“选择掉落组…”。";return false;}
            if(!model.Groups.ContainsKey(g)){error="掉落组 "+g+" 不存在，请重新选择。";return false;}
            if(!Decimal.TryParse(percentText.Text.Trim(),NumberStyles.Float,CultureInfo.InvariantCulture,out p)||p<0||p>100||p*10000m!=Decimal.Truncate(p*10000m)){error="触发概率应在 0~100 之间，最多 4 位小数，例如 30 或 0.5。";return false;}
            string remark=remarkText.Text;
            if(remark.IndexOf('\t')>=0||remark.IndexOf('\r')>=0||remark.IndexOf('\n')>=0){error="组名备注不能含制表符或换行。";return false;}
            GroupID=g;Percent=p;Remark=remark;RemarkEdited=remark!=initialRemark;return true;
        }
    }

    // 修改物品条目：物品ID、权重、最少/最多数量、条目描述
    public class ItemEditDialog:Form
    {
        public int ItemID,Weight,Min,Max;public string Description;
        readonly Model model;readonly TextBox itemText=new TextBox{Width=110},weightText=new TextBox{Width=90},minText=new TextBox{Width=80},maxText=new TextBox{Width=80},descText=new TextBox{Width=452};readonly Label name=new Label{AutoSize=true,ForeColor=Color.DarkSlateGray,Margin=new Padding(6,7,3,3)};
        public ItemEditDialog(Model model,string title,int itemID,int weight,int min,int max,string desc)
        {
            this.model=model;Text="修改物品条目 — "+title;
            AutoSize=true;AutoSizeMode=AutoSizeMode.GrowAndShrink;MinimumSize=new Size(680,0);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;MinimizeBox=false;ShowInTaskbar=false;
            var table=new TableLayoutPanel{AutoSize=true,ColumnCount=6};for(int i=0;i<6;i++)table.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            table.Controls.Add(new Label{Text="物品ID",AutoSize=true,Margin=new Padding(3,7,3,3)});table.Controls.Add(itemText);
            var pick=new Button{Text="搜索选择物品…",AutoSize=true};pick.Click+=(s,e)=>{using(var d=new ItemDialog(model.ItemNames))if(d.ShowDialog(this)==DialogResult.OK)SetItem(d.SelectedID);};table.Controls.Add(pick);table.SetColumnSpan(name,3);table.Controls.Add(name);
            table.Controls.Add(new Label{Text="权重",AutoSize=true,Margin=new Padding(3,7,3,3)});table.Controls.Add(weightText);
            table.Controls.Add(new Label{Text="最少数量",AutoSize=true,Margin=new Padding(12,7,3,3)});table.Controls.Add(minText);
            table.Controls.Add(new Label{Text="最多数量",AutoSize=true,Margin=new Padding(12,7,3,3)});table.Controls.Add(maxText);
            table.Controls.Add(new Label{Text="条目描述",AutoSize=true,Margin=new Padding(3,7,3,3)});table.SetColumnSpan(descText,5);table.Controls.Add(descText);
            var bottom=new FlowLayoutPanel{AutoSize=true,Margin=new Padding(0,8,0,0),FlowDirection=FlowDirection.RightToLeft};var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};var ok=new Button{Text="确定",AutoSize=true};bottom.Controls.Add(cancel);bottom.Controls.Add(ok);
            var root=new TableLayoutPanel{AutoSize=true,ColumnCount=1,Padding=new Padding(12)};root.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));root.Controls.Add(table);root.Controls.Add(bottom);
            Controls.Add(root);AcceptButton=ok;CancelButton=cancel;
            itemText.Text=itemID.ToString();weightText.Text=weight.ToString();minText.Text=min.ToString();maxText.Text=max.ToString();descText.Text=desc??"";UpdateName();
            itemText.TextChanged+=(s,e)=>UpdateName();
            ok.Click+=(s,e)=>{string error;if(TryApply(out error))DialogResult=DialogResult.OK;else DialogGrid.Warn(this,error,"输入无效");};
        }
        // 从物品选择框回来：条目描述还是旧物品名（或为空）时跟着换成新物品名
        void SetItem(int id)
        {
            int old;Int32.TryParse(itemText.Text.Trim(),out old);string d=descText.Text.Trim();
            itemText.Text=id.ToString();if(d.Length==0||d==model.ItemName(old))descText.Text=model.ItemName(id);
        }
        void UpdateName(){int id;name.Text=Int32.TryParse(itemText.Text.Trim(),out id)?model.ItemName(id):"";}
        // 自动化测试用：直接填入五个输入框
        internal void Fill(string item,string weight,string min,string max,string desc){itemText.Text=item??"";weightText.Text=weight??"";minText.Text=min??"";maxText.Text=max??"";descText.Text=desc??"";}
        public bool TryApply(out string error)
        {
            error="";
            if(!Int32.TryParse(itemText.Text.Trim(),out ItemID)||!model.ItemNames.ContainsKey(ItemID)){error="物品ID不存在，请点“搜索选择物品…”选择。";return false;}
            if(!Int32.TryParse(weightText.Text.Trim(),out Weight)||Weight<0){error="权重必须是不小于 0 的整数。";return false;}
            if(!Int32.TryParse(minText.Text.Trim(),out Min)||Min<1){error="最少数量必须是不小于 1 的整数。";return false;}
            if(!Int32.TryParse(maxText.Text.Trim(),out Max)||Max<Min){error="最多数量必须是不小于最少数量的整数。";return false;}
            Description=descText.Text;
            if(Description.IndexOf('\t')>=0||Description.IndexOf('\r')>=0||Description.IndexOf('\n')>=0){error="条目描述不能含制表符或换行。";return false;}
            return true;
        }
        // 把对话框里确认过的值写回物品条目
        public void ApplyTo(LootItem x){x.ItemID=ItemID;x.ItemName=model.ItemName(ItemID);x.Weight=Weight;x.Min=Min;x.Max=Max;x.Description=Description??"";}
    }

    // 修改掉落组：描述、组开关，以及组内物品的增删改（确定时整体校验并写回）
    public class GroupEditDialog:Form
    {
        readonly Model model;readonly LootGroup group;readonly TextBox desc=new TextBox{Width=430,Anchor=AnchorStyles.Left|AnchorStyles.Right};
        readonly CheckBox enabled=new CheckBox{Text="启用该组",AutoSize=true},byLevel=new CheckBox{Text="受等级差修正",AutoSize=true},random=new CheckBox{Text="随机耐久",AutoSize=true};
        readonly DataGridView list=DialogGrid.Make();readonly Label note=new Label{AutoSize=true,ForeColor=Color.DarkSlateGray,Margin=new Padding(12,7,3,3)};
        public GroupEditDialog(Model model,LootGroup group)
        {
            this.model=model;this.group=group;Text="修改掉落组 — "+group.ID+(group.RawIssue?"  ⚠ 原始行含无法解析的数值，禁止编辑":"");Size=new Size(900,640);MinimumSize=new Size(700,440);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);ShowInTaskbar=false;MinimizeBox=false;
            var top=new TableLayoutPanel{Dock=DockStyle.Top,AutoSize=true,ColumnCount=2,Padding=new Padding(10,10,10,4)};top.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));top.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
            top.Controls.Add(new Label{Text="组描述",AutoSize=true,Margin=new Padding(3,7,3,3)});top.Controls.Add(desc);
            var flags=new FlowLayoutPanel{AutoSize=true,Margin=new Padding(0,4,0,0)};flags.Controls.Add(enabled);flags.Controls.Add(byLevel);flags.Controls.Add(random);flags.Controls.Add(note);top.SetColumnSpan(flags,2);top.Controls.Add(flags);
            DialogGrid.Columns(list,new[]{"ItemID","ItemName","Weight","Min","Max","Description"},new[]{"物品ID","名称","权重","最少数量","最多数量","条目描述"});
            list.Columns[0].FillWeight=64;list.Columns[1].FillWeight=130;list.Columns[2].FillWeight=50;list.Columns[3].FillWeight=64;list.Columns[4].FillWeight=64;list.Columns[5].FillWeight=190;
            var bottom=new FlowLayoutPanel{Dock=DockStyle.Bottom,AutoSize=true,Padding=new Padding(10)};
            var add=new Button{Text="添加物品…",AutoSize=true};var edit=new Button{Text="修改所选物品…",AutoSize=true};var del=new Button{Text="删除所选物品",AutoSize=true};var ok=new Button{Text="确定",AutoSize=true};var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};
            bottom.Controls.Add(add);bottom.Controls.Add(edit);bottom.Controls.Add(del);bottom.Controls.Add(ok);bottom.Controls.Add(cancel);AcceptButton=ok;CancelButton=cancel;
            Controls.Add(list);Controls.Add(top);Controls.Add(bottom);
            desc.Text=group.Description;enabled.Checked=group.Enabled;byLevel.Checked=group.ByLevel;random.Checked=group.RandomDur;list.DataSource=group.Items;
            // 双击物品行 = 修改该物品
            list.CellDoubleClick+=(s,e)=>{if(e.RowIndex>=0)Guarded(Edit);};
            add.Click+=(s,e)=>Guarded(Add);edit.Click+=(s,e)=>Guarded(Edit);del.Click+=(s,e)=>Guarded(Delete);
            ok.Click+=(s,e)=>{string error;if(TryFinish(out error))DialogResult=DialogResult.OK;else DialogGrid.Warn(this,error,"无法保存");};
            list.SelectionChanged+=(s,e)=>UpdateNote();UpdateNote();
        }
        LootItem Selected(){return list.CurrentRow==null?null:list.CurrentRow.DataBoundItem as LootItem;}
        // 自动化测试用：直接设置组描述和三个开关
        internal void FillGroup(string description,bool on,bool level,bool randomDur){desc.Text=description??"";enabled.Checked=on;byLevel.Checked=level;random.Checked=randomDur;}
        // 绑定表格会缓存单元格值：改动后重绑，并尽量停在原来那一行
        void Rebind(int index)
        {
            list.DataSource=null;list.DataSource=group.Items;if(group.Items.Count>0)list.CurrentCell=list.Rows[Math.Max(0,Math.Min(index,group.Items.Count-1))].Cells[0];UpdateNote();
        }
        void UpdateNote(){long total=group.Items.Sum(x=>(long)x.Weight);note.Text="共 "+group.Items.Count+"/64 项，总权重 "+total+"；组内概率 = 权重 ÷ 总权重。双击物品行可修改。";}
        void Guarded(Action a){try{a();}catch(Exception ex){DialogGrid.Warn(this,ex.Message,"操作未完成");}}
        void GuardEdit(){if(group.RawIssue)throw new Exception("该组原始行含无法解析的数值，禁止编辑；请先修正 drop_group.txt。");}
        void Add()
        {
            GuardEdit();if(group.Items.Count>=64)throw new Exception("一个组最多 64 项。");
            var x=new LootItem{ItemID=301,Weight=1,Min=1,Max=1};x.ItemName=model.ItemName(301);x.Description=x.ItemName;
            using(var d=new ItemEditDialog(model,"添加物品 — 组 "+group.ID,x.ItemID,1,1,1,x.Description)){if(d.ShowDialog(this)!=DialogResult.OK)return;d.ApplyTo(x);}
            group.Items.Add(x);Rebind(group.Items.Count-1);
        }
        void Edit()
        {
            GuardEdit();var x=Selected();if(x==null)throw new Exception("先选择要修改的物品。");int index=list.CurrentRow.Index;
            using(var d=new ItemEditDialog(model,"修改物品 — 组 "+group.ID,x.ItemID,x.Weight,x.Min,x.Max,x.Description)){if(d.ShowDialog(this)!=DialogResult.OK)return;d.ApplyTo(x);}
            Rebind(index);
        }
        void Delete()
        {
            GuardEdit();var x=Selected();if(x==null)throw new Exception("先选择要删除的物品。");int index=list.CurrentRow.Index;
            if(MessageBox.Show(this,"从组 "+group.ID+" 删除物品 "+x.ItemID+"（"+model.ItemName(x.ItemID)+"）？","删除物品",MessageBoxButtons.YesNo,MessageBoxIcon.Question)!=DialogResult.Yes)return;
            group.Items.Remove(x);Rebind(index);
        }
        // 整体校验后把描述和开关写回组；物品的改动在对话框里已经直接生效
        public bool TryFinish(out string error)
        {
            error="";
            if(desc.Text.IndexOf('\t')>=0||desc.Text.IndexOf('\r')>=0||desc.Text.IndexOf('\n')>=0){error="组描述不能含制表符或换行。";return false;}
            if(group.Items.Count<1||group.Items.Count>64){error="掉落组需有 1~64 项；不想让这个组掉落可取消“启用该组”。";return false;}
            long total=0;
            foreach(var x in group.Items)
            {
                if(!model.ItemNames.ContainsKey(x.ItemID)){error="物品 "+x.ItemID+" 不存在于服务端物品表，请修改或删除该条目。";return false;}
                if(x.Weight<0||x.Min<1||x.Max<x.Min){error="物品 "+x.ItemID+" 的权重须不小于 0，数量至少 1，且最多数量不小于最少数量。";return false;}
                if((x.Description??"").IndexOfAny(new[]{'\t','\r','\n'})>=0){error="物品 "+x.ItemID+" 的条目描述不能含制表符或换行。";return false;}
                total+=x.Weight;
            }
            if(total<=0||total>Int32.MaxValue){error="组内权重总和须大于 0 且不超过 2147483647。";return false;}
            group.Enabled=enabled.Checked;group.ByLevel=byLevel.Checked;group.RandomDur=random.Checked;group.Description=desc.Text;return true;
        }
    }

    // 单行文本输入框（给列表行改名等）
    public class TextPromptDialog:Form
    {
        public string Value;readonly TextBox box=new TextBox{Width=460};
        public TextPromptDialog(string title,string label,string initial)
        {
            Text=title;AutoSize=true;AutoSizeMode=AutoSizeMode.GrowAndShrink;MinimumSize=new Size(600,0);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;MinimizeBox=false;ShowInTaskbar=false;
            var root=new TableLayoutPanel{AutoSize=true,ColumnCount=1,Padding=new Padding(12)};root.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            root.Controls.Add(new Label{Text=label,AutoSize=true,Margin=new Padding(3,3,3,3)});root.Controls.Add(box);
            var bottom=new FlowLayoutPanel{AutoSize=true,Margin=new Padding(0,8,0,0),FlowDirection=FlowDirection.RightToLeft};var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};var ok=new Button{Text="确定",AutoSize=true};bottom.Controls.Add(cancel);bottom.Controls.Add(ok);
            root.Controls.Add(bottom);Controls.Add(root);AcceptButton=ok;CancelButton=cancel;
            box.Text=initial??"";box.SelectAll();
            ok.Click+=(s,e)=>{string v=box.Text.Trim();if(v.Length==0){DialogGrid.Warn(this,"名称不能为空。","修改名称");return;}if(v.IndexOfAny(new[]{'\t','\r','\n'})>=0){DialogGrid.Warn(this,"名称里不能有制表符或换行。","修改名称");return;}Value=v;DialogResult=DialogResult.OK;};
        }
    }

    // 自动找到多个客户端目录时让用户选一个；也可手动浏览
    public class ClientPickerDialog:Form
    {
        public string Selected;readonly string toolDir;
        public ClientPickerDialog(List<ClientLocator.Hit> hits,string toolDir)
        {
            this.toolDir=toolDir;Text="选择客户端目录";Size=new Size(760,360);MinimumSize=new Size(560,260);StartPosition=FormStartPosition.CenterParent;Font=new Font("Microsoft YaHei UI",10);ShowInTaskbar=false;MinimizeBox=false;
            var top=new Label{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(10,10,10,6),Text="找到多个客户端目录，请选择“传奇永恒”客户端（含 MMOGame 文件夹）："};
            var list=new ListBox{Dock=DockStyle.Fill,HorizontalScrollbar=true};foreach(var h in hits)list.Items.Add(h.Dir+"      （来源："+h.How+"）");
            var bottom=new FlowLayoutPanel{Dock=DockStyle.Bottom,AutoSize=true,Padding=new Padding(10),FlowDirection=FlowDirection.RightToLeft};
            var cancel=new Button{Text="取消",AutoSize=true,DialogResult=DialogResult.Cancel};var browse=new Button{Text="手动选择…",AutoSize=true};var ok=new Button{Text="使用所选目录",AutoSize=true};
            bottom.Controls.Add(cancel);bottom.Controls.Add(browse);bottom.Controls.Add(ok);AcceptButton=ok;CancelButton=cancel;
            Controls.Add(list);Controls.Add(top);Controls.Add(bottom);
            if(list.Items.Count>0)list.SelectedIndex=0;
            ok.Click+=(s,e)=>{if(list.SelectedIndex<0){DialogGrid.Warn(this,"先在列表中选择一个目录。","选择客户端目录");return;}Selected=hits[list.SelectedIndex].Dir;DialogResult=DialogResult.OK;};
            list.DoubleClick+=(s,e)=>{if(list.SelectedIndex>=0){Selected=hits[list.SelectedIndex].Dir;DialogResult=DialogResult.OK;}};
            browse.Click+=(s,e)=>{using(var d=new FolderBrowserDialog{Description="选择客户端根目录（含 MMOGame 文件夹）"})
            {
                if(d.ShowDialog(this)!=DialogResult.OK)return;
                if(ClientLocator.Valid(d.SelectedPath)){Selected=d.SelectedPath;DialogResult=DialogResult.OK;}else DialogGrid.Warn(this,"所选目录下没有 MMOGame\\Config\\00000.pak，不是客户端根目录。","选择客户端目录");
            }};
        }
    }
}
