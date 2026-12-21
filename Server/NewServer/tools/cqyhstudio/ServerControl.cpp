#include "ServerControl.h"
#include <msclr/lock.h>

namespace CQYHStudio {

    using namespace System::IO;
    using namespace System::Diagnostics;
    using namespace System::Management;
    using namespace System::Threading;

    void ServerControl::EnsureDefs()
    {
        msclr::lock guard(ServerControl::typeid);   // the type object is a safe process-wide lock
        if (s_defs != nullptr)
        {
            return;
        }
        List<ServerDef^>^ defs = gcnew List<ServerDef^>();
        // Same start order as start_servers_d.bat / start_servers_wt.ps1 (each server waits for the ones before it).
        defs->Add(gcnew ServerDef("guardserver",   "_GUARD",        "guardserver64",   "guard_server",    2));
        defs->Add(gcnew ServerDef("nameserver",    "nameserver",    "nameserver64",    "name_server",     0));
        defs->Add(gcnew ServerDef("dbserver",      "dbserver",      "dbserver64",      "db_server",       0));
        defs->Add(gcnew ServerDef("manageserver",  "manageserver",  "manageserver64",  "manager_server",  0));
        defs->Add(gcnew ServerDef("datalogserver", "datalogserver", "datalogserver64", "datalog_server",  0));
        defs->Add(gcnew ServerDef("gameserver",    "gameserver",    "gameserver64",    "game_server",     0));
        defs->Add(gcnew ServerDef("loginserver",   "loginserver",   "loginserver64",   "login_server",    0));
        defs->Add(gcnew ServerDef("balanceserver", "balanceserver", "balanceserver64", "balance_server",  0));
        defs->Add(gcnew ServerDef("gateserver",    "gateserver",    "gateserver64",    "gate_server",     0));
        defs->Add(gcnew ServerDef("gmserver",      "gmserver",      "gmserver64",      "gm_server",       1));
        defs->Add(gcnew ServerDef("mgateserver",   "mgateserver",   "mgateserver64",   "mgate_server",    1));
        defs->Add(gcnew ServerDef("mobileserver",  "mobileserver",  "mobileserver64",  "mobile_server",   1));
        // Appended last so every existing index stays valid; StartOrder() runs it just before the manageserver
        // (the manageserver blocks at start-up until the cert server answers on 127.0.0.1:8111).
        defs->Add(gcnew ServerDef("certserver",    "certserver",    "certserver64",    "cert_server",     3));
        s_defs = defs;
    }

    ServerControl::ServerControl()
    {
        ServersPath = String::Empty;
        OptionalEnabled = false;
        EnsureDefs();
    }

    bool ServerControl::IsOptional(int index)
    {
        EnsureDefs();
        return index >= 0 && index < s_defs->Count && s_defs[index]->Kind == 1;
    }

    int ServerControl::Count() { EnsureDefs(); return s_defs->Count; }

    String^ ServerControl::NameOf(int index)
    {
        EnsureDefs();
        return (index >= 0 && index < s_defs->Count) ? s_defs[index]->Name : String::Empty;
    }

    array<int>^ ServerControl::StartOrder()
    {
        EnsureDefs();
        // 0..2 (guard, name, db), then the cert server (last def), then the rest in list order.
        int cert = s_defs->Count - 1;
        array<int>^ order = gcnew array<int>(s_defs->Count);
        int n = 0;
        for (int i = 0; i < cert; ++i)
        {
            if (i == 3) order[n++] = cert;
            order[n++] = i;
        }
        if (cert < 3) order[n++] = cert;
        return order;
    }

    array<int>^ ServerControl::StopOrder()
    {
        EnsureDefs();
        array<int>^ start = StartOrder();
        array<int>^ order = gcnew array<int>(start->Length);
        for (int i = 0; i < order->Length; ++i) order[i] = start[start->Length - 1 - i];
        return order;
    }

    bool ServerControl::UnderServersPath(String^ exePath)
    {
        if (String::IsNullOrWhiteSpace(ServersPath) || String::IsNullOrEmpty(exePath))
        {
            return true;   // nothing to compare against
        }
        return exePath->StartsWith(ServersPath->TrimEnd(L'\\', L'/'), StringComparison::OrdinalIgnoreCase);
    }

    // The portable Windows Terminal shipped at Server\terminal-*\wt.exe (two levels above NewServer\bin), else wt.exe on PATH.
    String^ ServerControl::FindTerminal()
    {
        try
        {
            if (!String::IsNullOrWhiteSpace(ServersPath))
            {
                String^ server = Path::GetFullPath(Path::Combine(ServersPath, "..\\.."));
                if (Directory::Exists(server))
                {
                    for each (String^ dir in Directory::GetDirectories(server, "terminal-*"))
                    {
                        String^ wt = Path::Combine(dir, "wt.exe");
                        if (File::Exists(wt)) return wt;
                    }
                }
            }
            String^ pathVar = Environment::GetEnvironmentVariable("PATH");
            if (pathVar != nullptr)
            {
                for each (String^ dir in pathVar->Split(L';'))
                {
                    try
                    {
                        String^ wt = Path::Combine(dir->Trim(), "wt.exe");
                        if (dir->Trim()->Length > 0 && File::Exists(wt)) return wt;
                    }
                    catch (Exception^) {}
                }
            }
        }
        catch (Exception^) {}
        return nullptr;
    }

    // <ExeBase>_d.exe (Configuration "Debug", the default) or <ExeBase>.exe ("Release") of that server;
    // nullptr when that build does not exist.
    String^ ServerControl::ExePath(ServerDef^ def)
    {
        if (String::IsNullOrWhiteSpace(ServersPath)) return nullptr;
        String^ dir = Path::Combine(ServersPath, def->Folder);
        bool release = String::Equals(Configuration, "Release", StringComparison::OrdinalIgnoreCase);
        String^ file = Path::Combine(dir, def->ExeBase + (release ? ".exe" : "_d.exe"));
        return File::Exists(file) ? file : nullptr;
    }

    // def index -> pids of running matching processes (and start times by pid).
    Dictionary<int, List<int>^>^ ServerControl::Find(Dictionary<int, DateTime>^ started)
    {
        Dictionary<int, List<int>^>^ result = gcnew Dictionary<int, List<int>^>();

        String^ whereText = String::Empty;
        for each (ServerDef^ d in s_defs)
        {
            whereText = whereText + (whereText->Length > 0 ? gcnew String(" OR ") : String::Empty)
                + "Name='" + d->ExeBase + ".exe' OR Name='" + d->ExeBase + "_d.exe'";
        }

        ManagementObjectSearcher^ searcher = gcnew ManagementObjectSearcher(
            "SELECT ProcessId, Name, ExecutablePath, CreationDate FROM Win32_Process WHERE " + whereText);
        try
        {
            for each (ManagementObject^ mo in searcher->Get())
            {
                String^ name = dynamic_cast<String^>(mo["Name"]);
                String^ path = dynamic_cast<String^>(mo["ExecutablePath"]);
                if (name == nullptr || !UnderServersPath(path)) continue;

                int pid = Convert::ToInt32(mo["ProcessId"]);
                for (int i = 0; i < s_defs->Count; ++i)
                {
                    ServerDef^ d = s_defs[i];
                    if (!String::Equals(name, d->ExeBase + ".exe", StringComparison::OrdinalIgnoreCase) &&
                        !String::Equals(name, d->ExeBase + "_d.exe", StringComparison::OrdinalIgnoreCase)) continue;

                    List<int>^ pids;
                    if (!result->TryGetValue(i, pids))
                    {
                        pids = gcnew List<int>();
                        result->Add(i, pids);
                    }
                    pids->Add(pid);

                    String^ created = dynamic_cast<String^>(mo["CreationDate"]);
                    if (started != nullptr && created != nullptr)
                    {
                        try { started[pid] = ManagementDateTimeConverter::ToDateTime(created); } catch (Exception^) {}
                    }
                    break;
                }
            }
        }
        finally
        {
            delete searcher;
        }
        return result;
    }

    List<ServerRow^>^ ServerControl::Snapshot()
    {
        Dictionary<int, DateTime>^ started = gcnew Dictionary<int, DateTime>();
        Dictionary<int, List<int>^>^ found = nullptr;
        String^ wmiError = nullptr;
        try { found = Find(started); }
        catch (Exception^ ex) { wmiError = ex->Message; found = gcnew Dictionary<int, List<int>^>(); }

        List<ServerRow^>^ rows = gcnew List<ServerRow^>();
        for (int i = 0; i < s_defs->Count; ++i)
        {
            ServerDef^ d = s_defs[i];
            ServerRow^ row = gcnew ServerRow();
            row->Index = i;
            row->Name = d->Name;
            row->Pid = String::Empty;
            row->Uptime = String::Empty;
            row->Memory = String::Empty;
            String^ exe = ExePath(d);
            row->ProcessName = (exe != nullptr) ? Path::GetFileName(exe) : (d->ExeBase + ".exe");

            List<int>^ pids;
            if (wmiError != nullptr) { row->Status = "Unknown"; }
            else if (found->TryGetValue(i, pids) && pids->Count > 0)
            {
                row->Status = "Running";
                String^ pidText = String::Empty;
                DateTime oldest = DateTime::MaxValue;
                long long bytes = 0;
                for each (int pid in pids)
                {
                    pidText = pidText + (pidText->Length > 0 ? gcnew String(", ") : String::Empty) + pid.ToString();
                    DateTime t;
                    if (started->TryGetValue(pid, t) && t < oldest) oldest = t;
                    try { Process^ p = Process::GetProcessById(pid); bytes += p->WorkingSet64; } catch (Exception^) {}
                }
                row->Pid = pidText;
                if (oldest != DateTime::MaxValue)
                {
                    TimeSpan up = DateTime::Now - oldest;
                    row->Uptime = (up.TotalDays >= 1.0)
                        ? String::Format("{0}d {1:00}:{2:00}:{3:00}", (int)up.TotalDays, up.Hours, up.Minutes, up.Seconds)
                        : String::Format("{0:00}:{1:00}:{2:00}", up.Hours, up.Minutes, up.Seconds);
                }
                if (bytes > 0) row->Memory = String::Format("{0:N0} MB", bytes / (1024 * 1024));
            }
            else { row->Status = (exe == nullptr && !String::IsNullOrWhiteSpace(ServersPath)) ? "Not built" : "Stopped"; }
            rows->Add(row);
        }
        if (wmiError == nullptr) PublishLauncherStatus(rows);
        return rows;
    }

    // Keeps the launcher's server list honest: the single "Legend" entry connects to 127.0.0.1:8701 (balanceserver),
    // so it is online only when the login chain is running and that port accepts a connection.
    void ServerControl::PublishLauncherStatus(List<ServerRow^>^ rows)
    {
        try
        {
            String^ client = LauncherClientPath;
            if (String::IsNullOrWhiteSpace(client)) return;
            String^ file = Path::Combine(client, "LauncherSkin3.0\\js\\cache\\8857\\server.json");
            if (!File::Exists(file)) return;

            bool dbUp = false, gameUp = false, loginUp = false;
            for each (ServerRow^ r in rows)
            {
                bool up = String::Equals(r->Status, "Running");
                if (String::Equals(r->Name, "dbserver")) dbUp = up;
                else if (String::Equals(r->Name, "gameserver")) gameUp = up;
                else if (String::Equals(r->Name, "loginserver")) loginUp = up;
            }
            bool online = dbUp && gameUp && loginUp;
            if (online)
            {
                System::Net::Sockets::TcpClient^ tcp = gcnew System::Net::Sockets::TcpClient();
                try
                {
                    IAsyncResult^ ar = tcp->BeginConnect("127.0.0.1", 8701, nullptr, nullptr);
                    online = ar->AsyncWaitHandle->WaitOne(500) && tcp->Connected;
                }
                catch (Exception^) { online = false; }
                finally { tcp->Close(); }
            }

            String^ text = File::ReadAllText(file, System::Text::Encoding::UTF8);
            String^ replacement = online ? "\"status\":\"Online\",\"statusCode\":5" : "\"status\":\"Maintenance\",\"statusCode\":4";
            String^ updated = System::Text::RegularExpressions::Regex::Replace(text, "\"status\":\"[^\"]*\",\"statusCode\":\\d+", replacement);
            if (!String::Equals(updated, text))
            {
                String^ tmp = file + ".tmp";
                File::WriteAllText(tmp, updated, gcnew System::Text::UTF8Encoding(false));
                File::Delete(file);
                File::Move(tmp, file);
            }
        }
        catch (Exception^) {}
    }

    // The globalconfig\*.lua file that holds that server's own settings (global_config.lua includes all of them).
    String^ ServerControl::ConfigPath(int index)
    {
        EnsureDefs();
        if (index < 0 || index >= s_defs->Count || String::IsNullOrWhiteSpace(ServersPath))
        {
            return nullptr;
        }
        array<String^>^ rel = gcnew array<String^> {
            "global_config.lua",            // guardserver: no file of its own
            "globalconfig\\nsconfig.lua",   // nameserver
            "globalconfig\\dbconfig.lua",   // dbserver
            "globalconfig\\msconfig.lua",   // manageserver
            "globalconfig\\dlconfig.lua",   // datalogserver
            "globalconfig\\gsconfig.lua",   // gameserver
            "globalconfig\\lsconfig.lua",   // loginserver
            "globalconfig\\bsconfig.lua",   // balanceserver
            "globalconfig\\gtconfig.lua",   // gateserver
            "globalconfig\\gmconfig.lua",   // gmserver
            "globalconfig\\mgconfig.lua",   // mgateserver
            "globalconfig\\mmconfig.lua" }; // mobileserver
        if (index >= rel->Length)
        {
            return nullptr;
        }
        String^ path = Path::Combine(ServersPath, rel[index]);
        return File::Exists(path) ? path : nullptr;
    }

    int ServerControl::OnlineCount(String^ dbserverPid)
    {
        try
        {
            String^ folder = LogFolder(0);
            int pid = 0;
            if (folder == nullptr || !Directory::Exists(folder) || !Int32::TryParse(dbserverPid, pid)) return -1;

            array<String^>^ days = Directory::GetDirectories(folder);
            Array::Sort(days, StringComparer::OrdinalIgnoreCase);
            Array::Reverse(days);
            for each (String^ day in days)
            {
                array<String^>^ files = Directory::GetFiles(day, "db_server_" + pid.ToString() + "_*.log");
                if (files->Length == 0) continue;

                FileStream^ stream = gcnew FileStream(files[0], FileMode::Open, FileAccess::Read, FileShare::ReadWrite | FileShare::Delete);
                try
                {
                    long long keep = Math::Min(stream->Length, 262144LL);   // the last 256 KB is plenty
                    stream->Seek(-keep, SeekOrigin::End);
                    array<unsigned char>^ bytes = gcnew array<unsigned char>((int)keep);
                    int got = stream->Read(bytes, 0, bytes->Length);
                    String^ text = System::Text::Encoding::GetEncoding(28591)->GetString(bytes, 0, got);   // Latin-1: the lines are ASCII
                    System::Text::RegularExpressions::MatchCollection^ all =
                        System::Text::RegularExpressions::Regex::Matches(text, "(?:login|logout), total (\\d+)");
                    if (all->Count == 0) return 0;
                    return Int32::Parse(all[all->Count - 1]->Groups[1]->Value);
                }
                finally
                {
                    stream->Close();
                }
            }
            return 0;
        }
        catch (Exception^)
        {
            return -1;
        }
    }

    String^ ServerControl::LogFolder(int /*index*/)
    {
        if (String::IsNullOrWhiteSpace(ServersPath))
        {
            return nullptr;
        }
        return Path::Combine(ServersPath, "log");
    }

    String^ ServerControl::LatestLog(int index, String^ pid)
    {
        try
        {
            EnsureDefs();
            String^ folder = LogFolder(index);
            int pidValue = 0;
            if (folder != nullptr && Directory::Exists(folder) && index >= 0 && index < s_defs->Count &&
                !String::IsNullOrEmpty(pid) && Int32::TryParse(pid->Split(L',')[0]->Trim(), pidValue))
            {
                array<String^>^ days = Directory::GetDirectories(folder);
                Array::Sort(days, StringComparer::OrdinalIgnoreCase);
                Array::Reverse(days);
                for each (String^ day in days)
                {
                    array<String^>^ files = Directory::GetFiles(day, s_defs[index]->LogPrefix + "_" + pidValue.ToString() + "_*.log");
                    if (files->Length > 0) return files[0];
                }
            }
        }
        catch (Exception^) {}
        return LatestLog(index);
    }

    String^ ServerControl::LatestLog(int index)
    {
        try
        {
            EnsureDefs();
            String^ folder = LogFolder(index);
            if (folder == nullptr || !Directory::Exists(folder) || index < 0 || index >= s_defs->Count)
            {
                return nullptr;
            }
            String^ prefix = s_defs[index]->LogPrefix;
            // Date folders are named yyyy_MM_dd, so a descending name sort is newest first.
            array<String^>^ days = Directory::GetDirectories(folder);
            Array::Sort(days, StringComparer::OrdinalIgnoreCase);
            Array::Reverse(days);
            for each (String^ day in days)
            {
                FileInfo^ newestAny = nullptr;
                FileInfo^ newestFull = nullptr;
                for each (FileInfo^ f in (gcnew DirectoryInfo(day))->GetFiles(prefix + "_*.log"))
                {
                    if (newestAny == nullptr || f->LastWriteTimeUtc > newestAny->LastWriteTimeUtc) newestAny = f;
                    if (f->Length > 0 && (newestFull == nullptr || f->LastWriteTimeUtc > newestFull->LastWriteTimeUtc)) newestFull = f;
                }
                FileInfo^ pick = (newestFull != nullptr) ? newestFull : newestAny;
                if (pick != nullptr) return pick->FullName;
            }
            return nullptr;
        }
        catch (Exception^)
        {
            return nullptr;
        }
    }

    String^ ServerControl::Start(int index)
    {
        EnsureDefs();
        if (index < 0 || index >= s_defs->Count) return "Unknown server";
        ServerDef^ d = s_defs[index];
        if (!OptionalEnabled && d->Kind == 1)
        {
            return d->Name + ": skipped (optional servers are unchecked)";
        }
        try
        {
            if (String::IsNullOrWhiteSpace(ServersPath)) return d->Name + ": servers path is not set (Settings)";
            Dictionary<int, List<int>^>^ found = Find(nullptr);
            List<int>^ running;
            if (found->TryGetValue(index, running) && running->Count > 0) return d->Name + ": already running";

            String^ file = ExePath(d);
            if (file == nullptr) return d->Name + ": not built: " + Path::Combine(ServersPath, d->Folder, d->ExeBase + "[_d].exe");

            if (LaunchTerminal)
            {
                // One shared window ("cqyh-servers"): every Start adds a tab, like start_servers_wt.ps1.
                String^ wt = FindTerminal();
                if (wt == nullptr) return d->Name + ": Windows Terminal (wt.exe) not found - use Open External instead";
                String^ workDir = (d->Kind == 2 || d->Kind == 3) ? Path::GetDirectoryName(file) : ServersPath;
                String^ command = (d->Kind == 2)
                    ? (".\\" + Path::GetFileName(file) + " cmd")
                    : (d->Kind == 3)
                        ? (".\\" + Path::GetFileName(file) + " /console")
                        : (Path::Combine(d->Folder, Path::GetFileName(file)));
                ProcessStartInfo^ wtInfo = gcnew ProcessStartInfo(wt);
                wtInfo->UseShellExecute = false;
                wtInfo->WorkingDirectory = workDir;
                wtInfo->Arguments = "-w cqyh-servers new-tab --title " + d->Name + " -d \"" + workDir + "\" cmd /k " + command;
                Process::Start(wtInfo);
                return "Started " + d->Name;
            }

            ProcessStartInfo^ psi = gcnew ProcessStartInfo(file);
            if (d->Kind == 2)
            {
                psi->Arguments = "cmd";                                   // guardserver runs from _GUARD with the "cmd" argument
                psi->WorkingDirectory = Path::GetDirectoryName(file);
            }
            else if (d->Kind == 3)
            {
                psi->Arguments = "/console";                              // certserver is a service unless told to run in the foreground
                psi->WorkingDirectory = Path::GetDirectoryName(file);
            }
            else
            {
                psi->WorkingDirectory = ServersPath;                      // global_config.lua + globalconfig\ live here
            }
            if (LaunchHidden)
            {
                psi->UseShellExecute = false;
                psi->CreateNoWindow = true;
                psi->WindowStyle = ProcessWindowStyle::Hidden;
            }
            else
            {
                psi->UseShellExecute = true;   // own console window, like the launcher tabs
            }
            Process::Start(psi);
            return "Started " + d->Name;
        }
        catch (Exception^ ex)
        {
            return d->Name + ": " + ex->Message;
        }
    }

    String^ ServerControl::Stop(int index)
    {
        EnsureDefs();
        if (index < 0 || index >= s_defs->Count) return "Unknown server";
        ServerDef^ d = s_defs[index];
        try
        {
            Dictionary<int, List<int>^>^ found = Find(nullptr);
            List<int>^ pids;
            if (!found->TryGetValue(index, pids) || pids->Count == 0) return d->Name + ": not running";

            String^ failed = nullptr;
            for each (int pid in pids)
            {
                try
                {
                    Process^ p = Process::GetProcessById(pid);
                    p->Kill();
                    p->WaitForExit(5000);
                }
                catch (System::ComponentModel::Win32Exception^)
                {
                    failed = "access denied - run CQYH Studio as administrator";
                }
                catch (Exception^ ex)
                {
                    failed = ex->Message;
                }
            }
            return (failed == nullptr) ? ("Stopped " + d->Name) : (d->Name + ": " + failed);
        }
        catch (Exception^ ex)
        {
            return d->Name + ": " + ex->Message;
        }
    }
}