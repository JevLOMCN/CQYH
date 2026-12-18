using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class PrivilegePriceTests
{
 [Theory]
 [InlineData("supreme_yuanbao=188",188)]
 [InlineData("# comment\r\nsupreme_yuanbao = 0\r\n",0)]
 [InlineData("\uFEFFsupreme_yuanbao=2147483647\n",2147483647)]
 public void Valid_prices(string text,int expected)=>Assert.Equal(expected,PrivilegePrice.Parse(text));
 [Theory]
 [InlineData("")][InlineData("supreme_yuanbao=-1")][InlineData("supreme_yuanbao=1.5")]
 [InlineData("supreme_yuanbao=2147483648")][InlineData("supreme_yuanbao=188\nsupreme_yuanbao=0")]
 [InlineData("wrong=188")][InlineData("supreme_yuanbao=abc")]
 public void Invalid_prices_are_rejected(string text)=>Assert.Throws<InvalidDataException>(()=>PrivilegePrice.Parse(text));
 [Fact]public void Save_uses_selected_zone_keeps_backup_and_invalid_input_does_not_write(){
  var root=Path.Combine(Path.GetTempPath(),"price-"+Guid.NewGuid().ToString("N"));
  var settings=new ConsoleSettings{RuntimeRoot=Path.Combine(root,"one")};var other=new ConsoleSettings{RuntimeRoot=Path.Combine(root,"two")};
  Directory.CreateDirectory(settings.SettingDir);Directory.CreateDirectory(other.SettingDir);
  try{
   Assert.Equal(288,PrivilegePrice.Read(settings));PrivilegePrice.Save(settings,"500");Assert.Equal(500,PrivilegePrice.Read(settings));Assert.Equal(288,PrivilegePrice.Read(other));
   PrivilegePrice.Save(settings,"0");Assert.Equal(0,PrivilegePrice.Read(settings));Assert.Single(Directory.GetFiles(settings.SettingDir,"*.bak-console-*"));
   var before=File.ReadAllBytes(PrivilegePrice.PathFor(settings));Assert.Throws<InvalidDataException>(()=>PrivilegePrice.Save(settings,"-1"));Assert.Equal(before,File.ReadAllBytes(PrivilegePrice.PathFor(settings)));
  }finally{Directory.Delete(root,true);}
 }
}
