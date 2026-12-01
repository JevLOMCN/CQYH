#include "GameData.h"

namespace CQYHStudio {

    using namespace System::IO;
    using namespace System::Text;
    using namespace System::Data;
    using namespace System::Globalization;

    static const int MaxShown = 3000;   // rows put in the grid (the match count still reports all of them)

    GameDataBrowser::GameDataBrowser(Window^ window, StudioSettings^ settings, System::Action<String^>^ status)
    {
        m_window   = window;
        m_settings = settings;
        m_status   = status;
        m_cache    = gcnew Dictionary<String^, GdTable^>();
        m_lock     = gcnew Object();
        m_seq      = 0;
        m_editors  = gcnew List<GdEditor^>();
    }

    void GameDataBrowser::Reload() { Start(); }

    void GdCopy::Click(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            Clipboard::SetText(m_command);
            if (m_message != nullptr) m_message->Text = "Copied: " + m_command + "   (run it as a GM command on a character)";
        }
        catch (Exception^ ex)
        {
            if (m_message != nullptr) m_message->Text = "Could not use the clipboard: " + ex->Message;
        }
    }

    static String^ RowField(DataRow^ row, String^ name)
    {
        for (int c = 0; c < row->Table->Columns->Count; ++c)
            if (String::Equals(row->Table->Columns[c]->Caption, name, StringComparison::OrdinalIgnoreCase))
                return row[c] == DBNull::Value ? String::Empty : Convert::ToString(row[c], CultureInfo::InvariantCulture)->Trim();
        return String::Empty;
    }

    // GM commands (functions in script\gs_gm\main.lua) that create/give the thing a row describes.
    List<String^>^ GameDataBrowser::GmCommands(String^ fileName, DataRow^ row)
    {
        List<String^>^ out = gcnew List<String^>();
        String^ file = fileName->ToLowerInvariant();
        String^ id;
        if (file == "item.txt" || file == "item_armor.txt")
        {
            id = RowField(row, "ID");
            if (id->Length > 0) { out->Add("Give item|AddItem(" + id + ", 1)"); out->Add("Give 10|AddItem(" + id + ", 10)"); }
        }
        else if (file == "npc.txt")
        {
            id = RowField(row, "TemplateID");
            if (id->Length > 0) out->Add("Spawn NPC|SummonNpc(" + id + ")");
        }
        else if (file == "spell.txt")
        {
            id = RowField(row, "SpellCommonAttribute.ID");
            if (id->Length > 0) out->Add("Learn skill|LearnSpell(" + id + ", 1)");
        }
        else if (file == "quest.txt")
        {
            id = RowField(row, "QuestTempID");
            if (id->Length > 0) { out->Add("Accept quest|AcceptQuest(" + id + ")"); out->Add("Complete quest|CompleteQuest(" + id + ")"); }
        }
        else if (file == "title.txt")
        {
            id = RowField(row, "ID");
            if (id->Length > 0) out->Add("Give title|AddTitle(" + id + ")");
        }
        else if (file == "achievement.txt")
        {
            id = RowField(row, "ID");
            if (id->Length > 0) out->Add("Complete achievement|CompleteAchievement(" + id + ")");
        }
        else if (file == "doodad.txt")
        {
            id = RowField(row, "ID");
            if (id->Length > 0) out->Add("Spawn doodad|SummonDoodad(" + id + ")");
        }
        else if (file == "mount.txt")
        {
            // there is no direct "give mount" command; mounts that are bought with an item can be given through it
            for (int n = 1; n <= 3; ++n)
            {
                String^ item = RowField(row, "ItemID" + n.ToString());
                String^ count = RowField(row, "ItemCount" + n.ToString());
                if (item->Length > 0 && item != "0") out->Add("Give mount item " + n.ToString() + "|AddItem(" + item + ", " + (count->Length > 0 && count != "0" ? count : "1") + ")");
            }
        }
        return out;
    }

    void GameDataBrowser::OnCopyPageClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        DataRowView^ rv = dynamic_cast<DataRowView^>(m_grid->SelectedItem);
        if (rv == nullptr) { Say("Select a row first."); return; }
        List<String^>^ cmds = GmCommands(Path::GetFileName(m_path), rv->Row);
        if (cmds->Count == 0) { Say("No GM command exists for " + m_label + " rows."); return; }
        String^ command = cmds[0]->Substring(cmds[0]->IndexOf('|') + 1);
        try { Clipboard::SetText(command); Say("Copied: " + command + "   (run it as a GM command on a character)"); }
        catch (Exception^ ex) { Say("Could not use the clipboard: " + ex->Message); }
    }

    int GameDataBrowser::Col(GdTable^ t, String^ name)
    {
        for (int i = 0; i < t->Columns->Length; ++i) if (String::Equals(t->Columns[i], name, StringComparison::OrdinalIgnoreCase)) return i;
        return -1;
    }

    GdTable^ GameDataBrowser::GetTable(String^ file)
    {
        String^ root = Path::Combine(m_settings->ServersPath, "commonconfig");
        String^ path = Path::Combine(Path::Combine(root, "setting"), file);
        if (!File::Exists(path)) path = Path::Combine(root, file);
        if (!File::Exists(path)) return nullptr;
        System::Threading::Monitor::Enter(m_lock);
        try
        {
            GdTable^ t;
            if (!m_cache->TryGetValue(path, t)) { t = Parse(path); m_cache[path] = t; }
            return t;
        }
        finally { System::Threading::Monitor::Exit(m_lock); }
    }

    static String^ Cell(GdTable^ t, array<String^>^ row, String^ column)
    {
        int c = -1;
        for (int i = 0; i < t->Columns->Length; ++i) if (String::Equals(t->Columns[i], column, StringComparison::OrdinalIgnoreCase)) { c = i; break; }
        return (c >= 0 && c < row->Length) ? row[c] : String::Empty;
    }

    void GdScriptEditor::Save(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            bool bom = false;
            array<Byte>^ bytes = File::ReadAllBytes(m_path);
            bom = bytes->Length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF;
            String^ backup = m_path + ".bak";
            if (!File::Exists(backup)) File::Copy(m_path, backup);
            File::WriteAllText(m_path, m_box->Text, gcnew UTF8Encoding(bom));
            m_message->Text = "Saved " + m_path + ". Restart the game server to reload the script.";
        }
        catch (Exception^ ex) { m_message->Text = "Save failed: " + ex->Message; }
    }

    // NPC extras: shop contents, drops and the AI script, joined from the other tables.
    void GameDataBrowser::AddNpcTabs(TabControl^ tabs, DataTable^ fields)
    {
        String^ shopId = "0";
        String^ templateId = "0";
        String^ aiId = "0";
        for each (DataRow^ f in fields->Rows)
        {
            String^ k = Convert::ToString(f[0]);
            if (k == "ShopID") shopId = Convert::ToString(f[1]);
            else if (k == "TemplateID") templateId = Convert::ToString(f[1]);
            else if (k == "AIDataID") aiId = Convert::ToString(f[1]);
        }

        // item id -> name
        Dictionary<String^, String^>^ names = gcnew Dictionary<String^, String^>();
        for each (String^ file in gcnew array<String^> { "item.txt", "item_armor.txt" })
        {
            GdTable^ t = GetTable(file);
            if (t == nullptr) continue;
            int ci = Col(t, "ID"), cn = Col(t, "Name");
            if (ci < 0 || cn < 0) continue;
            for each (array<String^>^ r in t->Rows) if (ci < r->Length && cn < r->Length) names[r[ci]] = r[cn];
        }
        String^ unknown = "";

        // --- Shop
        DataTable^ shop = gcnew DataTable("shop");
        for each (String^ c in gcnew array<String^> { "Shop", "Slot", "Item ID", "Item", "Count", "Cost 1", "Cost 1 amount", "Cost 2", "Cost 2 amount", "Money type" })
            shop->Columns->Add(c, String::typeid);
        if (shopId != "0" && shopId->Length > 0)
        {
            for each (String^ file in gcnew array<String^> { "shop.txt", "shop2.txt" })
            {
                GdTable^ t = GetTable(file);
                if (t == nullptr) continue;
                for each (array<String^>^ r in t->Rows)
                {
                    if (Cell(t, r, "ShopID") != shopId) continue;
                    String^ item = Cell(t, r, "ItemID");
                    String^ nm; if (!names->TryGetValue(item, nm)) nm = Cell(t, r, "ItemName");
                    shop->Rows->Add(Cell(t, r, "ShopName") + " (" + file + ")", Cell(t, r, "Index"), item, nm, Cell(t, r, "ItemCount"),
                                    Cell(t, r, "CostItemID1"), Cell(t, r, "CostValue1"), Cell(t, r, "CostItemID2"), Cell(t, r, "CostValue2"), Cell(t, r, "MoneyType"));
                }
            }
        }
        DataGrid^ shopGrid = gcnew DataGrid();
        shopGrid->IsReadOnly = true; shopGrid->ItemsSource = shop->DefaultView; shopGrid->ClipboardCopyMode = DataGridClipboardCopyMode::IncludeHeader;
        TabItem^ tShop = gcnew TabItem(); tShop->Header = "Shop (" + shop->Rows->Count.ToString() + ")"; tShop->Content = shopGrid;
        tabs->Items->Add(tShop);

        // --- Drops
        DataTable^ drops = gcnew DataTable("drops");
        for each (String^ c in gcnew array<String^> { "Group", "Group name", "Chance %", "Item ID", "Item", "Weight", "Min", "Max" })
            drops->Columns->Add(c, String::typeid);
        GdTable^ dn = GetTable("drop_npc_id.txt");
        GdTable^ dg = GetTable("drop_group.txt");
        if (dn != nullptr && dg != nullptr)
        {
            for each (array<String^>^ r in dn->Rows)
            {
                if (Cell(dn, r, "NpcTemplateID") != templateId) continue;
                for (int n = 1; n < 40; ++n)
                {
                    String^ gid = Cell(dn, r, "DropGroupID" + n.ToString());
                    if (gid->Length == 0 || gid == "0") { if (Col(dn, "DropGroupID" + n.ToString()) < 0) break; else continue; }
                    double chance = 0;
                    Double::TryParse(Cell(dn, r, "DropChance" + n.ToString()), NumberStyles::Float, CultureInfo::InvariantCulture, chance);
                    String^ gname = Cell(dn, r, "GroupName" + n.ToString());
                    bool any = false;
                    for each (array<String^>^ g in dg->Rows)
                    {
                        if (Cell(dg, g, "DropGroupID") != gid) continue;
                        any = true;
                        String^ item = Cell(dg, g, "Item");
                        String^ nm; if (!names->TryGetValue(item, nm)) nm = unknown;
                        drops->Rows->Add(gid, gname, (chance / 10000.0).ToString("0.####", CultureInfo::InvariantCulture), item, nm,
                                         Cell(dg, g, "Weight"), Cell(dg, g, "CountMin"), Cell(dg, g, "CountMax"));
                    }
                    if (!any) drops->Rows->Add(gid, gname, (chance / 10000.0).ToString("0.####", CultureInfo::InvariantCulture), "", "(group not found)", "", "", "");
                }
            }
        }
        DataGrid^ dropGrid = gcnew DataGrid();
        dropGrid->IsReadOnly = true; dropGrid->ItemsSource = drops->DefaultView; dropGrid->ClipboardCopyMode = DataGridClipboardCopyMode::IncludeHeader;
        TabItem^ tDrops = gcnew TabItem(); tDrops->Header = "Drops (" + drops->Rows->Count.ToString() + ")"; tDrops->Content = dropGrid;
        tabs->Items->Add(tDrops);

        // --- AI script (new_ai.txt -> script\newai\<ScriptName>\main.lua)
        String^ scriptName = String::Empty;
        GdTable^ ai = GetTable("new_ai.txt");
        if (ai != nullptr && aiId != "0")
        {
            for each (array<String^>^ r in ai->Rows) if (Cell(ai, r, "AIID") == aiId) { scriptName = Cell(ai, r, "ScriptName"); break; }
        }
        String^ luaPath = String::IsNullOrEmpty(scriptName) ? String::Empty :
            Path::Combine(Path::Combine(Path::Combine(Path::Combine(m_settings->ServersPath, "commonconfig"), "script"), "newai"), scriptName + "\\main.lua");
        TabItem^ tScript = gcnew TabItem(); tScript->Header = "AI script";
        DockPanel^ sp = gcnew DockPanel();
        TextBlock^ info = gcnew TextBlock(); info->Margin = Thickness(0, 6, 0, 6); info->TextWrapping = TextWrapping::Wrap;
        info->SetResourceReference(TextBlock::ForegroundProperty, "Brush.TextMuted");
        DockPanel::SetDock(info, Dock::Top);
        sp->Children->Add(info);
        if (luaPath->Length > 0 && File::Exists(luaPath))
        {
            info->Text = "AI " + aiId + " -> script '" + scriptName + "'  (" + luaPath + ")";
            TextBox^ box = gcnew TextBox();
            box->AcceptsReturn = true; box->AcceptsTab = true; box->FontFamily = gcnew System::Windows::Media::FontFamily("Consolas");
            box->HorizontalScrollBarVisibility = ScrollBarVisibility::Auto; box->VerticalScrollBarVisibility = ScrollBarVisibility::Auto;
            box->Text = File::ReadAllText(luaPath, gcnew UTF8Encoding(false));
            Button^ save = gcnew Button(); save->Content = "Save script"; save->HorizontalAlignment = System::Windows::HorizontalAlignment::Left;
            save->Padding = Thickness(14, 4, 14, 4); save->Margin = Thickness(0, 6, 0, 0);
            save->Click += gcnew RoutedEventHandler(gcnew GdScriptEditor(luaPath, box, info), &GdScriptEditor::Save);
            DockPanel::SetDock(save, Dock::Bottom);
            sp->Children->Add(save);
            sp->Children->Add(box);
        }
        else
        {
            info->Text = "This NPC has no AI script file (AI id " + aiId + (scriptName->Length > 0 ? ", script '" + scriptName + "' not found" : ", none") +
                         "). NPC behaviour otherwise comes from its pattern, shop and quest rows.";
        }
        tScript->Content = sp;
        tabs->Items->Add(tScript);
    }

    void GameDataBrowser::OnGridGenerating(Object^ /*sender*/, DataGridAutoGeneratingColumnEventArgs^ e)
    {
        if (String::Equals(e->PropertyName, "__line")) e->Cancel = true;
    }

    // ---------------------------------------------------------------------------
    // GdEditor
    // ---------------------------------------------------------------------------

    GdEditor::GdEditor(GdTable^ table, int line, DataTable^ fields, TextBlock^ message, System::Action^ refresh)
    {
        m_table = table; m_line = line; m_fields = fields; m_message = message; m_refresh = refresh;
        m_original = gcnew array<String^>(fields->Rows->Count);
        for (int i = 0; i < m_original->Length; ++i) m_original[i] = Convert::ToString(fields->Rows[i][1]);
    }

    void GdEditor::OnGenerating(Object^ /*sender*/, DataGridAutoGeneratingColumnEventArgs^ e)
    {
        if (String::Equals(e->PropertyName, "Field")) e->Column->IsReadOnly = true;
    }

    String^ GdEditor::Clean(String^ value)
    {
        return value->Replace(L'\t', L' ')->Replace(L'\r', L' ')->Replace(L'\n', L' ')->Trim();
    }

    void GdEditor::Save(Object^ /*sender*/, RoutedEventArgs^ /*e*/)  { Rewrite(false); }
    void GdEditor::Duplicate(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { Rewrite(true); }

    // Writes the field values back to the file: in place (save) or as a new last row (duplicate).
    void GdEditor::Rewrite(bool duplicate)
    {
        try
        {
            array<Byte>^ head = gcnew array<Byte>(3);
            // The tables come in two encodings: UTF-8 with BOM (item.txt) and UTF-16 LE with BOM (npc, shop, spell, quest ...).
            // Write back in the same one or the server cannot read the file.
            Encoding^ enc = gcnew UTF8Encoding(false);
            {
                FileStream^ fs = gcnew FileStream(m_table->Path, FileMode::Open, FileAccess::Read, FileShare::ReadWrite);
                try
                {
                    int n = fs->Read(head, 0, 3);
                    if (n >= 2 && head[0] == 0xFF && head[1] == 0xFE) enc = gcnew UnicodeEncoding(false, true);
                    else if (n == 3 && head[0] == 0xEF && head[1] == 0xBB && head[2] == 0xBF) enc = gcnew UTF8Encoding(true);
                }
                finally { fs->Close(); }
            }
            String^ text = File::ReadAllText(m_table->Path, enc);
            String^ nl = text->Contains("\r\n") ? "\r\n" : "\n";
            List<String^>^ lines = gcnew List<String^>(text->Split(gcnew array<String^> { nl }, StringSplitOptions::None));

            String^ backup = m_table->Path + ".bak";
            if (!File::Exists(backup)) File::Copy(m_table->Path, backup);

            int columns = m_table->Columns->Length;
            array<String^>^ cells;
            int target;
            if (duplicate)
            {
                cells = gcnew array<String^>(columns);
                for (int i = 0; i < columns; ++i) cells[i] = String::Empty;
                target = lines->Count;
                if (target > 0 && lines[target - 1]->Length == 0) --target;   // keep the trailing newline last
            }
            else
            {
                if (m_line < 0 || m_line >= lines->Count) throw gcnew InvalidOperationException("The file changed on disk; reload the table and try again.");
                cells = lines[m_line]->Split(L'\t');
                if (cells->Length < columns) Array::Resize(cells, columns);
                target = m_line;
            }
            int changed = 0;
            for (int i = 0; i < m_fields->Rows->Count && i < columns; ++i)
            {
                String^ now = Clean(Convert::ToString(m_fields->Rows[i][1]));
                if (duplicate || !String::Equals(now, m_original[i]))
                {
                    cells[i] = now;
                    ++changed;
                }
                else if (cells[i] == nullptr) cells[i] = String::Empty;
            }
            if (!duplicate && changed == 0) { m_message->Text = "Nothing changed."; return; }

            String^ line = String::Join("\t", cells);
            if (duplicate) lines->Insert(target, line); else lines[target] = line;
            File::WriteAllText(m_table->Path, String::Join(nl, lines), enc);

            // keep the cached table in step
            array<String^>^ trimmed = gcnew array<String^>(cells->Length);
            for (int i = 0; i < trimmed->Length; ++i) trimmed[i] = cells[i]->Trim();
            System::Threading::Monitor::Enter(m_table);
            try
            {
                if (duplicate) { m_table->Rows->Add(trimmed); m_table->Lines->Add(target); }
                else
                {
                    int at = m_table->Lines->IndexOf(m_line);
                    if (at >= 0) m_table->Rows[at] = trimmed;
                }
            }
            finally { System::Threading::Monitor::Exit(m_table); }
            if (!duplicate)
            {
                for (int i = 0; i < m_original->Length; ++i) m_original[i] = Clean(Convert::ToString(m_fields->Rows[i][1]));
            }
            m_message->Text = duplicate ? "Added a new row at the end of " + Path::GetFileName(m_table->Path) + ". Search for it to edit its id."
                                        : "Saved " + changed.ToString() + " field(s) to " + Path::GetFileName(m_table->Path) + ". Restart the servers to apply.";
            if (m_refresh != nullptr) m_refresh->Invoke();
        }
        catch (Exception^ ex)
        {
            m_message->Text = "Save failed: " + ex->Message;
        }
    }

    void GameDataBrowser::Say(String^ text)
    {
        if (m_status != nullptr) m_status->Invoke(text);
    }

    static Object^ Req(FrameworkElement^ root, String^ name)
    {
        Object^ found = root->FindName(name);
        if (found == nullptr) throw gcnew InvalidOperationException("XAML is missing a required element named '" + name + "'.");
        return found;
    }

    void GameDataBrowser::Show(FrameworkElement^ page)
    {
        m_list         = safe_cast<ListBox^>(Req(page, "GdTableList"));
        m_search       = safe_cast<TextBox^>(Req(page, "GdSearchBox"));
        m_searchButton = safe_cast<Button^>(Req(page, "GdSearchButton"));
        m_grid         = safe_cast<DataGrid^>(Req(page, "GdGrid"));
        m_title        = safe_cast<TextBlock^>(Req(page, "GdTitle"));
        m_count        = safe_cast<TextBlock^>(Req(page, "GdCountText"));
        m_statusText   = safe_cast<TextBlock^>(Req(page, "GdStatusText"));

        Fill();
        m_copyButton = dynamic_cast<Button^>(page->FindName("GdCopyButton"));
        if (m_copyButton != nullptr) m_copyButton->Click += gcnew RoutedEventHandler(this, &GameDataBrowser::OnCopyPageClick);

        m_searchButton->Click += gcnew RoutedEventHandler(this, &GameDataBrowser::OnSearchClick);
        m_search->KeyDown     += gcnew System::Windows::Input::KeyEventHandler(this, &GameDataBrowser::OnSearchKey);
        m_grid->MouseDoubleClick += gcnew System::Windows::Input::MouseButtonEventHandler(this, &GameDataBrowser::OnGridDouble);
        m_grid->AutoGeneratingColumn += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(this, &GameDataBrowser::OnGridGenerating);
        m_grid->KeyDown       +=gcnew System::Windows::Input::KeyEventHandler(this, &GameDataBrowser::OnGridKey);
        m_grid->ToolTip = "Double-click (or press Enter on) a row to see every field";

        // Select the first table (Items) after the handlers exist.
        m_list->SelectionChanged += gcnew SelectionChangedEventHandler(this, &GameDataBrowser::OnListChanged);
        for each (Object^ o in m_list->Items)
        {
            ListBoxItem^ it = dynamic_cast<ListBoxItem^>(o);
            if (it != nullptr && it->IsEnabled) { m_list->SelectedItem = it; break; }
        }
    }

    // ---------------------------------------------------------------------------
    // Table list: friendly names first, then every other table by file name.
    // ---------------------------------------------------------------------------

    void GameDataBrowser::Fill()
    {
        String^ root    = Path::Combine(m_settings->ServersPath, "commonconfig");
        String^ setting = Path::Combine(root, "setting");

        array<String^>^ curated = gcnew array<String^> {
            "Items|item.txt", "Equipment|item_armor.txt", "Skills|spell.txt", "Skill variables|spell_var.txt", "Skill nodes|spell_node.txt",
            "Quests|quest.txt", "Quest rewards|quest_reward.txt", "Kill quests|kill_npc_quest.txt", "Achievements|achievement.txt",
            "Maps (scenes)|scene.txt", "Monsters and NPCs|npc.txt", "NPC AI|new_ai.txt", "Mounts|mount.txt", "Mount power|mount_power.txt",
            "Wings|wings.txt", "Pets|pet.txt", "Titles|title.txt", "Auras and buffs|aura.txt", "Attributes|attribute.txt",
            "Drops by NPC|drop_npc_id.txt", "Drop groups|drop_group.txt", "Shops|shop.txt", "Item sets|set.txt", "Souls|soul.txt",
            "Runes|rune.txt", "Refine attributes|refine_attr.txt", "Compose|Compose.txt", "Decompose|decompose.txt",
            "Handbook|handbook.txt", "Reputation|reputation.txt", "Activities|Activity.txt", "Dungeons|dungeon.txt",
            "Guild buildings|guild_building.txt", "Guild achievements|guild_achievement.txt", "Mail templates|mail_template.txt",
            "Doodads|doodad.txt", "Levels|level.txt", "Transforms|transform.txt" };

        HashSet<String^>^ used = gcnew HashSet<String^>(StringComparer::OrdinalIgnoreCase);
        m_list->Items->Clear();

        for each (String^ entry in curated)
        {
            int bar = entry->IndexOf('|');
            String^ label = entry->Substring(0, bar);
            String^ file  = entry->Substring(bar + 1);
            String^ path  = Path::Combine(setting, file);
            if (!File::Exists(path)) path = Path::Combine(root, file);
            if (!File::Exists(path)) continue;
            used->Add(path);
            ListBoxItem^ it = gcnew ListBoxItem();
            it->Content = label;
            it->Tag = path;
            m_list->Items->Add(it);
        }

        List<String^>^ others = gcnew List<String^>();
        for each (String^ dir in gcnew array<String^> { setting, root })
        {
            if (!Directory::Exists(dir)) continue;
            for each (String^ f in Directory::GetFiles(dir, "*.txt"))
            {
                if (!used->Contains(f)) others->Add(f);
            }
        }
        others->Sort(StringComparer::OrdinalIgnoreCase);
        if (others->Count > 0)
        {
            ListBoxItem^ head = gcnew ListBoxItem();
            head->Content = "OTHER TABLES";
            head->IsEnabled = false;
            head->Margin = Thickness(0, 10, 0, 2);
            m_list->Items->Add(head);
            for each (String^ f in others)
            {
                ListBoxItem^ it = gcnew ListBoxItem();
                it->Content = Path::GetFileNameWithoutExtension(f);
                it->Tag = f;
                m_list->Items->Add(it);
            }
        }

        if (m_list->Items->Count == 0)
        {
            m_statusText->Text = "No tables found under " + root + ". Check the servers path in Settings.";
        }
    }

    // ---------------------------------------------------------------------------
    // Loading / searching
    // ---------------------------------------------------------------------------

    void GameDataBrowser::OnListChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        ListBoxItem^ it = dynamic_cast<ListBoxItem^>(m_list->SelectedItem);
        if (it == nullptr || it->Tag == nullptr) return;
        m_path = it->Tag->ToString();
        m_label = it->Content->ToString();
        m_search->Text = String::Empty;
        Start();
    }

    void GameDataBrowser::OnSearchClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { Start(); }

    void GameDataBrowser::OnSearchKey(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key == System::Windows::Input::Key::Enter) { Start(); e->Handled = true; }
    }

    void GameDataBrowser::Start()
    {
        if (m_path == nullptr) return;
        GdRequest^ req = gcnew GdRequest();
        req->Seq = ++m_seq;
        req->Path = m_path;
        req->Label = m_label;
        req->Search = m_search->Text->Trim();
        m_title->Text = m_label;
        m_statusText->Text = "Loading " + m_label + "...";

        System::Threading::Thread^ t = gcnew System::Threading::Thread(gcnew System::Threading::ParameterizedThreadStart(this, &GameDataBrowser::Work));
        t->IsBackground = true;
        t->Start(req);
    }

    // Worker thread.
    void GameDataBrowser::Work(Object^ state)
    {
        GdRequest^ req = safe_cast<GdRequest^>(state);
        try
        {
            System::Diagnostics::Stopwatch^ sw = System::Diagnostics::Stopwatch::StartNew();
            GdTable^ table = nullptr;
            System::Threading::Monitor::Enter(m_lock);
            try
            {
                if (!m_cache->TryGetValue(req->Path, table))
                {
                    table = Parse(req->Path);
                    m_cache[req->Path] = table;
                }
            }
            finally { System::Threading::Monitor::Exit(m_lock); }
            req->Table = table;

            // The grid's table: sanitised column names (a '.' would break WPF binding), numeric ones typed.
            DataTable^ dt = gcnew DataTable(table->Name);
            HashSet<String^>^ names = gcnew HashSet<String^>(StringComparer::OrdinalIgnoreCase);
            for (int c = 0; c < table->Columns->Length; ++c)
            {
                String^ raw = table->Columns[c];
                String^ name = raw->Replace(L'.', L'_')->Replace(L'[', L'(')->Replace(L']', L')');
                if (name->Length == 0) name = "col" + c.ToString();
                String^ unique = name;
                for (int n = 2; !names->Add(unique); ++n) unique = name + "_" + n.ToString();
                DataColumn^ col = gcnew DataColumn(unique, table->Numeric[c] ? Int64::typeid : String::typeid);
                col->Caption = raw;
                dt->Columns->Add(col);
            }

            String^ needle = req->Search->ToLowerInvariant();
            int matches = 0;
            dt->Columns->Add(gcnew DataColumn("__line", Int32::typeid));   // hidden: source line, used when saving edits
            dt->BeginLoadData();
            for (int r = 0; r < table->Rows->Count; ++r)
            {
                array<String^>^ row = table->Rows[r];
                if (needle->Length > 0)
                {
                    bool hit = false;
                    for (int c = 0; c < row->Length && !hit; ++c)
                    {
                        hit = row[c]->Length > 0 && row[c]->IndexOf(needle, StringComparison::OrdinalIgnoreCase) >= 0;
                    }
                    if (!hit) continue;
                }
                ++matches;
                if (dt->Rows->Count >= MaxShown) continue;
                array<Object^>^ cells = gcnew array<Object^>(dt->Columns->Count);
                cells[cells->Length - 1] = table->Lines[r];
                for (int c = 0; c < cells->Length - 1; ++c)
                {
                    String^ v = c < row->Length ? row[c] : String::Empty;
                    if (table->Numeric[c])
                    {
                        long long n = 0;
                        cells[c] = (v->Length > 0 && Int64::TryParse(v, NumberStyles::Integer, CultureInfo::InvariantCulture, n)) ? (Object^)n : DBNull::Value;
                    }
                    else cells[c] = v;
                }
                dt->Rows->Add(cells);
            }
            dt->EndLoadData();
            req->Data = dt;
            req->Matches = matches;
            req->Ms = sw->Elapsed.TotalMilliseconds;
        }
        catch (Exception^ ex)
        {
            req->Error = ex->Message;
        }
        m_window->Dispatcher->BeginInvoke(gcnew System::Action<GdRequest^>(this, &GameDataBrowser::Done), gcnew array<Object^> { req });
    }

    // Reads one tab-separated table. Called with m_lock held.
    GdTable^ GameDataBrowser::Parse(String^ path)
    {
        GdTable^ t = gcnew GdTable();
        t->Path = path;
        t->Name = Path::GetFileNameWithoutExtension(path);
        t->Rows = gcnew List<array<String^>^>();

        t->Lines = gcnew List<int>();
        bool first = true, second = true;
        int lineNo = -1;
        for each (String^ line in File::ReadLines(path, Encoding::UTF8))
        {
            ++lineNo;
            if (line->Length == 0) continue;
            array<String^>^ cells = line->Split(L'\t');
            if (first)
            {
                first = false;
                for (int i = 0; i < cells->Length; ++i) cells[i] = cells[i]->Trim();
                t->Columns = cells;
                continue;
            }
            if (second)
            {
                second = false;
                // scope row ("Both / Client / Server") is metadata, not data
                String^ c0 = cells[0]->Trim();
                if (c0 == "Both" || c0 == "Client" || c0 == "Server") continue;
            }
            for (int i = 0; i < cells->Length; ++i) cells[i] = cells[i]->Trim();
            t->Rows->Add(cells);
            t->Lines->Add(lineNo);
        }
        if (t->Columns == nullptr) throw gcnew InvalidOperationException("The table is empty.");

        t->Numeric = gcnew array<bool>(t->Columns->Length);
        for (int c = 0; c < t->Numeric->Length; ++c)
        {
            bool any = false, ok = true;
            for each (array<String^>^ row in t->Rows)
            {
                if (c >= row->Length || row[c]->Length == 0) continue;
                long long n;
                if (row[c]->Length > 18 || !Int64::TryParse(row[c], NumberStyles::Integer, CultureInfo::InvariantCulture, n)) { ok = false; break; }
                any = true;
            }
            t->Numeric[c] = ok && any;
        }
        return t;
    }

    // UI thread.
    void GameDataBrowser::Done(GdRequest^ req)
    {
        if (req->Seq != m_seq) return;   // a newer request superseded this one
        if (req->Error != nullptr)
        {
            m_grid->ItemsSource = nullptr;
            m_count->Text = String::Empty;
            m_statusText->Text = "Could not read " + req->Label + ": " + req->Error;
            return;
        }
        m_grid->ItemsSource = req->Data->DefaultView;
        int total = req->Table->Rows->Count;
        String^ shown = req->Data->Rows->Count < req->Matches ? ("showing the first " + req->Data->Rows->Count.ToString() + " of " + req->Matches.ToString()) : (req->Matches.ToString() + " shown");
        m_count->Text = (req->Search->Length > 0 ? req->Matches.ToString() + " of " + total.ToString() + " rows" : total.ToString() + " rows") +
                        "  |  " + req->Table->Columns->Length.ToString() + " columns";
        m_statusText->Text = req->Label + " (" + Path::GetFileName(req->Path) + "): " + shown +
                             (req->Data->Rows->Count < req->Matches ? ". Refine the search to narrow it down." : String::Empty) +
                             "  [" + ((int)req->Ms).ToString() + " ms]";
    }

    // ---------------------------------------------------------------------------
    // Row detail
    // ---------------------------------------------------------------------------

    void GameDataBrowser::OnGridDouble(Object^ /*sender*/, System::Windows::Input::MouseButtonEventArgs^ e)
    {
        DataRowView^ row = dynamic_cast<DataRowView^>(m_grid->SelectedItem);
        if (row == nullptr) return;
        // only react to a double-click on a row, not on a header or empty area
        DependencyObject^ src = dynamic_cast<DependencyObject^>(e->OriginalSource);
        while (src != nullptr && !dynamic_cast<DataGridRow^>(src) && !dynamic_cast<System::Windows::Controls::Primitives::DataGridColumnHeader^>(src))
        {
            src = System::Windows::Media::VisualTreeHelper::GetParent(src);
        }
        if (dynamic_cast<DataGridRow^>(src) == nullptr) return;
        ShowRow(row);
    }

    void GameDataBrowser::OnGridKey(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key != System::Windows::Input::Key::Enter) return;
        DataRowView^ row = dynamic_cast<DataRowView^>(m_grid->SelectedItem);
        if (row == nullptr) return;
        e->Handled = true;
        ShowRow(row);
    }

    void GameDataBrowser::ShowRow(DataRowView^ rowView)
    {
        try
        {
            DataRow^ row = rowView->Row;
            DataTable^ fields = gcnew DataTable("fields");
            fields->Columns->Add("Field", String::typeid);
            fields->Columns->Add("Value", String::typeid);
            String^ title = m_label;
            for (int c = 0; c < row->Table->Columns->Count; ++c)
            {
                if (row->Table->Columns[c]->ColumnName == "__line") continue;
                Object^ v = row[c];
                String^ text = (v == nullptr || v == DBNull::Value) ? String::Empty : Convert::ToString(v, CultureInfo::InvariantCulture);
                fields->Rows->Add(row->Table->Columns[c]->Caption, text);
            }
            // header: the id and, when the table has one, the name column
            String^ id = fields->Rows->Count > 0 ? Convert::ToString(fields->Rows[0][1]) : String::Empty;
            String^ name = String::Empty;
            for each (DataRow^ f in fields->Rows)
            {
                String^ k = Convert::ToString(f[0]);
                if (String::Equals(k, "Name", StringComparison::OrdinalIgnoreCase) || k->EndsWith("Name", StringComparison::OrdinalIgnoreCase))
                {
                    name = Convert::ToString(f[1]);
                    if (name->Length > 0) break;
                }
            }

            Window^ win = gcnew Window();
            win->Title = m_label + " " + id + (name->Length > 0 ? " - " + name : String::Empty);
            win->Width = 760; win->Height = 760;
            win->Owner = m_window;
            win->WindowStartupLocation = WindowStartupLocation::CenterOwner;
            win->SetResourceReference(Window::BackgroundProperty, "Brush.Window");
            win->SetResourceReference(Window::ForegroundProperty, "Brush.Text");

            DockPanel^ dock = gcnew DockPanel();
            dock->Margin = Thickness(14);

            TextBlock^ head = gcnew TextBlock();
            head->Text = m_label + "  #" + id + (name->Length > 0 ? "  -  " + name : String::Empty);
            head->FontSize = 18; head->FontWeight = FontWeights::SemiBold; head->Margin = Thickness(0, 0, 0, 8);
            head->TextWrapping = TextWrapping::Wrap;
            DockPanel^ headRow = gcnew DockPanel();
            headRow->Margin = Thickness(0, 0, 0, 8);
            head->Margin = Thickness(0);
            head->VerticalAlignment = VerticalAlignment::Center;
            // icon: the first Texture2D reference (Icon / DisplayIcon ...) that was exported to the icon cache
            String^ iconDir = Path::Combine(Environment::GetFolderPath(Environment::SpecialFolder::LocalApplicationData), "CQYHStudio\\icons");
            for each (DataRow^ f in fields->Rows)
            {
                String^ k = Convert::ToString(f[0]);
                String^ v = Convert::ToString(f[1]);
                if (k->IndexOf("Icon", StringComparison::OrdinalIgnoreCase) < 0 || k->IndexOf("Large", StringComparison::OrdinalIgnoreCase) >= 0 || !v->StartsWith("Texture2D")) continue;
                String^ name = v->Substring(9)->Trim()->Trim(L'\'', L'"', L' ');
                int dot = name->IndexOf(L'.');
                if (dot <= 0) continue;
                String^ png = Path::Combine(Path::Combine(iconDir, name->Substring(0, dot)), name->Substring(dot + 1) + ".png");
                if (!File::Exists(png)) continue;
                System::Windows::Media::Imaging::BitmapImage^ bmp = gcnew System::Windows::Media::Imaging::BitmapImage();
                bmp->BeginInit();
                bmp->CacheOption = System::Windows::Media::Imaging::BitmapCacheOption::OnLoad;
                bmp->UriSource = gcnew Uri(png, UriKind::Absolute);
                bmp->EndInit();
                Image^ img = gcnew Image();
                img->Source = bmp; img->Width = 64; img->Height = 64; img->Margin = Thickness(0, 0, 12, 0);
                img->ToolTip = name;
                DockPanel::SetDock(img, Dock::Left);
                headRow->Children->Add(img);
                break;
            }
            headRow->Children->Add(head);
            DockPanel::SetDock(headRow, Dock::Top);
            dock->Children->Add(headRow);

            CheckBox^ hide = gcnew CheckBox();
            hide->Content = "Hide empty fields";
            hide->IsChecked = true;
            hide->Margin = Thickness(0, 0, 0, 8);
            DockPanel::SetDock(hide, Dock::Top);
            dock->Children->Add(hide);

            // Save / duplicate bar (edits are written to the table's .txt)
            GdTable^ source = nullptr;
            m_cache->TryGetValue(m_path, source);
            TextBlock^ msg = gcnew TextBlock();
            msg->TextWrapping = TextWrapping::Wrap;
            msg->Margin = Thickness(0, 8, 0, 0);
            msg->SetResourceReference(TextBlock::ForegroundProperty, "Brush.TextMuted");
            msg->Text = "Double-click a value to edit it, then Save. A .bak copy of the file is made before the first save. Restart the servers to pick up changes.";
            DockPanel::SetDock(msg, Dock::Bottom);
            dock->Children->Add(msg);

            if (source != nullptr)
            {
                GdEditor^ editor = gcnew GdEditor(source, Convert::ToInt32(rowView->Row["__line"]), fields, msg,
                                                  gcnew System::Action(this, &GameDataBrowser::Reload));
                StackPanel^ bar = gcnew StackPanel();
                bar->Orientation = Orientation::Horizontal;
                bar->Margin = Thickness(0, 8, 0, 0);
                Button^ save = gcnew Button(); save->Content = "Save changes"; save->Padding = Thickness(14, 4, 14, 4);
                save->Click += gcnew RoutedEventHandler(editor, &GdEditor::Save);
                Button^ dup = gcnew Button(); dup->Content = "Duplicate as new row"; dup->Padding = Thickness(14, 4, 14, 4); dup->Margin = Thickness(8, 0, 0, 0);
                dup->ToolTip = "Appends a copy of this row (with the values shown) to the file - change its id afterwards";
                dup->Click += gcnew RoutedEventHandler(editor, &GdEditor::Duplicate);
                bar->Children->Add(save);
                bar->Children->Add(dup);
                for each (String^ pair in GmCommands(Path::GetFileName(m_path), rowView->Row))
                {
                    int bar2 = pair->IndexOf('|');
                    String^ cmd = pair->Substring(bar2 + 1);
                    Button^ copy = gcnew Button(); copy->Content = "Copy GM: " + pair->Substring(0, bar2);
                    copy->Padding = Thickness(14, 4, 14, 4); copy->Margin = Thickness(8, 0, 0, 0);
                    copy->ToolTip = cmd;
                    copy->Click += gcnew RoutedEventHandler(gcnew GdCopy(cmd, msg), &GdCopy::Click);
                    bar->Children->Add(copy);
                }
                DockPanel::SetDock(bar, Dock::Bottom);
                dock->Children->Add(bar);
                m_editors->Add(editor);
            }

            DataGrid^ grid = gcnew DataGrid();
            grid->IsReadOnly = false;
            grid->CanUserAddRows = false;
            if (source != nullptr) grid->AutoGeneratingColumn += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(m_editors[m_editors->Count - 1], &GdEditor::OnGenerating);
            grid->AutoGenerateColumns = true;
            grid->SelectionUnit = DataGridSelectionUnit::FullRow;
            grid->ClipboardCopyMode = DataGridClipboardCopyMode::IncludeHeader;
            grid->ColumnWidth = DataGridLength(1, DataGridLengthUnitType::Auto);
            grid->MaxColumnWidth = 520;
            DataView^ view = fields->DefaultView;
            view->RowFilter = "Value <> ''";
            grid->ItemsSource = view;
            String^ tag = String::Empty;
            for each (DataRow^ f in fields->Rows) { if (Convert::ToString(f[0]) == "TemplateID") tag = Convert::ToString(f[1]); }
            if (Path::GetFileName(m_path)->Equals("npc.txt", StringComparison::OrdinalIgnoreCase) && tag->Length > 0)
            {
                // NPC: fields + what it sells + what it drops + its AI script
                TabControl^ tabs = gcnew TabControl();
                TabItem^ tFields = gcnew TabItem(); tFields->Header = "Fields"; tFields->Content = grid;
                tabs->Items->Add(tFields);
                try { AddNpcTabs(tabs, fields); }
                catch (Exception^ ex) { msg->Text = "Could not read the NPC's shop/drops: " + ex->Message; }
                dock->Children->Add(tabs);
            }
            else
            {
                dock->Children->Add(grid);
            }

            // The check box handlers capture the view through a small helper object.
            GdFilter^ filter = gcnew GdFilter(view);
            hide->Checked   += gcnew RoutedEventHandler(filter, &GdFilter::On);
            hide->Unchecked += gcnew RoutedEventHandler(filter, &GdFilter::Off);

            win->Content = dock;
            win->Show();
        }
        catch (Exception^ ex)
        {
            Say("Could not open the row: " + ex->Message);
        }
    }
}
