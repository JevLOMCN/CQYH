#include "ClientPanel.h"
#include "StudioLog.h"

namespace CQYHStudio {

    using namespace System::IO;
    using namespace System::Text;
    using namespace System::Diagnostics;

    static array<String^>^ ResolutionPresets()
    {
        return gcnew array<String^> { "Game default", "1280 x 720", "1600 x 900", "1920 x 1080", "2560 x 1440", "3840 x 2160", "Custom" };
    }

    ClientPanel::ClientPanel(Window^ window, StudioSettings^ settings, System::Action<String^>^ status, System::Action^ save)
    {
        m_window   = window;
        m_settings = settings;
        m_status   = status;
        m_save     = save;
        m_loading  = false;
    }

    void ClientPanel::Say(String^ text)
    {
        if (m_statusText != nullptr) m_statusText->Text = text;
        if (m_status != nullptr) m_status(text);
    }

    // Looks for "<dir>\Client\client\UE3" (or "<dir>\client\UE3" / "<dir>\UE3") walking up from startDir.
    String^ ClientPanel::DetectClientPath(String^ startDir)
    {
        try
        {
            DirectoryInfo^ dir = gcnew DirectoryInfo(startDir);
            for (int level = 0; level < 12 && dir != nullptr; ++level)
            {
                for each (String^ rel in gcnew array<String^> { "Client\\client\\UE3", "client\\UE3", "UE3" })
                {
                    String^ candidate = Path::Combine(dir->FullName, rel);
                    if (Directory::Exists(Path::Combine(candidate, "Binaries")) && Directory::Exists(Path::Combine(candidate, "MMOGame")))
                    {
                        return candidate;
                    }
                }
                dir = dir->Parent;
            }
        }
        catch (Exception^)
        {
            // Best-effort detection only.
        }
        return String::Empty;
    }

    String^ ClientPanel::ExePath()
    {
        if (String::IsNullOrWhiteSpace(m_settings->ClientPath)) return nullptr;
        String^ arch = String::Equals(m_settings->ClientArch, "Win32", StringComparison::OrdinalIgnoreCase) ? "Win32" : "Win64";
        String^ name;
        if (String::Equals(m_settings->ClientConfig, "Debug", StringComparison::OrdinalIgnoreCase))         name = "MMOGame-" + arch + "-Debug.exe";
        else if (String::Equals(m_settings->ClientConfig, "Shipping", StringComparison::OrdinalIgnoreCase)) name = "MMOGame-" + arch + "-Shipping.exe";
        else                                                                                                 name = "MMOGame.exe";
        return Path::Combine(Path::Combine(Path::Combine(m_settings->ClientPath, "Binaries"), arch), name);
    }

    String^ ClientPanel::BuildArguments()
    {
        List<String^>^ a = gcnew List<String^>();

        if (m_settings->ClientSdot)    a->Add("-sdot");
        if (m_settings->ClientShowLog) a->Add("-log");
        if (m_settings->ClientNoSplash) a->Add("-nosplash");
        if (m_settings->ClientNoVSync)  a->Add("-novsync");

        if (String::Equals(m_settings->ClientRenderer, "dx11", StringComparison::OrdinalIgnoreCase))     a->Add("-dx11");
        else if (String::Equals(m_settings->ClientRenderer, "dx9", StringComparison::OrdinalIgnoreCase)) a->Add("-dx9");

        if (String::Equals(m_settings->ClientWindowMode, "windowed", StringComparison::OrdinalIgnoreCase))        a->Add("-windowed");
        else if (String::Equals(m_settings->ClientWindowMode, "fullscreen", StringComparison::OrdinalIgnoreCase)) a->Add("-fullscreen");

        if (m_settings->ClientResX > 0 && m_settings->ClientResY > 0)
        {
            a->Add("-ResX=" + m_settings->ClientResX.ToString());
            a->Add("-ResY=" + m_settings->ClientResY.ToString());
        }

        if (m_settings->ClientConnect && !String::IsNullOrWhiteSpace(m_settings->ClientHost))
        {
            // areaID,groupID,loginIP,loginPort,gateIP,gatePort,serverName (see Launch\SDOLogin.cpp ParseAreaGroup)
            a->Add(String::Format("-ip={0},{1},{2},{3},{2},{3},{4}", m_settings->ClientAreaId, m_settings->ClientGroupId,
                                  m_settings->ClientHost->Trim(), m_settings->ClientPort, m_settings->ClientServerName->Trim()));
        }

        if (!String::IsNullOrWhiteSpace(m_settings->ClientExtraArgs)) a->Add(m_settings->ClientExtraArgs->Trim());

        return String::Join(" ", a->ToArray());
    }

    static int ComboIndex(String^ value, array<String^>^ keys, int fallback)
    {
        for (int i = 0; i < keys->Length; ++i)
        {
            if (String::Equals(value, keys[i], StringComparison::OrdinalIgnoreCase)) return i;
        }
        return fallback;
    }

    static int ParseInt(String^ text, int fallback)
    {
        int v = 0;
        return Int32::TryParse(text->Trim(), v) ? v : fallback;
    }

    // Controls -> settings
    void ClientPanel::ReadControls()
    {
        array<String^>^ arch = gcnew array<String^> { "Win64", "Win32" };
        array<String^>^ cfg  = gcnew array<String^> { "Release", "Debug", "Shipping" };
        array<String^>^ rnd  = gcnew array<String^> { "dx11", "dx9", "default" };
        array<String^>^ win  = gcnew array<String^> { "default", "windowed", "fullscreen" };

        if (m_arch->SelectedIndex >= 0)       m_settings->ClientArch = arch[m_arch->SelectedIndex];
        if (m_config->SelectedIndex >= 0)     m_settings->ClientConfig = cfg[m_config->SelectedIndex];
        if (m_renderer->SelectedIndex >= 0)   m_settings->ClientRenderer = rnd[m_renderer->SelectedIndex];
        if (m_windowMode->SelectedIndex >= 0) m_settings->ClientWindowMode = win[m_windowMode->SelectedIndex];

        m_settings->ClientResX       = ParseInt(m_resX->Text, 0);
        m_settings->ClientResY       = ParseInt(m_resY->Text, 0);
        m_settings->ClientNoVSync    = m_noVSync->IsChecked.HasValue && m_noVSync->IsChecked.Value;
        m_settings->ClientNoSplash   = m_noSplash->IsChecked.HasValue && m_noSplash->IsChecked.Value;
        m_settings->ClientConnect    = m_connect->IsChecked.HasValue && m_connect->IsChecked.Value;
        m_settings->ClientShowLog    = m_showLog->IsChecked.HasValue && m_showLog->IsChecked.Value;
        m_settings->ClientSdot       = m_sdot->IsChecked.HasValue && m_sdot->IsChecked.Value;
        m_settings->ClientHost       = m_host->Text->Trim();
        m_settings->ClientPort       = ParseInt(m_port->Text, 8701);
        m_settings->ClientAreaId     = ParseInt(m_area->Text, 1);
        m_settings->ClientGroupId    = ParseInt(m_group->Text, 1);
        m_settings->ClientServerName = m_serverName->Text->Trim();
        m_settings->ClientExtraArgs  = m_extra->Text;
    }

    // Selects the preset that matches the width/height boxes ("Custom" when none does).
    void ClientPanel::SyncPreset()
    {
        bool wasLoading = m_loading;
        m_loading = true;
        int x = ParseInt(m_resX->Text, 0), y = ParseInt(m_resY->Text, 0);
        array<String^>^ presets = ResolutionPresets();
        int index = presets->Length - 1;
        if (x <= 0 || y <= 0) index = 0;
        else
        {
            for (int i = 1; i < presets->Length - 1; ++i)
            {
                if (String::Equals(presets[i], x.ToString() + " x " + y.ToString())) { index = i; break; }
            }
        }
        m_resPreset->SelectedIndex = index;
        m_loading = wasLoading;
    }

    bool ClientPanel::ClientRunning()
    {
        if (m_process != nullptr)
        {
            try { if (!m_process->HasExited) return true; } catch (Exception^) {}
        }
        return false;
    }

    void ClientPanel::Refresh()
    {
        String^ exe = ExePath();
        bool exists = exe != nullptr && File::Exists(exe);

        m_pathText->Text = String::IsNullOrWhiteSpace(m_settings->ClientPath)
            ? gcnew String("Client folder not set - open Settings and set it (the Client\\client\\UE3 folder).")
            : "Client folder: " + m_settings->ClientPath;

        if (exe == nullptr)
        {
            m_exeText->Text = "No client folder.";
            m_exeText->Foreground = dynamic_cast<System::Windows::Media::Brush^>(m_window->TryFindResource("Brush.Error"));
        }
        else if (exists)
        {
            m_exeText->Text = exe;
            m_exeText->Foreground = dynamic_cast<System::Windows::Media::Brush^>(m_window->TryFindResource("Brush.Ok"));
        }
        else
        {
            m_exeText->Text = "Not built: " + exe;
            m_exeText->Foreground = dynamic_cast<System::Windows::Media::Brush^>(m_window->TryFindResource("Brush.Warn"));
        }

        m_command->Text = (exe == nullptr ? gcnew String("MMOGame.exe") : Path::GetFileName(exe)) + " " + BuildArguments();
        m_launch->IsEnabled = exists;
        m_stop->IsEnabled = ClientRunning();
    }

    void ClientPanel::Show(FrameworkElement^ page)
    {
        m_arch       = safe_cast<ComboBox^>(page->FindName("ClientArch"));
        m_config     = safe_cast<ComboBox^>(page->FindName("ClientConfig"));
        m_renderer   = safe_cast<ComboBox^>(page->FindName("ClientRenderer"));
        m_windowMode = safe_cast<ComboBox^>(page->FindName("ClientWindowMode"));
        m_resPreset  = safe_cast<ComboBox^>(page->FindName("ClientResPreset"));
        m_resX       = safe_cast<TextBox^>(page->FindName("ClientResX"));
        m_resY       = safe_cast<TextBox^>(page->FindName("ClientResY"));
        m_host       = safe_cast<TextBox^>(page->FindName("ClientHost"));
        m_port       = safe_cast<TextBox^>(page->FindName("ClientPort"));
        m_area       = safe_cast<TextBox^>(page->FindName("ClientAreaId"));
        m_group      = safe_cast<TextBox^>(page->FindName("ClientGroupId"));
        m_serverName = safe_cast<TextBox^>(page->FindName("ClientServerName"));
        m_extra      = safe_cast<TextBox^>(page->FindName("ClientExtraArgs"));
        m_command    = safe_cast<TextBox^>(page->FindName("ClientCommandText"));
        m_noVSync    = safe_cast<CheckBox^>(page->FindName("ClientNoVSync"));
        m_noSplash   = safe_cast<CheckBox^>(page->FindName("ClientNoSplash"));
        m_connect    = safe_cast<CheckBox^>(page->FindName("ClientConnect"));
        m_showLog    = safe_cast<CheckBox^>(page->FindName("ClientShowLog"));
        m_sdot       = safe_cast<CheckBox^>(page->FindName("ClientSdot"));
        m_pathText   = safe_cast<TextBlock^>(page->FindName("ClientPathText"));
        m_exeText    = safe_cast<TextBlock^>(page->FindName("ClientExeText"));
        m_statusText = safe_cast<TextBlock^>(page->FindName("ClientStatusText"));
        m_launch     = safe_cast<Button^>(page->FindName("ClientLaunchButton"));
        m_stop       = safe_cast<Button^>(page->FindName("ClientStopButton"));

        m_loading = true;

        for each (String^ p in ResolutionPresets()) m_resPreset->Items->Add(p);

        m_arch->SelectedIndex       = ComboIndex(m_settings->ClientArch, gcnew array<String^> { "Win64", "Win32" }, 0);
        m_config->SelectedIndex     = ComboIndex(m_settings->ClientConfig, gcnew array<String^> { "Release", "Debug", "Shipping" }, 0);
        m_renderer->SelectedIndex   = ComboIndex(m_settings->ClientRenderer, gcnew array<String^> { "dx11", "dx9", "default" }, 0);
        m_windowMode->SelectedIndex = ComboIndex(m_settings->ClientWindowMode, gcnew array<String^> { "default", "windowed", "fullscreen" }, 0);
        m_resX->Text        = m_settings->ClientResX > 0 ? m_settings->ClientResX.ToString() : String::Empty;
        m_resY->Text        = m_settings->ClientResY > 0 ? m_settings->ClientResY.ToString() : String::Empty;
        m_noVSync->IsChecked  = m_settings->ClientNoVSync;
        m_noSplash->IsChecked = m_settings->ClientNoSplash;
        m_connect->IsChecked  = m_settings->ClientConnect;
        m_showLog->IsChecked  = m_settings->ClientShowLog;
        m_sdot->IsChecked     = m_settings->ClientSdot;
        m_host->Text        = m_settings->ClientHost;
        m_port->Text        = m_settings->ClientPort.ToString();
        m_area->Text        = m_settings->ClientAreaId.ToString();
        m_group->Text       = m_settings->ClientGroupId.ToString();
        m_serverName->Text  = m_settings->ClientServerName;
        m_extra->Text       = m_settings->ClientExtraArgs;
        SyncPreset();

        m_loading = false;

        // Fresh object graph on every page load, so wiring here never double-subscribes.
        SelectionChangedEventHandler^ sel = gcnew SelectionChangedEventHandler(this, &ClientPanel::OnSelection);
        m_arch->SelectionChanged       += sel;
        m_config->SelectionChanged     += sel;
        m_renderer->SelectionChanged   += sel;
        m_windowMode->SelectionChanged += sel;
        m_resPreset->SelectionChanged  += gcnew SelectionChangedEventHandler(this, &ClientPanel::OnPreset);

        TextChangedEventHandler^ txt = gcnew TextChangedEventHandler(this, &ClientPanel::OnText);
        for each (TextBox^ t in gcnew array<TextBox^> { m_resX, m_resY, m_host, m_port, m_area, m_group, m_serverName, m_extra })
        {
            t->TextChanged += txt;
        }

        RoutedEventHandler^ chk = gcnew RoutedEventHandler(this, &ClientPanel::OnChanged);
        for each (CheckBox^ c in gcnew array<CheckBox^> { m_noVSync, m_noSplash, m_connect, m_showLog, m_sdot })
        {
            c->Checked   += chk;
            c->Unchecked += chk;
        }

        m_launch->Click += gcnew RoutedEventHandler(this, &ClientPanel::OnLaunchClick);
        m_stop->Click   += gcnew RoutedEventHandler(this, &ClientPanel::OnStopClick);
        safe_cast<Button^>(page->FindName("ClientCopyButton"))->Click   += gcnew RoutedEventHandler(this, &ClientPanel::OnCopyClick);
        safe_cast<Button^>(page->FindName("ClientFolderButton"))->Click += gcnew RoutedEventHandler(this, &ClientPanel::OnFolderClick);
        safe_cast<Button^>(page->FindName("ClientLogButton"))->Click    += gcnew RoutedEventHandler(this, &ClientPanel::OnLogClick);

        Refresh();
        if (ClientRunning()) Say("Client running (PID " + m_process->Id.ToString() + ").");
    }

    void ClientPanel::OnChanged(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_loading) return;
        ReadControls();
        Refresh();
    }

    void ClientPanel::OnSelection(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_loading) return;
        ReadControls();
        Refresh();
    }

    void ClientPanel::OnText(Object^ /*sender*/, TextChangedEventArgs^ /*e*/)
    {
        if (m_loading) return;
        ReadControls();
        SyncPreset();
        Refresh();
    }

    void ClientPanel::OnPreset(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_loading) return;
        int index = m_resPreset->SelectedIndex;
        array<String^>^ presets = ResolutionPresets();
        if (index < 0 || index == presets->Length - 1) return;   // "Custom": leave the boxes alone

        m_loading = true;
        if (index == 0)
        {
            m_resX->Text = String::Empty;
            m_resY->Text = String::Empty;
        }
        else
        {
            array<String^>^ parts = presets[index]->Split(gcnew array<String^> { " x " }, StringSplitOptions::None);
            m_resX->Text = parts[0];
            m_resY->Text = parts[1];
        }
        m_loading = false;

        ReadControls();
        Refresh();
    }

    void ClientPanel::OnLaunchClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            ReadControls();
            String^ exe = ExePath();
            if (exe == nullptr || !File::Exists(exe))
            {
                Say("Client exe not found: " + (exe == nullptr ? gcnew String("(no client folder set)") : exe));
                return;
            }

            ProcessStartInfo^ info = gcnew ProcessStartInfo(exe, BuildArguments());
            info->WorkingDirectory = Path::GetDirectoryName(exe);   // the client resolves ..\..\MMOGame relative to its exe
            info->UseShellExecute = false;
            m_process = Process::Start(info);

            StudioLog::Info("Client launched: " + exe + " " + info->Arguments);
            if (m_save != nullptr) m_save();
            Refresh();
            Say("Launched " + Path::GetFileName(exe) + " (PID " + m_process->Id.ToString() + ").");
        }
        catch (Exception^ ex)
        {
            StudioLog::Error("launching client", ex);
            Say("Launch failed: " + ex->Message);
        }
    }

    void ClientPanel::OnStopClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            if (ClientRunning())
            {
                m_process->Kill();
                Say("Client stopped.");
            }
            else
            {
                Say("No client launched from Studio is running.");
            }
            Refresh();
        }
        catch (Exception^ ex)
        {
            Say("Stop failed: " + ex->Message);
        }
    }

    void ClientPanel::OnCopyClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            ReadControls();
            String^ exe = ExePath();
            Clipboard::SetText((exe == nullptr ? gcnew String("MMOGame.exe") : "\"" + exe + "\"") + " " + BuildArguments());
            Say("Command copied.");
        }
        catch (Exception^ ex)
        {
            Say("Copy failed: " + ex->Message);
        }
    }

    void ClientPanel::OnFolderClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            String^ exe = ExePath();
            String^ dir = exe == nullptr ? nullptr : Path::GetDirectoryName(exe);
            if (dir == nullptr || !Directory::Exists(dir)) { Say("Folder not found."); return; }
            Process::Start("explorer.exe", "\"" + dir + "\"");
        }
        catch (Exception^ ex)
        {
            Say("Open failed: " + ex->Message);
        }
    }

    void ClientPanel::OnLogClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            String^ dir = String::IsNullOrWhiteSpace(m_settings->ClientPath) ? nullptr : Path::Combine(Path::Combine(m_settings->ClientPath, "MMOGame"), "Logs");
            if (dir == nullptr || !Directory::Exists(dir)) { Say("No client logs yet."); return; }
            Process::Start("explorer.exe", "\"" + dir + "\"");
        }
        catch (Exception^ ex)
        {
            Say("Open failed: " + ex->Message);
        }
    }
}
