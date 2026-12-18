using System.Text;
using System.Security.Cryptography;

namespace CqyhConsole.Core;

/// <summary>Keep original encoding, metadata, unknown columns and untouched lines.</summary>
public sealed class EditableTable
{
    public string Path { get; }
    public string[] Header { get; }
    public List<string[]> Rows { get; }
    readonly Encoding encoding;
    readonly byte[] preamble, original;
    readonly string newline;
    readonly List<string> metadata = new();
    readonly bool finalNewline;
    public EditableTable(string path,string? numericKeyColumn=null)
    {
        Path=path; original=File.ReadAllBytes(path);
        var offset=0;
        if(original.AsSpan().StartsWith(new byte[]{255,254})){encoding=Encoding.Unicode;offset=2;}
        else if(original.AsSpan().StartsWith(new byte[]{254,255})){encoding=Encoding.BigEndianUnicode;offset=2;}
        else {encoding=new UTF8Encoding(false,true);if(original.AsSpan().StartsWith(new byte[]{239,187,191}))offset=3;}
        preamble=original[..offset]; string text;
        try{text=encoding.GetString(original,offset,original.Length-offset);}
        catch(DecoderFallbackException){encoding=Encoding.GetEncoding(936);text=encoding.GetString(original);}
        newline=text.Contains("\r\n")?"\r\n":"\n";finalNewline=text.EndsWith('\n');
        var lines=text.Replace("\r\n","\n").Split('\n').ToList();
        if(finalNewline)lines.RemoveAt(lines.Count-1);
        Header=lines[0].Split('\t');Rows=new();
        int key=numericKeyColumn==null?0:Array.IndexOf(Header,numericKeyColumn);
        if(key<0)throw new InvalidDataException("配置表缺少索引列："+numericKeyColumn);
        foreach(var line in lines.Skip(1))
        {
            var values=line.Split('\t');
            if(key>=values.Length||!int.TryParse(values[key],out _))metadata.Add(line);
            else Rows.Add(values);
        }
    }
    public int Column(string name)=>Array.IndexOf(Header,name);
    public string Value(string[] row,string name)=>Column(name) is var c && c>=0 && c<row.Length?row[c]:"";
    public void Save()
    {
        var text=string.Join(newline,new[]{string.Join('\t',Header)}.Concat(metadata).Concat(Rows.Select(r=>string.Join('\t',r))))+(finalNewline?newline:"");
        SaveBytes(Path,preamble.Concat(encoding.GetBytes(text)).ToArray(),original);
    }
    public static void SaveBytes(string path,byte[] bytes,byte[]? expected=null)
    {
        if(expected!=null&&!File.ReadAllBytes(path).AsSpan().SequenceEqual(expected))throw new IOException("文件已被其他工具修改，请重新读取后再保存："+path);
        var backup=path+".bak-console-"+DateTime.Now.ToString("yyyyMMdd-HHmmss-fff")+"-"+Guid.NewGuid().ToString("N")[..6];
        File.Copy(path,backup,false);
        var temp=path+".console-"+Guid.NewGuid().ToString("N");
        try {File.WriteAllBytes(temp,bytes);File.Replace(temp,path,null);}
        finally {if(File.Exists(temp))File.Delete(temp);}
    }
}
