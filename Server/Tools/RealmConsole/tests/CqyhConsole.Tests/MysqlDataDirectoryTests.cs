using CqyhConsole.Core;
namespace CqyhConsole.Tests;
public sealed class MysqlDataDirectoryTests:IDisposable
{
    readonly string root=Path.Combine(Path.GetTempPath(),"cqyh-data-path-"+Guid.NewGuid().ToString("N"));
    public MysqlDataDirectoryTests(){Directory.CreateDirectory(Path.Combine(root,"runtime"));Directory.CreateDirectory(Path.Combine(root,"data/mysql"));}
    public void Dispose()=>Directory.Delete(root,true);
    [Fact]public void Reader_windows_paths_pass_the_shared_check_for_a_correct_forward_slash_ini()
    {
        var runtime=Path.Combine(root,"runtime");var expected=MysqlIniFix.ExpectedDatadir(runtime);
        File.WriteAllText(Path.Combine(runtime,"my.ini"),"[mysqld]\ndatadir="+MysqlIniFix.ToIni(expected)+"\n");
        var read=DbConfig.LoadMysqlIni(new ConsoleSettings{RuntimeRoot=runtime})!;
        Assert.Contains('\\',read.DataDir);
        Assert.False(MysqlIniFix.PathValuesMatch(read.DataDir,expected)); // writer check is intentionally strict
        Assert.True(MysqlIniFix.CheckDataDirectory(runtime).Ok);
        Assert.DoesNotContain(MysqlIniFix.DiagnosePaths(runtime),s=>s.Contains("datadir"));
    }
    [Fact]public void Different_realm_directory_still_fails_with_actionable_paths()
    {
        var runtime=Path.Combine(root,"runtime");var other=Path.Combine(root,"other/mysql");Directory.CreateDirectory(other);
        File.WriteAllText(Path.Combine(runtime,"my.ini"),"[mysqld]\ndatadir="+MysqlIniFix.ToIni(other)+"\n");
        var check=MysqlIniFix.CheckDataDirectory(runtime);Assert.False(check.Ok);Assert.Contains(check.Current,check.Message);Assert.Contains(check.Expected,check.Message);Assert.Contains("my.ini",check.Message);
    }
    [Fact]public void Missing_datadir_is_not_reported_as_passed_by_diagnosis()
    {
        var runtime=Path.Combine(root,"runtime");File.WriteAllText(Path.Combine(runtime,"my.ini"),"[mysqld]\nport=33360\n");
        Assert.False(MysqlIniFix.CheckDataDirectory(runtime).Ok);Assert.Contains(MysqlIniFix.DiagnosePaths(runtime),s=>s.Contains("缺少datadir"));
    }
    [Fact]public void Directory_identity_accepts_separator_case_and_trailing_slash_but_rejects_controls()
    {
        var data=Path.Combine(root,"data/mysql");Assert.True(MysqlIniFix.SameDirectory(data,MysqlIniFix.ToIni(data)+"/"));Assert.True(MysqlIniFix.SameDirectory(data,data.ToUpperInvariant()));Assert.False(MysqlIniFix.SameDirectory(data+"\r",data));Assert.False(MysqlIniFix.SameDirectory("",data));
    }
}
