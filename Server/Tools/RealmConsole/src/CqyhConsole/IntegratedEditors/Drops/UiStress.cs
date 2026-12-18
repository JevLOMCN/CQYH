#nullable disable
using System;using System.Collections.Generic;using System.Diagnostics;using System.Drawing;using System.Globalization;using System.IO;using System.Linq;using System.Reflection;using System.Text;using System.Windows.Forms;
namespace MonsterDrops
{
    public static partial class Stress
    {
        static int Col(DataGridView g,string n){return g.Columns[n].Index;}
        // 三个编辑委托恢复成默认的弹窗实现
        // 选中列表里符合条件的第一行并等待界面刷新
        static MonsterRow SelectRow(DataGridView g,Func<MonsterRow,bool> match)
        {
            for(int i=0;i<g.Rows.Count;i++){var tr=g.Rows[i].DataBoundItem as MonsterRow;if(tr!=null&&match(tr)){g.CurrentCell=g.Rows[i].Cells[0];Application.DoEvents();return tr;}}
            return null;
        }
        static void ResetEditors(Form f)
        {
            foreach(var p in new[]{Tuple.Create("SlotEditor","DefaultSlotEditor"),Tuple.Create("ItemEditor","DefaultItemEditor"),Tuple.Create("GroupEditor","DefaultGroupEditor")})
            {var fi=typeof(EditorForm).GetField(p.Item1,BindingFlags.Instance|BindingFlags.NonPublic);fi.SetValue(f,Delegate.CreateDelegate(fi.FieldType,f,typeof(EditorForm).GetMethod(p.Item2,BindingFlags.Instance|BindingFlags.NonPublic)));}
        }
        public static int RunUi()
        {
            Form form=null;
            try
            {
                real=Real();if(real==null){Check(false,"找不到服务端根目录（可设置环境变量 DROP_EDITOR_TEST_SERVER）");return 1;}
                fixture=MakeFixture();Msg.Auto=true;Msg.AutoResult=DialogResult.Yes;Msg.ForceSave=null;Msg.ForceOpen=null;Msg.ForceFolder=null;
                log.Add("怪物掉落编辑器 v"+EditorVersion.Value+" · 界面层压力测试 · "+DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"));
                log.Add("真实服务端（只读）： "+real);log.Add("测试副本（可写）： "+fixture);log.Add("进程位数： "+(Environment.Is64BitProcess?"64":"32")+" 位；任何未处理异常都会直接判定失败");
                Environment.SetEnvironmentVariable("DROP_EDITOR_NO_AUTOLOAD","1");
                Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
                var proc=Process.GetCurrentProcess();int h0=proc.HandleCount;
                form=new EditorForm();
                using(form)
                {
                    form.Show();Application.DoEvents();F<TextBox>(form,"rootBox").Text=fixture;
                    double load=Ms(()=>C(form,"LoadData"));
                    var model=F<Model>(form,"model");var monsters=F<DataGridView>(form,"monsters");
                    log.Add(String.Format("U01 界面加载：{0} ms；怪物列表 {1} 行；提示/弹窗 {2} 次",Fmt(load),monsters.Rows.Count,Msg.Dialogs));
                    log.Add("    状态栏："+F<Label>(form,"state").Text);
                    Check(model.Monsters.Count>1000&&monsters.Rows.Count>100,"U01 界面加载成功");
                    Check(Msg.Errors==0,"U01 加载过程无错误提示");
                    Section("U02 逐行选中全部怪物",()=>U02(form));Section("U03 搜索输入 300 次",()=>U03(form));Section("U04 掉落项 新增/修改/取消/删除 80 只怪",()=>U04(form));
                    Section("U05 非法输入与只读表格",()=>U05(form));Section("U06 右键菜单",()=>U06(form));Section("U07 掉落组逐行选中与修改物品",()=>U07(form));
                    Section("U08 下拉框新建组 150 次并逐个删除",()=>U08(form));Section("U09 页签/过滤/搜索/预览混合 300 轮",()=>U09(form));
                    Section("U10 CSV 导出导入",()=>U10(form));Section("U10b 一键导出到默认文件夹",()=>U10b(form));Section("U11 全量导入并保存",()=>U11(form));Section("U12 检查与工具页",()=>U12(form));
                    Section("U13 复用对话框",()=>U13(form));Section("U14 批量复用 100 只",()=>U14(form));Section("U15 客户端校验与中文名（自动定位）",()=>U15(form));Section("U18 分隔条与布局",()=>U18(form));
                    Section("U19 表格固定行列与右键“修改”",()=>U19(form));Section("U20 删除组后列表保持位置",()=>U20(form));Section("U21 检查页右键修改",()=>U21(form));
                    Section("U22 同名模板合并、同步、统一与改名",()=>U22(form));Section("U23 组描述与首行条目解耦",()=>U23(form));Section("U16 关闭确认",()=>U16(form));
                }
                GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();proc.Refresh();int h1=proc.HandleCount;
                // 第二轮创建/释放：区分“框架一次性缓存”与“每次都增长的泄漏”
                using(var again=new EditorForm()){again.Show();Application.DoEvents();F<TextBox>(again,"rootBox").Text=fixture;C(again,"LoadData");F<TabControl>(again,"tabs").SelectedIndex=1;Application.DoEvents();again.Close();}
                GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();proc.Refresh();int h2=proc.HandleCount;
                log.Add(String.Format("句柄：测试前 {0} → 主窗体释放后 {1}（+{2}，含框架一次性缓存）→ 第二轮创建并释放后 {3}（第二轮增量 {4}）",h0,h1,h1-h0,h2,h2-h1));
                Check(h2-h1<30,"U17 第二轮创建/释放窗体后句柄不再增长（无泄漏）");
                var groups=Msg.Log.GroupBy(x=>x.Length>46?x.Substring(0,46):x).OrderByDescending(x=>x.Count()).Take(25);
                log.Add("");log.Add("── 自动化模式下工具给出的提示/错误（按内容归并）──");foreach(var g in groups)log.Add(String.Format("  ×{0,-4} {1}",g.Count(),g.Key));
            }
            catch(Exception ex){Check(false,"界面测试框架异常："+ex.GetType().Name+"："+ex.Message);log.Add(ex.ToString());}
            try{if(form!=null&&!form.IsDisposed)form.Dispose();}catch{}
            DropFixture();return Finish("压力测试报告-界面层.txt");
        }
        static void U02(Form f)
        {
            var monsters=F<DataGridView>(f,"monsters");var slots=F<DataGridView>(f,"slots");F<CheckBox>(f,"onlyDrop").Checked=false;Application.DoEvents();
            var sw=Stopwatch.StartNew();int bad=0;var examples=new List<string>();var seen=new HashSet<int>();
            for(int i=0;i<monsters.Rows.Count;i++)
            {
                monsters.CurrentCell=monsters.Rows[i].Cells[0];if(i%7==0)Application.DoEvents();var row=monsters.Rows[i].DataBoundItem as MonsterRow;var m=row==null?null:row.Monster;
                if(row!=null)foreach(int templateId in row.Monsters.Select(x=>x.ID))seen.Add(templateId);
                if(m==null||slots.Rows.Count!=m.Slots.Count)
                {
                    bad++;if(examples.Count<5){var cur=F<Monster>(f,"currentMonster");examples.Add(String.Format("行{0} 怪{1} 应有{2}行 实际{3}行 高亮行={4} 当前对象={5} binding={6}",i,m==null?-1:m.ID,m==null?-1:m.Slots.Count,slots.Rows.Count,monsters.CurrentRow==null?-1:monsters.CurrentRow.Index,cur==null?-1:cur.ID,F<bool>(f,"binding")));}
                }
            }
            Application.DoEvents();sw.Stop();double per=sw.Elapsed.TotalMilliseconds/monsters.Rows.Count;
            log.Add(String.Format("逐行选中 {0} 行怪物：{1} ms（每行 {2:F2} ms）；右侧掉落项行数与数据不一致 {3} 次",monsters.Rows.Count,Fmt(sw.Elapsed.TotalMilliseconds),per,bad));
            foreach(string ex in examples)log.Add("    "+ex);
            Check(monsters.Rows.Count>2000&&bad==0,"U02 全部怪物逐行选中：右侧掉落项行数始终正确");
            // 名称列显示的是“地图 · 怪物 · 层数”，与模型逐行一致
            var model=F<Model>(f,"model");Application.DoEvents();
            int withFloor=0,withMap=0;var diff=new List<string>();foreach(DataGridViewRow rw in monsters.Rows){var tr=rw.DataBoundItem as MonsterRow;if(tr==null)continue;if(Convert.ToString(rw.Cells[1].Value)!=tr.Name){bad++;if(diff.Count<6)diff.Add(String.Format("行{0} 怪{1} 单元格=[{2}] 模型=[{3}]",rw.Index,tr.ID,Convert.ToString(rw.Cells[1].Value),tr.Name));}if(tr.Floor>0)withFloor++;if(tr.Place!=null)withMap++;}
            foreach(var d in diff)log.Add("    名称不一致： "+d);
            Check(bad==0&&withMap>1500&&withFloor>300,"U02 名称列显示“地图 · 怪物 · 层数”，与模型逐行一致（带地图 "+withMap+" 行，其中带层数 "+withFloor+" 行）");
            Check(monsters.Rows.Count>seen.Count&&seen.Count==model.Monsters.Values.Count(z=>z.InGame.Length>0||z.Maps.Count>0),"U02 有中文名或被场景放置的怪物都在列表里，同一怪物每张地图占一行（"+seen.Count+" 只怪物 → "+monsters.Rows.Count+" 行）");
            var placedRow=model.Rows.First(r=>r.Place!=null&&r.Monsters.Any(x=>x.Slots.Count>0));SelectRow(monsters,r=>ReferenceEquals(r,placedRow));
            Check(F<Label>(f,"monsterInfo").Text.Contains("刷怪地图"),"U02 选中有场景记录的怪物后详情栏显示刷怪地图");
            var areaRow=model.Rows.First(r=>r.Place==null&&r.Area.Length>0&&r.Monsters.Any(x=>x.Slots.Count>0));SelectRow(monsters,r=>ReferenceEquals(r,areaRow));
            Check(F<Label>(f,"monsterInfo").Text.Contains("所在区域："+areaRow.Area)&&areaRow.Name.StartsWith(areaRow.Area+" "),"U02 没有场景记录的怪物显示 npcmap 给出的区域（"+areaRow.Name+"）");
            Check(F<DataGridView>(f,"monsters").Columns.Count==3&&F<DataGridView>(f,"monsters").Columns[1].HeaderText.Contains("层数"),"U02 怪物列表为 ID / 地图·怪物·层数 / 等级 三列");
            Check(per<15,"U02 每次切换怪物 < 15 ms（实际 "+per.ToString("F2")+"）");
        }
        static void U03(Form f)
        {
            var search=F<TextBox>(f,"search");var model=F<Model>(f,"model");var names=model.Rows.Select(x=>x.Name).Where(x=>x!=null&&x.Length>=2).ToList();
            var sw=Stopwatch.StartNew();double max=0;const int n=300;
            for(int i=0;i<n;i++)
            {
                string q=i%3==0?names[rnd.Next(names.Count)].Substring(0,2):i%3==1?rnd.Next(1,2700).ToString():((char)rnd.Next(0x4E00,0x9FFF)).ToString();
                var one=Stopwatch.StartNew();search.Text=q;Application.DoEvents();one.Stop();if(one.Elapsed.TotalMilliseconds>max)max=one.Elapsed.TotalMilliseconds;
            }
            sw.Stop();search.Text="";Application.DoEvents();double avg=sw.Elapsed.TotalMilliseconds/n;
            log.Add(String.Format("搜索输入 {0} 次：平均 {1:F1} ms/次，最慢 {2} ms",n,avg,Fmt(max)));
            Check(avg<150,"U03 搜索响应平均 < 150 ms/次（实际 "+avg.ToString("F1")+"）");
            Check(max<1000,"U03 搜索最慢一次 < 1 秒（实际 "+Fmt(max)+" ms）");
        }
        static void U04(Form f)
        {
            var monsters=F<DataGridView>(f,"monsters");var slots=F<DataGridView>(f,"slots");F<CheckBox>(f,"onlyDrop").Checked=true;Application.DoEvents();
            int cP=Col(slots,"Percent"),cR=Col(slots,"Remark"),tested=0,fail=0,e0=Msg.Errors;var sw=Stopwatch.StartNew();
            for(int i=0;i<monsters.Rows.Count&&tested<80;i++)
            {
                monsters.CurrentCell=monsters.Rows[i].Cells[0];Application.DoEvents();var row=monsters.Rows[i].DataBoundItem as MonsterRow;var m=row==null?null:row.Monster;
                if(m==null||m.Duplicate||m.RawIssue||m.Slots.Count==0||m.Slots.Count>=128)continue;
                int before=m.Slots.Count;int gid=m.Slots[0].GroupID;
                // 新增项先弹出修改框：自动化模式由编辑委托替用户输入（指向已有组、12.5%、备注）
                SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{if(ss.GroupID!=0)return false;ss.GroupID=gid;ss.Percent=12.5m;ss.Remark="压测备注";return true;}));
                C(f,"AddSlot");Application.DoEvents();
                if(m.Slots.Count!=before+1||!m.Edited){fail++;continue;}
                var s=m.Slots[m.Slots.Count-1];int last=slots.Rows.Count-1;
                bool shown=slots.Rows.Count==before+1&&Convert.ToDecimal(slots.Rows[last].Cells[cP].Value)==12.5m&&Equals(slots.Rows[last].Cells[cR].Value,"压测备注");
                if(!(s.GroupID==gid&&s.Percent==12.5m&&s.Remark=="压测备注"&&shown))fail++;
                // 再用修改框改概率：表格缓存值必须跟着变
                SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=33.25m;return true;}));
                slots.CurrentCell=slots.Rows[last].Cells[0];C(f,"EditSlot");Application.DoEvents();
                if(s.Percent!=33.25m||Convert.ToDecimal(slots.Rows[last].Cells[cP].Value)!=33.25m)fail++;
                // 用户点取消：数据和行数都不变
                SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>false));C(f,"EditSlot");Application.DoEvents();
                if(s.Percent!=33.25m||m.Slots.Count!=before+1)fail++;
                C(f,"DeleteSlot");Application.DoEvents();if(m.Slots.Count!=before)fail++;tested++;
            }
            sw.Stop();ResetEditors(f);
            log.Add(String.Format("对 {0} 只怪物执行 新增项→修改概率→取消→删除：{1} ms；失败 {2} 次；错误提示 {3} 次",tested,Fmt(sw.Elapsed.TotalMilliseconds),fail,Msg.Errors-e0));
            Check(tested>=60,"U04 至少完成 60 只怪物的掉落项编辑（实际 "+tested+"）");
            Check(fail==0,"U04 掉落项新增/修改/取消/删除全部正确，表格显示与数据同步");
            Check(Msg.Errors==e0,"U04 过程无错误提示");
        }
        static void U05(Form f)
        {
            var monsters=F<DataGridView>(f,"monsters");var slots=F<DataGridView>(f,"slots");Monster mon=null;
            for(int i=0;i<monsters.Rows.Count;i++){monsters.CurrentCell=monsters.Rows[i].Cells[0];Application.DoEvents();mon=F<Monster>(f,"currentMonster");if(mon!=null&&mon.Slots.Count>0)break;}
            var s0=mon.Slots[0];decimal before=s0.Percent;int gBefore=s0.GroupID;int e0=Msg.Errors;
            // 表格只读：单元格无法进入编辑状态，单击/双击/键盘输入都不会改动数据
            bool editable=true;try{slots.CurrentCell=slots.Rows[0].Cells[Col(slots,"Percent")];editable=slots.BeginEdit(false);if(editable)slots.CancelEdit();}catch{editable=false;}
            Check(!editable&&slots.Columns.Cast<DataGridViewColumn>().All(x=>x.ReadOnly),"U05 掉落项表格只读：单元格不能进入编辑状态");
            // 越界值由保存前校验拦截并说明原因（原先靠单元格内输入，现在来自修改框或导入）
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=150m;return true;}));slots.CurrentCell=slots.Rows[0].Cells[0];C(f,"EditSlot");Application.DoEvents();
            bool blocked=false;try{C(f,"Preview");}catch(Exception ex){blocked=ex.Message.Contains("0~100%");}
            Check(blocked,"U05 概率 150%：点“预览修改”被拦截并说明概率范围");
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=before;ss.GroupID=-7;return true;}));C(f,"EditSlot");Application.DoEvents();
            blocked=false;try{C(f,"Preview");}catch(Exception ex){blocked=ex.Message.Contains("不存在");}
            Check(blocked,"U05 掉落组为不存在的 ID：保存预览被拦截并指明原因");
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.GroupID=gBefore;return true;}));C(f,"EditSlot");Application.DoEvents();
            blocked=false;try{C(f,"Preview");}catch{blocked=true;}
            Check(!blocked&&s0.GroupID==gBefore&&s0.Percent==before,"U05 改回原值后预览恢复正常");
            Check(Msg.Errors==e0,"U05 修改框写入越界值的过程本身不弹错误（由保存前校验统一拦截）");
            ResetEditors(f);
        }
        static void RightClickRow(DataGridView g,int row)
        {
            var mi=typeof(DataGridView).GetMethods(BindingFlags.Instance|BindingFlags.NonPublic).First(x=>x.Name=="OnCellMouseDown"&&x.GetParameters().Length==1);
            mi.Invoke(g,new object[]{new DataGridViewCellMouseEventArgs(0,row,5,5,new MouseEventArgs(MouseButtons.Right,1,5,5,0))});Application.DoEvents();
        }
        static void U06(Form f)
        {
            var monsters=F<DataGridView>(f,"monsters");var slots=F<DataGridView>(f,"slots");var model=F<Model>(f,"model");int bad=0;
            for(int k=0;k<25;k++){int row=rnd.Next(monsters.Rows.Count);RightClickRow(monsters,row);var tr=monsters.Rows[row].DataBoundItem as MonsterRow;
                if(monsters.CurrentRow==null||monsters.CurrentRow.Index!=row||tr==null||!ReferenceEquals(F<Monster>(f,"currentMonster"),tr.Monster))bad++;}
            Check(bad==0,"U06 右键 25 次随机行：每次都先选中鼠标所在行并同步右侧");
            var menu=monsters.ContextMenuStrip;Check(menu!=null&&menu.Items.Count>=3,"U06 怪物列表右键菜单存在");
            Check(slots.ContextMenuStrip!=null&&F<DataGridView>(f,"groupList").ContextMenuStrip!=null&&F<DataGridView>(f,"items").ContextMenuStrip!=null,"U06 掉落项/掉落组/物品列表均挂有右键菜单");
            var add=menu.Items.OfType<ToolStripMenuItem>().First(x=>x.Text.StartsWith("新建"));int e0=Msg.Errors;bad=0;
            // “新建掉落项”先弹出修改框：自动化模式由编辑委托替用户输入
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{if(ss.GroupID!=0||mm.Slots.Count==0)return false;ss.GroupID=mm.Slots[0].GroupID;ss.Percent=50m;return true;}));
            for(int k=0;k<10;k++)
            {
                int row=rnd.Next(monsters.Rows.Count);var tr=monsters.Rows[row].DataBoundItem as MonsterRow;var m=tr==null?null:tr.Monster;if(m==null||m.Duplicate||m.RawIssue||m.Slots.Count==0||m.Slots.Count>=128){k--;continue;}
                RightClickRow(monsters,row);int count=m.Slots.Count;add.PerformClick();Application.DoEvents();if(m.Slots.Count!=count+1||m.Slots[m.Slots.Count-1].Percent!=50m)bad++;
                C(f,"DeleteSlot");Application.DoEvents();if(m.Slots.Count!=count)bad++;
            }
            Check(bad==0&&Msg.Errors==e0,"U06 右键“新建掉落项”10 次均作用于右键所在的怪物（修改框确认后落项），并能用“删除所选项”还原");
            var edit=slots.ContextMenuStrip.Items.OfType<ToolStripMenuItem>().First();Check(edit.Text.StartsWith("修改"),"U06 掉落项右键菜单第一项是“修改所选项…”");
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=77m;return true;}));
            slots.CurrentCell=slots.Rows[0].Cells[0];var cur=F<Monster>(f,"currentMonster");edit.PerformClick();Application.DoEvents();
            Check(cur.Slots[0].Percent==77m&&Convert.ToDecimal(slots.Rows[0].Cells[Col(slots,"Percent")].Value)==77m,"U06 右键“修改所选项…”后数据与表格显示同步更新");
            ResetEditors(f);
        }
        static void U07(Form f)
        {
            F<TabControl>(f,"tabs").SelectedIndex=1;Application.DoEvents();
            var groupList=F<DataGridView>(f,"groupList");var items=F<DataGridView>(f,"items");F<TextBox>(f,"groupSearch").Text="";F<ComboBox>(f,"groupFilter").SelectedIndex=1;Application.DoEvents();
            int bad=0;var sw=Stopwatch.StartNew();
            for(int i=0;i<groupList.Rows.Count;i+=3){groupList.CurrentCell=groupList.Rows[i].Cells[0];if(i%30==0)Application.DoEvents();var v=groupList.Rows[i].DataBoundItem as GroupView;if(v==null||items.Rows.Count!=v.Group.Items.Count)bad++;}
            Application.DoEvents();sw.Stop();double per=sw.Elapsed.TotalMilliseconds/(groupList.Rows.Count/3);
            log.Add(String.Format("组列表逐行选中 {0} 组：{1} ms（每组 {2:F2} ms）",groupList.Rows.Count/3,Fmt(sw.Elapsed.TotalMilliseconds),per));
            Check(groupList.Rows.Count>2000&&bad==0,"U07 逐行选中掉落组：右侧物品行数始终正确");
            Check(per<25,"U07 每次切换掉落组 < 25 ms（实际 "+per.ToString("F2")+"）");
            int tested=0,stale=0,multi=0,cS=Col(items,"Share");sw.Restart();
            // 通过“修改所选物品…”改权重：概率列必须立即刷新
            SetF(f,"ItemEditor",(Func<LootGroup,LootItem,bool>)((gg,xx)=>{xx.Weight++;return true;}));
            for(int i=0;i<groupList.Rows.Count&&tested<60;i++)
            {
                var v=groupList.Rows[i].DataBoundItem as GroupView;if(v==null||v.Group.RawIssue||v.Group.Items.Count<2)continue;multi++;
                groupList.CurrentCell=groupList.Rows[i].Cells[0];Application.DoEvents();items.CurrentCell=items.Rows[1].Cells[0];int w0=v.Group.Items[1].Weight;
                C(f,"EditItem");Application.DoEvents();if(v.Group.Items[1].Weight!=w0+1)stale++;
                // 读取实际显示值（FormattedValue 按 0.#### 格式化，比较时按显示精度取整）与缓存值
                decimal share=v.Group.Items[0].Share;var cell=items.Rows[0].Cells[cS];
                decimal shown=Convert.ToDecimal(cell.FormattedValue,CultureInfo.InvariantCulture);
                if(shown!=Math.Round(share,4,MidpointRounding.AwayFromZero)||!Equals(cell.Value,share)){stale++;if(stale<=3)log.Add(String.Format("    过期现场：组 {0} 权重 [{1}] 期望概率 {2} 显示 '{3}' 缓存值 {4}",v.Group.ID,String.Join("/",v.Group.Items.Select(z=>z.Weight.ToString())),share,cell.FormattedValue,cell.Value));}tested++;
            }
            sw.Stop();ResetEditors(f);
            log.Add(String.Format("修改 {0} 个多项组的权重：{1} ms；概率列显示过期 {2} 次",tested,Fmt(sw.Elapsed.TotalMilliseconds),stale));
            Check(tested>=30&&stale==0,"U07 修改权重后“组内概率%”列立即刷新（多项组共 "+multi+" 个，抽测 "+tested+" 个）");
        }
        static void U08(Form f)
        {
            var model=F<Model>(f,"model");F<TabControl>(f,"tabs").SelectedIndex=1;Application.DoEvents();
            var combo=F<ComboBox>(f,"groupFilter");var search=F<TextBox>(f,"groupSearch");var groupList=F<DataGridView>(f,"groupList");search.Text="";combo.SelectedIndex=1;Application.DoEvents();
            int g0=model.Groups.Count;var ids=new List<int>();int e0=Msg.Errors;var sw=Stopwatch.StartNew();
            for(int i=0;i<150;i++){combo.SelectedIndex=0;Application.DoEvents();var g=F<LootGroup>(f,"currentGroup");if(g==null)throw new Exception("新建组后右侧没有选中该组");ids.Add(g.ID);}
            sw.Stop();
            log.Add(String.Format("下拉框新建组 150 次：{0} ms（每次 {1:F0} ms）",Fmt(sw.Elapsed.TotalMilliseconds),sw.Elapsed.TotalMilliseconds/150));
            Check(model.Groups.Count==g0+150,"U08 下拉框「＋新建组」150 次全部生效（"+g0+" → "+model.Groups.Count+"）");
            Check(combo.SelectedIndex==1,"U08 新建后下拉框自动回到“全部组”");
            var del=groupList.ContextMenuStrip.Items.OfType<ToolStripMenuItem>().First(x=>x.Text.StartsWith("删除"));int bad=0;sw.Restart();var diag=new List<string>();
            foreach(int id in ids)
            {
                search.Text=id.ToString();Application.DoEvents();int row=-1;
                for(int k=0;k<groupList.Rows.Count;k++)if(Convert.ToInt32(groupList.Rows[k].Cells[0].Value)==id){row=k;break;}
                if(row<0){bad++;continue;}
                groupList.CurrentCell=groupList.Rows[row].Cells[0];
                if(diag.Count<4)diag.Add(String.Format("搜索 {0}: 列表 {1} 行, 首行ID={2}, 目标行={3}, 当前行索引={4}, 当前行ID={5}",id,groupList.Rows.Count,groupList.Rows.Count>0?groupList.Rows[0].Cells[0].Value:"-",row,groupList.CurrentRow==null?-1:groupList.CurrentRow.Index,groupList.CurrentRow==null?"-":Convert.ToString(groupList.CurrentRow.Cells[0].Value)));
                del.PerformClick();Application.DoEvents();if(model.Groups.ContainsKey(id))bad++;
            }
            sw.Stop();search.Text="";Application.DoEvents();foreach(string d in diag)log.Add("    "+d);
            log.Add(String.Format("右键逐个删除 150 个新建组：{0} ms；失败 {1} 次",Fmt(sw.Elapsed.TotalMilliseconds),bad));
            Check(bad==0&&model.Groups.Count==g0,"U08 右键“删除该组”逐个删除 150 个新建组：组数还原");
            Check(Msg.Errors==e0&&model.DeletedGroups.Count==150,"U08 过程无错误提示，150 个组标记为待删除");
            // “新建再删除”不应在组表里留下任何痕迹（U07 改过权重的组仍会在计划里，属正常）
            var pf=model.Plan().FirstOrDefault(x=>x.Path==model.GroupsTable.Path);
            if(pf!=null){var pt=Table.FromBytes(pf.Path,pf.Data);Check(pt.Rows.All(r=>!ids.Contains(Model.Num(pt.Get(r,"DropGroupID")))),"U08 “新建再删除”后保存预览中不含任何已删的新建组（不会写盘）");}
            else Check(true,"U08 “新建再删除”后保存预览为空（不会写盘）");
        }
        static void U09(Form f)
        {
            var tabs=F<TabControl>(f,"tabs");var inner=F<TabControl>(f,"innerTabs");var combo=F<ComboBox>(f,"groupFilter");var gs=F<TextBox>(f,"groupSearch");var rev=F<TextBox>(f,"revSearch");
            var proc=Process.GetCurrentProcess();int h0=proc.HandleCount;int e0=Msg.Errors;var sw=Stopwatch.StartNew();
            for(int i=0;i<300;i++)
            {
                tabs.SelectedIndex=i%3;inner.SelectedIndex=rnd.Next(3);combo.SelectedIndex=1+rnd.Next(3);gs.Text=i%8==0?"":((char)rnd.Next(0x4E00,0x9FA0)).ToString();
                if(i%5==0)rev.Text=rnd.Next(1,99999).ToString();if(i%4==0)C(f,"ReverseLookup");if(i%6==0)C(f,"RefreshMissing");if(i%10==0)C(f,"Preview");Application.DoEvents();
            }
            sw.Stop();gs.Text="";rev.Text="";tabs.SelectedIndex=0;Application.DoEvents();GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();proc.Refresh();double per=sw.Elapsed.TotalMilliseconds/300;
            log.Add(String.Format("页签/过滤/搜索/反查/预览混合 300 轮：{0} ms（{1:F1} ms/轮）；句柄 {2} → {3}",Fmt(sw.Elapsed.TotalMilliseconds),per,h0,proc.HandleCount));
            Check(Msg.Errors==e0,"U09 300 轮混合操作无错误提示");
            Check(per<300,"U09 平均每轮 < 300 ms（实际 "+per.ToString("F1")+"）");
            Check(proc.HandleCount-h0<200,"U09 句柄无持续增长（"+h0+" → "+proc.HandleCount+"）");
        }
        static void U10(Form f)
        {
            var model=F<Model>(f,"model");string p=Path.Combine(fixture,"ui-export.csv");Msg.ForceSave=p;Msg.ForceOpen=null;C(f,"ExportCsvFile");var b=File.ReadAllBytes(p);
            Check(b.Length>3&&b[0]==0xEF&&b[1]==0xBB&&b[2]==0xBF,"U10 界面导出的 CSV 带 BOM（Excel 直接打开不乱码）");
            long slots=model.Monsters.Values.Sum(x=>x.Slots.Count);Check(File.ReadAllLines(p).Length-1==slots,"U10 导出行数 = 掉落项总数（"+slots+"）");
            var sb=new StringBuilder("怪物ID,项号,掉落组ID,触发概率%\r\n");
            var list=model.Monsters.Values.SelectMany(x=>x.Slots.Select(s=>new{ID=x.ID,Num=s.Number,Grp=s.GroupID,Pct=s.Percent}).Where(z=>z.Pct<50m)).Take(1000).ToList();
            foreach(var z in list)sb.Append(z.ID+","+z.Num+","+z.Grp+","+(z.Pct+0.5m).ToString(CultureInfo.InvariantCulture)+"\r\n");
            string p2=Path.Combine(fixture,"ui-import.csv");File.WriteAllText(p2,sb.ToString(),new UTF8Encoding(true));Msg.ForceOpen=p2;Msg.ForceSave=null;
            C(f,"ImportCsvFile");
            Check(Msg.LastText.StartsWith("已应用修改：1000 行"),"U10 界面导入 1000 行修改生效："+Msg.LastText.Substring(0,Math.Min(40,Msg.LastText.Length)));
            Check(File.ReadAllBytes(Setting("drop_npc_id.txt")).SequenceEqual(File.ReadAllBytes(Path.Combine(real,"commonconfig","setting","drop_npc_id.txt"))),"U10 导入只改编辑状态：未保存前文件逐字节不变");
        }
        // 在控件树里查找指定类型的控件
        static IEnumerable<Control> Walk(Control c){yield return c;foreach(Control child in c.Controls)foreach(var d in Walk(child))yield return d;}
        static void U10b(Form f)
        {
            var model=F<Model>(f,"model");string dir=Path.Combine(fixture,"export");Environment.SetEnvironmentVariable("DROP_EDITOR_EXPORT_DIR",dir);Msg.ForceSave=null;
            try
            {
                C(f,"ExportCsvFile");string[] files=Directory.GetFiles(dir,"*.csv");
                Check(files.Length==1&&new FileInfo(files[0]).Length>1000,"U10b 一键导出：直接写入“导出”文件夹，不再需要选择保存位置（"+files.Length+" 个文件）");
                if(files.Length==0)return;byte[] bytes=File.ReadAllBytes(files[0]);
                Check(bytes.Length>3&&bytes[0]==0xEF&&bytes[1]==0xBB&&bytes[2]==0xBF,"U10b 导出的文件带 BOM（Excel 直接打开不乱码）");
                Check(Msg.LastExport==files[0]&&F<string>(f,"lastExport")==files[0]&&F<Label>(f,"state").Text.Contains("最近导出"),"U10b 工具记录并在状态栏显示导出位置");
                string csv=File.ReadAllText(files[0],Encoding.UTF8);
                var sw=Stopwatch.StartNew();
                using(var result=new ExportResultForm(files[0],csv))
                {
                    result.Show(f);Application.DoEvents();var grid=Walk(result).OfType<DataGridView>().First();long slots=model.Monsters.Values.Sum(x=>x.Slots.Count);
                    Check(grid.Rows.Count==slots&&grid.Columns.Count==10,"U10b 结果窗口内直接预览导出的表格（"+grid.Rows.Count+" 行 × "+grid.Columns.Count+" 列，构造 "+Fmt(sw.Elapsed.TotalMilliseconds)+" ms）");
                    Check(grid.Columns.Cast<DataGridViewColumn>().Where(x=>x.Name=="怪物ID"||x.Name=="触发概率%").All(x=>x.ValueType!=typeof(string)),"U10b 预览中的 ID 与概率列按数字类型显示");
                    // 路径栏与按钮必须真的显示在表格上方（停靠顺序错误时会被表格盖住）
                    var box=Walk(result).OfType<TextBox>().First();var buttons=Walk(result).OfType<Button>().Select(x=>x.Text).ToList();
                    Check(box.Visible&&box.Height>=12&&box.Top>=0&&grid.Top>box.Bottom&&buttons.Contains("打开文件")&&buttons.Contains("打开所在文件夹")&&buttons.Contains("另存为…"),"U10b 结果窗口顶部可见完整路径与“打开文件/打开所在文件夹/另存为”按钮（路径栏 {0}px 高，表格从 {1}px 开始）".Replace("{0}",box.Height.ToString()).Replace("{1}",grid.Top.ToString()));
                    result.Close();
                }
            }
            finally{Environment.SetEnvironmentVariable("DROP_EDITOR_EXPORT_DIR",null);}
        }
        static void U18(Form f)
        {
            var splitters=Walk(f).OfType<SplitContainer>().ToList();var stacked=splitters.Where(x=>x.Orientation==Orientation.Horizontal).ToList();
            log.Add(String.Format("分隔条共 {0} 个：上下堆叠（决定表格高度）{1} 个，已固定 {2} 个；左右分隔 {3} 个（保持可拖动以调整宽度）",splitters.Count,stacked.Count,stacked.Count(x=>x.IsSplitterFixed),splitters.Count-stacked.Count));
            Check(stacked.Count==2&&stacked.All(x=>x.IsSplitterFixed),"U18 上下堆叠表格的分隔条全部固定，不能拖动调整表格高度");
            // 通用布局检查：每个页签上的按钮都必须完整落在窗口内（不被遮挡、不被裁剪）
            var tabs=F<TabControl>(f,"tabs");var inner=F<TabControl>(f,"innerTabs");var outside=new List<string>();
            for(int t=0;t<3;t++)
            {
                tabs.SelectedIndex=t;
                for(int k=0;k<(t==2?3:1);k++)
                {
                    if(t==2)inner.SelectedIndex=k;Application.DoEvents();
                    foreach(var b in Walk(f).OfType<Button>().Where(x=>x.Visible))
                    {
                        var at=f.PointToClient(b.PointToScreen(Point.Empty));var sz=b.Size;
                        if(at.X<0||at.Y<0||at.X+sz.Width>f.ClientSize.Width||at.Y+sz.Height>f.ClientSize.Height||sz.Height<10)outside.Add(t+"/"+k+":"+b.Text);
                    }
                }
            }
            tabs.SelectedIndex=0;Application.DoEvents();
            Check(outside.Count==0,"U18 主窗体每个页签上的按钮都完整显示在窗口内（被遮挡/裁剪 "+outside.Count+" 个"+(outside.Count>0?": "+String.Join("、",outside.Take(8)):"")+"）");
        }
        static void U11(Form f)
        {
            var model=F<Model>(f,"model");var sb=new StringBuilder("怪物ID,项号,掉落组ID,触发概率%\r\n");var all=new List<Tuple<int,int,int,decimal>>();
            foreach(var m in model.Monsters.Values.Where(x=>!x.Duplicate&&!x.RawIssue))foreach(var s in m.Slots)
            {decimal np=s.Percent>=100m?s.Percent-0.0001m:s.Percent+0.0001m;all.Add(Tuple.Create(m.ID,s.Number,s.GroupID,np));sb.Append(m.ID+","+s.Number+","+s.GroupID+","+np.ToString(CultureInfo.InvariantCulture)+"\r\n");}
            string p=Path.Combine(fixture,"ui-all.csv");File.WriteAllText(p,sb.ToString(),new UTF8Encoding(true));Msg.ForceOpen=p;
            var sw=Stopwatch.StartNew();C(f,"ImportCsvFile");sw.Stop();int edited=model.Monsters.Values.Count(x=>x.Edited);
            log.Add(String.Format("导入全量 {0} 行（0.0001% 精度）：{1} ms；标记已修改的怪物 {2} 只",all.Count,Fmt(sw.Elapsed.TotalMilliseconds),edited));
            int okCount=all.Count(t=>model.Monsters[t.Item1].Slots.First(x=>x.Number==t.Item2).Percent==t.Item4);
            Check(okCount==all.Count,"U11 全量导入后内存中的数值逐项正确（"+okCount+"/"+all.Count+"）");
            sw.Restart();C(f,"Preview");sw.Stop();
            log.Add(String.Format("保存预览（{0} 只怪物差异）：{1} ms，文本 {2} 字符",edited,Fmt(sw.Elapsed.TotalMilliseconds),Msg.LastText.Length));
            Check(sw.Elapsed.TotalMilliseconds<8000&&Msg.LastText.Length>1000,"U11 全量保存预览 < 8 秒且列出逐槽位差异");
            string backups=Path.Combine(fixture,"DropEditorBackups");int b0=Directory.Exists(backups)?Directory.GetDirectories(backups).Length:0;int e0=Msg.Errors;
            sw.Restart();C(f,"Save");sw.Stop();int b1=Directory.Exists(backups)?Directory.GetDirectories(backups).Length:0;
            log.Add(String.Format("全量保存 {0} 只怪物：{1} ms；备份目录 {2} 个",edited,Fmt(sw.Elapsed.TotalMilliseconds),b1-b0));
            Check(b1-b0==1&&Msg.Errors==e0&&Msg.Log[Msg.Log.Count-1].Contains("已保存"),"U11 全量保存成功、回读校验通过并生成备份");
            Check(sw.Elapsed.TotalMilliseconds<15000,"U11 全量保存 < 15 秒");
            Check(!F<bool>(f,"dirty")&&!model.Dirty&&model.Plan().Count==0,"U11 保存后脏状态清除，界面与文件一致");
            var verify=new Model();verify.Load(fixture);int onDisk=all.Count(t=>verify.Monsters[t.Item1].Slots.First(x=>x.Number==t.Item2).Percent==t.Item4);
            Check(onDisk==all.Count,"U11 落盘后用全新实例重新加载：全部 "+all.Count+" 个概率与导入值一致");
            var orig=Table.Load(Path.Combine(real,"commonconfig","setting","drop_npc_id.txt"));var now=Table.Load(Setting("drop_npc_id.txt"));int bad=0;
            for(int r=0;r<orig.Rows.Count&&r<now.Rows.Count;r++)for(int k=0;k<orig.Rows[r].Length&&k<now.Rows[r].Length;k++)if(orig.Rows[r][k]!=now.Rows[r][k]&&(k>=now.Header.Length||!now.Header[k].StartsWith("DropChance")))bad++;
            Check(bad==0&&orig.Rows.Count==now.Rows.Count,"U11 全量保存只改动了概率列：组ID、组名备注及其他列零变化");
        }
        static void U12(Form f)
        {
            var model=F<Model>(f,"model");F<TabControl>(f,"tabs").SelectedIndex=2;Application.DoEvents();
            var miss=F<DataGridView>(f,"missingGrid");var ext=F<DataGridView>(f,"extMissingGrid");var orph=F<DataGridView>(f,"orphanGrid");
            Check(miss.Rows.Count==model.ListMissing().Count&&miss.Rows.Count==0,"U12 怪物表缺失引用列表为空（与模型一致）");
            Check(ext.Rows.Count==model.ExternalMissing().Count,"U12 其他表缺失引用列表 "+ext.Rows.Count+" 行（与模型一致）");
            var sw=Stopwatch.StartNew();C(f,"RefreshOrphans",true);sw.Stop();
            Check(model.TextRefs!=null&&orph.Rows.Count==model.OrphanGroups().Count,"U12 未引用组列表 "+orph.Rows.Count+" 行（与模型一致）");
            log.Add(String.Format("脚本/文本扫描：{0} ms；{1}",Fmt(sw.Elapsed.TotalMilliseconds),model.TextScanNote));
            C(f,"RefreshMissing");int scriptMissing=model.ScriptRefDetails.Count(x=>!model.Groups.ContainsKey(x.GroupID));
            log.Add("脚本中引用了不存在掉落组的位置："+scriptMissing+" 处");
            Check(ext.Rows.Count==model.ExternalMissing().Count&&ext.Rows.Count>=scriptMissing,"U12 扫描后缺失引用列表与模型一致（含脚本行）");
            int can=0;foreach(DataGridViewRow r in orph.Rows)if(Equals(r.Cells[Col(orph,"Can")].Value,"是"))can++;
            log.Add("未引用组 "+orph.Rows.Count+" 个：可直接删除 "+can+" 个，因出现在脚本/文本中需确认 "+(orph.Rows.Count-can)+" 个");
            orph.ClearSelection();int picked=0;foreach(DataGridViewRow r in orph.Rows){if(picked>=20)break;if(Equals(r.Cells[Col(orph,"Can")].Value,"是")){r.Selected=true;picked++;}}
            int g0=model.Groups.Count;C(f,"DeleteOrphans",false);
            Check(picked>0&&model.Groups.Count==g0-picked&&model.DeletedGroups.Count==picked,"U12 批量删除 "+picked+" 个可删组：恰好这些组被标记删除");
            C(f,"LoadData");model=F<Model>(f,"model");
            Check(model.Groups.Count==g0&&model.DeletedGroups.Count==0&&!model.Dirty,"U12 重新加载后放弃删除（全部还原）");
        }
        static void U13(Form f)
        {
            var model=F<Model>(f,"model");var target=model.Monsters[1092];
            using(var d=new ReuseDialog(model,target))
            {
                d.Show(f);Application.DoEvents();var search=F<TextBox>(d,"search");var list=F<DataGridView>(d,"list");search.Text="";Application.DoEvents();int all=list.Rows.Count;
                search.Text="蜘蛛";Application.DoEvents();int part=list.Rows.Count;search.Text="没有这个名字的怪物";Application.DoEvents();int none=list.Rows.Count;
                log.Add(String.Format("复用对话框搜索：全部 {0} 行，“蜘蛛” {1} 行，无匹配 {2} 行",all,part,none));
                Check(all>50&&part>0&&part<all&&none==0,"U13 复用对话框搜索过滤正常");
                d.Close();
            }
        }
        static void U14(Form f)
        {
            var model=F<Model>(f,"model");var slots=F<DataGridView>(f,"slots");var targets=model.Monsters.Values.Where(x=>x.Slots.Count>0&&x.ID!=801&&!x.Duplicate&&!x.RawIssue).Take(100).ToList();int src=model.Monsters[801].Slots.Count;
            var sw=Stopwatch.StartNew();foreach(var t in targets)model.CopyDrops(801,t.ID,false);sw.Stop();
            log.Add(String.Format("批量复用 100 只怪物（共用组）：{0} ms",Fmt(sw.Elapsed.TotalMilliseconds)));
            Check(targets.All(t=>t.Edited&&t.Slots.Count==src),"U14 批量复用后目标全部更新");
            C(f,"RefreshMonsters");var cur=F<Monster>(f,"currentMonster");
            Check(cur!=null&&slots.Rows.Count==cur.Slots.Count,"U14 批量复用后界面刷新正确");
            C(f,"LoadData");model=F<Model>(f,"model");
            Check(model.Plan().Count==0&&!model.Dirty,"U14 重新加载放弃修改");
        }
        static void U15(Form f)
        {
            string client=Environment.GetEnvironmentVariable("DROP_EDITOR_TEST_CLIENT");if(String.IsNullOrEmpty(client)){log.Add("（未设置 DROP_EDITOR_TEST_CLIENT，跳过界面触发的客户端校验与中文名读取）");return;}
            Msg.ForceFolder=client;Msg.ForceSave=null;Msg.ForceOpen=null;int e0=Msg.Errors;C(f,"CheckClient");
            Check(Msg.Errors==e0&&Msg.LastText.Contains("客户端一致性校验")&&Msg.LastText.Contains(client),"U15 界面触发客户端一致性校验成功：自动定位客户端目录，不弹文件夹选择框");
            // “读取客户端中文名”：自动化模式由 ClientLocator.Override 指定目录，结果应与发布用的名称映射一致
            string names=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"npc_names.tsv");byte[] backup=File.Exists(names)?File.ReadAllBytes(names):null;
            string old=ClientLocator.Override;ClientLocator.Override=client;var model=F<Model>(f,"model");int rowsBefore=model.Rows.Count;
            try
            {
                C(f,"ImportClient");model=F<Model>(f,"model");
                Check(Msg.Errors==e0&&model.Names.Count>2000&&model.Rows.Count==rowsBefore&&model.Rows.Count>2000,"U15 界面触发“读取客户端中文名”成功，列表按“地图 · 怪物 · 层数”重排（"+model.Rows.Count+" 行）");
                byte[] fresh=File.ReadAllBytes(names);Func<byte[],string[]> lines=bb=>Files.Decode(bb).Replace("\r\n","\n").Split('\n').Where(x=>x.Trim().Length>0).OrderBy(x=>x,StringComparer.Ordinal).ToArray();
                var a1=lines(fresh);var a2=backup==null?new string[0]:lines(backup);
                if(a1.Length!=a2.Length||!a1.SequenceEqual(a2))log.Add(String.Format("    名称映射不同：旧 {0} 字节 / 新 {1} 字节；内容不同的行 {2}",backup==null?-1:backup.Length,fresh.Length,a1.Except(a2).Count()+a2.Except(a1).Count()));
                Check(backup!=null&&a1.SequenceEqual(a2),"U15 重新读取的名称映射与发布文件内容一致（"+a1.Length+" 行）");
                string saved=ClientLocator.SavedPath(AppDomain.CurrentDomain.BaseDirectory);Check(!File.Exists(saved)||ClientLocator.Valid(Files.Decode(File.ReadAllBytes(saved))),"U15 工具记住的客户端目录有效，下次直接使用");
            }
            finally{if(backup!=null)File.WriteAllBytes(names,backup);ClientLocator.Override=old;}
        }
        static void U19(Form f)
        {
            var grids=Walk(f).OfType<DataGridView>().ToList();
            Check(grids.Count>=9&&grids.All(g=>!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows),"U19 主窗体全部 "+grids.Count+" 个表格的行高列宽固定，不可拖动调整");
            var slots=F<DataGridView>(f,"slots");var items=F<DataGridView>(f,"items");var groupList=F<DataGridView>(f,"groupList");
            Check(slots.Columns.Cast<DataGridViewColumn>().All(x=>x.ReadOnly)&&items.Columns.Cast<DataGridViewColumn>().All(x=>x.ReadOnly)&&groupList.Columns.Cast<DataGridViewColumn>().All(x=>x.ReadOnly),"U19 掉落项/物品/掉落组表格的每一列都是只读（不再单击或双击编辑）");
            var named=new Dictionary<string,DataGridView>{{"掉落项",slots},{"物品",items},{"掉落组",groupList},{"缺失引用",F<DataGridView>(f,"missingGrid")},{"其他表缺失",F<DataGridView>(f,"extMissingGrid")},{"未引用组",F<DataGridView>(f,"orphanGrid")},{"反查物品",F<DataGridView>(f,"revGroups")},{"反查怪物",F<DataGridView>(f,"revMonsters")}};
            foreach(var p in named)
            {
                var menu=p.Value.ContextMenuStrip;Check(menu!=null&&menu.Items.Count>0&&menu.Items[0].Text.StartsWith("修改")||p.Key=="其他表缺失","U19 "+p.Key+" 表格右键菜单第一项是“修改…”");
            }
            // 对话框里的表格同样固定
            var model=F<Model>(f,"model");
            using(var d=new GroupPickerDialog(model,301)){var g=Walk(d).OfType<DataGridView>().First();Check(!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows,"U19 “选择掉落组”对话框的表格行列固定");}
            using(var d=new GroupEditDialog(model,model.Groups[301])){var g=Walk(d).OfType<DataGridView>().First();Check(!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows&&g.ReadOnly,"U19 “修改掉落组”对话框的表格行列固定、只读");}
            using(var d=new ItemDialog(model.ItemNames)){var g=Walk(d).OfType<DataGridView>().First();Check(!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows,"U19 “搜索选择物品”对话框的表格行列固定");}
            using(var d=new ReuseDialog(model,model.Monsters[1092])){var g=Walk(d).OfType<DataGridView>().First();Check(!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows,"U19 “复用怪物掉落”对话框的表格行列固定");}
            using(var d=new ExportResultForm(Path.Combine(fixture,"preview.csv"),"怪物ID,项号\r\n1,2\r\n")){var g=Walk(d).OfType<DataGridView>().First();Check(!g.AllowUserToResizeColumns&&!g.AllowUserToResizeRows,"U19 导出结果预览表格行列固定");}
        }
        static void U20(Form f)
        {
            var model=F<Model>(f,"model");var tabs=F<TabControl>(f,"tabs");tabs.SelectedIndex=1;Application.DoEvents();
            var combo=F<ComboBox>(f,"groupFilter");var search=F<TextBox>(f,"groupSearch");var groupList=F<DataGridView>(f,"groupList");search.Text="";combo.SelectedIndex=1;Application.DoEvents();
            // 挑一个未被引用、位置靠后的组：删除后高亮应停在原来那一行（现在是下一组），滚动位置不变
            var orphans=new HashSet<int>(model.OrphanGroups().Select(g=>g.ID));int target=-1;
            for(int i=groupList.Rows.Count-800;i>=0;i--)if(orphans.Contains(Convert.ToInt32(groupList.Rows[i].Cells[0].Value))){target=i;break;}
            Check(target>500,"U20 找到靠后的可删除组用于测试（行号 "+target+"）");if(target<0)return;
            groupList.CurrentCell=groupList.Rows[target].Cells[0];Application.DoEvents();
            int first=groupList.FirstDisplayedScrollingRowIndex,index=groupList.CurrentRow.Index;int gid=Convert.ToInt32(groupList.Rows[index].Cells[0].Value),next=Convert.ToInt32(groupList.Rows[index+1].Cells[0].Value);
            Check(first>0,"U20 删除前列表已滚动（首行 "+first+"，当前行 "+index+"）");
            var del=groupList.ContextMenuStrip.Items.OfType<ToolStripMenuItem>().First(x=>x.Text.StartsWith("删除"));del.PerformClick();Application.DoEvents();
            Check(!model.Groups.ContainsKey(gid),"U20 组 "+gid+" 已删除");
            Check(groupList.CurrentRow!=null&&groupList.CurrentRow.Index==index&&Convert.ToInt32(groupList.CurrentRow.Cells[0].Value)==next,"U20 删除后高亮停在原来那一行（现在是下一组 "+next+"），没有跳回顶部（当前行 "+(groupList.CurrentRow==null?-1:groupList.CurrentRow.Index)+"，首行 "+groupList.FirstDisplayedScrollingRowIndex+"）");
            Check(groupList.FirstDisplayedScrollingRowIndex==first,"U20 删除后列表滚动位置不变（首行 "+first+" → "+groupList.FirstDisplayedScrollingRowIndex+"）");
            var cur=F<LootGroup>(f,"currentGroup");Check(cur!=null&&cur.ID==next,"U20 右侧编辑器跟随到相邻的组");
            // 切换页签再回来：选中行和滚动位置都保留
            tabs.SelectedIndex=0;Application.DoEvents();tabs.SelectedIndex=1;Application.DoEvents();
            Check(groupList.CurrentRow!=null&&groupList.CurrentRow.Index==index&&groupList.FirstDisplayedScrollingRowIndex==first,"U20 切换页签返回后列表仍停在原位置（当前行 "+(groupList.CurrentRow==null?-1:groupList.CurrentRow.Index)+"，首行 "+groupList.FirstDisplayedScrollingRowIndex+"）");
            // 连续删除 30 个：每次都停在原位，不会越跑越远
            int e0=Msg.Errors,stayed=0;for(int k=0;k<30;k++)
            {
                int at=groupList.CurrentRow.Index,beforeFirst=groupList.FirstDisplayedScrollingRowIndex;int here=Convert.ToInt32(groupList.Rows[at].Cells[0].Value);
                if(!orphans.Contains(here)||!model.Groups.ContainsKey(here))break;
                del.PerformClick();Application.DoEvents();
                if(groupList.CurrentRow!=null&&groupList.CurrentRow.Index==at&&groupList.FirstDisplayedScrollingRowIndex==beforeFirst)stayed++;
            }
            Check(stayed>=20&&Msg.Errors==e0,"U20 连续删除 "+stayed+" 个组：每次都停在原位");
            C(f,"LoadData");
        }
        static void U21(Form f)
        {
            var model=F<Model>(f,"model");var tabs=F<TabControl>(f,"tabs");var inner=F<TabControl>(f,"innerTabs");tabs.SelectedIndex=2;inner.SelectedIndex=0;Application.DoEvents();
            var miss=F<DataGridView>(f,"missingGrid");var rev=F<DataGridView>(f,"revGroups");var revM=F<DataGridView>(f,"revMonsters");var orph=F<DataGridView>(f,"orphanGrid");int e0=Msg.Errors;
            // 缺失引用 → 右键“修改该掉落项…”：改成有效组后从列表消失
            var victim=model.Monsters.Values.First(x=>!x.Duplicate&&!x.RawIssue&&x.Slots.Count>0&&x.Slots.Count<100);
            var bad=new Slot{Number=Enumerable.Range(1,128).First(n=>victim.Slots.All(x=>x.Number!=n)),GroupID=123456789,Percent=5m};victim.Slots.Add(bad);
            C(f,"RefreshMissing");Check(miss.Rows.Count==1&&miss.CurrentRow!=null&&miss.CurrentRow.Index==0,"U21 制造一条缺失引用后检查页显示 1 行并停在这一行");
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.GroupID=301;return true;}));C(f,"EditMissingSlot");Application.DoEvents();
            Check(bad.GroupID==301&&miss.Rows.Count==0,"U21 检查页右键“修改该掉落项…”把缺失引用改成有效组后，列表清空");
            victim.Slots.Remove(bad);victim.Edited=false;C(f,"RefreshMissing");
            // 物品反查 → 右键“修改该掉落项…” / “修改该物品条目…”（查询后第一组应直接带出怪物列表）
            inner.SelectedIndex=2;Application.DoEvents();F<TextBox>(f,"revSearch").Text="301";C(f,"ReverseLookup");Application.DoEvents();
            Check(rev.Rows.Count>0&&revM.Rows.Count>0,"U21 物品反查 301 得到组和怪物两张列表");
            revM.CurrentCell=revM.Rows[0].Cells[0];Application.DoEvents();int mid=(int)revM.Rows[0].Cells[0].Value;int slotNo=(int)revM.Rows[0].Cells[2].Value;decimal old=model.Monsters[mid].Slots.First(x=>x.Number==slotNo).Percent;decimal want=old==66m?67m:66m;
            SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=want;return true;}));C(f,"EditRevSlot");Application.DoEvents();
            Check(model.Monsters[mid].Slots.First(x=>x.Number==slotNo).Percent==want,"U21 反查结果右键“修改该掉落项…”写回对应怪物的对应项");
            rev.CurrentCell=rev.Rows[0].Cells[0];Application.DoEvents();int gid=(int)rev.Rows[0].Cells[0].Value,iid=(int)rev.Rows[0].Cells[1].Value;var grp=model.Groups[gid];int w0=grp.Items.First(x=>x.ItemID==iid).Weight;
            SetF(f,"ItemEditor",(Func<LootGroup,LootItem,bool>)((gg,xx)=>{xx.Weight=w0+7;return true;}));C(f,"EditRevItem");Application.DoEvents();
            Check(grp.Items.First(x=>x.ItemID==iid).Weight==w0+7&&grp.Edited,"U21 反查结果右键“修改该物品条目…”写回对应组的对应物品");
            // 未引用组 → 右键“修改该组…”
            inner.SelectedIndex=1;C(f,"RefreshOrphans",false);Check(orph.Rows.Count>0,"U21 未引用组列表有数据");
            orph.CurrentCell=orph.Rows[0].Cells[0];int ogid=((OrphanRow)orph.Rows[0].DataBoundItem).GroupID;bool flip=!model.Groups[ogid].RandomDur;
            SetF(f,"GroupEditor",(Func<LootGroup,bool>)(gg=>{gg.Description="右键修改测试";gg.RandomDur=flip;return true;}));C(f,"EditOrphanGroup");Application.DoEvents();
            Check(model.Groups[ogid].Description=="右键修改测试"&&model.Groups[ogid].RandomDur==flip&&model.Groups[ogid].Edited,"U21 未引用组右键“修改该组…”写回组描述和开关");
            ResetEditors(f);Check(Msg.Errors==e0,"U21 检查页右键修改过程无错误提示");
            C(f,"LoadData");
        }
        // 同图同层同名的模板合并成一行：修改同步到全部模板；掉落不一致的行可统一；改名；未放置的英文名怪默认隐藏
        static void U22(Form f)
        {
            var model=F<Model>(f,"model");var monsters=F<DataGridView>(f,"monsters");var slots=F<DataGridView>(f,"slots");var search=F<TextBox>(f,"search");var nameBox=F<TextBox>(f,"nameBox");
            F<TabControl>(f,"tabs").SelectedIndex=0;F<CheckBox>(f,"onlyDrop").Checked=false;F<CheckBox>(f,"showUnplaced").Checked=false;search.Text="";Application.DoEvents();
            int visible=monsters.Rows.Count;F<CheckBox>(f,"showUnplaced").Checked=true;Application.DoEvents();int all=monsters.Rows.Count;F<CheckBox>(f,"showUnplaced").Checked=false;Application.DoEvents();
            Check(all>visible&&all-visible==model.Rows.Count(r=>r.Hidden)&&monsters.Rows.Count==visible,"U22 未放置的英文名怪物默认隐藏，勾选后才显示（"+visible+" → "+all+" 行）");
            F<CheckBox>(f,"onlyDrop").Checked=true;Application.DoEvents();
            // 按钮布局：「复制独立组并关联」在「新增掉落项」正下方，右边是“地图·怪物·层数”描述框
            var add=Walk(f).OfType<Button>().First(b=>b.Text=="新增掉落项");var clone=Walk(f).OfType<Button>().First(b=>b.Text=="复制独立组并关联");
            Point a1=add.PointToScreen(Point.Empty),c1=clone.PointToScreen(Point.Empty),n1=nameBox.PointToScreen(Point.Empty);
            Check(Math.Abs(c1.X-a1.X)<=2&&c1.Y>=a1.Y+add.Height&&n1.X>=c1.X+clone.Width&&Math.Abs((n1.Y+nameBox.Height/2)-(c1.Y+clone.Height/2))<=6,"U22 “复制独立组并关联”与“新增掉落项”上下对齐，右侧紧邻“地图·怪物·层数”描述框");
            try
            {
                // 同步行：改一项，全部模板一起变
                search.Text="矿区 僵尸 一层";Application.DoEvents();
                var row=model.Rows.First(r=>r.Name=="矿区 僵尸 一层");
                Check(row.Monsters.Count>=3&&row.InSync&&ReferenceEquals(F<MonsterRow>(f,"currentRow"),row)&&nameBox.Text=="矿区 僵尸 一层"&&F<Label>(f,"syncLabel").Text.Contains("掉落配置相同"),"U22 同名模板合并成一行，描述框显示该行名称并提示修改同时生效（模板 "+row.TemplateList+"）");
                var first=row.Monster;var target=row.Monsters.First(x=>!ReferenceEquals(x,first));var slot0=first.Slots.First(s=>s.GroupID>0);decimal want=slot0.Percent==21m?22m:21m;
                SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=want;return true;}));slots.CurrentCell=slots.Rows[0].Cells[0];C(f,"EditSlot");Application.DoEvents();
                Check(slot0.Percent==want&&target.Slots.First(s=>s.Number==slot0.Number).Percent==want&&row.Monsters.All(x=>x.Edited&&x.Slots.First(s=>s.Number==slot0.Number).Percent==want)&&model.RowInSync(row),"U22 修改“矿区 僵尸 一层”的一项：同一行的全部模板同步变化");
                // 掉落不一致的行：只改选中的模板，统一后一致
                search.Text="红猪妖 七层";Application.DoEvents();var split=model.Rows.First(r=>r.Name=="九层妖塔 红猪妖 七层");
                Check(!split.InSync&&F<ComboBox>(f,"templateBox").Visible&&F<ComboBox>(f,"templateBox").Items.Count==2&&F<Label>(f,"syncLabel").Text.Contains("不一致"),"U22 同名但掉落不一致的行：给出提示和模板下拉框");
                var partA=split.Monster;var partB=split.Monsters.First(x=>!ReferenceEquals(x,partA));decimal pctB=partB.Slots[0].Percent;
                slots.CurrentCell=slots.Rows[0].Cells[0];SetF(f,"SlotEditor",(Func<Monster,Slot,bool>)((mm,ss)=>{ss.Percent=44m;return true;}));C(f,"EditSlot");Application.DoEvents();
                Check(partA.Slots[0].Percent==44m&&partB.Slots[0].Percent==pctB&&!split.InSync,"U22 不一致的行里修改只作用于当前显示的模板");
                C(f,"UnifyRow");Application.DoEvents();
                Check(model.RowInSync(split)&&partB.Slots[0].Percent==44m&&partB.Slots.Count==partA.Slots.Count,"U22 「统一成当前显示的配置」后各模板掉落一致");
                // 改名：描述框与左侧条目同步，恢复后还原
                search.Text="矿区 僵尸 一层";Application.DoEvents();var before=row.Name;
                SetF(f,"NameEditor",(Func<MonsterRow,string>)(r=>"矿区 测试僵尸 一层"));C(f,"RenameRow");Application.DoEvents();
                Check(row.Name=="矿区 测试僵尸 一层"&&row.IsAlias&&nameBox.Text=="矿区 测试僵尸 一层"&&Convert.ToString(monsters.CurrentRow.Cells[1].Value)=="矿区 测试僵尸 一层","U22 右键「修改名称…」后左侧条目与描述框同步改名");
                C(f,"ResetRowName");Application.DoEvents();
                Check(row.Name==before&&!row.IsAlias&&Convert.ToString(monsters.CurrentRow.Cells[1].Value)==before,"U22 「恢复自动名称」还原");
            }
            finally{ResetEditors(f);try{if(File.Exists(Model.AliasPath))File.Delete(Model.AliasPath);}catch{}}
            C(f,"LoadData");model=F<Model>(f,"model");
            Check(!model.Dirty&&model.Plan().Count==0,"U22 重新加载放弃修改");
        }
        // 组描述与首行条目描述解耦：改组描述不动首行 desc，左侧组列表联动，重新加载后保留，且不写进服务端文件
        static void U23(Form f)
        {
            var model=F<Model>(f,"model");F<TabControl>(f,"tabs").SelectedIndex=1;Application.DoEvents();
            var groupList=F<DataGridView>(f,"groupList");var items=F<DataGridView>(f,"items");var desc=F<TextBox>(f,"groupDescription");
            F<TextBox>(f,"groupSearch").Text="";F<ComboBox>(f,"groupFilter").SelectedIndex=1;Application.DoEvents();
            try
            {
                var group=model.Groups[301];string first=group.Items[0].Description;C(f,"SelectGroup",301);Application.DoEvents();
                Check(ReferenceEquals(F<LootGroup>(f,"currentGroup"),group)&&desc.Text==group.Description,"U23 选中组后组描述框显示该组的描述");
                string note="测试组描述"+DateTime.Now.Millisecond;desc.Text=note;Application.DoEvents();
                int rowIndex=-1;for(int i=0;i<groupList.Rows.Count;i++)if(ReferenceEquals((groupList.Rows[i].DataBoundItem as GroupView).Group,group)){rowIndex=i;break;}
                Check(group.Note==note&&group.Items[0].Description==first&&Convert.ToString(groupList.Rows[rowIndex].Cells[1].Value)==note&&Equals(items.Rows[0].Cells[Col(items,"Description")].Value,first),"U23 修改组描述：左侧组列表联动，首行条目描述保持不变");
                var planFile=model.Plan().FirstOrDefault(q=>q.Path==model.GroupsTable.Path);bool untouched=true;
                if(planFile!=null)
                {
                    var pt=Table.FromBytes(planFile.Path,planFile.Data);
                    Func<Table,string,string> rowsOf=(t,key)=>String.Join("\n",t.Rows.Where(r=>Model.Num(t.Get(r,"DropGroupID"))==301).Select(r=>String.Join("\t",r)));
                    untouched=rowsOf(pt,"")==rowsOf(model.GroupsTable,"");
                }
                Check(untouched,"U23 组描述不写进 drop_group.txt：保存计划里组 301 的行与原文件相同");
                C(f,"LoadData");model=F<Model>(f,"model");F<TabControl>(f,"tabs").SelectedIndex=1;Application.DoEvents();
                Check(model.Groups[301].Description==note&&model.Groups[301].Items[0].Description==first&&File.Exists(Model.GroupNotePath),"U23 组描述重新加载后仍在（工具旁的 组描述.txt），首行 desc 没有被改动");
                model.Groups[301].Note=null;model.GroupNotes.Remove(301);model.SaveGroupNotes();
            }
            finally{try{if(File.Exists(Model.GroupNotePath)&&File.ReadAllText(Model.GroupNotePath).Trim().Length==0)File.Delete(Model.GroupNotePath);}catch{}}
            C(f,"LoadData");model=F<Model>(f,"model");
            Check(model.Groups[301].Description==model.Groups[301].Items[0].Description,"U23 清掉测试的组描述后回落到首行条目描述");
        }
        static void U16(Form f)
        {
            var model=F<Model>(f,"model");var m=model.Monsters.Values.First(x=>x.Slots.Count>0);m.Slots[0].Percent=44.4m;m.Edited=true;SetF(f,"dirty",true);
            Msg.AutoResult=DialogResult.No;f.Close();
            Check(!f.IsDisposed,"U16 有未保存修改且选择“否”：窗口不关闭，修改仍在");
            Msg.AutoResult=DialogResult.Yes;f.Close();Check(f.IsDisposed,"U16 选择“是”：正常关闭");
        }
    }
}
