#include "ServerDashboard.h"

namespace CQYHStudio {

    using namespace System::Data;
    using namespace System::Globalization;
    using namespace System::Threading;

    // ---------------------------------------------------------------------------
    // basics
    // ---------------------------------------------------------------------------

    ServerDashboard::ServerDashboard(Window^ window, StudioSettings^ settings, DbBrowser^ browser,
                                     System::Action<String^>^ status)
    {
        m_window     = window;
        m_settings   = settings;
        m_db         = browser;
        m_status     = status;
        m_servers    = gcnew ServerControl();
        m_generation = 0;
        m_snapshotBusy = false;
        m_online     = -1;
        m_dbShown    = false;
    }

    String^ ServerDashboard::G() { return DbBrowser::Quote(m_settings->GameSchema); }

    Object^ ServerDashboard::Named(FrameworkElement^ root, String^ name)
    {
        return (root == nullptr) ? nullptr : root->FindName(name);
    }

    double ServerDashboard::Num(Object^ value)
    {
        if (value == nullptr || value == DBNull::Value)
        {
            return 0.0;
        }
        double parsed = 0.0;
        String^ text = Convert::ToString(value, CultureInfo::InvariantCulture);
        if (Double::TryParse(text, NumberStyles::Float, CultureInfo::InvariantCulture, parsed))
        {
            return parsed;
        }
        return 0.0;
    }

    String^ ServerDashboard::Count(double value)
    {
        return String::Format(CultureInfo::CurrentCulture, "{0:N0}", value);
    }

    void ServerDashboard::SetBrush(TextBlock^ target, String^ resourceKey)
    {
        if (target == nullptr) return;
        Object^ brush = m_window->TryFindResource(resourceKey);
        System::Windows::Media::Brush^ typed = dynamic_cast<System::Windows::Media::Brush^>(brush);
        if (typed != nullptr)
        {
            target->Foreground = typed;
        }
    }

    // ---------------------------------------------------------------------------
    // page lifetime
    // ---------------------------------------------------------------------------

    void ServerDashboard::Show(FrameworkElement^ page)
    {
        Leave();

        m_refresh        = dynamic_cast<Button^>(Named(page, "DashRefreshButton"));
        m_updated        = dynamic_cast<TextBlock^>(Named(page, "DashUpdatedText"));
        m_statusText     = dynamic_cast<TextBlock^>(Named(page, "DashStatusText"));
        m_statusSub      = dynamic_cast<TextBlock^>(Named(page, "DashStatusSubText"));
        m_accountsText   = dynamic_cast<TextBlock^>(Named(page, "DashAccountsText"));
        m_rolesText      = dynamic_cast<TextBlock^>(Named(page, "DashRolesText"));
        m_guildsText     = dynamic_cast<TextBlock^>(Named(page, "DashGuildsText"));
        m_onlineText     = dynamic_cast<TextBlock^>(Named(page, "DashOnlineText"));
        m_onlineSub      = dynamic_cast<TextBlock^>(Named(page, "DashOnlineSubText"));
        m_groupList      = dynamic_cast<ItemsControl^>(Named(page, "DashGroupList"));
        m_groupEmpty     = dynamic_cast<TextBlock^>(Named(page, "DashGroupEmptyText"));
        m_dailyList      = dynamic_cast<ItemsControl^>(Named(page, "DashDailyList"));
        m_dailyEmpty     = dynamic_cast<TextBlock^>(Named(page, "DashDailyEmptyText"));

        if (m_refresh != nullptr) m_refresh->Click += gcnew RoutedEventHandler(this, &ServerDashboard::OnRefreshClick);

        m_timer = gcnew System::Windows::Threading::DispatcherTimer();
        m_timer->Interval = TimeSpan::FromSeconds(15.0);
        m_timer->Tick += gcnew EventHandler(this, &ServerDashboard::OnTick);
        m_timer->Start();

        Refresh();
    }

    void ServerDashboard::Leave()
    {
        ++m_generation;   // answers still on their way are stale now
        if (m_timer != nullptr)
        {
            m_timer->Stop();
            m_timer = nullptr;
        }
        m_refresh = nullptr;  m_updated = nullptr;
        m_statusText = nullptr;  m_statusSub = nullptr;
        m_accountsText = nullptr;  m_rolesText = nullptr;  m_guildsText = nullptr;  m_onlineText = nullptr;  m_onlineSub = nullptr;
        m_groupList = nullptr;  m_groupEmpty = nullptr;  m_dailyList = nullptr;  m_dailyEmpty = nullptr;
    }

    void ServerDashboard::OnTick(Object^ /*sender*/, EventArgs^ /*e*/) { Refresh(); }

    void ServerDashboard::OnRefreshClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/) { Refresh(); }

    // ---------------------------------------------------------------------------
    // loading
    // ---------------------------------------------------------------------------

    void ServerDashboard::Send(String^ kind, String^ sql)
    {
        BrowserJob^ job = gcnew BrowserJob(m_db, m_window->Dispatcher,
                                           gcnew System::Action<BrowserResult^>(this, &ServerDashboard::OnDone));
        job->Action = "query";
        job->Sql = sql;
        job->MaxRows = 2000;

        DashRequest^ request = gcnew DashRequest();
        request->Kind = kind;
        request->Generation = m_generation;
        job->Seq = m_generation;
        job->State = request;
        job->Start();
    }

    void ServerDashboard::Refresh()
    {
        if (m_statusText == nullptr)
        {
            return;   // page left
        }
        ++m_generation;
        m_dbShown = false;
        m_db->Configure(m_settings->DbHost, m_settings->DbPort, m_settings->DbUser, m_settings->DbPass);

        String^ g = G();
        Send("totals",
             "SELECT (SELECT COUNT(*) FROM " + g + ".`user`) AS Accounts,"
             " (SELECT COUNT(*) FROM " + g + ".`role` WHERE RoleDeleted = 0) AS Roles,"
             " (SELECT COUNT(*) FROM " + g + ".guild WHERE DeleteTime = '0000-00-00 00:00:00') AS Guilds");
        // Class is byte 79 of role.BaseData (ROLE_DB_BASE_DATA.byClass; the offset is the same in every base data version).
        Send("classes",
             "SELECT ASCII(SUBSTRING(BaseData, 79, 1)) AS ClassId, COUNT(*) AS N FROM " + g + ".`role` WHERE RoleDeleted = 0"
             " GROUP BY ClassId");
        Send("daily",
             "SELECT DATE_FORMAT(CreateTime, '%Y-%m-%d') AS Label, COUNT(*) AS N FROM " + g + ".`role`"
             " WHERE CreateTime >= DATE_SUB(CURDATE(), INTERVAL 6 DAY) GROUP BY Label ORDER BY Label");

        StartSnapshot();
        if (m_updated != nullptr)
        {
            m_updated->Text = "Updated " + DateTime::Now.ToString("HH:mm:ss");
        }
    }

    void ServerDashboard::OnDone(BrowserResult^ result)
    {
        DashRequest^ request = dynamic_cast<DashRequest^>(result->State);
        if (request == nullptr || request->Generation != m_generation || m_statusText == nullptr)
        {
            return;   // stale or the page was left
        }
        if (!result->Ok)
        {
            if (!m_dbShown && m_status != nullptr)
            {
                m_dbShown = true;
                m_status->Invoke("Dashboard: " + result->Error);
            }
            return;
        }
        if (String::Equals(request->Kind, "totals"))      ApplyTotals(result->Table);
        else if (String::Equals(request->Kind, "classes")) ApplyClasses(result->Table);
        else if (String::Equals(request->Kind, "daily"))  ApplyBars(result->Table, m_dailyList, m_dailyEmpty, "No characters created in the last 7 days.");
    }

    void ServerDashboard::ApplyTotals(DataTable^ table)
    {
        if (table->Rows->Count == 0) return;
        DataRow^ row = table->Rows[0];
        if (m_accountsText != nullptr) m_accountsText->Text = Count(Num(row["Accounts"]));
        if (m_rolesText != nullptr)    m_rolesText->Text    = Count(Num(row["Roles"]));
        if (m_guildsText != nullptr)   m_guildsText->Text   = Count(Num(row["Guilds"]));
    }

    // One bar per in-game class (CHAR_CLASS_TYPE in char_def.h), zero counts included.
    void ServerDashboard::ApplyClasses(DataTable^ table)
    {
        if (m_groupList == nullptr) return;
        array<String^>^ names = gcnew array<String^> { "Warrior", "Mage", "Rogue", "Archer", "Taoist", "Lancer", "Demon" };
        array<double>^ counts = gcnew array<double>(names->Length);
        double other = 0.0;
        for each (DataRow^ row in table->Rows)
        {
            int id = (int)Num(row["ClassId"]);
            if (id >= 0 && id < names->Length) counts[id] += Num(row["N"]);
            else other += Num(row["N"]);
        }
        double max = other;
        for each (double n in counts) if (n > max) max = n;

        List<DashBar^>^ bars = gcnew List<DashBar^>();
        for (int i = 0; i < names->Length; ++i)
        {
            DashBar^ bar = gcnew DashBar();
            bar->Label = names[i];
            bar->ValueText = Count(counts[i]);
            bar->Fraction = (max > 0.0) ? counts[i] / max : 0.0;
            bars->Add(bar);
        }
        if (other > 0.0)
        {
            DashBar^ bar = gcnew DashBar();
            bar->Label = "Unknown class";
            bar->ValueText = Count(other);
            bar->Fraction = other / max;
            bars->Add(bar);
        }
        m_groupList->ItemsSource = bars;
        if (m_groupEmpty != nullptr) m_groupEmpty->Visibility = System::Windows::Visibility::Collapsed;
    }

    void ServerDashboard::ApplyBars(DataTable^ table, ItemsControl^ list, TextBlock^ empty, String^ emptyText)
    {
        if (list == nullptr) return;
        double max = 0.0;
        for each (DataRow^ row in table->Rows)
        {
            double n = Num(row["N"]);
            if (n > max) max = n;
        }
        List<DashBar^>^ bars = gcnew List<DashBar^>();
        for each (DataRow^ row in table->Rows)
        {
            DashBar^ bar = gcnew DashBar();
            double n = Num(row["N"]);
            bar->Label = Convert::ToString(row["Label"]);
            bar->ValueText = Count(n);
            bar->Fraction = (max > 0.0) ? n / max : 0.0;
            bars->Add(bar);
        }
        list->ItemsSource = bars;
        if (empty != nullptr)
        {
            empty->Text = emptyText;
            empty->Visibility = (bars->Count == 0) ? System::Windows::Visibility::Visible : System::Windows::Visibility::Collapsed;
        }
    }

    // ---------------------------------------------------------------------------
    // server status (process snapshot)
    // ---------------------------------------------------------------------------

    void ServerDashboard::StartSnapshot()
    {
        if (m_snapshotBusy)
        {
            return;   // the previous (slow, WMI) snapshot is still running
        }
        m_snapshotBusy = true;
        m_servers->ServersPath = m_settings->ServersPath;
        m_servers->OptionalEnabled = m_settings->ServerOptionalEnabled;
        ThreadPool::QueueUserWorkItem(gcnew WaitCallback(this, &ServerDashboard::SnapshotWork));
    }

    void ServerDashboard::SnapshotWork(Object^ /*state*/)
    {
        List<ServerRow^>^ rows = nullptr;
        int online = -1;
        try
        {
            rows = m_servers->Snapshot();
            // The db server counts logged-in users; read its latest total from its own log.
            for each (ServerRow^ row in rows)
            {
                if (String::Equals(row->Name, "dbserver") && String::Equals(row->Status, "Running"))
                {
                    online = m_servers->OnlineCount(row->Pid);
                    break;
                }
                if (String::Equals(row->Name, "dbserver")) online = 0;   // db server down: nobody is online
            }
        }
        catch (Exception^)
        {
            rows = nullptr;
        }
        m_online = online;
        m_window->Dispatcher->BeginInvoke(System::Windows::Threading::DispatcherPriority::Normal,
                                          gcnew System::Action<List<ServerRow^>^>(this, &ServerDashboard::ApplySnapshot), rows);
    }

    void ServerDashboard::ApplySnapshot(List<ServerRow^>^ rows)
    {
        m_snapshotBusy = false;
        if (m_statusText == nullptr || m_statusSub == nullptr)
        {
            return;   // page left meanwhile
        }
        if (m_onlineText != nullptr)
        {
            m_onlineText->Text = (m_online < 0) ? gcnew String("--") : Count(m_online);
            if (m_onlineSub != nullptr)
            {
                m_onlineSub->Text = (m_online < 0) ? gcnew String("could not read the db server log") : gcnew String("logged in right now");
            }
        }
        if (rows == nullptr)
        {
            m_statusText->Text = "Unknown";
            m_statusSub->Text = "could not read the process list";
            SetBrush(m_statusText, "Brush.Warn");
            return;
        }

        int expected = 0;
        int running = 0;
        for each (ServerRow^ row in rows)
        {
            if (ServerControl::IsOptional(row->Index) && !m_settings->ServerOptionalEnabled)
            {
                continue;   // switched off: not expected to run
            }
            if (String::Equals(row->Status, "Not built", StringComparison::OrdinalIgnoreCase))
            {
                continue;
            }
            ++expected;
            if (String::Equals(row->Status, "Running", StringComparison::OrdinalIgnoreCase))
            {
                ++running;
            }
        }

        if (expected == 0)
        {
            m_statusText->Text = "No servers";
            m_statusSub->Text = "no built servers found - check Settings";
            SetBrush(m_statusText, "Brush.Warn");
        }
        else if (running == expected)
        {
            m_statusText->Text = "Online";
            m_statusSub->Text = String::Format("all {0} servers running", running);
            SetBrush(m_statusText, "Brush.Ok");
        }
        else if (running == 0)
        {
            m_statusText->Text = "Offline";
            m_statusSub->Text = String::Format("0 of {0} servers running", expected);
            SetBrush(m_statusText, "Brush.Error");
        }
        else
        {
            m_statusText->Text = "Partial";
            m_statusSub->Text = String::Format("{0} of {1} servers running", running, expected);
            SetBrush(m_statusText, "Brush.Warn");
        }
    }
}