using System.Text;
using System.Text.Json.Nodes;
using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class ConsoleFeatureTests:IDisposable
{
    readonly string root=Path.Combine(Path.GetTempPath(),"console-features-"+Guid.NewGuid().ToString("N"));
    public ConsoleFeatureTests(){Directory.CreateDirectory(root);Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);}
    public void Dispose(){Directory.Delete(root,true);}
    [Fact]public void Table_keeps_utf16_metadata_and_unknown_columns()
    {
        var file=Path.Combine(root,"shop.txt");File.WriteAllText(file,"ID\tPrice\tUnknown\r\nServer\tServer\tServer\r\n1\t7\tkeep\r\n",Encoding.Unicode);
        var table=new EditableTable(file);table.Rows[0][1]="19";table.Save();var raw=File.ReadAllBytes(file);
        Assert.Equal(255,raw[0]);Assert.Equal(254,raw[1]);Assert.Contains("Server\tServer\tServer\r\n1\t19\tkeep",File.ReadAllText(file));Assert.Single(Directory.GetFiles(root,"*.bak-console-*"));
    }
    [Fact]public void Table_rejects_external_concurrent_edit()
    {
        var file=Path.Combine(root,"table.txt");File.WriteAllText(file,"ID\tValue\n1\t3\n");var table=new EditableTable(file);File.WriteAllText(file,"ID\tValue\n1\t9\n");Assert.Throws<IOException>(()=>table.Save());Assert.Contains("1\t9",File.ReadAllText(file));
    }
    [Fact]public void Gm_switch_uses_real_inverse_semantics_and_keeps_other_config()
    {
        var file=Path.Combine(root,"ms.lua");File.WriteAllText(file,"-- bGmComandEnable = true,\nServerConfig.CC = { bGmComandEnable = false, GmRoleName = {szRoleName0=\"old\"}, Other=42 };\n");
        // Production writes one setting per line; ensure commented examples do not count.
        File.WriteAllText(file,"-- bGmComandEnable = false,\nServerConfig.CC = {\n bGmComandEnable = false,\n GmRoleName = {szRoleName0=\"old\"}, Other=42 };\n");
        Assert.True(CommandSettings.Read(file).AllowPlayers);CommandSettings.Save(file,false,new[]{"测试GM"});
        var value=CommandSettings.Read(file);Assert.False(value.AllowPlayers);Assert.Equal(new[]{"测试GM"},value.Gms);Assert.Contains("Other=42",File.ReadAllText(file));
    }
    [Fact]public void Gm_rejects_lua_injection_and_too_many_names()
    {
        var file=Path.Combine(root,"ms.lua");Assert.Throws<ArgumentException>(()=>CommandSettings.Save(file,true,new[]{"x\";bad"}));Assert.Throws<ArgumentException>(()=>CommandSettings.Save(file,true,Enumerable.Range(0,11).Select(i=>"GM"+i)));Assert.Throws<ArgumentException>(()=>CommandSettings.Save(file,false,Array.Empty<string>()));
    }
    [Fact]public void Hidden_mode_keeps_commerce_and_clears_foreground_overrides()
    {
        File.WriteAllText(Path.Combine(root,"launcher.json"),"{\"display_mode\":\"foreground\",\"commerce_enabled\":true,\"service_display_modes\":{\"gameserver\":\"foreground\"}}");
        HiddenLaunchPolicy.Apply(root);var obj=JsonNode.Parse(File.ReadAllText(Path.Combine(root,"launcher.json")))!;Assert.Equal("background",obj["display_mode"]!.GetValue<string>());Assert.True(obj["commerce_enabled"]!.GetValue<bool>());Assert.Equal("background",obj["service_display_modes"]!["gameserver"]!.GetValue<string>());
    }
    [Fact]public void New_zone_copy_does_not_copy_players_or_credentials()
    {
        var source=Path.Combine(root,"source");var dest=Path.Combine(root,"dest");Directory.CreateDirectory(Path.Combine(source,"data/mysql"));Directory.CreateDirectory(Path.Combine(source,"private"));Directory.CreateDirectory(Path.Combine(source,"bin/gameserver"));
        foreach(var name in new[]{"data/mysql/role.ibd","private/appsettings.json","credentials.json","mysql-admin.cnf","processes.json","database-imported.flag","my.ini","runtime-layout.json"})File.WriteAllText(Path.Combine(source,name),"old-player-or-secret");
        File.WriteAllText(Path.Combine(source,"bin/gameserver/gameserver64.exe"),"binary");NewZoneService.CopyRuntime(source,dest);Assert.Single(Directory.GetFiles(dest,"*",SearchOption.AllDirectories));Assert.True(File.Exists(Path.Combine(dest,"bin/gameserver/gameserver64.exe")));
    }
    [Fact]public void Single_spawn_edit_keeps_unknown_block_and_exact_coordinates()
    {
        var file=Path.Combine(root,"map.scn");var raw=new byte[12+24+4+148+7];void W(int at,int n)=>BitConverter.GetBytes(n).CopyTo(raw,at);
        W(4,12);W(8,2);W(12,1);W(16,152);W(20,36);W(24,99);W(28,7);W(32,188);W(36,1);W(40,42);W(44,2);W(56,1024);W(60,2048);W(64,3072);W(108,1000);W(112,2000);for(int i=188;i<195;i++)raw[i]=0x7b;File.WriteAllBytes(file,raw);
        var scene=new SceneSpawns(file);Assert.Equal(1,scene.Points[0].X);scene.Points[0].X=12.5;scene.Add(77,1,2,3);scene.Save();var after=new SceneSpawns(file);Assert.Equal(2,after.Points.Count);Assert.Equal(12.5,after.Points[0].X);Assert.Equal(42,after.Points[0].Template);Assert.Equal(Enumerable.Repeat((byte)0x7b,7),File.ReadAllBytes(file).TakeLast(7));
    }
    [Fact]public void Database_identifiers_cannot_inject_sql()
    {
        Assert.Equal("`cqyh_name`",MysqlMaintenance.Identifier("cqyh_name"));Assert.Throws<ArgumentException>(()=>MysqlMaintenance.Identifier("a`;DROP DATABASE b;"));
        Assert.Throws<ArgumentException>(()=>MysqlMaintenance.RequireGameDatabase("mysql"));Assert.Throws<ArgumentException>(()=>MysqlMaintenance.RequireGameDatabase("INFORMATION_SCHEMA"));MysqlMaintenance.RequireGameDatabase("cqyh_names");
    }
    [Fact]public void Group_spawn_edits_preserve_weights_timers_and_other_blocks()
    {
        var file=Path.Combine(root,"group.scn");var raw=new byte[36+260+5];void W(int at,int n)=>BitConverter.GetBytes(n).CopyTo(raw,at);
        W(4,12);W(8,2);W(12,2);W(16,260);W(20,36);W(24,77);W(28,5);W(32,296);
        int b=36;W(b,1);W(b+68,1);W(b+72+60,1);W(b+72+12,3000);W(b+72+16,5000);W(b+136+4,1);W(b+148,1024);W(b+152,2048);W(b+156,3072);W(b+228,42);W(b+232,100);for(int i=296;i<301;i++)raw[i]=0x3a;File.WriteAllBytes(file,raw);
        var scene=new SceneSpawns(file);Assert.Single(scene.Points);Assert.True(scene.Points[0].Group);Assert.Equal(3000,scene.Points[0].MinMs);scene.Points[0].Y=12;scene.Save();
        var after=new SceneSpawns(file);Assert.Equal(12,after.Points[0].Y);Assert.Equal(42,after.Points[0].Template);Assert.Equal(5000,after.Points[0].MaxMs);
        var bytes=File.ReadAllBytes(file);int groupOffset=BitConverter.ToInt32(bytes,20);Assert.Equal(100,BitConverter.ToInt32(bytes,groupOffset+232));int otherOffset=BitConverter.ToInt32(bytes,32);Assert.Equal(Enumerable.Repeat((byte)0x3a,5),bytes.Skip(otherOffset).Take(5));
    }
}
