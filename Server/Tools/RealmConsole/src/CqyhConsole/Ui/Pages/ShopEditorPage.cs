using CqyhConsole.Core;
namespace CqyhConsole.Ui.Pages;
public class ShopEditorPage:PageBase
{
    readonly bool premium; readonly DataGridView grid; readonly Label status; readonly TextBox query;
    EditableTable? table;
    public ShopEditorPage(ConsoleApp app,bool premium):base(app)
    {
        this.premium=premium;
        grid=Theme.Grid();grid.ReadOnly=false;grid.SelectionMode=DataGridViewSelectionMode.CellSelect;
        Add(Theme.Hint(premium?"编辑珍宝商城物品、数量、分页、现价原价及展示字段；GMM玩家寄售不使用此表。保存自动备份，正常重启后生效。":"编辑NPC商店的货架、物品、数量、币种、价格及购买要求；币种使用CostItemID字段。保存自动备份，正常重启后生效。"));
        status=Add(new Label{AutoSize=true,MaximumSize=new Size(1100,0)});
        query=new TextBox{Width=240,PlaceholderText="按物品ID、名称或商店ID筛选"};query.TextChanged+=(_,_)=>Filter();
        var load=Theme.Ghost("重新读取");load.Click+=(_,_)=>Reload();
        var add=Theme.Ok("新增商品");add.Click+=(_,_)=>AddItem();
        var remove=Theme.Danger("删除选中商品");remove.Click+=(_,_)=>{if(grid.CurrentRow!=null&&!grid.CurrentRow.ReadOnly&&MessageBox.Show(this,"删除选中商品？保存后生效。","删除",MessageBoxButtons.YesNo)==DialogResult.Yes)grid.Rows.Remove(grid.CurrentRow);};
        var save=Theme.Ok("备份并保存");save.Click+=(_,_)=>Save();
        Add(ButtonRow(query,load,add,remove,save));
        grid.DataError+=(_,e)=>{e.ThrowException=false;MessageBox.Show(this,"请输入有效的字段内容。");};
        Add(grid,fill:true);Reload();
    }
    public override void Bind(RuntimeSnapshot s){}
    void Reload()
    {
        try{
            table=new EditableTable(Path.Combine(App.Settings.SettingDir,premium?"real_money_shop.txt":"shop.txt"));
            grid.Columns.Clear();grid.Rows.Clear();
            foreach(var h in table.Header)grid.Columns.Add(new DataGridViewTextBoxColumn{Name=h,HeaderText=h,Width=h.Contains("Name")?160:110,SortMode=DataGridViewColumnSortMode.NotSortable});
            foreach(var row in table.Rows){int i=grid.Rows.Add(table.Header.Select((_,i)=>(object)(i<row.Length?row[i]:"")).ToArray());if(!premium&&table.Value(row,"ItemID")=="0"){grid.Rows[i].ReadOnly=true;grid.Rows[i].DefaultCellStyle.ForeColor=Theme.Muted;}}
            status.Text=table.Path+" · "+grid.Rows.Count+"条";Filter();
        }catch(Exception e){status.Text=e.Message;}
    }
    void Filter(){if(grid==null)return;grid.CurrentCell=null;foreach(DataGridViewRow r in grid.Rows)r.Visible=query.Text.Length==0||r.Cells.Cast<DataGridViewCell>().Any(c=>(c.Value?.ToString()??"").Contains(query.Text.Trim(),StringComparison.OrdinalIgnoreCase));}
    void AddItem()
    {
        if(table==null)return;query.Clear();
        var row=Enumerable.Repeat<object>("0",table.Header.Length).ToArray();
        var count=table.Column("ItemCount");if(count>=0)row[count]="1";
        if(!premium){row[table.Column("ShopID")]=grid.CurrentRow?.Cells["ShopID"].Value??"1";row[table.Column("Index")]=(grid.Rows.Cast<DataGridViewRow>().Select(r=>int.TryParse(r.Cells["Index"].Value?.ToString(),out var n)?n:0).DefaultIfEmpty().Max()+1).ToString();}
        int at=grid.Rows.Add(row);grid.CurrentCell=grid.Rows[at].Cells["ItemID"];grid.BeginEdit(true);
    }
    void Save()
    {
        if(table==null)return;
        try{
            grid.EndEdit();var rows=grid.Rows.Cast<DataGridViewRow>().Select(r=>r.Cells.Cast<DataGridViewCell>().Select(c=>c.Value?.ToString()??"").ToArray()).ToList();
            var keys=new HashSet<string>();
            foreach(var r in rows){
                string V(string n)=>r[table.Column(n)];
                if(!premium&&V("ItemID")=="0"&&table.Rows.Any(old=>old.SequenceEqual(r)))continue;
                if(!int.TryParse(V("ItemID"),out var id)||id<=0||!int.TryParse(V("ItemCount"),out var count)||count<=0)throw new InvalidDataException("商品ID和数量必须为正整数。");
                for(int i=0;i<r.Length;i++){
                    if(r[i].IndexOfAny(new[]{'\t','\r','\n','\0'})>=0)throw new InvalidDataException("字段不能包含换行或制表符。");
                    bool signed=table.Header[i] is "CostItemID1" or "CostItemID2" or "MoneyType" or "RequireForceID";
                    if(table.Header[i] is "CostItemID1" or "CostItemID2" && System.Text.RegularExpressions.Regex.IsMatch(r[i],@"^MONEYTYPE_0[1-4]$"))continue;
                    if(!table.Header[i].Contains("Name")&&r[i].Length>0&&(!int.TryParse(r[i],out var value)||(!signed&&value<0)))throw new InvalidDataException(table.Header[i]+(signed?"必须为整数。":"必须为非负整数。"));
                }
                var key=premium?V("ItemID"):V("ShopID")+":"+V("Index");
                if(!keys.Add(key))throw new InvalidDataException("商品键重复："+key);
            }
            if(MessageBox.Show(this,"保存当前商品配置并自动备份？运行中的服务需正常重启后生效。","保存",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
            table.Rows.Clear();table.Rows.AddRange(rows);table.Save();App.AppendRun("已备份保存商品表："+table.Path);Reload();
        }catch(Exception e){MessageBox.Show(this,e.Message,"保存失败",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    }
}
