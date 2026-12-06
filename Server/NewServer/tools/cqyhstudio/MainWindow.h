#pragma once

// =============================================================================
// CQYHStudio - MainWindow  (C++/CLI + WPF, runtime-loaded XAML)
//
// Internal admin tool for managing everything server side for CQYH (Chuan Yong) (servers,
// accounts, characters, items/mail, game data, database, logs). This file is
// the application shell: a left navigation list, a page host, and a status bar.
//
// HOW THE UI IS BUILT
//   A vcxproj has no XAML->BAML compile step, so none of the XAML is compiled
//   into the exe. Instead every .xaml file lives in a "Xaml" folder next to the
//   executable (copied there by the post-build event) and is parsed at runtime
//   with System::Windows::Markup::XamlReader. Consequences:
//     * The XAML must NOT carry x:Class or Click="..."-style event attributes.
//       Controls get an x:Name, this class looks them up with FindName() and
//       wires the events in C++.
//     * Xaml\Theme.xaml (a ResourceDictionary) is merged into the Application
//       resources BEFORE the window is parsed, so {StaticResource ...} keys in
//       MainWindow.xaml and in the pages resolve.
//     * Pages are UserControls in Xaml\Pages\. The nav ListBox items carry the
//       page file name in their Tag; selecting one parses that file and drops
//       the result into ContentHost. Edit a page, press F5 in the app (or the
//       "Reload UI" button) and it is re-read from disk - no rebuild needed.
//
// C++/CLI CONSTRAINTS (same rules as the other C++/CLI tools)
//   * Native aggregate types (std::wstring, the native ToolConfig, ...) are
//     never ref class members - only transient locals. Settings live in the
//     managed StudioSettings mirror.
//   * Event handlers are named member functions bound with gcnew delegates.
//     C++/CLI cannot turn a lambda that captures managed handles into a
//     delegate, so per-operation state goes in fields, not captures.
//   * <Windows.h> is deliberately not included here (IServiceProvider clash
//     with `using namespace System`), and System::Windows::Shapes is never
//     brought in with `using` because its Path would clash with System::IO::Path.
// =============================================================================

#include "StudioSettings.h"
#include "ServerControl.h"
#include "DbBridge.h"
#include "DbBrowser.h"
#include "PlayerAdmin.h"
#include "GameData.h"
#include "GmPanel.h"
#include "ClientPanel.h"
#include "ServerDashboard.h"
#include "StudioLog.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::IO;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    public ref class MainWindow {
    public:
        MainWindow();

        // The WPF Window to hand to Application::Run().
        Window^ GetWindow();

    private:
        // ---- paths / settings ------------------------------------------------
        String^            m_configPath;
        String^            m_xamlRoot;
        StudioSettings^    m_settings;

        // ---- shell controls (from Xaml\MainWindow.xaml) ------------------------
        Window^            m_window;
        ListBox^           m_navList;
        ContentControl^    m_contentHost;
        TextBlock^         m_pageTitle;
        TextBlock^         m_statusText;
        TextBlock^         m_dbStatusText;
        Button^            m_reloadXamlButton;
        Button^            m_aboutButton;

        // ---- runtime state ---------------------------------------------------
        ResourceDictionary^ m_theme;            // merged Theme.xaml (swapped on reload)
        String^             m_currentPageFile;  // e.g. "Dashboard.xaml"
        String^             m_currentPageTitle;
        FrameworkElement^   m_currentPage;      // root of the loaded page (nullptr on load error)

        // ---- startup helpers -------------------------------------------------
        static String^ DetectServersPath(String^ startDir);
        String^  ResolveXamlRoot();
        String^  XamlPath(String^ relative);
        Object^  LoadXamlObject(String^ relative);
        static Object^ FindRequired(FrameworkElement^ root, String^ name);
        static Object^ FindOptional(FrameworkElement^ root, String^ name);
        void     LoadTheme();
        void     BindControls();
        void     WireEvents();
        void     RestoreWindowState();
        void     SelectInitialSection();

        // ---- navigation / pages ----------------------------------------------
        void     NavigateTo(String^ pageFile, String^ title);
        void     ShowLoadError(String^ pageFile, Exception^ ex);
        void     ReloadUi();
        void     PopulateSettingsPage(FrameworkElement^ page);
        void     PopulateDashboardPage(FrameworkElement^ page);

        // ---- misc helpers ----------------------------------------------------
        void     OnGdAutoGeneratingColumn(Object^ sender, DataGridAutoGeneratingColumnEventArgs^ e);
        void     UpdateDbStatus();
        void     SetStatus(String^ text);
        String^  DbSummary();
        static String^ AppVersion();
        int      CountServerFolders();

        // ---- event handlers --------------------------------------------------
        void OnNavSelectionChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnReloadXamlClick(Object^ sender, RoutedEventArgs^ e);
        void OnAboutClick(Object^ sender, RoutedEventArgs^ e);
        void OnWindowKeyDown(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnWindowClosing(Object^ sender, System::ComponentModel::CancelEventArgs^ e);
        void OnBrowseServersClick(Object^ sender, RoutedEventArgs^ e);
        void OnBrowseClientClick(Object^ sender, RoutedEventArgs^ e);
        void SaveSettingsFile();
        void OnSaveSettingsClick(Object^ sender, RoutedEventArgs^ e);

        // ---- Accounts page (PlayerAdmin) / Dashboard -----------------------------------
        PlayerAdmin^ m_players;
        GameDataBrowser^ m_gameData;   // Game Data page
        GmPanel^         m_gm;         // GM Commands page
        ClientPanel^     m_client;     // Client page (launcher)
        ServerDashboard^ m_dashboard;   // Dashboard page: server status + database totals
        String^      m_pendingCharSearch;   // set by Accounts (double-click a character), consumed by the Characters page
        void EnsurePlayers();
        void NavigateToPage(String^ pageTag, String^ search);

        // ---- Database browser page (Xaml\Pages\DatabaseBrowser.xaml) ----------------
        DbBrowser^                  m_browser;
        List<BrowseNode^>^          m_brSchemas;      // cached catalog (null = not loaded)
        BrowseNode^                 m_brSelected;
        int                         m_brOffset;
        int                         m_brSeqCatalog, m_brSeqData, m_brSeqCols, m_brSeqIdx, m_brSeqDdl;   // newest request per kind
        bool                        m_brSuppress;     // true while the tree is rebuilt
        TreeView^   m_brTree;  TextBox^ m_brFilter;  Button^ m_brRefresh;
        TextBlock^  m_brTitle;  TextBlock^ m_brInfo;  TextBlock^ m_brStatus;  TextBlock^ m_brPageText;
        TabControl^ m_brTabs;
        DataGrid^   m_brData;  DataGrid^ m_brCols;  DataGrid^ m_brIdx;
        TextBox^    m_brDdl;
        Button^     m_brPrev;  Button^ m_brNext;  Button^ m_brCopyDdl;

        void PopulateBrowserPage(FrameworkElement^ page);
        void ClearBrowserHandles();
        void StartBrowserJob(String^ action, BrowseNode^ node, int offset);
        void OnBrowserDone(BrowserResult^ result);
        void BuildBrowserTree();
        void SelectBrowserNode(BrowseNode^ node);
        void OnBrTreeSelected(Object^ sender, RoutedPropertyChangedEventArgs<Object^>^ e);
        void OnBrFilterChanged(Object^ sender, TextChangedEventArgs^ e);
        void OnBrRefreshClick(Object^ sender, RoutedEventArgs^ e);
        void OnBrPrevClick(Object^ sender, RoutedEventArgs^ e);
        void OnBrNextClick(Object^ sender, RoutedEventArgs^ e);
        void OnBrCopyDdlClick(Object^ sender, RoutedEventArgs^ e);
        void OnBrCellEditEnding(Object^ sender, DataGridCellEditEndingEventArgs^ e);   // inline edit -> UPDATE
        List<String^>^                    m_brPk;        // primary key columns of the open table
        bool                              m_brColsKnown; // true once the column info for the open table arrived
        Dictionary<int, BrowserEdit^>^    m_brPending;   // exec request number -> the edit, for reverting on failure
        int                               m_brSeqExec;

        // ---- Database connection + Database page (Xaml\Pages\Database.xaml) --------
        DbBridge^   m_db;
        bool        m_dbBusy;
        String^     m_dbAction;      // "test" | "query"
        String^     m_dbHost;  int m_dbPort;  String^ m_dbUser;  String^ m_dbPass;  String^ m_dbSchema;   // connection used by the worker
        String^     m_dbSql;
        bool        m_dbOk;
        String^     m_dbMessage;     // server version (test ok), or the error text
        System::Data::DataTable^ m_dbTable;
        bool        m_dbTruncated;  long long m_dbAffected;  double m_dbMs;
        String^     m_dbState;       // text after the DB summary in the header
        TextBox^    m_dbSqlBox;  Button^ m_dbRunButton;  Button^ m_dbClearButton;  DataGrid^ m_dbGrid;  TextBlock^ m_dbStatus;

        // Run Script page: schema the script runs against + the list from SHOW DATABASES.
        String^     m_dbRunSchema;
        System::Collections::Generic::List<String^>^ m_dbSchemas;
        ComboBox^   m_dbSchemaBox;  Button^ m_dbSchemaRefresh;
        bool        m_dbSuppressSchema;
        void FillSchemaBox();
        void OnDbSchemaChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnDbSchemaRefreshClick(Object^ sender, RoutedEventArgs^ e);

        void LoadDbParamsFromSettings();
        void StartDbTask(String^ action);
        void DbWorker();
        void OnDbWorkerDone();
        void PopulateDatabasePage(FrameworkElement^ page);
        void ClearDatabaseHandles();
        void OnDbRunClick(Object^ sender, RoutedEventArgs^ e);
        void OnDbClearClick(Object^ sender, RoutedEventArgs^ e);
        void OnDbSqlKeyDown(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnTestDbClick(Object^ sender, RoutedEventArgs^ e);

        // ---- Servers page (Xaml\Pages\Servers.xaml) -----------------------------
        ServerControl^                     m_servers;
        System::Windows::Threading::DispatcherTimer^ m_srvTimer;
        bool                               m_srvBusy;          // a worker is running
        String^                            m_srvAction;        // "" refresh | "start" | "stop" | "restart"
        array<int>^                        m_srvIndexes;
        String^                            m_srvResult;
        List<ServerRow^>^                  m_srvSnapshot;
        DataGrid^   m_srvGrid;
        TextBlock^  m_srvStatusText;
        Button^     m_srvConfig;
        void OnSrvConfigClick(Object^ sender, RoutedEventArgs^ e);
        ComboBox^   m_srvLaunchMode;
        ComboBox^   m_srvBuild;
        CheckBox^   m_srvOptional;
        void OnSrvOptionalChanged(Object^ sender, RoutedEventArgs^ e);
        void OnSrvLaunchModeChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnSrvBuildChanged(Object^ sender, SelectionChangedEventArgs^ e);
        Button^     m_srvStartAll;  Button^ m_srvStopAll;  Button^ m_srvStart;  Button^ m_srvStop;  Button^ m_srvRestart;  Button^ m_srvRefresh;

        // Log panel under the grid: tail of the selected server's newest log file.
        TextBox^    m_srvLogBox;
        TextBlock^  m_srvLogTitle;
        CheckBox^   m_srvLogFollow;
        Button^     m_srvLogOpenFile;  Button^ m_srvLogOpenFolder;
        int         m_srvLogIndex;          // server index shown, -1 = none
        String^     m_srvLogFile;           // file currently shown
        long long   m_srvLogStamp;          // length + write time of what is shown (skip identical reloads)
        bool        m_srvSuppressSel;       // true while the grid rows are being rebuilt

        void RefreshServerLog(bool force);
        void OnSrvSelectionChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnSrvLogOpenFileClick(Object^ sender, RoutedEventArgs^ e);
        void OnSrvLogOpenFolderClick(Object^ sender, RoutedEventArgs^ e);

        void PopulateServersPage(FrameworkElement^ page);
        void ClearServersHandles();                  // stops the timer, nulls handles (called on every navigation)
        void StartServerWorker(String^ action, array<int>^ indexes);
        void ServerWorker();                         // worker thread: optional action, then a fresh snapshot
        void OnServerWorkerDone();                   // UI thread
        void OnSrvTimerTick(Object^ sender, EventArgs^ e);
        void OnSrvStartAllClick(Object^ sender, RoutedEventArgs^ e);
        void OnSrvStopAllClick(Object^ sender, RoutedEventArgs^ e);
        void OnSrvSelectedClick(Object^ sender, RoutedEventArgs^ e);   // Start/Stop/Restart Selected (by sender)
        void OnSrvRefreshClick(Object^ sender, RoutedEventArgs^ e);
        array<int>^ SelectedServerIndexes();
    };
}
