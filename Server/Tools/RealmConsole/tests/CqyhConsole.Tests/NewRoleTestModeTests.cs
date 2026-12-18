using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class NewRoleTestModeTests
{
    [Fact]public void Toggle_defaults_off_and_new_zones_do_not_inherit_test_mode()
    {
        var root=Path.Combine(Path.GetTempPath(),"new-role-mode-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(root);
        try{
            var settings=new ConsoleSettings{RuntimeRoot=Path.Combine(root,"source")};Directory.CreateDirectory(settings.RuntimeRoot);
            Assert.False(NewRoleTestMode.Read(settings));NewRoleTestMode.Save(settings,true);Assert.True(NewRoleTestMode.Read(settings));
            NewRoleTestMode.Save(settings,false);Assert.False(NewRoleTestMode.Read(settings));Assert.Single(Directory.GetFiles(settings.Bin,"*.bak-console-*"));
            NewRoleTestMode.Save(settings,true);File.WriteAllText(Path.Combine(settings.Bin,"game.exe"),"placeholder");
            var dest=Path.Combine(root,"new-zone");NewZoneService.CopyRuntime(settings.RuntimeRoot,dest);
            Assert.False(File.Exists(Path.Combine(dest,"bin/new-role-test-mode.flag")));
        }finally{Directory.Delete(root,true);}
    }
}
