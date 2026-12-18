#nullable disable
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace SpawnPositions
{
    public static class Tests
    {
        static readonly string LogPath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "self-test-result.txt");
        static void Write(string line)
        {
            Console.WriteLine(line);
            try { File.AppendAllText(LogPath, line + "\r\n", Files.Utf8); } catch { }
        }
        static void Check(bool ok, string message)
        {
            if (!ok) throw new Exception("自检失败：" + message);
            Write("  PASS  " + message);
        }

        const string LuaScript =
            "--自动生成的测试脚本\r\n" +
            "SPAWN_NPC = \r\n" +
            "{\r\n" +
            "\t--***************** 测试一\r\n" +
            "\t{ closed = false, npc = { 5287 }, count = 1, time = '0', pos = {\r\n" +
            "\t{ scene = 147, x = 39000, y = 55300, z = 5000, range = 0 },\r\n" +
            "\t}},\r\n" +
            "\t--***************** 测试二\r\n" +
            "\t{ closed = false, npc = { 6528, 6192 }, count = 2, time = '2020-05-18 20:15:00 86400 3650', pos = {\r\n" +
            "\t{ scene = 143, x = 62800, y = 48000, z = 5000, range = 0 },\r\n" +
            "\t}},\r\n" +
            "\r\n" +
            "--[[\r\n" +
            "\t--***************** 注释中的条目，不应被编辑\r\n" +
            "\t{ closed = false, npc = { 9999 }, count = 1, time = '0', pos = {\r\n" +
            "\t{ scene = 147, x = 1, y = 2, z = 3, range = 0 },\r\n" +
            "\t}},\r\n" +
            "]]--\r\n" +
            "\r\n" +
            "};\r\n";

        static byte[] MakeTable(string[] header, string[][] rows)
        {
            var sb = new StringBuilder();
            sb.Append(String.Join("\t", header)).Append("\r\n");
            sb.Append(String.Join("\t", header.Select((h, i) => i < 2 ? "Server" : "Both").ToArray())).Append("\r\n");
            foreach (var r in rows) sb.Append(String.Join("\t", r)).Append("\r\n");
            var bytes = new byte[2 + Encoding.Unicode.GetByteCount(sb.ToString())];
            bytes[0] = 255; bytes[1] = 254;
            Buffer.BlockCopy(Encoding.Unicode.GetBytes(sb.ToString()), 0, bytes, 2, bytes.Length - 2);
            return bytes;
        }

        public static int Run()
        {
            Write("刷新位置编辑器自检 v" + EditorVersion.Value);
            try
            {
                File.WriteAllText(LogPath, "", Files.Utf8);
                string root = Path.Combine(Path.GetTempPath(), "cqyh-spawn-selftest-" + Guid.NewGuid().ToString("N").Substring(0, 8));
                string setting = Path.Combine(root, "commonconfig", "setting");
                string activity = Path.Combine(root, "commonconfig", "script", "activity");
                Directory.CreateDirectory(setting); Directory.CreateDirectory(activity);
                File.WriteAllText(Path.Combine(activity, "spawn_npc.lua"), LuaScript, new UTF8Encoding(false));
                File.WriteAllBytes(Path.Combine(setting, "npc.txt"), MakeTable(new[] { "Index", "TemplateID", "DisplayName" }, new[]
                {
                    new[]{"N1","5287","触龙神"}, new[]{"N2","6528","传送员"}, new[]{"N3","6192","宝石雕色"}
                }));
                File.WriteAllBytes(Path.Combine(setting, "scene.txt"), MakeTable(new[] { "SceneID", "MapDisplayName", "ExportMapName" }, new[]
                {
                    new[]{"147","盟重省","MirPb01"}, new[]{"143","比奇省","Mir_Pb02"}
                }));

                var model = new Model();
                model.Load(root);
                Check(model.ActiveCount == 2, "解析到 2 个启用条目，块注释内条目被跳过");
                Check(model.ValidTemplates.Count == 3 && model.Scenes.Count == 2, "读取 NPC 模板与地图映射");
                Check(model.Plan().Count == 0, "未修改时保存计划为空（字节级往返一致）");
                Check(model.Trailing.Contains("]]--") && model.Trailing.Contains("9999"), "末尾块注释完整保留");

                var first = model.Segments[0].Entry;
                first.Positions[0].X = 40000;
                first.Closed = true;
                first.Edited = true;
                var plan = model.Plan();
                Check(plan.Count == 1, "修改后生成 1 个保存文件");
                string changed = Files.Decode(plan[0].Data);
                Check(changed.Contains("closed = true") && changed.Contains("x = 40000"), "修改写入正确");
                Check(changed.Contains("]]--") && changed.Contains("9999"), "块注释未被破坏");
                Check(Regex.Matches(changed, @"\{ closed =").Count == 3, "条目总数保持 3（2 启用 + 1 注释）");
                Check(changed.Contains("--***************** 测试二"), "未修改条目的注释保留");

                var added = model.AddEntry();
                added.NpcIds.Clear(); added.NpcIds.Add(6192);
                added.Positions[0].Scene = 143;
                Check(model.ActiveCount == 3, "新增条目后计数为 3");
                Check(model.Plan().Count == 1, "新增条目进入保存计划");

                added.Time = "abc";
                bool threw = false;
                try { model.Plan(); } catch (Exception) { threw = true; }
                Check(threw, "非法时间格式被拒绝");
                added.Time = "0";

                var second = model.Segments[1];
                second.Deleted = true;
                string afterDelete = Files.Decode(model.Plan()[0].Data);
                Check(!afterDelete.Contains("测试二") && afterDelete.Contains("测试一"), "删除条目生效且其他条目保留");
                Check(afterDelete.Contains("9999"), "删除条目未影响块注释");

                string backup = model.Save(false);
                Check(Directory.Exists(backup) && File.Exists(Path.Combine(backup, "spawn_npc.lua")), "备份目录与脚本备份已创建");
                var reloaded = new Model();
                reloaded.Load(root);
                Check(reloaded.ActiveCount == 2, "重新加载后启用条目为 2");
                Check(reloaded.Segments[0].Entry.Positions[0].X == 40000 && reloaded.Segments[0].Entry.Closed, "修改值持久化正确");
                Check(reloaded.Plan().Count == 0, "重新加载后无未保存变化");

                Write("RESULT: ALL PASS");
                return 0;
            }
            catch (Exception ex)
            {
                Write("RESULT: FAIL - " + ex.Message);
                Write(ex.StackTrace);
                return 1;
            }
        }
    }
}
