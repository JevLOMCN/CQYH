using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class PrivilegeDurationTests
{
 [Theory][InlineData(1)][InlineData(7)][InlineData(365)]
 public void Price_and_duration_are_read_together(int days){
  var v=PrivilegePrice.ParseOptions($"supreme_yuanbao=188\nsupreme_days={days}\n");
  Assert.Equal(188,v.Price);Assert.Equal(days,v.Days);
 }
 [Fact]public void Legacy_price_file_defaults_to_one_week()=>Assert.Equal(7,PrivilegePrice.ParseOptions("supreme_yuanbao=500").Days);
 [Theory][InlineData("0")][InlineData("-1")][InlineData("366")][InlineData("1.5")][InlineData("7\nsupreme_days=14")]
 public void Invalid_duration_is_rejected(string value)=>Assert.Throws<InvalidDataException>(()=>PrivilegePrice.ParseOptions("supreme_yuanbao=188\nsupreme_days="+value));
 [Fact]public void Price_only_save_preserves_duration_and_bad_pair_never_writes(){
  var root=Path.Combine(Path.GetTempPath(),"privilege-duration-"+Guid.NewGuid().ToString("N"));
  var s=new ConsoleSettings{RuntimeRoot=root};Directory.CreateDirectory(s.SettingDir);
  try{
   PrivilegePrice.Save(s,"200",14);PrivilegePrice.Save(s,"300");
   var v=PrivilegePrice.ReadOptions(s);Assert.Equal(new PrivilegePrice.Options(300,14),v);
   var old=File.ReadAllBytes(PrivilegePrice.PathFor(s));
   Assert.Throws<InvalidDataException>(()=>PrivilegePrice.Save(s,"400",0));
   Assert.Equal(old,File.ReadAllBytes(PrivilegePrice.PathFor(s)));
  }finally{Directory.Delete(root,true);}
 }
}
