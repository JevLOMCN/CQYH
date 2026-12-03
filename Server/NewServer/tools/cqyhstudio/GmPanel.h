#pragma once

// =============================================================================
// CQYHStudio - GmPanel  (GM page)
//
// Lists the in-game GM commands parsed from commonconfig\script\include\command_table.lua
// (name, server, Lua function, usage text), groups them, and sends them the way a GM does:
// the game client's own console (".<command> <args>"). Studio brings the MMOGame window to
// the front, presses the console key, types the text and presses Enter - nothing is sent to
// the server directly. Quick controls cover the commands that act on the world rather than
// a character (weather, drop/EXP rate, announcements).
// =============================================================================

#include "StudioSettings.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    public ref class GmPanel {
    public:
        GmPanel(Window^ window, StudioSettings^ settings, System::Action<String^>^ status);
        void Show(FrameworkElement^ page);

    private:
        Window^                  m_window;
        StudioSettings^          m_settings;
        System::Action<String^>^ m_status;
        System::Data::DataTable^ m_table;
        System::Data::DataView^  m_view;
        String^                  m_group;
        bool                     m_loaded;

        ListBox^ m_groups;  TextBox^ m_search;  DataGrid^ m_grid;  TextBlock^ m_statusText;  TextBlock^ m_count;
        TextBlock^ m_usage;  TextBlock^ m_preview;  TextBlock^ m_params;  TextBox^ m_args;  TextBox^ m_key;
        ComboBox^ m_weather;  TextBox^ m_weatherSeconds;  TextBox^ m_dropRate;  TextBox^ m_expRate;  TextBox^ m_announce;

        void Say(String^ text);
        void Load();
        void Refilter();
        String^ Selected();                 // "name" of the selected command, or nullptr
        void UpdatePreview();
        bool Send(String^ command);         // command without the leading dot

        void OnGroup(Object^ sender, SelectionChangedEventArgs^ e);
        void OnSearch(Object^ sender, TextChangedEventArgs^ e);
        void OnRow(Object^ sender, SelectionChangedEventArgs^ e);
        void OnArgs(Object^ sender, TextChangedEventArgs^ e);
        void OnArgsKey(Object^ sender, System::Windows::Input::KeyEventArgs^ e);
        void OnSendClick(Object^ sender, RoutedEventArgs^ e);
        void OnCopyClick(Object^ sender, RoutedEventArgs^ e);
        void OnGridDouble(Object^ sender, System::Windows::Input::MouseButtonEventArgs^ e);
        void OnWeatherClick(Object^ sender, RoutedEventArgs^ e);
        void OnDropClick(Object^ sender, RoutedEventArgs^ e);
        void OnExpClick(Object^ sender, RoutedEventArgs^ e);
        void OnAnnounceClick(Object^ sender, RoutedEventArgs^ e);
    };
}
