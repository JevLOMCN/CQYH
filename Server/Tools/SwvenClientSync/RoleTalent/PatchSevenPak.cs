using Mir3DCrypto;using StormLibSharp;using System.Text;using System.Security.Cryptography;using System.Text.Json;
var root=@"D:\1.05\compat-audit-20261211\role-lifecycle-talent";
var source=@"C:\CQYH\swvenClassis\MMOGame\Config\00000.pak";
string Hash(byte[] b)=>Convert.ToHexString(SHA256.HashData(b));
var before=File.ReadAllBytes(source);if(Hash(before)!="ED626B5411FBDCFB53F4E24DB4D378536590D514B5AB8429D549AA521C7ED215")throw new Exception("Unexpected source PAK");
if(!Constants.TryLoadSwvenMultiTablesBytes(File.ReadAllBytes(@"D:\login-dotnet8\SwvenAdapter\payload\keys\swven_multi_tables.bin"),"owned-talent-entry"))throw new Exception("Key rejected");
byte[] Read(MpqArchive a,string n){using var f=a.OpenFile(n);var b=new byte[f.Length];f.ReadExactly(b);return b;}
string[] Names(MpqArchive a)=>Encoding.UTF8.GetString(Read(a,"(listfile)")).Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries).Distinct(StringComparer.OrdinalIgnoreCase).Order(StringComparer.OrdinalIgnoreCase).ToArray();
// Preserve every raw cell and quoted embedded newline/tab; do not reserialize TSV.
List<List<(int Start,int End,string Value)>> Parse(string s){var rows=new List<List<(int,int,string)>>();var row=new List<(int,int,string)>();int start=0;bool quoted=false;for(int i=0;i<=s.Length;i++){
 if(i<s.Length&&s[i]=='"'){if(quoted&&i+1<s.Length&&s[i+1]=='"'){i++;continue;}quoted=!quoted;continue;}
 if(i==s.Length||!quoted&&(s[i]=='\t'||s[i]=='\r'||s[i]=='\n')){var raw=s[start..i];var value=raw.StartsWith('"')&&raw.EndsWith('"')?raw[1..^1].Replace("\"\"","\""):raw;row.Add((start,i,value));if(i==s.Length||s[i]!='\t'){rows.Add(row);row=new();if(i+1<s.Length&&s[i]=='\r'&&s[i+1]=='\n')i++;}start=i+1;}
 }if(quoted)throw new Exception("Unclosed quoted cell");return rows;}
string[] names;Dictionary<string,string> hashes;byte[] replacement;int changedOffset;
using(var a=new MpqArchive(source,FileAccess.Read)){
 names=Names(a);hashes=names.ToDictionary(n=>n,n=>Hash(Read(a,n)),StringComparer.OrdinalIgnoreCase);
 var cipher=Read(a,"quest.txt");var plain=Crypto.Decrypt(cipher,"quest.txt");if(plain[0]!=255||plain[1]!=254)throw new Exception("Expected UTF16LE BOM");var text=Encoding.Unicode.GetString(plain,2,plain.Length-2);var rows=Parse(text);var header=rows[0];int id=header.FindIndex(c=>c.Value=="QuestTempID"),npc=header.FindIndex(c=>c.Value=="MinLevelLimit");if(id<0||npc<0)throw new Exception("Required columns missing");var targets=rows.Where(r=>r.Count>Math.Max(id,npc)&&r[id].Value=="2047").ToArray();if(targets.Length!=1||targets[0][npc].Value!="30")throw new Exception("Exact target row mismatch");var cell=targets[0][npc];if(text[cell.Start..cell.End]!="30")throw new Exception("Unexpected raw cell");var modified=text[..cell.Start]+"46"+text[cell.End..];var output=new byte[plain.Length];plain.CopyTo(output,0);Encoding.Unicode.GetBytes(modified).CopyTo(output,2);changedOffset=2+cell.Start*2;
 for(int i=0;i<plain.Length;i++)if(plain[i]!=output[i]&&(i<changedOffset||i>=changedOffset+4))throw new Exception("Unrelated plaintext change");
 if(Parse(modified).Single(r=>r.Count>id&&r[id].Value=="2047")[npc].Value!="46")throw new Exception("Postparse mismatch");replacement=Crypto.Encrypt(output,"quest.txt",cipher);if(!Crypto.Decrypt(replacement,"quest.txt").SequenceEqual(output))throw new Exception("Roundtrip failed");
}
var candidate=Path.Combine(root,"00000.talent-seven.pak");File.WriteAllBytes(candidate,before);using(var a=new MpqArchive(candidate,FileAccess.ReadWrite))a.FileCreateFile("quest.txt",0x200,replacement);
var changed=new List<string>();using(var a=new MpqArchive(candidate,FileAccess.Read)){if(!names.SequenceEqual(Names(a),StringComparer.OrdinalIgnoreCase))throw new Exception("Entry inventory drift");foreach(var n in names)if(hashes[n]!=Hash(Read(a,n)))changed.Add(n);}
if(changed.Count!=1||changed[0]!="quest.txt")throw new Exception("Unexpected members modified");
var report=new{sourceSha=Hash(before),candidateSha=Hash(File.ReadAllBytes(candidate)),members=names.Length,changedEntries=changed,quest=2047,field="MinLevelLimit",oldLevel=30,newLevel=46,changedOffset,liveFilesModified=false};File.WriteAllText(Path.Combine(root,"pak-seven-candidate.json"),JsonSerializer.Serialize(report,new JsonSerializerOptions{WriteIndented=true}));Console.WriteLine(JsonSerializer.Serialize(report));
