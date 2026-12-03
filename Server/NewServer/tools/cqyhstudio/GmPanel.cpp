// Native input helpers first (windows.h before the managed headers).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vcclr.h>

#pragma managed(push, off)
static void GmKey(WORD vk)
{
    INPUT in[2] = {};
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = vk;
    in[1] = in[0]; in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

static void GmType(const wchar_t* text, int delayMs)
{
    for (; *text; ++text)
    {
        INPUT in[2] = {};
        in[0].type = INPUT_KEYBOARD; in[0].ki.wScan = *text; in[0].ki.dwFlags = KEYEVENTF_UNICODE;
        in[1] = in[0]; in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        Sleep(delayMs);
    }
}

static void GmFocus(HWND h)
{
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    HWND fg = GetForegroundWindow();
    DWORD cur = GetCurrentThreadId();
    DWORD ft = GetWindowThreadProcessId(fg, nullptr);
    AttachThreadInput(cur, ft, TRUE);
    SetForegroundWindow(h);
    BringWindowToTop(h);
    AttachThreadInput(cur, ft, FALSE);
}

// Brings the game to the front, opens its console, types the text and presses Enter.
static void GmSendToGame(HWND h, WORD consoleVk, const wchar_t* text)
{
    GmFocus(h);
    Sleep(120);
    GmKey(consoleVk);
    Sleep(150);
    GmKey(VK_BACK);          // removes the console key's own character if it was typed
    GmType(text, 8);
    Sleep(50);
    GmKey(VK_RETURN);
}
#pragma managed(pop)

#include "GmPanel.h"

namespace CQYHStudio {

    using namespace System::IO;
    using namespace System::Text;
    using namespace System::Text::RegularExpressions;
    using namespace System::Data;
    using namespace System::Diagnostics;

    // "name|group|English description" for the commands worth a clean label; the rest keep the table's own text.
    static Dictionary<String^, array<String^>^>^ Info()
    {
        array<String^>^ lines = gcnew array<String^> {
            "help|General|List commands or explain one", "me|General|Show your own info", "finfo|General|Show the focused target's info",
            "sync|General|Force position sync",
            "weather|World|Change the weather of the current scene (weather <swtName> <seconds>)",
            "droprate|World|View or set the global drop rate (10000 = 1x)", "exprate|World|View or set the global EXP rate (10000 = 1x)",
            "dropmax|World|Toggle 100% drops", "qfgg|World|Server-wide announcement", "door|World|Toggle a door in the scene",
            "killallnpc|World|Kill every NPC in the scene", "occupysabac|World|Take Sabak", "summonnpc|World|Spawn an NPC by ID",
            "summondoodad|World|Spawn a doodad", "kill|World|Kill a character (no ID = your target)", "jump|World|Teleport to a jump point or coordinates",
            "jumpguildmap|World|Teleport to the guild territory", "take|World|Pull a player to you",
            "level|Character|Set your level", "addexp|Character|Add EXP", "extraexp|Character|Add bonus EXP", "add_ability_pts|Character|Add skill points",
            "learnspell|Character|Learn a skill at a level", "forgetspell|Character|Forget a skill", "equiprune|Character|Equip a rune",
            "speed|Character|Set your move speed", "power|Character|Boost attack, defence and speed", "fullhp|Character|Fill HP", "fullmp|Character|Fill MP",
            "sethp|Character|Set HP", "god|Character|Toggle invincibility", "hide|Character|Toggle invisibility", "cd|Character|Toggle skill cooldowns",
            "revive|Character|Revive yourself", "suicide|Character|Kill yourself", "pk|Character|Set PK mode", "pkvalue|Character|Set PK value",
            "vip|Character|Subscribe to VIP", "addspiritpts|Character|Add cultivation points", "setspiritairlevel|Character|Set Qi level",
            "setspiritlevel|Character|Set realm level", "reputation|Character|Set reputation with a faction",
            "additem|Items|Give yourself an item", "refine|Items|Set an equipment slot's enhance level", "mingwen|Items|Inscribe your weapon",
            "xingyun|Items|Set your weapon's Luck", "qianghua|Items|Set your weapon's enhance", "lvzi|Items|Add green bonus stats to your weapon",
            "addmoney|Money|Add currency", "submoney|Money|Remove currency", "setmoney|Money|Set currency", "addmasterexp|Character|Add mentor points",
            "addtitle|Titles|Add a title", "deltitle|Titles|Remove a title", "equiptitle|Titles|Equip a title", "unequiptitle|Titles|Unequip your title",
            "complete_av|Titles|Complete an achievement", "accept|Quests|Accept a quest", "complete|Quests|Complete a quest", "setqv|Quests|Set a quest variable",
            "hire|Heroes and pets|Hire a hero (level class sex)", "heroai|Heroes and pets|Set your hero's AI", "callpet|Heroes and pets|Summon a pet",
            "addpetexp|Heroes and pets|Add EXP to all pets", "changepetstate|Heroes and pets|Pet: rest or fight",
            "kick|Other players|Kick a player (role ID)", "kickall|Other players|Kick everyone on a server group",
            "additemtorole|Other players|Give an item to a character", "addmoneytorole|Other players|Add a character's currency",
            "submoneytorole|Other players|Remove a character's currency", "addexptorole|Other players|Add EXP to a character",
            "leveltorole|Other players|Set a character's level", "completetorole|Other players|Complete a quest for a character",
            "accepttorole|Other players|Accept a quest for a character", "learnspelltorole|Other players|Teach a character a skill",
            "removespelltorole|Other players|Remove a character's skill", "addtitletorole|Other players|Give a character a title",
            "deltitletorole|Other players|Remove a character's title", "arrest|Other players|Jail a player (name seconds)",
            "guildwaropen|Guild and arena|Allow guild wars", "guildwarclose|Guild and arena|Disallow guild wars", "beginguildwar|Guild and arena|Start a guild war now",
            "arenaopen|Guild and arena|Allow 1v1 arena", "arenaclose|Guild and arena|Disallow 1v1 arena", "arenabegin|Guild and arena|Start 1v1 arena",
            "arenaend|Guild and arena|End 1v1 arena", "clearguildcd|Guild and arena|Clear guild cooldowns", "clearmastercd|Guild and arena|Clear mentor cooldowns",
            "upguild|Guild and arena|Upgrade guild buildings",
            "option|Debug|Toggle a debug switch", "debugline|Debug|Debug drawing", "testbt|Debug|Behaviour-tree test", "msg|Debug|Send a message id",
            "run|Debug|Run Lua on the manage server (dangerous)", "testgpk|Debug|Anti-cheat test" };
        Dictionary<String^, array<String^>^>^ map = gcnew Dictionary<String^, array<String^>^>();
        for each (String^ l in lines)
        {
            array<String^>^ p = l->Split('|');
            map[p[0]] = p;
        }
        return map;
    }

    GmPanel::GmPanel(Window^ window, StudioSettings^ settings, System::Action<String^>^ status)
    {
        m_window   = window;
        m_settings = settings;
        m_status   = status;
        m_group    = "All";
        m_loaded   = false;
    }

    void GmPanel::Say(String^ text)
    {
        if (m_statusText != nullptr) m_statusText->Text = text;
        if (m_status != nullptr) m_status(text);
    }

    void GmPanel::Load()
    {
        m_table = gcnew DataTable("gm");
        for each (String^ c in gcnew array<String^> { "Command", "Params", "Group", "Server", "Usage", "Description" }) m_table->Columns->Add(c, String::typeid);

        // Lua function signatures, used when the usage text names no parameters
        String^ lua = String::Empty;
        for each (String^ f in gcnew array<String^> { "gs_gm\\main.lua", "gs_gm\\gm_command.lua", "final_gm\\gs.lua", "final_gm\\ms.lua" })
        {
            String^ lp = Path::Combine(Path::Combine(m_settings->ServersPath, "commonconfig\\script"), f);
            try { if (File::Exists(lp)) lua += File::ReadAllText(lp) + "\n"; } catch (Exception^) {}
        }

        String^ path = Path::Combine(m_settings->ServersPath, "commonconfig\\script\\include\\command_table.lua");
        if (!File::Exists(path)) { Say("Not found: " + path); m_view = m_table->DefaultView; return; }

        array<Byte>^ bytes = File::ReadAllBytes(path);
        String^ text;
        try { text = (gcnew UTF8Encoding(false, true))->GetString(bytes); }
        catch (Exception^) { text = Encoding::GetEncoding(936)->GetString(bytes); }

        Dictionary<String^, array<String^>^>^ info = Info();
        Regex^ rx = gcnew Regex("(\\w+)\\s*=\\s*\\{\\s*(\\w+)_GM_COMMAND,\\s*[^,]+,\\s*'(\\w+)',\\s*'([^']*)'");
        for each (Match^ m in rx->Matches(text))
        {
            String^ name = m->Groups[1]->Value;
            String^ server = m->Groups[2]->Value;
            String^ original = m->Groups[4]->Value;
            String^ usage = original;
            String^ desc = original;
            int colon = original->IndexOf(':');
            if (colon > 0) { usage = original->Substring(0, colon)->Trim(); desc = original->Substring(colon + 1)->Trim(); }
            else usage = name;
            array<String^>^ i;
            String^ group = "Other";
            if (info->TryGetValue(name, i)) { group = i[1]; desc = i[2]; }
            // parameter names: "name(a,b,c)" or "name a b" in the usage text, else the Lua function's signature
            String^ pars = String::Empty;
            int lp = usage->IndexOf('('), rp = usage->LastIndexOf(')');
            if (lp > 0 && rp > lp) pars = usage->Substring(lp + 1, rp - lp - 1)->Trim();
            else { int sp = usage->IndexOf(' '); if (sp > 0) pars = usage->Substring(sp + 1)->Trim(); }
            if (pars->Length == 0)
            {
                Match^ fm = Regex::Match(lua, "function\\s+" + Regex::Escape(m->Groups[3]->Value) + "\\s*\\(([^)]*)\\)");
                if (fm->Success) pars = fm->Groups[1]->Value->Trim();
            }
            pars = Regex::Replace(pars, "\\s*,\\s*", ", ");
            m_table->Rows->Add(name, pars, group, server, usage, desc);
        }
        m_view = m_table->DefaultView;
        m_view->Sort = "Group ASC, Command ASC";
    }

    void GmPanel::Refilter()
    {
        if (m_view == nullptr) return;
        String^ f = String::Empty;
        if (m_group != "All") f = "Group = '" + m_group->Replace("'", "''") + "'";
        String^ q = m_search->Text->Trim();
        if (q->Length > 0)
        {
            q = q->Replace("'", "''")->Replace("[", "")->Replace("]", "")->Replace("%", "")->Replace("*", "");
            String^ s = "(Command LIKE '%" + q + "%' OR Usage LIKE '%" + q + "%' OR Description LIKE '%" + q + "%')";
            f = f->Length > 0 ? f + " AND " + s : s;
        }
        m_view->RowFilter = f;
        m_count->Text = m_view->Count.ToString() + " of " + m_table->Rows->Count.ToString();
    }

    String^ GmPanel::Selected()
    {
        DataRowView^ rv = dynamic_cast<DataRowView^>(m_grid->SelectedItem);
        return rv == nullptr ? nullptr : Convert::ToString(rv["Command"]);
    }

    void GmPanel::UpdatePreview()
    {
        String^ name = Selected();
        if (name == nullptr) { m_preview->Text = ""; return; }
        m_preview->Text = "." + name + (m_args->Text->Trim()->Length > 0 ? " " + m_args->Text->Trim() : "");
    }

    bool GmPanel::Send(String^ command)
    {
        command = command->Trim();
        if (command->Length == 0) return false;
        HWND game = nullptr;
        for each (Process^ p in Process::GetProcesses())
        {
            try
            {
                if (p->ProcessName->StartsWith("mmogame", StringComparison::OrdinalIgnoreCase) && p->MainWindowHandle != IntPtr::Zero)
                { game = (HWND)p->MainWindowHandle.ToPointer(); break; }
            }
            catch (Exception^) {}
        }
        if (game == nullptr) { Say("Game window not found - is MMOGame.exe running?"); return false; }

        int vk = 0xC0;
        try { vk = Convert::ToInt32(m_key->Text->Trim()->Replace("0x", "")->Replace("0X", ""), 16); }
        catch (Exception^) { Say("Console key must be a hex virtual-key code, e.g. 0xC0."); return false; }

        String^ full = "." + command;
        pin_ptr<const wchar_t> w = PtrToStringChars(full);
        GmSendToGame(game, (WORD)vk, w);
        Say("Sent: " + full);
        return true;
    }

    void GmPanel::OnGroup(Object^ /*s*/, SelectionChangedEventArgs^ /*e*/)
    {
        String^ g = dynamic_cast<String^>(m_groups->SelectedItem);
        if (g == nullptr) return;
        m_group = g->Substring(0, g->LastIndexOf(" ("));
        Refilter();
    }
    void GmPanel::OnSearch(Object^ /*s*/, TextChangedEventArgs^ /*e*/) { Refilter(); }

    void GmPanel::OnRow(Object^ /*s*/, SelectionChangedEventArgs^ /*e*/)
    {
        DataRowView^ rv = dynamic_cast<DataRowView^>(m_grid->SelectedItem);
        if (rv == nullptr) { m_usage->Text = "Select a command."; m_params->Text = ""; UpdatePreview(); return; }
        String^ pars = Convert::ToString(rv["Params"]);
        m_params->Text = pars->Length > 0 ? "Arguments (separate with spaces): " + pars->Replace(", ", "   ")
                                          : "Arguments: none listed - leave empty, or see usage";
        m_args->ToolTip = pars->Length > 0 ? pars : "no arguments";
        m_usage->Text = "Usage: " + Convert::ToString(rv["Usage"]) + "     " + Convert::ToString(rv["Description"]) +
                        "     [" + Convert::ToString(rv["Server"]) + "]";
        UpdatePreview();
    }
    void GmPanel::OnArgs(Object^ /*s*/, TextChangedEventArgs^ /*e*/) { UpdatePreview(); }

    void GmPanel::OnArgsKey(Object^ /*s*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key == System::Windows::Input::Key::Return) { OnSendClick(nullptr, nullptr); e->Handled = true; }
    }

    void GmPanel::OnSendClick(Object^ /*s*/, RoutedEventArgs^ /*e*/)
    {
        String^ name = Selected();
        if (name == nullptr) { Say("Select a command first."); return; }
        Send(name + (m_args->Text->Trim()->Length > 0 ? " " + m_args->Text->Trim() : ""));
    }
    void GmPanel::OnGridDouble(Object^ s, System::Windows::Input::MouseButtonEventArgs^ /*e*/) { OnSendClick(s, nullptr); }

    void GmPanel::OnCopyClick(Object^ /*s*/, RoutedEventArgs^ /*e*/)
    {
        if (Selected() == nullptr) { Say("Select a command first."); return; }
        try { Clipboard::SetText(m_preview->Text); Say("Copied: " + m_preview->Text); }
        catch (Exception^ ex) { Say("Could not use the clipboard: " + ex->Message); }
    }

    static array<String^>^ WeatherNames() { return gcnew array<String^> { "swtNormal", "swtFog", "swtThunder", "swtRain", "swtSnow", "swtStorm", "swtEclipse" }; }

    void GmPanel::OnWeatherClick(Object^ /*s*/, RoutedEventArgs^ /*e*/)
    {
        int i = m_weather->SelectedIndex;
        if (i < 0) return;
        String^ sec = m_weatherSeconds->Text->Trim();
        Send("weather " + WeatherNames()[i] + " " + (sec->Length > 0 ? sec : "600"));
    }
    void GmPanel::OnDropClick(Object^ /*s*/, RoutedEventArgs^ /*e*/) { Send("droprate " + m_dropRate->Text->Trim()); }
    void GmPanel::OnExpClick(Object^ /*s*/, RoutedEventArgs^ /*e*/)  { Send("exprate " + m_expRate->Text->Trim()); }

    void GmPanel::OnAnnounceClick(Object^ /*s*/, RoutedEventArgs^ /*e*/)
    {
        // the server splits GM arguments at spaces and commas, so use a no-break space and a full-width comma
        String^ t = m_announce->Text->Trim()->Replace(" ", L" ")->Replace(",", L"，");
        if (t->Length > 0) Send("qfgg 0 " + t);
    }

    void GmPanel::Show(FrameworkElement^ page)
    {
        m_groups        = safe_cast<ListBox^>(page->FindName("GmGroupList"));
        m_search        = safe_cast<TextBox^>(page->FindName("GmSearchBox"));
        m_grid          = safe_cast<DataGrid^>(page->FindName("GmGrid"));
        m_statusText    = safe_cast<TextBlock^>(page->FindName("GmStatusText"));
        m_count         = safe_cast<TextBlock^>(page->FindName("GmCountText"));
        m_usage         = safe_cast<TextBlock^>(page->FindName("GmUsageText"));
        m_preview       = safe_cast<TextBlock^>(page->FindName("GmPreview"));
        m_args          = safe_cast<TextBox^>(page->FindName("GmArgs"));
        m_params        = safe_cast<TextBlock^>(page->FindName("GmParamsText"));
        m_key           = safe_cast<TextBox^>(page->FindName("GmConsoleKey"));
        m_weather       = safe_cast<ComboBox^>(page->FindName("GmWeather"));
        m_weatherSeconds= safe_cast<TextBox^>(page->FindName("GmWeatherSeconds"));
        m_dropRate      = safe_cast<TextBox^>(page->FindName("GmDropRate"));
        m_expRate       = safe_cast<TextBox^>(page->FindName("GmExpRate"));
        m_announce      = safe_cast<TextBox^>(page->FindName("GmAnnounceText"));

        Load();

        for each (String^ w in gcnew array<String^> { "Clear", "Fog", "Thunder", "Rain", "Snow", "Storm", "Eclipse" }) m_weather->Items->Add(w);
        m_weather->SelectedIndex = 0;

        // group list with counts
        SortedDictionary<String^, int>^ counts = gcnew SortedDictionary<String^, int>();
        for each (DataRow^ r in m_table->Rows)
        {
            String^ g = Convert::ToString(r["Group"]);
            int n; counts->TryGetValue(g, n); counts[g] = n + 1;
        }
        m_groups->Items->Add("All (" + m_table->Rows->Count.ToString() + ")");
        if (counts->ContainsKey("World")) m_groups->Items->Add("World (" + counts["World"].ToString() + ")");
        for each (KeyValuePair<String^, int> kv in counts)
            if (kv.Key != "World") m_groups->Items->Add(kv.Key + " (" + kv.Value.ToString() + ")");

        m_grid->ItemsSource = m_view;
        m_grid->ColumnWidth = DataGridLength::Auto;

        m_groups->SelectionChanged += gcnew SelectionChangedEventHandler(this, &GmPanel::OnGroup);
        m_search->TextChanged      += gcnew TextChangedEventHandler(this, &GmPanel::OnSearch);
        m_grid->SelectionChanged   += gcnew SelectionChangedEventHandler(this, &GmPanel::OnRow);
        m_grid->MouseDoubleClick   += gcnew System::Windows::Input::MouseButtonEventHandler(this, &GmPanel::OnGridDouble);
        m_args->TextChanged        += gcnew TextChangedEventHandler(this, &GmPanel::OnArgs);
        m_args->KeyDown            += gcnew System::Windows::Input::KeyEventHandler(this, &GmPanel::OnArgsKey);
        safe_cast<Button^>(page->FindName("GmSendButton"))->Click     += gcnew RoutedEventHandler(this, &GmPanel::OnSendClick);
        safe_cast<Button^>(page->FindName("GmCopyButton"))->Click     += gcnew RoutedEventHandler(this, &GmPanel::OnCopyClick);
        safe_cast<Button^>(page->FindName("GmWeatherButton"))->Click  += gcnew RoutedEventHandler(this, &GmPanel::OnWeatherClick);
        safe_cast<Button^>(page->FindName("GmDropButton"))->Click     += gcnew RoutedEventHandler(this, &GmPanel::OnDropClick);
        safe_cast<Button^>(page->FindName("GmExpButton"))->Click      += gcnew RoutedEventHandler(this, &GmPanel::OnExpClick);
        safe_cast<Button^>(page->FindName("GmAnnounceButton"))->Click += gcnew RoutedEventHandler(this, &GmPanel::OnAnnounceClick);

        m_groups->SelectedIndex = 0;
        Refilter();
        m_loaded = true;
        Say(m_table->Rows->Count.ToString() + " GM commands loaded. Send needs the game client running; type them with the GM character in game.");
    }
}
