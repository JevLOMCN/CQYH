using CqyhConsole.Core;
using Xunit;
public class WipeConnectionTests {
 [Theory]
 [InlineData(" ")]
 [InlineData("\r\n")]
 public void GameAndNameserverAreSeparated(string nl){
  var dir=Directory.CreateTempSubdirectory();
  try{
   var s=new ConsoleSettings{RuntimeRoot=dir.FullName,MysqlUser="root",MysqlPassword="stale"};
   Directory.CreateDirectory(s.GlobalConfig);
   File.WriteAllText(Path.Combine(s.GlobalConfig,"area_config.local.lua"),
    "-- DB={szDBAccount='comment'}\nAreaConfig={ DB={"+nl+"szDBAccount='unit_role',"+nl+"szDBPassword='test--pass,{}',"+nl+"dwDBPort=33362,szDBName='game'},NS={szDBAccount='unit_ns',szDBName='names'}}");
   File.WriteAllText(Path.Combine(s.GlobalConfig,"dbconfig.lua"),"szDBAccount='root'\nszDBPassword='wrong'\nszDBName='wrong'\nszLogDBName='logs'");
   var x=MysqlMaintenance.MaintenanceDb(s,0);
   Assert.Equal("unit_role",x.Account);Assert.Equal("test--pass,{}",x.Password);Assert.Equal(33362,x.Port);
   Assert.Equal("game",x.RoleDb);Assert.Equal("logs",x.LogDb);
   Assert.Equal("stale",MysqlMaintenance.MaintenanceDb(s,1).Password);
   Assert.Empty(MysqlMaintenance.MaintenanceDb(s,2).Password);
  }finally{dir.Delete(true);}
 }
}