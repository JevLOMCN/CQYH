using UELib;using UELib.Core;using System.Text.Json;
var root=@"D:/1.05/compat-audit-20261213/v69-privilege-ui";var dir=Path.Combine(root,"candidate");var old=File.ReadAllBytes(Path.Combine(dir,"UI_MonthlyCard.upk.stock"));var candidate=File.ReadAllBytes(Path.Combine(dir,"UI_MonthlyCard.upk"));
using var p=UnrealLoader.LoadPackage("UI_MonthlyCard",old);using var q=UnrealLoader.LoadPackage("UI_MonthlyCard_check",candidate);p.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);q.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
if(p.Exports.Count!=q.Exports.Count||p.Imports.Count!=q.Imports.Count||!p.Names.Select(x=>x.Name).SequenceEqual(q.Names.Select(x=>x.Name)))throw new Exception("Package tables changed");int props=0;
for(int i=0;i<p.Exports.Count;++i){var x=p.Exports[i];var y=q.Exports[i];if(x.SerialOffset!=y.SerialOffset||x.SerialSize!=y.SerialSize||x.ClassIndex!=y.ClassIndex||x.OuterIndex!=y.OuterIndex||x.ObjectName!=y.ObjectName)throw new Exception("Export metadata changed");x.Object.BeginDeserializing();y.Object.BeginDeserializing();if(x.Object.Properties.Count!=y.Object.Properties.Count)throw new Exception("Property count changed");
 for(int j=0;j<x.Object.Properties.Count;++j){props++;var a=x.Object.Properties[j];var b=y.Object.Properties[j];if(a.Name!=b.Name)throw new Exception("Property metadata changed");if(a.ValueData.SequenceEqual(b.ValueData))continue;
  if(i!=0||a.Name.ToString()!="RawData"||a.ValueData.Length!=b.ValueData.Length||a.ValueData.Zip(b.ValueData).Count(z=>z.First!=z.Second)!=4)throw new Exception("Unexpected property mutation");
  if(!a.ValueData[4..].SequenceEqual(File.ReadAllBytes(Path.Combine(dir,"MonthlyCard.gfx")))||!b.ValueData[4..].SequenceEqual(File.ReadAllBytes(Path.Combine(dir,"MonthlyCard.gfx.candidate"))))throw new Exception("RawData patch mismatch");
 }
 if(i!=0&&!old.AsSpan(x.SerialOffset,x.SerialSize).SequenceEqual(candidate.AsSpan(y.SerialOffset,y.SerialSize)))throw new Exception("Other texture/export changed");
}
if(old.Length!=candidate.Length||old.Zip(candidate).Count(z=>z.First!=z.Second)!=4)throw new Exception("Not exact four-byte mutation");
var report=new{exports=p.Exports.Count,properties=props,total_changed_bytes=4,table_offsets_and_sizes_identical=true,other_exports_exact=true,gui_verified=false};File.WriteAllText(Path.Combine(root,"GFX_SEMANTIC_READBACK.json"),JsonSerializer.Serialize(report,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine(JsonSerializer.Serialize(report));
