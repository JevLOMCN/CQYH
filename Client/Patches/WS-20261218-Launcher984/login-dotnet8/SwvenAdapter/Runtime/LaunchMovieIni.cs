using System.Text;
using System.Text.RegularExpressions;
namespace OwnedSwvenLogo;
// Pure byte transformation. Caller owns process-exit, selected user path, backup,
// compare-before-write and atomic replacement. This never edits PAK/default files.
public static class LaunchMovieIni {
 public sealed record Candidate(byte[] Bytes,bool Changed,string Format);
 public static Candidate Prepare(byte[] original,byte[] key){
  if(key.Length!=1536)throw new InvalidDataException("Expected swven six-table key");
  for(int k=0;k<6;k++)if(key.Skip(k*256).Take(256).Distinct().Count()!=256)throw new InvalidDataException("Not permutation key");
  // ASCII sum(lower basename MMOEngine.ini)%5 == 0, as actual Mir3DCrypto.
  const int bucket=0;var decode=key.Skip(bucket*256).Take(256).ToArray();var encode=new byte[256];for(int i=0;i<256;i++)encode[decode[i]]=(byte)i;
  bool wide=original.Length>=128&&original.Length%2==0&&Enumerable.Range(0,Math.Min(128,(original.Length-2)/2)).Count(i=>original[3+i*2]==5)>=120;
  byte[] plain=wide?Enumerable.Range(0,(original.Length-2)/2).Select(i=>decode[original[2+i*2]]).ToArray():original.Select(x=>decode[x]).ToArray();
  if(plain.Length<8||plain[0]!=(byte)'['||Array.IndexOf(plain,(byte)0)>=0)throw new InvalidDataException("Expected current ASCII/CP936 INI byte stream");
  // Latin1 is intentionally byte-preserving. We edit ASCII keys only; do not
  // decode/re-encode Chinese names using UTF8 or widen CP936 to UTF16.
  var text=Encoding.Latin1.GetString(plain);var head=Regex.Matches(text,@"(?im)^\[FullScreenMovie\][ \t]*\r?$");
  if(head.Count!=1)throw new InvalidDataException("Expected unique FullScreenMovie section");
  int start=head[0].Index+head[0].Length;var next=Regex.Match(text[start..],@"(?m)^\[");int end=next.Success?start+next.Index:text.Length;
  var section=text[start..end];var nl=text.Contains("\r\n")?"\r\n":"\n";
  var force=Regex.Matches(section,@"(?im)^[ \t]*bForceNoMovies[ \t]*=[^\r\n]*");
  if(force.Count>1)throw new InvalidDataException("Duplicate movie disable key");
  if(force.Count==1)section=Regex.Replace(section,@"(?im)^([ \t]*bForceNoMovies[ \t]*=)[^\r\n]*","${1}FALSE");
  else section+=nl+"bForceNoMovies=FALSE"+nl;
  bool logo=Regex.Matches(section,@"(?im)^[ \t]*[+]?StartupMovies[ \t]*=[ \t]*([^\r\n;]+)").Any(m=>m.Groups[1].Value.Trim().Equals("logo",StringComparison.OrdinalIgnoreCase));
  if(!logo)section+=nl+"StartupMovies=logo"+nl;
  var modified=text[..start]+section+text[end..];var bytes=Encoding.Latin1.GetBytes(modified);byte[] output;
  if(wide){output=new byte[2+bytes.Length*2];Array.Copy(original,output,2);for(int i=0;i<bytes.Length;i++){output[2+i*2]=encode[bytes[i]];output[3+i*2]=5;}}
  else output=bytes.Select(x=>encode[x]).ToArray();
  // Byte-exact round trip, plus all surrounding settings are kept verbatim.
  var round=wide?Enumerable.Range(0,(output.Length-2)/2).Select(i=>decode[output[2+i*2]]).ToArray():output.Select(x=>decode[x]).ToArray();
  if(!round.SequenceEqual(bytes)||modified[..start]!=text[..start]||!modified.EndsWith(text[end..],StringComparison.Ordinal))throw new InvalidDataException("Movie INI roundtrip failed");
  return new(output,!output.SequenceEqual(original),wide?"multi/wide-interleaved/header2":"multi/ordinary");
 }
}
