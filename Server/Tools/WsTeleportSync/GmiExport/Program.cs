using UELib;
using System.Security.Cryptography;
if(args.Length!=2)throw new ArgumentException("GmiExport GlobalMapsInfos.upk decoder.bin");
var raw=File.ReadAllBytes(args[0]);var table=File.ReadAllBytes(args[1]);if(table.Length!=65536)throw new InvalidDataException("Invalid decoder dimensions");
Console.WriteLine("SOURCE_SHA256="+Convert.ToHexString(SHA256.HashData(raw)));
var plain=new byte[raw.Length];for(int i=0;i<raw.Length;i++)plain[i]=table[raw[i]*256+(i&255)];
var pkg=UnrealLoader.LoadPackage("GlobalMapsInfos",plain);pkg.InitializePackage(UnrealPackage.InitFlags.RegisterClasses|UnrealPackage.InitFlags.Construct);
var exports=pkg.Exports.Where(e=>e.ClassName.ToString()=="GlobalMapInfo").ToArray();if(exports.Length!=1)throw new InvalidDataException("Expected one actual GlobalMapInfo");
var obj=exports[0].Object;obj.BeginDeserializing();foreach(var prop in obj.Properties)if(prop.Name.ToString() is "ExportMaps" or "TeleportLinks")Console.WriteLine($"PROP {prop.Name} type={prop.TypeName} value={prop.GoodValue}");
