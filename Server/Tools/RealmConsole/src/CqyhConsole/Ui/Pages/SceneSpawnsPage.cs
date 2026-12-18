using System.ComponentModel;
using CqyhConsole.Core;
namespace CqyhConsole.Ui.Pages;
public sealed class SceneSpawnsPage:PageBase
{
    readonly ComboBox maps=new(){DropDownStyle=ComboBoxStyle.DropDown,AutoCompleteMode=AutoCompleteMode.SuggestAppend,AutoCompleteSource=AutoCompleteSource.ListItems,Width=300};
    readonly NumericUpDown template=new(){Minimum=1,Maximum=int.MaxValue,Width=100};
    readonly TextBox search=new(){Width=280,PlaceholderText="名称 / 模板ID / 点ID / 模型资源"};
    readonly ComboBox visibility=new(){DropDownStyle=ComboBoxStyle.DropDownList,Width=120};
    readonly DataGridView grid;readonly Label status;SceneSpawns? model;Dictionary<int,NpcInfo> npcs=new();bool dirty,rendering;
    public SceneSpawnsPage(ConsoleApp app):base(app)
    {
        grid=Theme.Grid();grid.ReadOnly=false;grid.MultiSelect=true;
        Add(Theme.Hint("按地图查看NPC与怪物刷新点；模型列显示真实资源名。点击列头排序，搜索名称/ID/模型。显示/隐藏保留点位，不删除；加权组开关作用于同一刷新组。保存前先正常停服，重启后生效。"));
        status=Add(new Label{AutoSize=true,MaximumSize=new Size(1200,0)});
        var load=Theme.Ghost("读取地图");load.Click+=(_,_)=>LoadMap();
        var add=Theme.Ok("新增单点");add.Click+=(_,_)=>Act(()=>{if(model==null)return;if(!npcs.ContainsKey((int)template.Value))throw new Exception("模板ID不在npc.txt中");Commit();var selected=grid.CurrentRow?.Tag as SpawnPoint;model.Add((int)template.Value,selected?.X??0,selected?.Y??0,selected?.Z??0);dirty=true;Render();});
        var show=Theme.Ok("显示选中");show.Click+=(_,_)=>Toggle(true);
        var hide=Theme.Danger("隐藏选中");hide.Click+=(_,_)=>Toggle(false);
        var save=Theme.Ok("备份保存");save.Click+=(_,_)=>Act(()=>{if(model==null)return;MysqlMaintenance.EnsureServicesStopped(App.Settings);Commit();model.Save();dirty=false;App.AppendRun("已备份保存NPC显示状态/点位："+model.Path);model=new SceneSpawns(model.Path);Render();});
        var script=Theme.Ghost("定时/Boss刷新脚本");script.Click+=(_,_)=>new SpawnPositions.EditorForm(App.Settings.Bin).Show(this);
        Add(ButtonRow(maps,load,new Label{Text="新增模板ID",AutoSize=true},template,add));
        visibility.Items.AddRange(new object[]{"全部状态","仅显示","仅隐藏"});visibility.SelectedIndex=0;
        Add(ButtonRow(search,visibility,show,hide,save,script));
        var columns=new[]{("状态",90),("类型",80),("点ID",80),("模板ID",115),("NPC名称",180),("模型资源",370),("资源包",110),("客户端模板",100),("X厘米",100),("Y厘米",100),("Z厘米",100),("最短刷新ms",115),("最长刷新ms",115)};
        foreach(var (name,width) in columns)grid.Columns.Add(new DataGridViewTextBoxColumn{Name=name,HeaderText=name,Width=width,ReadOnly=name is not ("模板ID" or "X厘米" or "Y厘米" or "Z厘米" or "最短刷新ms" or "最长刷新ms"),SortMode=DataGridViewColumnSortMode.Automatic});
        grid.SortCompare+=(_,e)=>{
            if(e.Column.Name=="模板ID"){
                var a=(SpawnPoint)grid.Rows[e.RowIndex1].Tag!;var b=(SpawnPoint)grid.Rows[e.RowIndex2].Tag!;
                e.SortResult=a.Template.CompareTo(b.Template);e.Handled=true;
            }
        };
        grid.CellValueChanged+=(_,_)=>{if(!rendering)dirty=true;};
        grid.DataError+=(_,e)=>{e.ThrowException=false;status.Text="输入格式错误，请输入有效数字。";};
        search.TextChanged+=(_,_)=>Filter();visibility.SelectedIndexChanged+=(_,_)=>Filter();
        Add(grid,fill:true);ReadMaps();
    }
    public override void Bind(RuntimeSnapshot s){}
    void Act(Action action){try{action();}catch(Exception e){MessageBox.Show(this,e.Message,"NPC编辑未完成");}}
    void ReadMaps(){Act(()=>{
        var data=new EditableTable(Path.Combine(App.Settings.SettingDir,"scene.txt"));
        foreach(var r in data.Rows){string name=data.Value(r,"ConfigName");if(name.Length==0||name=="0")continue;maps.Items.Add(new MapItem(data.Value(r,"SceneID")+" "+data.Value(r,"MapName"),Path.Combine(App.Settings.SceneDir,name,name+".scn")));}
        npcs=NpcCatalog.Read(GameFiles.NpcPath(App.Settings));if(maps.Items.Count>0)maps.SelectedIndex=0;
    });}
    sealed record MapItem(string Text,string Path){public override string ToString()=>Text;}
    void LoadMap(){Act(()=>{
        Commit();if(dirty&&MessageBox.Show(this,"当前地图有未保存修改。放弃后读取地图？","切换地图",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
        var m=maps.SelectedItem as MapItem??maps.Items.Cast<MapItem>().FirstOrDefault(m=>m.Text==maps.Text);if(m==null)throw new Exception("请从地图列表选择有效地图。");
        var loaded=new SceneSpawns(m.Path);npcs=NpcCatalog.Read(GameFiles.NpcPath(App.Settings));model=loaded;dirty=false;Render();
    });}
    int[] Ids(SpawnPoint p)=>p.Group?p.Templates:new[]{p.Template};
    string Names(SpawnPoint p)=>string.Join(" / ",Ids(p).Select(id=>id==0?"预留空点":npcs.TryGetValue(id,out var n)?n.Name:"未知模板 #"+id));
    string Models(SpawnPoint p)=>string.Join(" / ",Ids(p).Select(id=>npcs.GetValueOrDefault(id)?.Model??"未配置").Distinct());
    void Filter(){if(model!=null)Act(()=>{Commit();Render();});}
    void Toggle(bool enabled){Act(()=>{
        if(model==null)return;Commit();var selected=grid.SelectedRows.Cast<DataGridViewRow>().Select(r=>(SpawnPoint)r.Tag!).ToArray();if(selected.Length==0)return;
        if(selected.Any(p=>p.Group)&&MessageBox.Show(this,"所选包含加权刷新组，将同时切换同组的所有点位。继续？","刷新组开关",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
        foreach(var p in selected)model.SetEnabled(p,enabled);dirty=true;Render();
    });}
    void Render(){
        rendering=true;try{
            var sort=grid.SortedColumn;var order=grid.SortOrder;grid.Rows.Clear();if(model==null)return;
            string q=search.Text.Trim();foreach(var p in model.Points){
                if(visibility.SelectedIndex==1&&!p.Enabled||visibility.SelectedIndex==2&&p.Enabled)continue;
                var ids=string.Join(" / ",Ids(p));var names=Names(p);var models=Models(p);
                if(q.Length>0&&!$"{p.Id} {ids} {names} {models}".Contains(q,StringComparison.OrdinalIgnoreCase))continue;
                object templateValue=p.Group?ids:p.Template;
                var i=grid.Rows.Add(p.Enabled?"显示":"隐藏",p.Group?"加权组":"单点",p.Id,templateValue,names,models,string.Join(" / ",Ids(p).Select(id=>npcs.GetValueOrDefault(id)?.Package??"").Distinct()),string.Join(" / ",Ids(p).Select(id=>npcs.GetValueOrDefault(id)?.ClientId??"").Distinct()),p.X,p.Y,p.Z,p.MinMs,p.MaxMs);
                var row=grid.Rows[i];row.Tag=p;if(!p.Enabled)row.DefaultCellStyle.ForeColor=System.Drawing.Color.Gray;
                if(p.Group)foreach(var name in new[]{"模板ID","最短刷新ms","最长刷新ms"})row.Cells[name].ReadOnly=true;
                row.Cells["模型资源"].ToolTipText=models;
            }
            if(sort!=null&&order!=SortOrder.None)grid.Sort(sort,order==SortOrder.Ascending?ListSortDirection.Ascending:ListSortDirection.Descending);
            status.Text=$"{model.Path} · 列出 {grid.Rows.Count}/{model.Points.Count} 点 · 隐藏 {model.Points.Count(p=>!p.Enabled)} 点"+(dirty?" · 有修改待保存":"");
        }finally{rendering=false;}
    }
    void Commit(){grid.EndEdit();foreach(DataGridViewRow r in grid.Rows){
        var p=(SpawnPoint)r.Tag!;
        if(!p.Group){var id=int.Parse(r.Cells["模板ID"].Value!.ToString()!);if(id!=p.Template&&!npcs.ContainsKey(id))throw new InvalidDataException("模板不存在："+id);p.Template=id;p.MinMs=int.Parse(r.Cells["最短刷新ms"].Value!.ToString()!);p.MaxMs=int.Parse(r.Cells["最长刷新ms"].Value!.ToString()!);}
        p.X=double.Parse(r.Cells["X厘米"].Value!.ToString()!);p.Y=double.Parse(r.Cells["Y厘米"].Value!.ToString()!);p.Z=double.Parse(r.Cells["Z厘米"].Value!.ToString()!);
    }}
}
