#pragma once

// =============================================================================
// CQYHStudio - ClientPanel  (Client page)
//
// Launches the UE3 game client (MMOGame.exe) with chosen options: architecture, configuration
// (Release / Debug / Shipping), renderer (DX11 / DX9), window mode, resolution, log console,
// the server to connect to (-ip=area,group,ip,port,ip,port,name) and free-form extra arguments.
// The client folder (Client\client\UE3) is a setting, next to the servers path.
//
// Exe names follow the UE3 build output:
//   Release  Binaries\<arch>\MMOGame.exe
//   Debug    Binaries\<arch>\MMOGame-<arch>-Debug.exe
//   Shipping Binaries\<arch>\MMOGame-<arch>-Shipping.exe
// =============================================================================

#include "StudioSettings.h"

namespace CQYHStudio {

    using namespace System;
    using namespace System::Collections::Generic;
    using namespace System::Windows;
    using namespace System::Windows::Controls;

    public ref class ClientPanel {
    public:
        // `save` persists the settings file (called after a launch and when options change).
        ClientPanel(Window^ window, StudioSettings^ settings, System::Action<String^>^ status, System::Action^ save);
        void Show(FrameworkElement^ page);

        // Walks up from startDir looking for Client\client\UE3 (the folder holding Binaries and MMOGame).
        static String^ DetectClientPath(String^ startDir);

    private:
        Window^                  m_window;
        StudioSettings^          m_settings;
        System::Action<String^>^ m_status;
        System::Action^          m_save;
        System::Diagnostics::Process^ m_process;
        bool                     m_loading;

        ComboBox^ m_arch;  ComboBox^ m_config;  ComboBox^ m_renderer;  ComboBox^ m_windowMode;  ComboBox^ m_resPreset;
        TextBox^  m_resX;  TextBox^  m_resY;  TextBox^ m_host;  TextBox^ m_port;  TextBox^ m_area;  TextBox^ m_group;
        TextBox^  m_serverName;  TextBox^ m_extra;  TextBox^ m_command;
        CheckBox^ m_noVSync;  CheckBox^ m_noSplash;  CheckBox^ m_connect;  CheckBox^ m_showLog;  CheckBox^ m_sdot;
        TextBlock^ m_pathText;  TextBlock^ m_exeText;  TextBlock^ m_statusText;
        Button^   m_launch;  Button^ m_stop;

        void Say(String^ text);
        String^ ExePath();                        // full path for the current architecture + configuration
        String^ BuildArguments();
        void ReadControls();                      // controls -> settings
        void Refresh();                           // preview, exe status, button state
        void SyncPreset();
        bool ClientRunning();

        void OnChanged(Object^ sender, RoutedEventArgs^ e);
        void OnSelection(Object^ sender, SelectionChangedEventArgs^ e);
        void OnText(Object^ sender, TextChangedEventArgs^ e);
        void OnPreset(Object^ sender, SelectionChangedEventArgs^ e);
        void OnLaunchClick(Object^ sender, RoutedEventArgs^ e);
        void OnStopClick(Object^ sender, RoutedEventArgs^ e);
        void OnCopyClick(Object^ sender, RoutedEventArgs^ e);
        void OnFolderClick(Object^ sender, RoutedEventArgs^ e);
        void OnLogClick(Object^ sender, RoutedEventArgs^ e);
    };
}
