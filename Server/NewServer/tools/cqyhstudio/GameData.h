#pragma once

// =============================================================================
// CQYHStudio - GameData  (Game Data page)
//
// Read-only browser over the server's tab-separated game tables
// (NewServer\bin\commonconfig\*.txt and commonconfig\setting\*.txt): items,
// equipment, skills, quests, achievements, maps, NPCs, mounts, drops, ...
// Every table is a header row, an optional scope row (Both/Client/Server) and the data
// rows. Any table in the folders can be opened; the common ones are listed first
// under friendly names. A table is parsed once on a worker thread and cached;
// searching filters every cell (case-insensitive). Double-click (or Enter) a row
// to see every field of it, including the many columns the grid cannot fit.
// =============================================================================

#include "StudioSettings.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    // One parsed table (immutable after loading, shared between threads).
    public ref class GdTable {
    public:
        String^                        Name;
        String^                        Path;
        array<String^>^                Columns;    // raw header names
        List<array<String^>^>^         Rows;
        array<bool>^                   Numeric;    // column holds only integers -> sorts numerically
        List<int>^                     Lines;      // 0-based file line of each row (for saving edits)
    };

    // A load/search request travelling to the worker thread and back.
    public ref class GdRequest {
    public:
        int                            Seq;
        String^                        Path;
        String^                        Label;
        String^                        Search;
        GdTable^                       Table;      // result
        System::Data::DataTable^       Data;       // result (matching rows, capped)
        int                            Matches;
        String^                        Error;
        double                         Ms;
    };

    // Row window: edit field values and write them back to the table's .txt (a .bak copy is made once).
    public ref class GdEditor {
    public:
        GdEditor(GdTable^ table, int line, System::Data::DataTable^ fields, TextBlock^ message, System::Action^ refresh);
        void OnGenerating(Object^ sender, DataGridAutoGeneratingColumnEventArgs^ e);
        void Save(Object^ sender, RoutedEventArgs^ e);
        void Duplicate(Object^ sender, RoutedEventArgs^ e);
    private:
        GdTable^                  m_table;
        int                       m_line;
        System::Data::DataTable^  m_fields;
        TextBlock^                m_message;
        System::Action^           m_refresh;
        array<String^>^           m_original;
        static String^ Clean(String^ value);
        void Rewrite(bool duplicate);
    };

    // "Copy GM command" button: puts the Lua command text on the clipboard.
    public ref class GdCopy {
    public:
        GdCopy(String^ command, TextBlock^ message) { m_command = command; m_message = message; }
        void Click(Object^ sender, RoutedEventArgs^ e);
    private:
        String^ m_command; TextBlock^ m_message;
    };

    // Lua script tab of an NPC row: edit the AI script and save it (keeps the file's BOM).
    public ref class GdScriptEditor {
    public:
        GdScriptEditor(String^ path, TextBox^ box, TextBlock^ message) { m_path = path; m_box = box; m_message = message; }
        void Save(Object^ sender, RoutedEventArgs^ e);
    private:
        String^ m_path; TextBox^ m_box; TextBlock^ m_message;
    };

    // "Hide empty fields" check box of the row window.
    public ref class GdFilter {
    public:
        GdFilter(System::Data::DataView^ view) { m_view = view; }
        void On(Object^, RoutedEventArgs^)  { m_view->RowFilter = "Value <> ''"; }
        void Off(Object^, RoutedEventArgs^) { m_view->RowFilter = String::Empty; }
    private:
        System::Data::DataView^ m_view;
    };

    public ref class GameDataBrowser {
    public:
        GameDataBrowser(Window^ window, StudioSettings^ settings, System::Action<String^>^ status);

        void Show(FrameworkElement^ page);

    private:
        Window^                        m_window;
        StudioSettings^                m_settings;
        System::Action<String^>^       m_status;
        Dictionary<String^, GdTable^>^ m_cache;      // key: full path
        Object^                        m_lock;
        int                            m_seq;
        String^                        m_path;       // table currently shown
        String^                        m_label;
        List<GdEditor^>^               m_editors;    // keeps open row windows' editors alive

        ListBox^   m_list;  TextBox^ m_search;  Button^ m_searchButton;  DataGrid^ m_grid;
        TextBlock^ m_title;  TextBlock^ m_count;  TextBlock^ m_statusText;

        void Say(String^ text);
        void Fill();                                  // table list
        void Start();                                 // load / search the selected table
        void Work(Object^ state);                     // worker thread
        void Done(GdRequest^ request);                // UI thread
        GdTable^ Parse(String^ path);
        void OnListChanged(Object^ sender, SelectionChangedEventArgs^ e);
        void OnSearchClick(Object^ sender, RoutedEventArgs^ e);
        void OnSearchKey(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnGridDouble(Object^ sender, System::Windows::Input::MouseButtonEventArgs^ e);
        void OnGridKey(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void ShowRow(System::Data::DataRowView^ row);
        void OnGridGenerating(Object^ sender, DataGridAutoGeneratingColumnEventArgs^ e);
        void Reload();
        void OnCopyPageClick(Object^ sender, RoutedEventArgs^ e);
        Button^ m_copyButton;
        static List<String^>^ GmCommands(String^ fileName, System::Data::DataRow^ row);   // "label|command" pairs
        GdTable^ GetTable(String^ file);                 // by file name; loaded on demand (UI thread ok)
        void AddNpcTabs(TabControl^ tabs, System::Data::DataTable^ fields);
        static int Col(GdTable^ t, String^ name);
    };
}
