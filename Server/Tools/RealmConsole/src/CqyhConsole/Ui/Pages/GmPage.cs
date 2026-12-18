using CqyhConsole.Core;
namespace CqyhConsole.Ui.Pages;
public sealed class GmPage:PageBase
{
    readonly CheckBox allow=new(){Text="允许普通玩家使用游戏命令（全区）",AutoSize=true};
    readonly CheckBox level55=new(){Text="新角色首次上线 55 级（仅创建时生效）",AutoSize=true};
    readonly CheckBox testMode=new(){Text="测试模式：新建角色送50000元宝 + 5000万金币（仅一次）",AutoSize=true};
    readonly CheckBox autoLearn=new(){Text="到达等级自动获得未学技能（默认关闭）",AutoSize=true};
    readonly TextBox names=new(){Multiline=true,ScrollBars=ScrollBars.Vertical,Width=400,Height=200};
    readonly TextBox privilegePrice=new(){Width=160,MaxLength=10,Text=PrivilegePrice.Default.ToString()};
    readonly NumericUpDown privilegeDays=new(){Width=90,Minimum=1,Maximum=365,Value=PrivilegePrice.DefaultDays};
    readonly CheckBox weaponRateEnabled=new(){Text="启用三爷每点自定义成功率",AutoSize=true};
    readonly FlowLayoutPanel[] weaponRateRows=Enumerable.Range(0,7).Select(_=>new FlowLayoutPanel{AutoSize=true,WrapContents=false}).ToArray();
    readonly Label status;
    public GmPage(ConsoleApp app):base(app)
    {
        Add(Theme.Hint("使用服务端已有 bGmComandEnable 和 GmRoleName 配置；GM按游戏角色名匹配。关闭普通玩家命令后仅名单内角色可通过这层检查。保存自动备份，正常重启后生效。"));
        status=Add(new Label{AutoSize=true,MaximumSize=new Size(1000,0)});Add(allow);
        Add(testMode);Add(level55);
        var saveTest=Theme.Ok("保存新角色设置");saveTest.Click+=(_,_)=>{
            try{if(NewRoleTestMode.Read(App.Settings)!=testMode.Checked)NewRoleTestMode.Save(App.Settings,testMode.Checked);
                if(NewRoleTestMode.ReadLevel55(App.Settings)!=level55.Checked)NewRoleTestMode.SaveLevel55(App.Settings,level55.Checked);
                status.Text=$"赠送{(testMode.Checked?"已开启":"已关闭")}，新角色55级{(level55.Checked?"已开启":"已关闭")}。只对之后创建的角色生效。";App.AppendRun(status.Text);}
            catch(Exception e){MessageBox.Show(this,e.Message,"测试开关保存失败");}
        };Add(ButtonRow(saveTest));
        Add(autoLearn);
        Add(Theme.Hint("只控制到级自动获得新技能。关闭不会删除已学技能；已学技能仍按角色等级自动升级，使用技能书新学的技能也立即提升到当前可达等级。新角色七职业入门技能照常赠送。保存后下一次上线或升级时按开关执行。"));
        var saveAutoLearn=Theme.Ok("保存到级自动学习开关");saveAutoLearn.Click+=(_,_)=>{
            try{AutoLearnSkills.Save(App.Settings,autoLearn.Checked);status.Text="到级自动获得新技能已"+(autoLearn.Checked?"开启":"关闭")+"；已学技能升级不受影响。";App.AppendRun(status.Text);}
            catch(Exception e){MessageBox.Show(this,e.Message,"自动学习设置未保存");}
        };Add(ButtonRow(saveAutoLearn));
        Add(new Label{Text="全区经验 / 怪物爆率（正常停服后保存，重启生效）",AutoSize=true});
        Add(Theme.Hint("经验选项是相对怪物原始基础经验的最终倍率，不是在当前倍率上叠乘。例如：当前20倍改为5倍，经验会降为原来的1/4；1倍改为5倍才是增加5倍。角色等级差、组队、双倍经验储备等仍另行计算。"));
        var expRow=new FlowLayoutPanel{AutoSize=true};var dropRow=new FlowLayoutPanel{AutoSize=true};
        foreach(var value in WorldRates.Experience)expRow.Controls.Add(new RadioButton{Text=value+"倍经验",Tag=value,AutoSize=true});
        foreach(var value in WorldRates.Drops)dropRow.Controls.Add(new RadioButton{Text=value+"倍爆率",Tag=value,AutoSize=true});
        Add(expRow);Add(dropRow);
        try{var rates=WorldRates.Read(App.Settings);foreach(RadioButton b in expRow.Controls)b.Checked=(decimal)b.Tag! ==rates.Exp;foreach(RadioButton b in dropRow.Controls)b.Checked=(decimal)b.Tag! ==rates.Drop;}catch(Exception e){status.Text=e.Message;}
        var saveRates=Theme.Ok("保存经验与爆率");saveRates.Click+=(_,_)=>{
            try{MysqlMaintenance.EnsureServicesStopped(App.Settings);var e=expRow.Controls.OfType<RadioButton>().Single(b=>b.Checked);var d=dropRow.Controls.OfType<RadioButton>().Single(b=>b.Checked);WorldRates.Save(App.Settings,(decimal)e.Tag!,(decimal)d.Tag!);status.Text="倍率已备份保存，启动后生效。20倍经验须使用配套新版GS。";}
            catch(Exception e){MessageBox.Show(this,e.Message,"倍率未保存");}
        };Add(ButtonRow(saveRates));
        Add(new Label{Text="玛法至尊：售价与有效期（称号、特权同期限；保存后下一次购买/续费生效）",AutoSize=true});
        var privilegeRow=new FlowLayoutPanel{AutoSize=true};
        privilegeRow.Controls.Add(new Label{Text="售价（元宝）",AutoSize=true,Padding=new Padding(0,5,0,0)});
        privilegeRow.Controls.Add(privilegePrice);
        privilegeRow.Controls.Add(new Label{Text="有效期（天）",AutoSize=true,Padding=new Padding(12,5,0,0)});
        privilegeRow.Controls.Add(privilegeDays);Add(privilegeRow);
        Add(Theme.Hint("默认7天（一周），按购买时刻连续计时。0元宝表示免费。续费在原到期时间上累加，称号同步延长。修改不重置已购玩家剩余时间；需配套新版GS。"));
        var savePrice=Theme.Ok("保存玛法至尊售价与时长");savePrice.Click+=(_,_)=>{
            try{PrivilegePrice.Save(App.Settings,privilegePrice.Text,(int)privilegeDays.Value);var v=PrivilegePrice.ReadOptions(App.Settings);privilegePrice.Text=v.Price.ToString();privilegeDays.Value=v.Days;status.Text=$"玛法至尊已保存：{v.Price}元宝 / {v.Days}天，下一次购买或续费生效，称号同期限。";App.AppendRun(status.Text);}
            catch(Exception e){MessageBox.Show(this,e.Message,"特权配置未保存");}
        };Add(ButtonRow(savePrice));
        Add(new Label{Text="三爷武器升级：每点本次成功率",AutoSize=true});Add(weaponRateEnabled);
        for(int i=0;i<7;i++){
            var row=weaponRateRows[i];row.Controls.Add(new Label{Text=$"+{i} → +{i+1}",Width=90,Padding=new Padding(0,5,0,0)});
            for(int rate=10;rate<=100;rate+=10)row.Controls.Add(new RadioButton{Text=rate+"%",Tag=rate,AutoSize=true});Add(row);
        }
        weaponRateEnabled.CheckedChanged+=(_,_)=>{foreach(var row in weaponRateRows)row.Enabled=weaponRateEnabled.Checked;};
        Add(Theme.Hint("每行独立单选。关闭自定义时沿用原材料算法；开启后该百分比直接作为本次成功率，不是累计概率或倍率。黑铁持久、首饰属性选择仍生效；免费/10万/300万取回共用，300万失败不碎但仍需试刀。保存后下一次取回判定生效，已取出待试刀结果不变。需配套新版GS。"));
        var saveWeapon=Theme.Ok("保存三爷升级成功率");saveWeapon.Click+=(_,_)=>{
            try{var rates=weaponRateRows.Select(row=>(int)row.Controls.OfType<RadioButton>().Single(b=>b.Checked).Tag!).ToArray();WeaponUpgradeRates.Save(App.Settings,new(weaponRateEnabled.Checked,rates));status.Text="三爷升级成功率已备份保存，下一次取回判定生效。";App.AppendRun(status.Text);}
            catch(Exception e){MessageBox.Show(this,e.Message,"升级概率未保存");}
        };Add(ButtonRow(saveWeapon));
        Add(new Label{Text="GM角色名：每行一个，最多10个。添加或移除后点击保存。",AutoSize=true});Add(names);
        var load=Theme.Ghost("重新读取");load.Click+=(_,_)=>LoadData();
        var save=Theme.Ok("保存命令权限和GM名单");save.Click+=(_,_)=>{
            try{CommandSettings.Save(CommandSettings.PathFor(App.Settings),allow.Checked,names.Lines);App.AppendRun("已保存普通玩家命令开关与GM角色名单；重启后生效");status.Text="保存成功，已自动备份；正常重启后生效。";}
            catch(Exception ex){MessageBox.Show(this,ex.Message,"保存失败");}
        };Add(ButtonRow(load,save));LoadData();
    }
    void LoadData(){try{var p=CommandSettings.PathFor(App.Settings);var v=CommandSettings.Read(p);allow.Checked=v.AllowPlayers;testMode.Checked=NewRoleTestMode.Read(App.Settings);level55.Checked=NewRoleTestMode.ReadLevel55(App.Settings);autoLearn.Checked=AutoLearnSkills.Read(App.Settings);var privilege=PrivilegePrice.ReadOptions(App.Settings);privilegePrice.Text=privilege.Price.ToString();privilegeDays.Value=privilege.Days;var weapon=WeaponUpgradeRates.Read(App.Settings);weaponRateEnabled.Checked=weapon.Enabled;for(int i=0;i<7;i++){weaponRateRows[i].Enabled=weapon.Enabled;foreach(var b in weaponRateRows[i].Controls.OfType<RadioButton>())b.Checked=(int)b.Tag! == weapon.Percent[i];}names.Lines=v.Gms;status.Text=p;}catch(Exception e){status.Text=e.Message;}}
    public override void Bind(RuntimeSnapshot s){}
}
