namespace CqyhConsole.Core;
public sealed record NpcInfo(int Id,string Name,string Model,string Package,string ClientId);
public static class NpcCatalog
{
    public static Dictionary<int,NpcInfo> Read(string path)
    {
        var t=new EditableTable(path,"TemplateID");var result=new Dictionary<int,NpcInfo>();
        foreach(var row in t.Rows){
            if(!int.TryParse(t.Value(row,"TemplateID"),out int id)||id<=0)continue;
            string First(params string[] fields)=>fields.Select(f=>t.Value(row,f)).FirstOrDefault(v=>!string.IsNullOrWhiteSpace(v)&&v!="0")??"";
            result[id]=new(id,First("DisplayName","NameID","Name"),First("AvatarTemplate","ActorName"),First("PackageFolder"),First("ClientTemplateID"));
        }
        return result;
    }
}
