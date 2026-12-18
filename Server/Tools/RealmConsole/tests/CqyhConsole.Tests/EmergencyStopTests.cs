using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class EmergencyStopTests
{
    [Fact]public void Ownership_is_exact_and_never_includes_shared_cert_or_sibling_roots()
    {
        var root=Path.Combine(Path.GetTempPath(),"cqyh-force-owner");
        Assert.True(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root,"bin/gameserver/gameserver64.exe")));
        Assert.True(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root,"bin/_GUARD/guardserver64_d.exe")));
        Assert.True(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root,"account/WsAccountServer.exe")));
        Assert.False(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root+"-other","bin/gameserver/gameserver64.exe")));
        Assert.False(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root,"bin/certserver/certserver64_d.exe")));
        Assert.False(EmergencyZoneStop.IsServiceImage(root,Path.Combine(root,"bin/gameserver/unrelated.exe")));
    }
    [Fact]public void Mysql_requires_this_realms_ini_and_data_even_if_the_image_is_shared()
    {
        var root=Path.Combine(Path.GetTempPath(),"cqyh-force-mysql-"+Guid.NewGuid().ToString("N"));Directory.CreateDirectory(root);
        try{
            var vendor=Path.Combine(root,"vendor/mysql-26.10.0-winx64");var data=MysqlIniFix.ExpectedDatadir(root);var exe=Path.Combine(vendor,"bin/mysqld.exe");
            File.WriteAllText(Path.Combine(root,"my.ini"),"[mysqld]\nbasedir="+vendor.Replace('\\','/')+"\ndatadir="+data.Replace('\\','/')+"\n");
            var settings=new ConsoleSettings{RuntimeRoot=root};var own="\""+exe+"\" --defaults-file=\""+Path.Combine(root,"my.ini")+"\"";
            Assert.True(EmergencyZoneStop.IsMysql(settings,exe,own));
            Assert.False(EmergencyZoneStop.IsMysql(settings,exe,"\""+exe+"\" --defaults-file=\"C:/other/my.ini\""));
            Assert.False(EmergencyZoneStop.IsMysql(settings,exe,own+" --datadir=\"C:/other/data\""));
            Assert.False(EmergencyZoneStop.IsMysql(settings,exe,own+" --defaults-extra-file=\"C:/other/override.ini\""));
            Assert.False(EmergencyZoneStop.IsMysql(settings,exe,"\""+exe+"\""));
        }finally{Directory.Delete(root,true);}
    }
}
