using System.Text;
using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class NpcVisibilityTests:IDisposable
{
    readonly string root=Path.Combine(Path.GetTempPath(),"npc-visibility-"+Guid.NewGuid().ToString("N"));
    public NpcVisibilityTests(){Directory.CreateDirectory(root);Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);}
    public void Dispose()=>Directory.Delete(root,true);
    [Fact]public void Hide_and_show_keep_record_and_respawn_policy_byte_exact()
    {
        var file=Path.Combine(root,"single.scn");var raw=new byte[36+152+7];
        void W(int at,int n)=>BitConverter.GetBytes(n).CopyTo(raw,at);
        W(4,12);W(8,2);W(12,1);W(16,152);W(20,36);W(24,99);W(28,7);W(32,188);
        W(36,1);W(40,7119);W(44,208);W(100,1);W(104,0);W(108,1000);W(112,2000);raw[187]=77;raw[194]=98;
        File.WriteAllBytes(file,raw);var model=new SceneSpawns(file);Assert.True(model.Points[0].Enabled);
        model.SetEnabled(model.Points[0],false);model.Save();var hidden=File.ReadAllBytes(file);
        var expected=raw.ToArray();expected[100]=0;Assert.Equal(expected,hidden);
        var again=new SceneSpawns(file);Assert.Single(again.Points);Assert.False(again.Points[0].Enabled);Assert.Equal(7119,again.Points[0].Template);
        again.SetEnabled(again.Points[0],true);again.Save();Assert.Equal(raw,File.ReadAllBytes(file));
    }
    [Fact]public void Weighted_group_visibility_is_shared_and_preserves_all_templates_weights()
    {
        var file=Path.Combine(root,"group.scn");var raw=new byte[24+372];
        void W(int at,int n)=>BitConverter.GetBytes(n).CopyTo(raw,at);
        W(4,12);W(8,1);W(12,2);W(16,372);W(20,24);int b=24;
        W(b,1);W(b+68,1);W(b+72+4,1);W(b+72+8,1);W(b+72+12,3000);W(b+72+16,5000);W(b+72+60,1);W(b+136+4,2);
        foreach(int p in new[]{148,260}){W(b+p+80,7119);W(b+p+84,20);W(b+p+88,6476);W(b+p+92,80);}
        File.WriteAllBytes(file,raw);var scene=new SceneSpawns(file);Assert.Equal(2,scene.Points.Count);Assert.Equal(new[]{7119,6476},scene.Points[0].Templates);
        scene.SetEnabled(scene.Points[1],false);Assert.All(scene.Points,p=>Assert.False(p.Enabled));scene.Save();
        var expected=raw.ToArray();expected[b+76]=0;Assert.Equal(expected,File.ReadAllBytes(file));
        var again=new SceneSpawns(file);again.SetEnabled(again.Points[0],true);again.Save();Assert.Equal(raw,File.ReadAllBytes(file));
    }
    [Fact]public void Catalog_resolves_real_name_and_model_columns()
    {
        var file=Path.Combine(root,"npc.txt");File.WriteAllText(file,"Index\tTemplateID\tNameID\tDisplayName\tAvatarTemplate\tPackageFolder\tClientTemplateID\nServer\tServer\tServer\tServer\tServer\tServer\tServer\nNt_Npc_Mir.Post\t7119\t内部名\t玛法通驿\tAvatarData NpcAD_Hum.Model\tNpc_Mir\t7119\nNt_Npc_Mir.Activity\t6476\t活动任务\t\t\tNpc_Mir\t6476\n",Encoding.Unicode);
        var result=NpcCatalog.Read(file);Assert.Equal("玛法通驿",result[7119].Name);Assert.Equal("AvatarData NpcAD_Hum.Model",result[7119].Model);Assert.Equal("活动任务",result[6476].Name);
    }
}
