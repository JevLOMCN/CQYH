#include "PlayerAdmin.h"

namespace CQYHStudio {

    using namespace System::Text;
    using namespace System::Data;

    PlayerAdmin::PlayerAdmin(Window^ window, StudioSettings^ settings, DbBrowser^ browser, System::Action<String^>^ status,
                             System::Action<String^, String^>^ navigate, String^ xamlRoot)
    {
        m_navigate = navigate;
        m_xamlRoot = xamlRoot;
        m_banSeconds = 0;
        m_pendingDeleted = false;
        m_window   = window;
        m_settings = settings;
        m_db       = browser;
        m_status   = status;
        m_seq      = gcnew Dictionary<String^, int>();
        m_accName  = String::Empty;
        m_accIndex = 0;
        m_accRoleCount = 0;
    }

    String^ PlayerAdmin::Schema() { return DbBrowser::Quote(m_settings->GameSchema); }

    Object^ PlayerAdmin::Req(FrameworkElement^ root, String^ name)
    {
        Object^ found = root->FindName(name);
        if (found == nullptr)
        {
            throw gcnew InvalidOperationException("XAML is missing a required element named '" + name + "'.");
        }
        return found;
    }

    void PlayerAdmin::Say(String^ text)
    {
        if (m_status != nullptr) m_status->Invoke(text);
    }

    // 'value' with quotes, backslashes and control characters escaped.
    String^ PlayerAdmin::SqlStr(String^ value)
    {
        StringBuilder^ sb = gcnew StringBuilder("'");
        for each (wchar_t c in value)
        {
            if (c == L'\\')      sb->Append("\\\\");
            else if (c == L'\'') sb->Append("''");
            else if (c == L'\0') sb->Append("\\0");
            else if (c == L'\n') sb->Append("\\n");
            else if (c == L'\r') sb->Append("\\r");
            else if (c == L'\x1a') sb->Append("\\Z");
            else                 sb->Append(c);
        }
        sb->Append("'");
        return sb->ToString();
    }

    // '%value%' for LIKE, with % _ and \ in the value escaped.
    String^ PlayerAdmin::LikeStr(String^ value)
    {
        String^ escaped = value->Replace("\\", "\\\\")->Replace("%", "\\%")->Replace("_", "\\_");
        String^ quoted = SqlStr(escaped);               // 'escaped'
        return "'%" + quoted->Substring(1, quoted->Length - 2) + "%'";
    }

    String^ PlayerAdmin::Cell(DataRowView^ row, String^ column)
    {
        if (row == nullptr || !row->Row->Table->Columns->Contains(column)) return String::Empty;
        Object^ v = row[column];
        return (v == nullptr || v == DBNull::Value) ? String::Empty : Convert::ToString(v);
    }

    void PlayerAdmin::Send(String^ kind, String^ sql) { Send(kind, sql, false); }

    void PlayerAdmin::Send(String^ kind, String^ sql, bool isExec)
    {
        m_db->Configure(m_settings->DbHost, m_settings->DbPort, m_settings->DbUser, m_settings->DbPass);

        BrowserJob^ job = gcnew BrowserJob(m_db, m_window->Dispatcher,
                                           gcnew System::Action<BrowserResult^>(this, &PlayerAdmin::OnDone));
        job->Action = isExec ? "exec" : "query";
        job->Sql = sql;
        job->MaxRows = 5000;

        int seq = 0;
        m_seq->TryGetValue(kind, seq);
        ++seq;
        m_seq[kind] = seq;

        PlayerRequest^ request = gcnew PlayerRequest();
        request->Kind = kind;
        request->Seq = seq;
        job->Seq = seq;
        job->State = request;
        job->Start();
    }

    void PlayerAdmin::Leave()
    {
        m_accSearch = nullptr;  m_accSort = nullptr;  m_accSearchButton = nullptr;  m_accRefresh = nullptr;
        m_accCount = nullptr;  m_accStatus = nullptr;  m_accTitle = nullptr;  m_accMeta = nullptr;
        m_accGrid = nullptr;  m_accRoles = nullptr;  m_accDelete = nullptr;  m_accBan = nullptr;  m_accUnban = nullptr;
        m_chrSearch = nullptr;  m_chrSort = nullptr;  m_chrDeleted = nullptr;  m_chrSearchButton = nullptr;  m_chrRefresh = nullptr;
        m_chrCount = nullptr;  m_chrStatus = nullptr;  m_chrGrid = nullptr;
    }

    void PlayerAdmin::OnDone(BrowserResult^ r)
    {
        PlayerRequest^ req = (r == nullptr) ? nullptr : dynamic_cast<PlayerRequest^>(r->State);
        if (req == nullptr) return;

        int newest = 0;
        bool perRequest = String::Equals(req->Kind, "chardetail");   // several character windows may be opening at once
        if (!perRequest && m_seq->TryGetValue(req->Kind, newest) && newest != req->Seq) return;   // a newer request replaced this one

        if (String::Equals(req->Kind, "accounts"))
        {
            if (m_accGrid == nullptr) return;
            if (!r->Ok) { m_accStatus->Text = "Could not load accounts: " + r->Error; return; }
            m_accGrid->ItemsSource = r->Table->DefaultView;
            m_accCount->Text = String::Format("{0:N0} account(s)", r->Table->Rows->Count);
            m_accStatus->Text = String::Format("Loaded in {0:N0} ms.", r->Ms);
            if (!String::IsNullOrEmpty(m_accName))
            {
                for each (DataRowView^ row in r->Table->DefaultView)
                {
                    if (String::Equals(Cell(row, "Account"), m_accName)) { m_accGrid->SelectedItem = row; break; }
                }
            }
        }
        else if (String::Equals(req->Kind, "roles"))
        {
            if (m_accRoles == nullptr) return;
            m_accRoles->ItemsSource = r->Ok ? r->Table->DefaultView : nullptr;
            m_accRoleCount = r->Ok ? r->Table->Rows->Count : 0;
            if (!r->Ok) m_accStatus->Text = "Could not load roles: " + r->Error;
        }
        else if (String::Equals(req->Kind, "chars"))
        {
            if (m_chrGrid == nullptr) return;
            if (!r->Ok) { m_chrStatus->Text = "Could not load characters: " + r->Error; return; }
            m_chrGrid->ItemsSource = r->Table->DefaultView;
            m_chrCount->Text = String::Format("{0:N0} character(s)", r->Table->Rows->Count);
            m_chrStatus->Text = String::Format("Loaded in {0:N0} ms.", r->Ms);
        }
        else if (String::Equals(req->Kind, "ban") || String::Equals(req->Kind, "unban"))
        {
            bool ban = String::Equals(req->Kind, "ban");
            if (!r->Ok) { Say("Failed: " + r->Error); if (m_accStatus != nullptr) m_accStatus->Text = "Failed: " + r->Error; return; }
            String^ done = ban
                ? ("Banned " + m_accName + ": froze " + r->Affected.ToString() + " row(s). Restart the manageserver for it to apply.")
                : ("Unbanned " + m_accName + " (" + r->Affected.ToString() + " row(s) removed). Restart the manageserver for it to apply.");
            Say(done);
            if (m_accStatus != nullptr) m_accStatus->Text = done;
            if (m_accGrid != nullptr) LoadAccounts();
            if (m_accRoles != nullptr) LoadRoles(m_accName);
        }
        else if (perRequest)
        {
            CharacterDetail^ detail = dynamic_cast<CharacterDetail^>(req->Context);
            if (!r->Ok) { Say("Could not load the character: " + r->Error); return; }
            if (detail == nullptr)
            {
                String^ why = dynamic_cast<String^>(req->Context);
                Say("Could not read the character: " + (why == nullptr ? gcnew String("no data") : why));
                if (m_chrStatus != nullptr) m_chrStatus->Text = "Could not read the character: " + why;
                return;
            }
            ShowCharacterWindow(detail);
        }
        else if (String::Equals(req->Kind, "delroles"))
        {
            if (!r->Ok) { Say("Delete failed (characters): " + r->Error); if (m_accStatus != nullptr) m_accStatus->Text = "Delete failed: " + r->Error; return; }
            // Characters are gone; now the account row itself.
            Send("deluser", "DELETE FROM " + Schema() + ".`user` WHERE `Index` = " + m_accIndex.ToString(), true);
        }
        else if (String::Equals(req->Kind, "deluser"))
        {
            if (!r->Ok) { Say("Delete failed (account): " + r->Error); if (m_accStatus != nullptr) m_accStatus->Text = "Delete failed: " + r->Error; return; }
            String^ done = "Deleted account " + m_accName + " and its " + m_accRoleCount.ToString() + " character(s).";
            DbBrowser::Audit(done);
            Say(done);
            if (m_accStatus != nullptr) m_accStatus->Text = done;
            m_accName = String::Empty;  m_accIndex = 0;  m_accRoleCount = 0;
            if (m_accDelete != nullptr) m_accDelete->IsEnabled = false;
            if (m_accBan != nullptr) m_accBan->IsEnabled = false;
            if (m_accUnban != nullptr) m_accUnban->IsEnabled = false;
            if (m_accTitle != nullptr) m_accTitle->Text = "Select an account";
            if (m_accMeta != nullptr) m_accMeta->Text = String::Empty;
            if (m_accRoles != nullptr) m_accRoles->ItemsSource = nullptr;
            if (m_accGrid != nullptr) LoadAccounts();
        }
    }

    void PlayerAdmin::ShowAccounts(FrameworkElement^ page)
    {
        m_accSearch       = safe_cast<TextBox^>(Req(page, "AccSearchBox"));
        m_accSort         = safe_cast<ComboBox^>(Req(page, "AccSortBox"));
        m_accSearchButton = safe_cast<Button^>(Req(page, "AccSearchButton"));
        m_accRefresh      = safe_cast<Button^>(Req(page, "AccRefreshButton"));
        m_accCount        = safe_cast<TextBlock^>(Req(page, "AccCountText"));
        m_accStatus       = safe_cast<TextBlock^>(Req(page, "AccStatusText"));
        m_accTitle        = safe_cast<TextBlock^>(Req(page, "AccDetailTitle"));
        m_accMeta         = safe_cast<TextBlock^>(Req(page, "AccDetailMeta"));
        m_accGrid         = safe_cast<DataGrid^>(Req(page, "AccountsGrid"));
        m_accRoles        = safe_cast<DataGrid^>(Req(page, "AccRolesGrid"));
        m_accDelete       = safe_cast<Button^>(Req(page, "AccDeleteButton"));
        m_accDelete->IsEnabled = false;
        m_accDelete->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnAccDeleteClick);
        m_accBan          = safe_cast<Button^>(Req(page, "AccBanButton"));
        m_accUnban        = safe_cast<Button^>(Req(page, "AccUnbanButton"));
        m_accBan->IsEnabled = false;  m_accUnban->IsEnabled = false;
        m_accBan->Click   += gcnew RoutedEventHandler(this, &PlayerAdmin::OnAccBanClick);
        m_accUnban->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnAccUnbanClick);
        m_accRoles->MouseDoubleClick += gcnew System::Windows::Input::MouseButtonEventHandler(this, &PlayerAdmin::OnRoleDoubleClick);
        m_accRoles->ToolTip = "Double-click a character to open it on the Characters page";

        m_accSearchButton->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnAccSearchClick);
        m_accRefresh->Click      += gcnew RoutedEventHandler(this, &PlayerAdmin::OnAccSearchClick);
        m_accSearch->KeyDown     += gcnew System::Windows::Input::KeyEventHandler(this, &PlayerAdmin::OnAccSearchKey);
        m_accSort->SelectionChanged += gcnew SelectionChangedEventHandler(this, &PlayerAdmin::OnAccSortChanged);
        m_accGrid->SelectionChanged += gcnew SelectionChangedEventHandler(this, &PlayerAdmin::OnAccSelected);

        m_accName = String::Empty;
        m_accStatus->Text = "Loading accounts...";
        LoadAccounts();
    }

    void PlayerAdmin::LoadAccounts()
    {
        if (m_accSearch == nullptr) return;

        String^ q = m_accSearch->Text->Trim();
        String^ filterSql = String::Empty;
        if (q->Length > 0)
        {
            long long number = 0;
            String^ cond = "u.UserName LIKE " + LikeStr(q) +
                           " OR u.UserName IN (SELECT UserName FROM " + Schema() + ".`role` WHERE RoleName LIKE " + LikeStr(q) + ")";
            if (Int64::TryParse(q, number))
            {
                cond = cond + " OR u.`Index` = " + number.ToString() +
                       " OR u.UserName IN (SELECT UserName FROM " + Schema() + ".`role` WHERE RoleID = " + number.ToString() + ")";
            }
            filterSql = " WHERE " + cond;
        }

        String^ sortKey = String::Empty;
        ComboBoxItem^ item = dynamic_cast<ComboBoxItem^>(m_accSort->SelectedItem);
        if (item != nullptr && item->Tag != nullptr) sortKey = item->Tag->ToString();
        String^ order = "u.`Index` DESC";
        if (String::Equals(sortKey, "login"))      order = "LastLogin DESC, u.`Index`";
        else if (String::Equals(sortKey, "chars")) order = "Characters DESC, u.`Index`";
        else if (String::Equals(sortKey, "money")) order = "u.RealMoney DESC, u.`Index`";
        else if (String::Equals(sortKey, "name"))  order = "u.UserName";

        // The password columns are deliberately not selected.
        String^ sql =
            "SELECT u.`Index` AS UID, u.UserName AS Account, u.RegisterTime AS Registered, u.RealMoney AS Yuanbao, "
            "COUNT(r.RoleID) AS Characters, MAX(r.LoginTime) AS LastLogin, "
            "(SELECT MAX(g.Time) FROM " + Schema() + ".gm g JOIN " + Schema() + ".`role` br ON br.RoleID = g.ID "
            "WHERE br.UserName = u.UserName AND g.Time > NOW()) AS BannedUntil "
            "FROM " + Schema() + ".`user` u "
            "LEFT JOIN " + Schema() + ".`role` r ON r.UserName = u.UserName AND r.RoleDeleted = 0" +
            filterSql +
            " GROUP BY u.`Index`, u.UserName, u.RegisterTime, u.RealMoney"
            " ORDER BY " + order + " LIMIT 1000";
        Send("accounts", sql);
    }

    void PlayerAdmin::LoadRoles(String^ userName)
    {
        String^ sql =
            "SELECT r.RoleID, r.RoleName AS Name, r.GroupID AS GroupId, r.CreateTime, r.LoginTime, "
            "IF(r.RoleDeleted <> 0, CONCAT('Deleted ', r.DeleteTime), '') AS State, "
            "IF(g.Time > NOW(), g.Time, NULL) AS BannedUntil "
            "FROM " + Schema() + ".`role` r LEFT JOIN " + Schema() + ".gm g ON g.ID = r.RoleID "
            "WHERE r.UserName = " + SqlStr(userName) + " ORDER BY r.RoleID";
        Send("roles", sql);
    }

    void PlayerAdmin::OnAccSearchClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { LoadAccounts(); }

    void PlayerAdmin::OnAccSearchKey(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key == System::Windows::Input::Key::Enter) { LoadAccounts(); e->Handled = true; }
    }

    void PlayerAdmin::OnAccSortChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_accGrid != nullptr) LoadAccounts();
    }

    void PlayerAdmin::OnAccSelected(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        DataRowView^ row = (m_accGrid == nullptr) ? nullptr : dynamic_cast<DataRowView^>(m_accGrid->SelectedItem);
        if (row == nullptr) return;
        m_accName = Cell(row, "Account");
        Int64::TryParse(Cell(row, "UID"), m_accIndex);
        m_accRoleCount = 0;
        if (m_accDelete != nullptr) m_accDelete->IsEnabled = true;
        if (m_accBan != nullptr) m_accBan->IsEnabled = true;
        // Unban only makes sense while the account is banned (BannedUntil is filled by the accounts query).
        if (m_accUnban != nullptr) m_accUnban->IsEnabled = Cell(row, "BannedUntil")->Length > 0;
        m_accTitle->Text = m_accName;
        m_accMeta->Text = "Account index " + Cell(row, "UID") + "  |  registered " + Cell(row, "Registered") +
                          "  |  yuanbao " + Cell(row, "Yuanbao");
        LoadRoles(m_accName);
    }

    // Double-click a character of the selected account -> Characters page, filtered to that name.
    void PlayerAdmin::OnRoleDoubleClick(Object^ /*sender*/, System::Windows::Input::MouseButtonEventArgs^ e)
    {
        DependencyObject^ node = dynamic_cast<DependencyObject^>(e->OriginalSource);
        while (node != nullptr && dynamic_cast<DataGridRow^>(node) == nullptr)
        {
            if (dynamic_cast<System::Windows::Media::Visual^>(node) != nullptr) node = System::Windows::Media::VisualTreeHelper::GetParent(node);
            else node = LogicalTreeHelper::GetParent(node);
        }
        DataGridRow^ gridRow = dynamic_cast<DataGridRow^>(node);   // not a row (header / empty area): ignore
        if (gridRow == nullptr || m_navigate == nullptr) return;
        DataRowView^ row = dynamic_cast<DataRowView^>(gridRow->Item);
        if (row == nullptr) return;

        String^ name = Cell(row, "Name");
        m_pendingDeleted = Cell(row, "State")->Length > 0;   // a deleted character is only listed with "Show deleted"
        m_navigate->Invoke("Characters.xaml", name);
        e->Handled = true;
    }

    // ---------------------------------------------------------------------------
    // delete account
    // ---------------------------------------------------------------------------

    void PlayerAdmin::OnAccDeleteClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (String::IsNullOrEmpty(m_accName) || m_accIndex == 0) return;

        MessageBoxResult answer = MessageBox::Show(m_window,
            "Delete account '" + m_accName + "' (index " + m_accIndex.ToString() + ") from the database?\n\n" +
            "This also deletes its " + m_accRoleCount.ToString() + " character(s) (deleted ones included) from the role table. " +
            "It cannot be undone.\n\nStop the servers first if the player could be online: the db server caches character data.",
            "Delete account", MessageBoxButton::YesNo, MessageBoxImage::Warning, MessageBoxResult::No);
        if (answer != MessageBoxResult::Yes) return;

        DbBrowser::Audit("Deleting account " + m_accName + " (index " + m_accIndex.ToString() + ")");
        if (m_accStatus != nullptr) m_accStatus->Text = "Deleting " + m_accName + "...";
        if (m_accDelete != nullptr) m_accDelete->IsEnabled = false;
        Send("delroles", "DELETE FROM " + Schema() + ".`role` WHERE UserName = " + SqlStr(m_accName), true);
    }

    // ---------------------------------------------------------------------------
    // characters
    // ---------------------------------------------------------------------------

    void PlayerAdmin::ShowCharacters(FrameworkElement^ page, String^ presetSearch)
    {
        m_chrSearch       = safe_cast<TextBox^>(Req(page, "ChrSearchBox"));
        m_chrSort         = safe_cast<ComboBox^>(Req(page, "ChrSortBox"));
        m_chrDeleted      = safe_cast<CheckBox^>(Req(page, "ChrDeletedCheck"));
        m_chrSearchButton = safe_cast<Button^>(Req(page, "ChrSearchButton"));
        m_chrRefresh      = safe_cast<Button^>(Req(page, "ChrRefreshButton"));
        m_chrCount        = safe_cast<TextBlock^>(Req(page, "ChrCountText"));
        m_chrStatus       = safe_cast<TextBlock^>(Req(page, "ChrStatusText"));
        m_chrGrid         = safe_cast<DataGrid^>(Req(page, "CharactersGrid"));

        m_chrSearchButton->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnChrSearchClick);
        m_chrRefresh->Click      += gcnew RoutedEventHandler(this, &PlayerAdmin::OnChrSearchClick);
        m_chrSearch->KeyDown     += gcnew System::Windows::Input::KeyEventHandler(this, &PlayerAdmin::OnChrSearchKey);
        m_chrSort->SelectionChanged += gcnew SelectionChangedEventHandler(this, &PlayerAdmin::OnChrSortChanged);
        m_chrDeleted->Checked    += gcnew RoutedEventHandler(this, &PlayerAdmin::OnChrOptionChanged);
        m_chrDeleted->Unchecked  += gcnew RoutedEventHandler(this, &PlayerAdmin::OnChrOptionChanged);
        m_chrGrid->MouseDoubleClick += gcnew System::Windows::Input::MouseButtonEventHandler(this, &PlayerAdmin::OnChrDoubleClick);
        m_chrGrid->KeyDown += gcnew System::Windows::Input::KeyEventHandler(this, &PlayerAdmin::OnChrKeyDown);
        m_chrGrid->ToolTip = "Double-click (or press Enter on) a character to see its skills, items, quests and more";

        // Set before the handlers fire: a preset (from Accounts) filters to that character.
        if (!String::IsNullOrEmpty(presetSearch)) m_chrSearch->Text = presetSearch;
        if (m_pendingDeleted) { m_chrDeleted->IsChecked = true; m_pendingDeleted = false; }

        m_chrStatus->Text = "Loading characters...";
        LoadCharacters();
    }

    void PlayerAdmin::LoadCharacters()
    {
        if (m_chrSearch == nullptr) return;

        String^ q = m_chrSearch->Text->Trim();
        bool withDeleted = m_chrDeleted->IsChecked.HasValue && m_chrDeleted->IsChecked.Value;
        String^ where = withDeleted ? String::Empty : "RoleDeleted = 0";
        if (q->Length > 0)
        {
            long long number = 0;
            String^ cond = "(RoleName LIKE " + LikeStr(q) + " OR UserName LIKE " + LikeStr(q);
            if (Int64::TryParse(q, number)) cond = cond + " OR RoleID = " + number.ToString();
            cond = cond + ")";
            where = (where->Length > 0) ? (where + " AND " + cond) : cond;
        }

        String^ sortKey = String::Empty;
        ComboBoxItem^ item = dynamic_cast<ComboBoxItem^>(m_chrSort->SelectedItem);
        if (item != nullptr && item->Tag != nullptr) sortKey = item->Tag->ToString();
        String^ order = "RoleID DESC";
        if (String::Equals(sortKey, "level"))      order = "Level DESC, RoleID";
        else if (String::Equals(sortKey, "login")) order = "LoginTime DESC, RoleID";
        else if (String::Equals(sortKey, "name"))  order = "RoleName";
        else if (String::Equals(sortKey, "class")) order = "ASCII(SUBSTRING(BaseData, 79, 1)), Level DESC";

        // Class, sex, level and guild are bytes of role.BaseData (ROLE_DB_BASE_DATA, 1-based offsets: class 79, sex 80,
        // level 85, guild name 164..188). The deleted state is only worth a column when deleted characters are listed.
        String^ stateColumn = withDeleted ? gcnew String("IF(RoleDeleted <> 0, CONCAT('Deleted ', DeleteTime), '') AS State, ") : String::Empty;
        String^ sql =
            "SELECT RoleID, RoleName AS Name, "
            "ELT(ASCII(SUBSTRING(BaseData, 79, 1)) + 1, 'Warrior', 'Mage', 'Rogue', 'Archer', 'Taoist', 'Lancer', 'Demon') AS Class, "
            "ASCII(SUBSTRING(BaseData, 85, 1)) AS Level, "
            "ELT(ASCII(SUBSTRING(BaseData, 80, 1)), 'Male', 'Female') AS Sex, "
            "NULLIF(CONVERT(SUBSTRING_INDEX(SUBSTRING(BaseData, 164, 25), CHAR(0), 1) USING utf8), '') AS Guild, "
            "UserName AS Account, CreateTime, LoginTime, " + stateColumn +
            "(SELECT g.Time FROM " + Schema() + ".gm g WHERE g.ID = RoleID AND g.Time > NOW()) AS BannedUntil "
            "FROM " + Schema() + ".`role`" + ((where->Length > 0) ? (" WHERE " + where) : String::Empty) +
            " ORDER BY " + order + " LIMIT 5000";        Send("chars", sql);
    }

    void PlayerAdmin::OnChrSearchClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { LoadCharacters(); }
    void PlayerAdmin::OnChrOptionChanged(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { if (m_chrGrid != nullptr) LoadCharacters(); }
    void PlayerAdmin::OnChrSortChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/) { if (m_chrGrid != nullptr) LoadCharacters(); }

    void PlayerAdmin::OnChrSearchKey(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key == System::Windows::Input::Key::Enter) { LoadCharacters(); e->Handled = true; }
    }

    // ---------------------------------------------------------------------------
    // ban / unban
    //
    // The server has no account ban: it freezes characters through the gm table (gm.ID = the role id in this
    // build, gm.Time = freeze end; the manageserver loads those rows at start and refuses the character's
    // login until then). Banning an account therefore freezes every non-deleted character on it.
    // ---------------------------------------------------------------------------

    static String^ BanSqlTime(long long seconds)
    {
        return (seconds < 0) ? gcnew String("'2037-12-31 23:59:59'") : ("DATE_ADD(NOW(), INTERVAL " + seconds.ToString() + " SECOND)");
    }

    bool PlayerAdmin::ReadBanDuration(long long% seconds)
    {
        ComboBoxItem^ item = dynamic_cast<ComboBoxItem^>(m_banDuration->SelectedItem);
        String^ tag = (item == nullptr || item->Tag == nullptr) ? String::Empty : item->Tag->ToString();
        if (String::Equals(tag, "perm")) { seconds = -1; return true; }
        if (String::Equals(tag, "custom"))
        {
            double days = 0.0;
            if (!Double::TryParse(m_banCustom->Text->Trim(), System::Globalization::NumberStyles::Float,
                                  System::Globalization::CultureInfo::InvariantCulture, days) || days <= 0.0 || days > 3650.0)
            {
                return false;
            }
            seconds = (long long)(days * 86400.0);
            return true;
        }
        return Int64::TryParse(tag, seconds) && seconds > 0;
    }

    void PlayerAdmin::UpdateBanPreview()
    {
        if (m_banWin == nullptr || m_banUntil == nullptr) return;
        long long seconds = 0;
        if (!ReadBanDuration(seconds)) { m_banUntil->Text = "Enter a number of days between 0 and 3650."; return; }
        m_banUntil->Text = (seconds < 0) ? gcnew String("Banned until: never (permanent)")
                                         : ("Banned until: " + DateTime::Now.AddSeconds((double)seconds).ToString("yyyy-MM-dd HH:mm"));
    }

    void PlayerAdmin::OnBanDurationChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_banWin == nullptr) return;
        ComboBoxItem^ item = dynamic_cast<ComboBoxItem^>(m_banDuration->SelectedItem);
        bool custom = item != nullptr && item->Tag != nullptr && String::Equals(item->Tag->ToString(), "custom");
        m_banCustomRow->Visibility = custom ? System::Windows::Visibility::Visible : System::Windows::Visibility::Collapsed;
        UpdateBanPreview();
    }

    void PlayerAdmin::OnBanCustomChanged(Object^ /*sender*/, TextChangedEventArgs^ /*e*/) { UpdateBanPreview(); }

    void PlayerAdmin::OnBanOkClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        long long seconds = 0;
        if (!ReadBanDuration(seconds)) { UpdateBanPreview(); return; }
        m_banSeconds = seconds;
        m_banReasonText = m_banReason->Text->Trim();
        m_banWin->DialogResult = true;
    }

    void PlayerAdmin::OnBanCancelClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { m_banWin->DialogResult = false; }

    void PlayerAdmin::OnAccBanClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (String::IsNullOrEmpty(m_accName)) return;
        String^ account = m_accName;
        try
        {
            String^ path = System::IO::Path::Combine(m_xamlRoot, "BanWindow.xaml");
            System::Windows::Markup::ParserContext^ context = gcnew System::Windows::Markup::ParserContext();
            context->BaseUri = gcnew Uri(path, UriKind::Absolute);
            System::IO::FileStream^ stream = gcnew System::IO::FileStream(path, System::IO::FileMode::Open, System::IO::FileAccess::Read, System::IO::FileShare::Read);
            try { m_banWin = dynamic_cast<Window^>(System::Windows::Markup::XamlReader::Load(stream, context)); }
            finally { stream->Close(); }
            if (m_banWin == nullptr) throw gcnew InvalidOperationException("BanWindow.xaml: the root element must be a <Window>.");

            m_banWin->Owner = m_window;
            safe_cast<TextBlock^>(m_banWin->FindName("BanTitle"))->Text = "Ban " + account;
            safe_cast<TextBlock^>(m_banWin->FindName("BanSub"))->Text =
                "Freezes the " + m_accRoleCount.ToString() + " character(s) on this account (deleted ones are skipped).";
            m_banDuration  = safe_cast<ComboBox^>(m_banWin->FindName("BanDurationBox"));
            m_banCustom    = safe_cast<TextBox^>(m_banWin->FindName("BanCustomBox"));
            m_banCustomRow = safe_cast<FrameworkElement^>(m_banWin->FindName("BanCustomRow"));
            m_banReason    = safe_cast<TextBox^>(m_banWin->FindName("BanReasonBox"));
            m_banUntil     = safe_cast<TextBlock^>(m_banWin->FindName("BanUntilText"));
            m_banDuration->SelectionChanged += gcnew SelectionChangedEventHandler(this, &PlayerAdmin::OnBanDurationChanged);
            m_banCustom->TextChanged += gcnew TextChangedEventHandler(this, &PlayerAdmin::OnBanCustomChanged);
            safe_cast<Button^>(m_banWin->FindName("BanOkButton"))->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnBanOkClick);
            safe_cast<Button^>(m_banWin->FindName("BanCancelButton"))->Click += gcnew RoutedEventHandler(this, &PlayerAdmin::OnBanCancelClick);
            UpdateBanPreview();

            Nullable<bool> result = m_banWin->ShowDialog();
            m_banWin = nullptr;  m_banDuration = nullptr;  m_banCustom = nullptr;  m_banCustomRow = nullptr;  m_banReason = nullptr;  m_banUntil = nullptr;
            if (!result.HasValue || !result.Value) return;
        }
        catch (Exception^ ex)
        {
            m_banWin = nullptr;
            Say("Could not open the ban window: " + ex->Message);
            return;
        }

        String^ until = (m_banSeconds < 0) ? gcnew String("permanent") : DateTime::Now.AddSeconds((double)m_banSeconds).ToString("yyyy-MM-dd HH:mm");
        DbBrowser::Audit("Banned account " + account + " until " + until + ". Reason: " +
                         (String::IsNullOrEmpty(m_banReasonText) ? gcnew String("(none given)") : m_banReasonText));
        if (m_accStatus != nullptr) m_accStatus->Text = "Banning " + account + "...";
        // REPLACE keeps one freeze row per character; GroupID comes from the role.
        Send("ban", "REPLACE INTO " + Schema() + ".gm (GroupID, ID, Time) SELECT GroupID, RoleID, " + BanSqlTime(m_banSeconds) +
                    " FROM " + Schema() + ".`role` WHERE UserName = " + SqlStr(account) + " AND RoleDeleted = 0", true);
    }

    void PlayerAdmin::OnAccUnbanClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (String::IsNullOrEmpty(m_accName)) return;
        MessageBoxResult answer = MessageBox::Show(m_window, "Remove the ban from every character on '" + m_accName + "'?",
                                                   "Unban account", MessageBoxButton::YesNo, MessageBoxImage::Question);
        if (answer != MessageBoxResult::Yes) return;
        DbBrowser::Audit("Unbanned account " + m_accName);
        if (m_accStatus != nullptr) m_accStatus->Text = "Unbanning " + m_accName + "...";
        Send("unban", "DELETE FROM " + Schema() + ".gm WHERE ID IN (SELECT RoleID FROM " + Schema() + ".`role` WHERE UserName = " + SqlStr(m_accName) + ")", true);
    }

    // ---------------------------------------------------------------------------
    // character window
    // ---------------------------------------------------------------------------

    void PlayerAdmin::OnChrDoubleClick(Object^ /*sender*/, System::Windows::Input::MouseButtonEventArgs^ e)
    {
        DependencyObject^ node = dynamic_cast<DependencyObject^>(e->OriginalSource);
        while (node != nullptr && dynamic_cast<DataGridRow^>(node) == nullptr)
        {
            if (dynamic_cast<System::Windows::Media::Visual^>(node) != nullptr) node = System::Windows::Media::VisualTreeHelper::GetParent(node);
            else node = LogicalTreeHelper::GetParent(node);
        }
        DataGridRow^ gridRow = dynamic_cast<DataGridRow^>(node);   // header / empty area: ignore
        if (gridRow == nullptr) return;
        DataRowView^ row = dynamic_cast<DataRowView^>(gridRow->Item);
        if (row == nullptr) return;
        long long id = 0;
        if (Int64::TryParse(Cell(row, "RoleID"), id)) { OpenCharacter(id); e->Handled = true; }
    }

    void PlayerAdmin::OnChrKeyDown(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key != System::Windows::Input::Key::Enter || m_chrGrid == nullptr) return;
        DataRowView^ row = dynamic_cast<DataRowView^>(m_chrGrid->SelectedItem);
        long long id = 0;
        if (row != nullptr && Int64::TryParse(Cell(row, "RoleID"), id)) { OpenCharacter(id); e->Handled = true; }
    }

    void PlayerAdmin::OpenCharacter(long long roleId)
    {
        m_db->Configure(m_settings->DbHost, m_settings->DbPort, m_settings->DbUser, m_settings->DbPass);
        BrowserJob^ job = gcnew BrowserJob(m_db, m_window->Dispatcher, gcnew System::Action<BrowserResult^>(this, &PlayerAdmin::OnDone));
        job->Action = "query";
        // RoleData is binary: ask for it as hex so it survives the text-based result.
        job->Sql = "SELECT RoleID, RoleName, UserName, CreateTime, LoginTime, HEX(RoleData) AS RoleDataHex FROM " + Schema() +
                   ".`role` WHERE RoleID = " + roleId.ToString();
        job->MaxRows = 1;
        job->PostProcess = gcnew System::Action<BrowserResult^>(this, &PlayerAdmin::ParseCharacter);

        PlayerRequest^ request = gcnew PlayerRequest();
        request->Kind = "chardetail";
        request->Seq = 0;
        job->State = request;
        Say("Opening character " + roleId.ToString() + "...");
        job->Start();
    }

    // Worker thread, after the query: decode the blob so the UI thread only has to show it.
    void PlayerAdmin::ParseCharacter(BrowserResult^ r)
    {
        PlayerRequest^ request = dynamic_cast<PlayerRequest^>(r->State);
        if (request == nullptr) return;
        try
        {
            if (r->Table == nullptr || r->Table->Rows->Count == 0) throw gcnew InvalidOperationException("The character no longer exists.");
            DataRow^ row = r->Table->Rows[0];
            String^ hex = Convert::ToString(row["RoleDataHex"]);
            array<unsigned char>^ blob = gcnew array<unsigned char>(hex->Length / 2);
            for (int i = 0; i < blob->Length; ++i) blob[i] = Convert::ToByte(hex->Substring(i * 2, 2), 16);

            GameTables::EnsureLoaded(System::IO::Path::Combine(m_settings->ServersPath, "commonconfig\\setting"));
            request->Context = CharacterDetail::Parse(Convert::ToInt32(row["RoleID"]), Convert::ToString(row["RoleName"]),
                                                      Convert::ToString(row["UserName"]), Convert::ToString(row["CreateTime"]),
                                                      Convert::ToString(row["LoginTime"]), blob);
        }
        catch (Exception^ ex)
        {
            request->Context = ex->Message;
        }
    }

    void PlayerAdmin::ShowCharacterWindow(CharacterDetail^ detail)
    {
        try
        {
            String^ path = System::IO::Path::Combine(m_xamlRoot, "CharacterWindow.xaml");
            System::Windows::Markup::ParserContext^ context = gcnew System::Windows::Markup::ParserContext();
            context->BaseUri = gcnew Uri(path, UriKind::Absolute);
            System::IO::FileStream^ stream = gcnew System::IO::FileStream(path, System::IO::FileMode::Open, System::IO::FileAccess::Read, System::IO::FileShare::Read);
            Window^ win = nullptr;
            try { win = dynamic_cast<Window^>(System::Windows::Markup::XamlReader::Load(stream, context)); }
            finally { stream->Close(); }
            if (win == nullptr) throw gcnew InvalidOperationException("CharacterWindow.xaml: the root element must be a <Window>.");

            win->Owner = m_window;
            win->Title = detail->Name + " - character";
            safe_cast<TextBlock^>(win->FindName("ChTitle"))->Text = detail->Name;
            safe_cast<TextBlock^>(win->FindName("ChSub"))->Text =
                "Level " + detail->Level.ToString() + " " + detail->ClassName + "  |  account " + detail->Account +
                "  |  guild " + (detail->Guild->Length > 0 ? detail->Guild : gcnew String("none")) + "  |  role id " + detail->RoleId.ToString();

            safe_cast<DataGrid^>(win->FindName("OvGrid"))->ItemsSource = detail->Overview->DefaultView;
            safe_cast<DataGrid^>(win->FindName("CurGrid"))->ItemsSource = detail->Currencies->DefaultView;
            safe_cast<DataGrid^>(win->FindName("SkillGrid"))->ItemsSource = detail->Skills->DefaultView;
            safe_cast<DataGrid^>(win->FindName("HotbarGrid"))->ItemsSource = detail->Hotbar->DefaultView;
            safe_cast<DataGrid^>(win->FindName("EqGrid"))->ItemsSource = detail->Equipment->DefaultView;
            safe_cast<DataGrid^>(win->FindName("BagGrid"))->ItemsSource = detail->Bag->DefaultView;
            safe_cast<DataGrid^>(win->FindName("StoreGrid"))->ItemsSource = detail->Storage->DefaultView;
            safe_cast<DataGrid^>(win->FindName("OtherGrid"))->ItemsSource = detail->OtherItems->DefaultView;
            safe_cast<DataGrid^>(win->FindName("QAccGrid"))->ItemsSource = detail->AcceptedQuests->DefaultView;
            safe_cast<DataGrid^>(win->FindName("QDoneGrid"))->ItemsSource = detail->CompletedQuests->DefaultView;

            safe_cast<TabItem^>(win->FindName("TabEquipment"))->Header = "Equipment (" + detail->Equipment->Rows->Count.ToString() + ")";
            safe_cast<TabItem^>(win->FindName("TabBag"))->Header = "Bag (" + detail->Bag->Rows->Count.ToString() + ")";
            safe_cast<TabItem^>(win->FindName("TabStorage"))->Header = "Storage (" + detail->Storage->Rows->Count.ToString() + ")";
            safe_cast<TabItem^>(win->FindName("TabOther"))->Header = "Other items (" + detail->OtherItems->Rows->Count.ToString() + ")";
            safe_cast<TabItem^>(win->FindName("TabSkills"))->Header = "Skills (" + detail->Skills->Rows->Count.ToString() + ")";
            safe_cast<TabItem^>(win->FindName("TabQuests"))->Header = "Quests (" + detail->AcceptedQuests->Rows->Count.ToString() + " active)";
            safe_cast<TextBlock^>(win->FindName("QAccTitle"))->Text = "ACCEPTED (" + detail->AcceptedQuests->Rows->Count.ToString() + ")";
            safe_cast<TextBlock^>(win->FindName("QDoneTitle"))->Text = "COMPLETED (" + detail->CompletedQuests->Rows->Count.ToString() + ")";

            win->Show();
            Say("Opened " + detail->Name);
        }
        catch (Exception^ ex)
        {
            Say("Could not open the character window: " + ex->Message);
        }
    }
}