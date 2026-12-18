using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class WorldRatesTests
{
    [Fact]public void Rates_are_explicit_scaled_and_preserve_other_settings(){
        var root=Path.Combine(Path.GetTempPath(),"world-rates-"+Guid.NewGuid().ToString("N"));var s=new ConsoleSettings{RuntimeRoot=root};Directory.CreateDirectory(s.GlobalConfig);
        try{
            var path=WorldRates.PathFor(s);File.WriteAllText(path,"-- nGlobalExpRate = 99,\r\n nGlobalExpRate = 10000, -- keep\r\n nGlobalDropRate = 10000,\r\n Other = 7,\r\n");
            foreach(var exp in WorldRates.Experience)foreach(var drop in WorldRates.Drops){WorldRates.Save(s,exp,drop);Assert.Equal((exp,drop),WorldRates.Read(s));}
            var text=File.ReadAllText(path);Assert.Contains("Other = 7",text);Assert.Contains("-- nGlobalExpRate = 99",text);Assert.Contains("-- keep",text);
            Assert.Throws<ArgumentException>(()=>WorldRates.Save(s,100,1));Assert.Throws<ArgumentException>(()=>WorldRates.Save(s,1,0));
        }finally{Directory.Delete(root,true);}
    }
}
