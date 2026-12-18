using Wushuang.Launcher.Core;
using System.Security.Cryptography;
using var http=new HttpClient();var text=await http.GetStringAsync("http://127.0.0.1:8080/http/list.txt");
var list=ServerListService.Parse(text);if(list.Updates.Count!=0||list.Servers.Count!=1)throw new Exception("Comment changed active updates/realms");
var example=text.Split('\n').Single(l=>l.TrimStart().StartsWith("; http://127.0.0.1:8080/http/patch-examples"));var entry=ClientUpdateFile.Parse(example.Trim()[1..].Trim());
var payload=await http.GetByteArrayAsync(entry.Url);if(Convert.ToHexString(MD5.HashData(payload))!=entry.Md5)throw new Exception("HTTP example MD5 mismatch");
var installed=@"C:\CQYH\swvenClassis\JinlinLauncher.exe";using var file=File.OpenRead(installed);if(Convert.ToHexString(SHA256.HashData(file))!="5C5C7A6331B578F3C9CEBEAF2089D49FA718A0E2D17D2B03065810B8A9818110")throw new Exception("Installed launcher mismatch");
Console.WriteLine("PASS actual HTTP list: one realm, zero active updates, commented PAK example parses, real sample URL/MD5 valid, local installed EXE matches v9");
