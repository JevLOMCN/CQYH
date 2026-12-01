#pragma once

// =============================================================================
// CQYHStudio - ServerDashboard  (Dashboard page)
//
//   * Status        servers running (process snapshot, worker thread) vs expected
//   * Statistics    accounts / characters / players online / guilds
//   * Class breakdown  live roles per class (every in-game class listed, zeros included)
//   * New roles     roles created per day over the last 7 days
// Deleted roles (RoleDeleted <> 0) are left out of every figure.
// All queries run on worker threads through DbBrowser/BrowserJob and are applied
// on the UI thread; the page refreshes itself every 15 seconds while it is open.
// =============================================================================

#include "StudioSettings.h"
#include "DbBrowser.h"
#include "ServerControl.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    // One bar row in the dashboard lists. Bound by the XAML DataTemplate: properties only.
    public ref class DashBar {
    public:
        property String^ Label;
        property String^ ValueText;
        property double  Fraction;     // 0..1
    };

    // Echoed back with each database answer.
    public ref class DashRequest {
    public:
        property String^ Kind;         // totals | classes | daily
        property int     Generation;
    };

    public ref class ServerDashboard {
    public:
        ServerDashboard(Window^ window, StudioSettings^ settings, DbBrowser^ browser,
                        System::Action<String^>^ status);

        void Show(FrameworkElement^ page);   // bind the page, load, start the 15 s refresh
        void Leave();                        // stop the timer and drop every control handle

    private:
        Window^                    m_window;
        StudioSettings^            m_settings;
        DbBrowser^                 m_db;
        System::Action<String^>^   m_status;
        ServerControl^             m_servers;
        System::Windows::Threading::DispatcherTimer^ m_timer;
        int                        m_generation;     // bumped on every refresh and on Leave; older answers are dropped
        bool                       m_snapshotBusy;
        int                        m_online;         // players online (from the db server log); -1 = unknown
        bool                       m_dbShown;        // an error was already reported for this refresh

        // ---- controls ----
        Button^    m_refresh;
        TextBlock^ m_updated;
        TextBlock^ m_statusText;  TextBlock^ m_statusSub;
        TextBlock^ m_accountsText;  TextBlock^ m_rolesText;  TextBlock^ m_onlineText;  TextBlock^ m_onlineSub;  TextBlock^ m_guildsText;
        ItemsControl^ m_groupList;  TextBlock^ m_groupEmpty;
        ItemsControl^ m_dailyList;  TextBlock^ m_dailyEmpty;

        static Object^ Named(FrameworkElement^ root, String^ name);
        static double  Num(Object^ value);
        static String^ Count(double value);        // 12,345
        void Refresh();
        void Send(String^ kind, String^ sql);
        String^ G();
        void StartSnapshot();
        void SnapshotWork(Object^ state);                          // thread pool
        void ApplySnapshot(List<ServerRow^>^ rows);                // UI thread
        void SetBrush(TextBlock^ target, String^ resourceKey);

        void ApplyTotals(System::Data::DataTable^ table);
        void ApplyClasses(System::Data::DataTable^ table);
        void ApplyBars(System::Data::DataTable^ table, ItemsControl^ list, TextBlock^ empty, String^ emptyText);

        void OnDone(BrowserResult^ result);
        void OnTick(Object^ sender, EventArgs^ e);
        void OnRefreshClick(Object^ sender, RoutedEventArgs^ e);
    };
}