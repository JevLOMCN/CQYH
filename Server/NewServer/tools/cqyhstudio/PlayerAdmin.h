#pragma once

// =============================================================================
// CQYHStudio - PlayerAdmin  (Accounts page)
//
// Read-only roster over the game database (schema cqyh_name by default):
//   Accounts   user table (account, registration time, yuanbao balance) with the
//              number of live roles and the last login, search by account name,
//              account index or role name, sortable.
//   Roles      selecting an account lists its roles (role table, deleted ones
//              included and marked).
// Passwords are never read or shown. Player state (BaseData / RoleData) is a
// packed blob owned by the game server, so roles are not edited here.
//
// All database work runs on worker threads through DbBrowser/BrowserJob and comes
// back on the UI thread in OnDone.
// =============================================================================

#include "StudioSettings.h"
#include "DbBrowser.h"
#include "CharacterData.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    // Carried through a BrowserJob so OnDone knows what an answer is for.
    public ref class PlayerRequest {
    public:
        property String^ Kind;      // accounts | roles | chars | delroles | deluser
        property int     Seq;
        property Object^ Context;   // chardetail: the decoded CharacterDetail (or an error string), set on the worker thread
    };

    public ref class PlayerAdmin {
    public:
        // status(text) writes to the main status bar.
        // navigate(pageTag, search) switches page (double-click a character on Accounts -> Characters filtered to it).
        PlayerAdmin(Window^ window, StudioSettings^ settings, DbBrowser^ browser, System::Action<String^>^ status,
                    System::Action<String^, String^>^ navigate, String^ xamlRoot);

        void ShowAccounts(FrameworkElement^ page);
        void ShowCharacters(FrameworkElement^ page, String^ presetSearch);
        void Leave();   // drop all page control handles (called on every navigation)

    private:
        Window^                                   m_window;
        StudioSettings^                           m_settings;
        DbBrowser^                                m_db;
        System::Action<String^>^                  m_status;
        System::Action<String^, String^>^         m_navigate;
        String^                                   m_xamlRoot;
        bool                                      m_pendingDeleted;   // tick "Show deleted" for the next Characters load
        Dictionary<String^, int>^                 m_seq;       // newest request number per kind

        TextBox^   m_accSearch;  ComboBox^ m_accSort;  Button^ m_accSearchButton;  Button^ m_accRefresh;
        TextBlock^ m_accCount;  TextBlock^ m_accStatus;  TextBlock^ m_accTitle;  TextBlock^ m_accMeta;
        DataGrid^  m_accGrid;  DataGrid^ m_accRoles;
        String^    m_accName;       // selected account name ("" = none)
        long long  m_accIndex;      // its user.Index (0 = none)
        int        m_accRoleCount;  // characters of the selected account, deleted ones included
        Button^    m_accDelete;  Button^ m_accBan;  Button^ m_accUnban;

        // ban dialog (Xaml\BanWindow.xaml), alive only while it is open
        Window^    m_banWin;  ComboBox^ m_banDuration;  TextBox^ m_banCustom;  TextBox^ m_banReason;
        FrameworkElement^ m_banCustomRow;  TextBlock^ m_banUntil;
        long long  m_banSeconds;   // chosen duration; -1 = permanent
        String^    m_banReasonText;

        TextBox^   m_chrSearch;  ComboBox^ m_chrSort;  CheckBox^ m_chrDeleted;  Button^ m_chrSearchButton;  Button^ m_chrRefresh;
        TextBlock^ m_chrCount;  TextBlock^ m_chrStatus;  DataGrid^ m_chrGrid;

        String^ Schema();   // quoted game schema
        static Object^ Req(FrameworkElement^ root, String^ name);
        static String^ SqlStr(String^ value);        // 'escaped'
        static String^ LikeStr(String^ value);       // '%escaped%' for LIKE
        static String^ Cell(System::Data::DataRowView^ row, String^ column);
        void Say(String^ text);
        void Send(String^ kind, String^ sql);
        void Send(String^ kind, String^ sql, bool isExec);
        void OnDone(BrowserResult^ result);

        void LoadAccounts();
        void LoadRoles(String^ userName);
        void LoadCharacters();
        void OpenCharacter(long long roleId);
        void ParseCharacter(BrowserResult^ result);          // worker thread (BrowserJob post-process)
        void ShowCharacterWindow(CharacterDetail^ detail);
        void OnChrKeyDown(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnChrDoubleClick(Object^ sender, System::Windows::Input::MouseButtonEventArgs^ e);
        void OnChrSearchClick(Object^ sender, RoutedEventArgs^ e);
        void OnChrSearchKey(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnChrSortChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnChrOptionChanged(Object^ sender, RoutedEventArgs^ e);
        void OnRoleDoubleClick(Object^ sender, System::Windows::Input::MouseButtonEventArgs^ e);
        void OnAccBanClick(Object^ sender, RoutedEventArgs^ e);
        void OnAccUnbanClick(Object^ sender, RoutedEventArgs^ e);
        void OnBanDurationChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnBanCustomChanged(Object^ sender, TextChangedEventArgs^ e);
        void OnBanOkClick(Object^ sender, RoutedEventArgs^ e);
        void OnBanCancelClick(Object^ sender, RoutedEventArgs^ e);
        void UpdateBanPreview();
        bool ReadBanDuration(long long% seconds);   // false = invalid input (message shown)
        void OnAccDeleteClick(Object^ sender, RoutedEventArgs^ e);
        void OnAccSearchClick(Object^ sender, RoutedEventArgs^ e);
        void OnAccSearchKey(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnAccSortChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnAccSelected(Object^ sender, SelectionChangedEventArgs^ e);
    };
}