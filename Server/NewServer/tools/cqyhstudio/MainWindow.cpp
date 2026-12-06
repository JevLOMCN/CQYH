#include "MainWindow.h"

namespace CQYHStudio {

    using namespace System::Collections::Generic;
    using namespace System::Collections::ObjectModel;
    using namespace System::Windows::Markup;
    using namespace System::Windows::Media;

    namespace {
        const int kMaxWalkUpLevels = 10;
    }

    // =========================================================================
    // Construction
    // =========================================================================

    MainWindow::MainWindow()
    {
        String^ baseDir = AppDomain::CurrentDomain->BaseDirectory;

        m_configPath = Path::Combine(baseDir, "CQYHStudio.config.json");
        m_settings   = StudioSettings::Load(m_configPath);

        if (String::IsNullOrWhiteSpace(m_settings->ServersPath))
        {
            m_settings->ServersPath = DetectServersPath(baseDir);
        }
        if (String::IsNullOrWhiteSpace(m_settings->ClientPath))
        {
            m_settings->ClientPath = ClientPanel::DetectClientPath(baseDir);
        }
        ServerControl::LauncherClientPath = m_settings->ClientPath;

        m_xamlRoot = ResolveXamlRoot();
        LoadTheme();

        Object^ root = LoadXamlObject("MainWindow.xaml");
        m_window = dynamic_cast<Window^>(root);
        if (m_window == nullptr)
        {
            throw gcnew InvalidOperationException("Xaml\\MainWindow.xaml: the root element must be a <Window>.");
        }

        BindControls();
        WireEvents();
        RestoreWindowState();
        UpdateDbStatus();
        LoadDbParamsFromSettings();
        StartDbTask("test");   // background connection check; the header shows the result
        SelectInitialSection();
    }

    Window^ MainWindow::GetWindow()
    {
        return m_window;
    }

    // =========================================================================
    // Startup helpers
    // =========================================================================

    // Walks up from startDir looking for the NewServer\bin folder (the one holding
    // global_config.lua), either as "<dir>\NewServer\bin", "<dir>\Server\NewServer\bin"
    // or "<dir>\bin" itself.
    String^ MainWindow::DetectServersPath(String^ startDir)
    {
        try
        {
            DirectoryInfo^ dir = gcnew DirectoryInfo(startDir);
            for (int level = 0; level < kMaxWalkUpLevels && dir != nullptr; ++level)
            {
                for each (String^ rel in gcnew array<String^> { "NewServer\\bin", "Server\\NewServer\\bin", "bin" })
                {
                    String^ candidate = Path::Combine(dir->FullName, rel);
                    if (File::Exists(Path::Combine(candidate, "global_config.lua")))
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

    // Order: configured XamlRoot -> "<exe dir>\Xaml" -> walk up from the exe dir
    // (so a Debug build run straight from x64\Debug finds the project's Xaml
    // folder even before the post-build copy has happened).
    String^ MainWindow::ResolveXamlRoot()
    {
        if (!String::IsNullOrWhiteSpace(m_settings->XamlRoot) &&
            File::Exists(Path::Combine(m_settings->XamlRoot, "MainWindow.xaml")))
        {
            return m_settings->XamlRoot;
        }

        String^ baseDir = AppDomain::CurrentDomain->BaseDirectory;

        String^ beside = Path::Combine(baseDir, "Xaml");
        if (File::Exists(Path::Combine(beside, "MainWindow.xaml")))
        {
            return beside;
        }

        DirectoryInfo^ dir = gcnew DirectoryInfo(baseDir);
        for (int level = 0; level < kMaxWalkUpLevels && dir != nullptr; ++level)
        {
            String^ candidate = Path::Combine(dir->FullName, "Xaml");
            if (File::Exists(Path::Combine(candidate, "MainWindow.xaml")))
            {
                return candidate;
            }
            dir = dir->Parent;
        }

        throw gcnew FileNotFoundException(
            "Could not locate the Xaml folder (MainWindow.xaml). Looked in the configured XamlRoot, "
            "next to the executable, and up the directory tree from " + baseDir + ".");
    }

    String^ MainWindow::XamlPath(String^ relative)
    {
        return Path::Combine(m_xamlRoot, relative);
    }

    Object^ MainWindow::LoadXamlObject(String^ relative)
    {
        String^ fullPath = XamlPath(relative);

        // BaseUri = the file itself, so relative Source="Theme.xaml" /
        // "../Theme.xaml" merged dictionaries inside the XAML resolve against
        // the file's own folder (XamlReader has no base URI otherwise).
        ParserContext^ context = gcnew ParserContext();
        context->BaseUri = gcnew Uri(fullPath, UriKind::Absolute);

        FileStream^ stream = gcnew FileStream(fullPath, FileMode::Open, FileAccess::Read, FileShare::Read);
        try
        {
            return XamlReader::Load(stream, context);
        }
        finally
        {
            stream->Close();
        }
    }

    Object^ MainWindow::FindRequired(FrameworkElement^ root, String^ name)
    {
        Object^ found = (root == nullptr) ? nullptr : root->FindName(name);
        if (found == nullptr)
        {
            throw gcnew InvalidOperationException("XAML is missing a required element named '" + name + "'.");
        }
        return found;
    }

    Object^ MainWindow::FindOptional(FrameworkElement^ root, String^ name)
    {
        return (root == nullptr) ? nullptr : root->FindName(name);
    }

    void MainWindow::LoadTheme()
    {
        if (Application::Current == nullptr)
        {
            throw gcnew InvalidOperationException("A WPF Application must exist before the theme is loaded.");
        }

        ResourceDictionary^ theme = dynamic_cast<ResourceDictionary^>(LoadXamlObject("Theme.xaml"));
        if (theme == nullptr)
        {
            throw gcnew InvalidOperationException("Xaml\\Theme.xaml: the root element must be a <ResourceDictionary>.");
        }

        Collection<ResourceDictionary^>^ merged = Application::Current->Resources->MergedDictionaries;
        if (m_theme != nullptr)
        {
            merged->Remove(m_theme);
        }
        merged->Add(theme);
        m_theme = theme;
    }

    void MainWindow::BindControls()
    {
        m_navList          = safe_cast<ListBox^>(FindRequired(m_window, "NavList"));
        m_contentHost      = safe_cast<ContentControl^>(FindRequired(m_window, "ContentHost"));
        m_pageTitle        = safe_cast<TextBlock^>(FindRequired(m_window, "PageTitle"));
        m_statusText       = safe_cast<TextBlock^>(FindRequired(m_window, "StatusText"));
        m_dbStatusText     = safe_cast<TextBlock^>(FindRequired(m_window, "DbStatusText"));
        m_reloadXamlButton = safe_cast<Button^>(FindRequired(m_window, "ReloadXamlButton"));
        m_aboutButton      = safe_cast<Button^>(FindRequired(m_window, "AboutButton"));
    }

    void MainWindow::WireEvents()
    {
        m_navList->SelectionChanged  += gcnew SelectionChangedEventHandler(this, &MainWindow::OnNavSelectionChanged);
        m_reloadXamlButton->Click    += gcnew RoutedEventHandler(this, &MainWindow::OnReloadXamlClick);
        m_aboutButton->Click         += gcnew RoutedEventHandler(this, &MainWindow::OnAboutClick);
        m_window->KeyDown            += gcnew System::Windows::Input::KeyEventHandler(this, &MainWindow::OnWindowKeyDown);
        m_window->Closing            += gcnew System::ComponentModel::CancelEventHandler(this, &MainWindow::OnWindowClosing);
    }

    void MainWindow::RestoreWindowState()
    {
        if (m_settings->WindowWidth >= 640)
        {
            m_window->Width = m_settings->WindowWidth;
        }
        if (m_settings->WindowHeight >= 480)
        {
            m_window->Height = m_settings->WindowHeight;
        }
        if (m_settings->WindowMaximized)
        {
            m_window->WindowState = WindowState::Maximized;
        }
    }

    void MainWindow::SelectInitialSection()
    {
        ListBoxItem^ match = nullptr;

        for each (Object^ entry in m_navList->Items)
        {
            ListBoxItem^ item = dynamic_cast<ListBoxItem^>(entry);
            if (item == nullptr)
            {
                continue;
            }
            if (match == nullptr)
            {
                match = item; // first page is the fallback
            }

            String^ tag = dynamic_cast<String^>(item->Tag);
            if (tag != nullptr && String::Equals(tag, m_settings->LastSection, StringComparison::OrdinalIgnoreCase))
            {
                match = item;
                break;
            }
        }

        if (match == nullptr)
        {
            SetStatus("NavList has no ListBoxItem entries - nothing to show.");
            return;
        }

        m_navList->SelectedItem = match; // raises SelectionChanged -> NavigateTo

        // If the item was already selected in XAML, no SelectionChanged fires.
        if (m_currentPageFile == nullptr)
        {
            OnNavSelectionChanged(m_navList, nullptr);
        }
    }

    // =========================================================================
    // Navigation / pages
    // =========================================================================

    void MainWindow::OnNavSelectionChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        ListBoxItem^ item = dynamic_cast<ListBoxItem^>(m_navList->SelectedItem);
        if (item == nullptr)
        {
            return;
        }

        String^ tag = dynamic_cast<String^>(item->Tag);
        if (String::IsNullOrWhiteSpace(tag))
        {
            return;
        }

        String^ title = (item->Content == nullptr) ? tag : item->Content->ToString();
        NavigateTo(tag, title);
    }

    void MainWindow::NavigateTo(String^ pageFile, String^ title)
    {
        StudioLog::Info("Navigate to page: " + pageFile);
        m_currentPageFile  = pageFile;
        m_currentPageTitle = title;
        m_pageTitle->Text  = title;

        // Page-specific control handles belong to the object graph being
        // replaced; drop them so stale handlers can't touch a dead page.
        ClearServersHandles();
        ClearDatabaseHandles();
        ClearBrowserHandles();
        if (m_players != nullptr) m_players->Leave();
        if (m_dashboard != nullptr) m_dashboard->Leave();

        FrameworkElement^ page = nullptr;
        try
        {
            page = dynamic_cast<FrameworkElement^>(LoadXamlObject(Path::Combine("Pages", pageFile)));
            if (page == nullptr)
            {
                throw gcnew InvalidOperationException("The page root must be a FrameworkElement (use a <UserControl>).");
            }
        }
        catch (Exception^ ex)
        {
            ShowLoadError(pageFile, ex);
            return;
        }

        m_currentPage = page;
        m_contentHost->Content = page;

        try
        {
            if (String::Equals(pageFile, "Settings.xaml", StringComparison::OrdinalIgnoreCase))
            {
                PopulateSettingsPage(page);
            }
            else if (String::Equals(pageFile, "Dashboard.xaml", StringComparison::OrdinalIgnoreCase))
            {
                PopulateDashboardPage(page);
                if (m_browser == nullptr)
                {
                    m_browser = gcnew DbBrowser();
                }
                if (m_dashboard == nullptr)
                {
                    m_dashboard = gcnew ServerDashboard(m_window, m_settings, m_browser,
                                                        gcnew System::Action<String^>(this, &MainWindow::SetStatus));
                }
                m_dashboard->Show(page);
            }
            else if (String::Equals(pageFile, "Servers.xaml", StringComparison::OrdinalIgnoreCase))
            {
                PopulateServersPage(page);
            }
            else if (String::Equals(pageFile, "Database.xaml", StringComparison::OrdinalIgnoreCase))
            {
                PopulateDatabasePage(page);
            }
            else if (String::Equals(pageFile, "DatabaseBrowser.xaml", StringComparison::OrdinalIgnoreCase))
            {
                PopulateBrowserPage(page);
            }
            else if (String::Equals(pageFile, "Accounts.xaml", StringComparison::OrdinalIgnoreCase))
            {
                EnsurePlayers();
                m_players->ShowAccounts(page);
            }
            else if (String::Equals(pageFile, "GameData.xaml", StringComparison::OrdinalIgnoreCase))
            {
                if (m_gameData == nullptr)
                {
                    m_gameData = gcnew GameDataBrowser(m_window, m_settings, gcnew System::Action<String^>(this, &MainWindow::SetStatus));
                }
                m_gameData->Show(page);
            }
            else if (String::Equals(pageFile, "Client.xaml", StringComparison::OrdinalIgnoreCase))
            {
                if (m_client == nullptr)
                {
                    m_client = gcnew ClientPanel(m_window, m_settings, gcnew System::Action<String^>(this, &MainWindow::SetStatus),
                                                 gcnew System::Action(this, &MainWindow::SaveSettingsFile));
                }
                m_client->Show(page);
            }
            else if (String::Equals(pageFile, "GmPanel.xaml", StringComparison::OrdinalIgnoreCase))
            {
                m_gm = gcnew GmPanel(m_window, m_settings, gcnew System::Action<String^>(this, &MainWindow::SetStatus));
                m_gm->Show(page);
            }
            else if (String::Equals(pageFile, "Characters.xaml", StringComparison::OrdinalIgnoreCase))
            {
                EnsurePlayers();
                String^ preset = m_pendingCharSearch;
                m_pendingCharSearch = nullptr;
                m_players->ShowCharacters(page, preset);
            }
        }
        catch (Exception^ ex)
        {
            // The page is on screen; only the data fill failed (e.g. a renamed control).
            SetStatus("Loaded " + pageFile + " but could not populate it: " + ex->Message);
            return;
        }

        SetStatus("Loaded " + pageFile);
    }

    void MainWindow::ShowLoadError(String^ pageFile, Exception^ ex)
    {
        StudioLog::Error("loading page " + pageFile, ex);
        TextBlock^ message = gcnew TextBlock();
        message->Text = "Failed to load Pages\\" + pageFile + "\r\n\r\n" + ex->Message;
        message->TextWrapping = TextWrapping::Wrap;
        message->Foreground = Brushes::OrangeRed;
        message->Margin = Thickness(8.0);

        m_currentPage = nullptr;
        m_contentHost->Content = message;
        SetStatus("Error loading " + pageFile + ": " + ex->Message);
    }

    // Re-reads Theme.xaml and the current page from disk. Note: the shell
    // window itself was parsed with {StaticResource} lookups, so brush changes
    // only show on reloaded pages until the app is restarted.
    void MainWindow::ReloadUi()
    {
        try
        {
            m_xamlRoot = ResolveXamlRoot();
            LoadTheme();
            if (m_currentPageFile != nullptr)
            {
                NavigateTo(m_currentPageFile, m_currentPageTitle);
            }
            SetStatus("UI reloaded from " + m_xamlRoot);
        }
        catch (Exception^ ex)
        {
            SetStatus("Reload failed: " + ex->Message);
        }
    }

    void MainWindow::PopulateSettingsPage(FrameworkElement^ page)
    {
        TextBox^     serversPathBox = safe_cast<TextBox^>(FindRequired(page, "ServersPathBox"));
        Button^      browseButton   = safe_cast<Button^>(FindRequired(page, "BrowseServersButton"));
        TextBox^     dbHostBox      = safe_cast<TextBox^>(FindRequired(page, "DbHostBox"));
        TextBox^     dbPortBox      = safe_cast<TextBox^>(FindRequired(page, "DbPortBox"));
        TextBox^     dbUserBox      = safe_cast<TextBox^>(FindRequired(page, "DbUserBox"));
        PasswordBox^ dbPassBox      = safe_cast<PasswordBox^>(FindRequired(page, "DbPassBox"));
        TextBox^     gameSchemaBox  = safe_cast<TextBox^>(FindRequired(page, "GameSchemaBox"));
        TextBox^     xamlRootBox    = safe_cast<TextBox^>(FindRequired(page, "XamlRootBox"));
        Button^      saveButton     = safe_cast<Button^>(FindRequired(page, "SaveSettingsButton"));
        TextBlock^   statusText     = safe_cast<TextBlock^>(FindRequired(page, "SettingsStatusText"));

        int port = m_settings->DbPort;

        safe_cast<TextBox^>(FindRequired(page, "ClientPathBox"))->Text = m_settings->ClientPath;
        safe_cast<Button^>(FindRequired(page, "BrowseClientButton"))->Click += gcnew RoutedEventHandler(this, &MainWindow::OnBrowseClientClick);

        serversPathBox->Text = m_settings->ServersPath;
        dbHostBox->Text      = m_settings->DbHost;
        dbPortBox->Text      = port.ToString();
        dbUserBox->Text      = m_settings->DbUser;
        dbPassBox->Password  = m_settings->DbPass;
        gameSchemaBox->Text  = m_settings->GameSchema;
        xamlRootBox->Text    = m_settings->XamlRoot;
        statusText->Text     = "Config file: " + m_configPath;

        // The page is a fresh object graph every time it is loaded, so wiring
        // here never double-subscribes.
        browseButton->Click += gcnew RoutedEventHandler(this, &MainWindow::OnBrowseServersClick);
        safe_cast<Button^>(FindRequired(page, "TestDbButton"))->Click += gcnew RoutedEventHandler(this, &MainWindow::OnTestDbClick);
        saveButton->Click   += gcnew RoutedEventHandler(this, &MainWindow::OnSaveSettingsClick);
    }

    void MainWindow::PopulateDashboardPage(FrameworkElement^ page)
    {
        TextBlock^ text;

        text = dynamic_cast<TextBlock^>(FindOptional(page, "DashServerCountText"));
        if (text != nullptr)
        {
            int count = CountServerFolders();
            text->Text = count.ToString();
        }

        text = dynamic_cast<TextBlock^>(FindOptional(page, "DashServersPathText"));
        if (text != nullptr)
        {
            // Both branches must be String^ (a char literal vs String^ does not
            // unify in a C++/CLI conditional expression).
            text->Text = String::IsNullOrWhiteSpace(m_settings->ServersPath)
                ? gcnew String("(not set - see Settings)")
                : m_settings->ServersPath;
        }

        text = dynamic_cast<TextBlock^>(FindOptional(page, "DashDbText"));
        if (text != nullptr)
        {
            text->Text = DbSummary();
        }

        text = dynamic_cast<TextBlock^>(FindOptional(page, "DashVersionText"));
        if (text != nullptr)
        {
            text->Text = AppVersion();
        }

        text = dynamic_cast<TextBlock^>(FindOptional(page, "DashXamlRootText"));
        if (text != nullptr)
        {
            text->Text = m_xamlRoot;
        }
    }

    // The default DataGridColumnHeader template treats "_" as an access-key
    // marker and swallows it. Escape it for display only.
    void MainWindow::OnGdAutoGeneratingColumn(Object^ /*sender*/, DataGridAutoGeneratingColumnEventArgs^ e)
    {
        if (e != nullptr && e->Column != nullptr && e->PropertyName != nullptr)
        {
            e->Column->Header = e->PropertyName->Replace("_", "__");
        }
    }

    // =========================================================================
    // Misc helpers
    // =========================================================================

    void MainWindow::UpdateDbStatus()
    {
        m_dbStatusText->Text = DbSummary() + "  |  " + (String::IsNullOrEmpty(m_dbState) ? gcnew String("not connected") : m_dbState);
    }

    void MainWindow::SetStatus(String^ text)
    {
        if (m_statusText != nullptr)
        {
            m_statusText->Text = text;
        }
    }

    String^ MainWindow::DbSummary()
    {
        return String::Format("DB {0}:{1} / {2}", m_settings->DbHost, m_settings->DbPort, m_settings->GameSchema);
    }

    String^ MainWindow::AppVersion()
    {
        Version^ version = System::Reflection::Assembly::GetExecutingAssembly()->GetName()->Version;
        return (version == nullptr) ? gcnew String("0.0.0.0") : version->ToString();
    }

    // Number of immediate subfolders of ServersPath that contain at least one
    // .exe (nameserver, dbserver, gameserver, gateserver, ...).
    int MainWindow::CountServerFolders()
    {
        String^ root = m_settings->ServersPath;
        if (String::IsNullOrWhiteSpace(root) || !Directory::Exists(root))
        {
            return 0;
        }

        int count = 0;
        try
        {
            for each (String^ dir in Directory::GetDirectories(root))
            {
                if (Directory::GetFiles(dir, "*.exe")->Length > 0)
                {
                    ++count;
                }
            }
        }
        catch (Exception^)
        {
            // Unreadable folder - report what we managed to count.
        }
        return count;
    }

    // =========================================================================
    // Event handlers
    // =========================================================================

    void MainWindow::OnReloadXamlClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        ReloadUi();
    }

    void MainWindow::OnWindowKeyDown(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        if (e->Key == System::Windows::Input::Key::F5)
        {
            ReloadUi();
            e->Handled = true;
        }
    }

    void MainWindow::OnAboutClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        String^ serversPath = String::IsNullOrWhiteSpace(m_settings->ServersPath)
            ? gcnew String("(not set)")
            : m_settings->ServersPath;

        String^ text = String::Format(
            "CQYH Studio {0}\nCQYH (Chuan Yong) server management studio\n\n"
            "Config:  {1}\nXAML:    {2}\nServers: {3}",
            AppVersion(), m_configPath, m_xamlRoot, serversPath);

        MessageBox::Show(m_window, text, "About CQYH Studio", MessageBoxButton::OK, MessageBoxImage::Information);
    }

    void MainWindow::OnWindowClosing(Object^ /*sender*/, System::ComponentModel::CancelEventArgs^ /*e*/)
    {
        try
        {
            if (m_currentPageFile != nullptr)
            {
                m_settings->LastSection = m_currentPageFile;
            }

            bool maximized = (m_window->WindowState == WindowState::Maximized);
            m_settings->WindowMaximized = maximized;

            if (maximized)
            {
                Rect restore = m_window->RestoreBounds;
                if (!restore.IsEmpty && restore.Width > 0 && restore.Height > 0)
                {
                    m_settings->WindowWidth  = static_cast<int>(restore.Width);
                    m_settings->WindowHeight = static_cast<int>(restore.Height);
                }
            }
            else if (m_window->WindowState == WindowState::Normal)
            {
                m_settings->WindowWidth  = static_cast<int>(m_window->ActualWidth);
                m_settings->WindowHeight = static_cast<int>(m_window->ActualHeight);
            }

            m_settings->Save(m_configPath);
        }
        catch (Exception^)
        {
            // Never block shutdown over a settings save.
        }
    }

    void MainWindow::OnBrowseServersClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_currentPage == nullptr)
        {
            return;
        }

        try
        {
            TextBox^ serversPathBox = safe_cast<TextBox^>(FindRequired(m_currentPage, "ServersPathBox"));

            // WPF on .NET Framework 4.8 has no folder picker of its own; borrow
            // the WinForms one (fully qualified - never `using` that namespace,
            // it clashes with System::Windows on Application/MessageBox).
            System::Windows::Forms::FolderBrowserDialog^ dialog = gcnew System::Windows::Forms::FolderBrowserDialog();
            try
            {
                dialog->Description = "Select the NewServer\\bin folder (the one containing global_config.lua and the server folders)";
                dialog->ShowNewFolderButton = false;
                if (!String::IsNullOrWhiteSpace(serversPathBox->Text) && Directory::Exists(serversPathBox->Text))
                {
                    dialog->SelectedPath = serversPathBox->Text;
                }

                if (dialog->ShowDialog() == System::Windows::Forms::DialogResult::OK)
                {
                    serversPathBox->Text = dialog->SelectedPath;
                }
            }
            finally
            {
                delete dialog;
            }
        }
        catch (Exception^ ex)
        {
            SetStatus("Browse failed: " + ex->Message);
        }
    }

    void MainWindow::OnBrowseClientClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_currentPage == nullptr)
        {
            return;
        }

        try
        {
            TextBox^ clientPathBox = safe_cast<TextBox^>(FindRequired(m_currentPage, "ClientPathBox"));

            System::Windows::Forms::FolderBrowserDialog^ dialog = gcnew System::Windows::Forms::FolderBrowserDialog();
            try
            {
                dialog->Description = "Select the client's UE3 folder (Client\\client\\UE3: the one containing Binaries and MMOGame)";
                dialog->ShowNewFolderButton = false;
                if (!String::IsNullOrWhiteSpace(clientPathBox->Text) && Directory::Exists(clientPathBox->Text))
                {
                    dialog->SelectedPath = clientPathBox->Text;
                }

                if (dialog->ShowDialog() == System::Windows::Forms::DialogResult::OK)
                {
                    clientPathBox->Text = dialog->SelectedPath;
                }
            }
            finally
            {
                delete dialog;
            }
        }
        catch (Exception^ ex)
        {
            SetStatus("Browse failed: " + ex->Message);
        }
    }

    void MainWindow::SaveSettingsFile()
    {
        try
        {
            m_settings->Save(m_configPath);
        }
        catch (Exception^)
        {
            // Best-effort; the settings are also saved on exit.
        }
    }

    void MainWindow::OnSaveSettingsClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_currentPage == nullptr)
        {
            return;
        }

        try
        {
            TextBox^     serversPathBox = safe_cast<TextBox^>(FindRequired(m_currentPage, "ServersPathBox"));
            TextBox^     dbHostBox      = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbHostBox"));
            TextBox^     dbPortBox      = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbPortBox"));
            TextBox^     dbUserBox      = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbUserBox"));
            PasswordBox^ dbPassBox      = safe_cast<PasswordBox^>(FindRequired(m_currentPage, "DbPassBox"));
            TextBox^     gameSchemaBox  = safe_cast<TextBox^>(FindRequired(m_currentPage, "GameSchemaBox"));
            TextBox^     xamlRootBox    = safe_cast<TextBox^>(FindRequired(m_currentPage, "XamlRootBox"));
            TextBlock^   statusText     = safe_cast<TextBlock^>(FindRequired(m_currentPage, "SettingsStatusText"));

            int port = 0;
            if (!Int32::TryParse(dbPortBox->Text->Trim(), port) || port <= 0 || port > 65535)
            {
                statusText->Text = "DB port must be a whole number between 1 and 65535.";
                return;
            }

            m_settings->ServersPath = serversPathBox->Text->Trim();
            m_settings->ClientPath  = safe_cast<TextBox^>(FindRequired(m_currentPage, "ClientPathBox"))->Text->Trim();
            ServerControl::LauncherClientPath = m_settings->ClientPath;
            m_settings->DbHost      = dbHostBox->Text->Trim();
            m_settings->DbPort      = port;
            m_settings->DbUser      = dbUserBox->Text->Trim();
            m_settings->DbPass      = dbPassBox->Password;
            m_settings->GameSchema  = gameSchemaBox->Text->Trim();
            m_settings->XamlRoot    = xamlRootBox->Text->Trim();

            m_settings->Save(m_configPath);
            m_dbState = nullptr;
            m_brSchemas = nullptr;     // reload the Database browser with the new connection
            UpdateDbStatus();
            LoadDbParamsFromSettings();
            StartDbTask("test");   // re-check with the saved values

            statusText->Text = "Saved to " + m_configPath;
            SetStatus("Settings saved.");
        }
        catch (Exception^ ex)
        {
            SetStatus("Failed to save settings: " + ex->Message);
        }
    }

    // =========================================================================
    // Servers page: process status + start / stop / restart (ServerControl)
    // =========================================================================

    void MainWindow::ClearServersHandles()
    {
        if (m_srvTimer != nullptr)
        {
            m_srvTimer->Stop();
            m_srvTimer = nullptr;
        }
        m_srvGrid = nullptr;
        m_srvStatusText = nullptr;
        m_srvStartAll = nullptr;
        m_srvStopAll = nullptr;
        m_srvStart = nullptr;
        m_srvStop = nullptr;
        m_srvRestart = nullptr;
        m_srvRefresh = nullptr;
        m_srvLaunchMode = nullptr;
        m_srvConfig = nullptr;
        m_srvOptional = nullptr;
        m_srvLogBox = nullptr;
        m_srvLogTitle = nullptr;
        m_srvLogFollow = nullptr;
        m_srvLogOpenFile = nullptr;
        m_srvLogOpenFolder = nullptr;
        m_srvLogFile = nullptr;
        m_srvLogStamp = 0;
        // m_srvLogIndex is kept so the same server's log reappears after a page round trip.
    }

    void MainWindow::PopulateServersPage(FrameworkElement^ page)
    {
        m_srvGrid       = safe_cast<DataGrid^>(FindRequired(page, "ServersGrid"));
        m_srvStatusText = safe_cast<TextBlock^>(FindRequired(page, "SrvStatusText"));
        m_srvStartAll   = safe_cast<Button^>(FindRequired(page, "SrvStartAllButton"));
        m_srvStopAll    = safe_cast<Button^>(FindRequired(page, "SrvStopAllButton"));
        m_srvStart      = safe_cast<Button^>(FindRequired(page, "SrvStartButton"));
        m_srvStop       = safe_cast<Button^>(FindRequired(page, "SrvStopButton"));
        m_srvRestart    = safe_cast<Button^>(FindRequired(page, "SrvRestartButton"));
        m_srvRefresh    = safe_cast<Button^>(FindRequired(page, "SrvRefreshButton"));
        m_srvConfig        = safe_cast<Button^>(FindRequired(page, "SrvConfigButton"));
        m_srvConfig->Click += gcnew RoutedEventHandler(this, &MainWindow::OnSrvConfigClick);
        m_srvOptional    = safe_cast<CheckBox^>(FindRequired(page, "SrvOptionalCheck"));
        m_srvOptional->IsChecked = m_settings->ServerOptionalEnabled;   // before the handler is attached
        m_srvOptional->Checked   += gcnew RoutedEventHandler(this, &MainWindow::OnSrvOptionalChanged);
        m_srvOptional->Unchecked += gcnew RoutedEventHandler(this, &MainWindow::OnSrvOptionalChanged);
        m_srvBuild         = safe_cast<ComboBox^>(FindRequired(page, "SrvBuildBox"));
        m_srvBuild->SelectedIndex = String::Equals(m_settings->ServerConfig, "Release", StringComparison::OrdinalIgnoreCase) ? 1 : 0;   // before the handler is attached
        m_srvBuild->SelectionChanged += gcnew SelectionChangedEventHandler(this, &MainWindow::OnSrvBuildChanged);
        m_srvLaunchMode    = safe_cast<ComboBox^>(FindRequired(page, "SrvLaunchModeBox"));
        m_srvLaunchMode->SelectedIndex = m_settings->ServerLaunchTerminal ? 2 : (m_settings->ServerLaunchHidden ? 1 : 0);   // before the handler is attached
        m_srvLaunchMode->SelectionChanged += gcnew SelectionChangedEventHandler(this, &MainWindow::OnSrvLaunchModeChanged);
        m_srvLogBox        = safe_cast<TextBox^>(FindRequired(page, "LogTextBox"));
        m_srvLogTitle      = safe_cast<TextBlock^>(FindRequired(page, "LogTitleText"));
        m_srvLogFollow     = safe_cast<CheckBox^>(FindRequired(page, "LogFollowCheck"));
        m_srvLogOpenFile   = safe_cast<Button^>(FindRequired(page, "LogOpenFileButton"));
        m_srvLogOpenFolder = safe_cast<Button^>(FindRequired(page, "LogOpenFolderButton"));
        m_srvLogOpenFile->Click   += gcnew RoutedEventHandler(this, &MainWindow::OnSrvLogOpenFileClick);
        m_srvLogOpenFolder->Click += gcnew RoutedEventHandler(this, &MainWindow::OnSrvLogOpenFolderClick);
        m_srvGrid->SelectionChanged += gcnew SelectionChangedEventHandler(this, &MainWindow::OnSrvSelectionChanged);
        if (m_srvLogIndex == 0 && m_srvLogFile == nullptr) { m_srvLogIndex = -1; }   // first visit: nothing selected

        m_srvStartAll->Click += gcnew RoutedEventHandler(this, &MainWindow::OnSrvStartAllClick);
        m_srvStopAll->Click  += gcnew RoutedEventHandler(this, &MainWindow::OnSrvStopAllClick);
        m_srvStart->Click    += gcnew RoutedEventHandler(this, &MainWindow::OnSrvSelectedClick);
        m_srvStop->Click     += gcnew RoutedEventHandler(this, &MainWindow::OnSrvSelectedClick);
        m_srvRestart->Click  += gcnew RoutedEventHandler(this, &MainWindow::OnSrvSelectedClick);
        m_srvRefresh->Click  += gcnew RoutedEventHandler(this, &MainWindow::OnSrvRefreshClick);

        if (m_servers == nullptr)
        {
            m_servers = gcnew ServerControl();
        }
        m_servers->ServersPath = m_settings->ServersPath;
        m_servers->LaunchHidden = m_settings->ServerLaunchHidden;
        m_servers->LaunchTerminal = m_settings->ServerLaunchTerminal;
        m_servers->OptionalEnabled = m_settings->ServerOptionalEnabled;
        m_servers->Configuration = m_settings->ServerConfig;

        if (String::IsNullOrWhiteSpace(m_settings->ServersPath))
        {
            m_srvStatusText->Text = "Servers path is not set (Settings): status works, Start needs it.";
        }

        m_srvTimer = gcnew System::Windows::Threading::DispatcherTimer();
        m_srvTimer->Interval = TimeSpan::FromSeconds(3.0);
        m_srvTimer->Tick += gcnew EventHandler(this, &MainWindow::OnSrvTimerTick);
        m_srvTimer->Start();

        StartServerWorker(String::Empty, nullptr);
    }

    // Debug (0) / Release (1): which exe the next Start launches; remembered.
    void MainWindow::OnSrvBuildChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_srvBuild == nullptr || m_servers == nullptr)
        {
            return;
        }
        String^ config = (m_srvBuild->SelectedIndex == 1) ? "Release" : "Debug";
        m_servers->Configuration = config;
        m_settings->ServerConfig = config;
        try { m_settings->Save(m_configPath); } catch (Exception^) {}
        if (m_srvStatusText != nullptr)
        {
            m_srvStatusText->Text = config + " build selected: Start launches the " + (config == "Release" ? "<name>64.exe" : "<name>64_d.exe")
                + " of each server. Servers that are already running keep running.";
        }
        StartServerWorker(String::Empty, nullptr);   // refresh the grid so "Not built" reflects the chosen build
    }

    // Open External (0) / Open Internal (1): applies to the next Start and is remembered.
    void MainWindow::OnSrvLaunchModeChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_srvLaunchMode == nullptr || m_servers == nullptr)
        {
            return;
        }
        bool hidden = (m_srvLaunchMode->SelectedIndex == 1);
        bool terminal = (m_srvLaunchMode->SelectedIndex == 2);
        m_servers->LaunchHidden = hidden;
        m_servers->LaunchTerminal = terminal;
        m_settings->ServerLaunchHidden = hidden;
        m_settings->ServerLaunchTerminal = terminal;
        try { m_settings->Save(m_configPath); } catch (Exception^) {}
        if (m_srvStatusText != nullptr)
        {
            m_srvStatusText->Text = terminal
                ? gcnew String("Open External w Terminal: every server starts as a tab of one Windows Terminal window.")
                : (hidden
                    ? gcnew String("Open Internal: servers will start hidden. Use the log panel to watch them.")
                    : gcnew String("Open External: each server opens its own console window."));
        }
    }

    // Opens the selected server's Lua config in the default editor.
    void MainWindow::OnSrvConfigClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            ServerRow^ row = (m_srvGrid == nullptr) ? nullptr : dynamic_cast<ServerRow^>(m_srvGrid->SelectedItem);
            if (row == nullptr)
            {
                m_srvStatusText->Text = "Select a server first.";
                return;
            }
            m_servers->ServersPath = m_settings->ServersPath;
            String^ path = m_servers->ConfigPath(row->Index);
            if (path == nullptr)
            {
                m_srvStatusText->Text = row->Name + " has no config file (or the servers path is not set).";
                return;
            }
            System::Diagnostics::ProcessStartInfo^ psi = gcnew System::Diagnostics::ProcessStartInfo(path);
            psi->UseShellExecute = true;   // the default editor for .lua files
            System::Diagnostics::Process::Start(psi);
        }
        catch (Exception^ ex)
        {
            SetStatus("Could not open the config: " + ex->Message);
        }
    }

    void MainWindow::OnSrvTimerTick(Object^ /*sender*/, EventArgs^ /*e*/)
    {
        StartServerWorker(String::Empty, nullptr);   // ignored while a worker is running
    }

    void MainWindow::OnSrvRefreshClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        StartServerWorker(String::Empty, nullptr);
    }

    array<int>^ MainWindow::SelectedServerIndexes()
    {
        List<int>^ picked = gcnew List<int>();
        if (m_srvGrid != nullptr)
        {
            for each (Object^ item in m_srvGrid->SelectedItems)
            {
                ServerRow^ row = dynamic_cast<ServerRow^>(item);
                if (row != nullptr)
                {
                    picked->Add(row->Index);
                }
            }
        }
        picked->Sort();
        return picked->ToArray();
    }

    // Optional-servers checkbox: remembered, and applied to the next Start. Servers that are
    // already running are not touched (Stop All still stops every process).
    void MainWindow::OnSrvOptionalChanged(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_srvOptional == nullptr || m_servers == nullptr)
        {
            return;
        }
        bool enabled = m_srvOptional->IsChecked.HasValue && m_srvOptional->IsChecked.Value;
        m_servers->OptionalEnabled = enabled;
        m_settings->ServerOptionalEnabled = enabled;
        try { m_settings->Save(m_configPath); } catch (Exception^) {}
        if (m_srvStatusText != nullptr)
        {
            m_srvStatusText->Text = enabled
                ? gcnew String("Optional servers enabled: Start All also launches gmserver, mgateserver and mobileserver.")
                : gcnew String("Optional servers disabled: Start All / Start skip gmserver, mgateserver and mobileserver.");
        }
    }

    void MainWindow::OnSrvStartAllClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        // Leave the optional servers out of "Start All" when the box is unchecked.
        List<int>^ order = gcnew List<int>();
        for each (int index in ServerControl::StartOrder())
        {
            if (m_settings->ServerOptionalEnabled || !ServerControl::IsOptional(index))
            {
                order->Add(index);
            }
        }
        StartServerWorker("start", order->ToArray());
    }

    void MainWindow::OnSrvStopAllClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        System::Windows::MessageBoxResult answer = System::Windows::MessageBox::Show(
            m_window, "Stop every server process?\nPlayers will be disconnected. ",
            "Stop all servers", System::Windows::MessageBoxButton::YesNo, System::Windows::MessageBoxImage::Warning);
        if (answer == System::Windows::MessageBoxResult::Yes)
        {
            StartServerWorker("stop", ServerControl::StopOrder());
        }
    }

    void MainWindow::OnSrvSelectedClick(Object^ sender, RoutedEventArgs^ /*e*/)
    {
        array<int>^ picked = SelectedServerIndexes();
        if (picked->Length == 0)
        {
            if (m_srvStatusText != nullptr) m_srvStatusText->Text = "Select one or more servers first.";
            return;
        }

        String^ action = "start";
        if (Object::ReferenceEquals(sender, m_srvStop))         action = "stop";
        else if (Object::ReferenceEquals(sender, m_srvRestart)) action = "restart";

        if (!String::Equals(action, "start"))
        {
            // Stop in reverse start order, like Stop All.
            Array::Reverse(picked);
        }
        StartServerWorker(action, picked);
    }

    // Runs one action (or just a status refresh when action is empty) on a worker
    // thread. Refresh requests are dropped while busy; action requests report it.
    void MainWindow::StartServerWorker(String^ action, array<int>^ indexes)
    {
        if (m_servers == nullptr)
        {
            return;
        }
        if (m_srvBusy)
        {
            if (!String::IsNullOrEmpty(action) && m_srvStatusText != nullptr)
            {
                m_srvStatusText->Text = "Busy - wait for the current operation to finish.";
            }
            return;
        }

        m_srvBusy    = true;
        m_srvAction  = action;
        m_srvIndexes = indexes;
        m_srvResult  = String::Empty;
        m_servers->ServersPath = m_settings->ServersPath;

        if (!String::IsNullOrEmpty(action))
        {
            array<Button^>^ buttons = gcnew array<Button^> { m_srvStartAll, m_srvStopAll, m_srvStart, m_srvStop, m_srvRestart };
            for each (Button^ b in buttons)
            {
                if (b != nullptr) b->IsEnabled = false;
            }
            if (m_srvStatusText != nullptr) m_srvStatusText->Text = "Working...";
        }

        System::Threading::Thread^ worker = gcnew System::Threading::Thread(
            gcnew System::Threading::ThreadStart(this, &MainWindow::ServerWorker));
        worker->IsBackground = true;
        worker->Start();
    }

    void MainWindow::ServerWorker()
    {
        try
        {
            if (!String::IsNullOrEmpty(m_srvAction) && m_srvIndexes != nullptr)
            {
                List<String^>^ problems = gcnew List<String^>();
                int ok = 0;
                bool restart = String::Equals(m_srvAction, "restart");

                if (String::Equals(m_srvAction, "stop") || restart)
                {
                    for each (int index in m_srvIndexes)
                    {
                        String^ r = m_servers->Stop(index);
                        if (r->StartsWith("Stopped")) ++ok; else problems->Add(r);
                    }
                    if (restart)
                    {
                        System::Threading::Thread::Sleep(1500);
                        Array::Reverse(m_srvIndexes);   // start in launch order again
                    }
                }
                if (String::Equals(m_srvAction, "start") || restart)
                {
                    ok = restart ? 0 : ok;
                    for (int i = 0; i < m_srvIndexes->Length; ++i)
                    {
                        String^ r = m_servers->Start(m_srvIndexes[i]);
                        if (r->StartsWith("Started"))
                        {
                            ++ok;
                            if (i + 1 < m_srvIndexes->Length) System::Threading::Thread::Sleep(1500);   // let each server bind first
                        }
                        else problems->Add(r);
                    }
                }

                String^ verb = String::Equals(m_srvAction, "stop") ? gcnew String("Stopped")
                             : (restart ? gcnew String("Restarted") : gcnew String("Started"));
                m_srvResult = verb + " " + ok.ToString() + " server(s).";
                if (problems->Count > 0)
                {
                    m_srvResult = m_srvResult + " Problems: " + String::Join("; ", problems);
                }
            }
            m_srvSnapshot = m_servers->Snapshot();
        }
        catch (Exception^ ex)
        {
            m_srvResult = "Server control error: " + ex->Message;
        }

        try
        {
            m_window->Dispatcher->BeginInvoke(System::Windows::Threading::DispatcherPriority::Normal,
                                              gcnew System::Action(this, &MainWindow::OnServerWorkerDone));
        }
        catch (Exception^)
        {
            m_srvBusy = false;   // window is closing
        }
    }

    // ---- server log panel ----------------------------------------------------

    void MainWindow::OnSrvSelectionChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_srvSuppressSel || m_srvGrid == nullptr)
        {
            return;
        }
        ServerRow^ row = dynamic_cast<ServerRow^>(m_srvGrid->SelectedItem);
        int index = (row == nullptr) ? -1 : row->Index;
        if (index != m_srvLogIndex)
        {
            m_srvLogIndex = index;
            RefreshServerLog(true);
        }
    }

    // Shows the last ~256 KB of the newest log of the selected server. Cheap enough
    // for the UI thread; skipped when the file has not changed since the last read.
    void MainWindow::RefreshServerLog(bool force)
    {
        if (m_srvLogBox == nullptr || m_servers == nullptr)
        {
            return;
        }

        if (m_srvLogIndex < 0)
        {
            m_srvLogTitle->Text = "LOG - select a server above";
            m_srvLogBox->Text = String::Empty;
            m_srvLogFile = nullptr;
            return;
        }

        String^ name = ServerControl::NameOf(m_srvLogIndex);
        m_servers->ServersPath = m_settings->ServersPath;
        // Prefer the log of the process that is running right now; an older run's log is only a fallback.
        String^ runningPid = nullptr;
        if (m_srvSnapshot != nullptr)
        {
            for each (ServerRow^ row in m_srvSnapshot)
            {
                if (row->Index == m_srvLogIndex && String::Equals(row->Status, "Running")) { runningPid = row->Pid; break; }
            }
        }
        String^ path = m_servers->LatestLog(m_srvLogIndex, runningPid);
        if (path == nullptr)
        {
            String^ folder = m_servers->LogFolder(m_srvLogIndex);
            m_srvLogTitle->Text = "LOG - " + name;
            m_srvLogBox->Text = (folder == nullptr)
                ? gcnew String("No log file found yet for this server (logs are written to NewServer\\bin\\log\\<date>\\).")
                : ("No log file found in " + folder);
            m_srvLogFile = nullptr;
            return;
        }

        try
        {
            FileInfo^ info = gcnew FileInfo(path);
            long long stamp = info->Length + info->LastWriteTimeUtc.Ticks;
            if (!force && String::Equals(path, m_srvLogFile) && stamp == m_srvLogStamp)
            {
                return;
            }

            const long long kTailBytes = 256 * 1024;
            String^ text;
            FileStream^ stream = gcnew FileStream(path, FileMode::Open, FileAccess::Read, FileShare::ReadWrite | FileShare::Delete);
            try
            {
                long long start = (stream->Length > kTailBytes) ? stream->Length - kTailBytes : 0;
                stream->Seek(start, SeekOrigin::Begin);
                array<Byte>^ buffer = gcnew array<Byte>(static_cast<int>(stream->Length - start));
                int read = stream->Read(buffer, 0, buffer->Length);
                text = System::Text::Encoding::UTF8->GetString(buffer, 0, read);
                if (start > 0)
                {
                    int firstBreak = text->IndexOf(L'\n');   // drop the partial first line
                    if (firstBreak >= 0) text = text->Substring(firstBreak + 1);
                }
            }
            finally
            {
                stream->Close();
            }

            m_srvLogFile  = path;
            m_srvLogStamp = stamp;
            String^ state = String::IsNullOrEmpty(runningPid)
                ? gcnew String("  |  not running - log of the last run")
                : ("  |  running, PID " + runningPid);
            m_srvLogTitle->Text = "LOG - " + name + "  |  " + Path::GetFileName(path) + "  |  " + String::Format("{0:N0}", info->Length / 1024) + " KB" + state;
            if (info->Length == 0 && !String::IsNullOrEmpty(runningPid))
            {
                text = "This server is running (PID " + runningPid + ") but has not written anything to its log file yet.\r\n" +
                       "The older log files in this folder belong to earlier runs. If it never fills, check the server's console window\r\n" +
                       "(start it with Open External or Open External w Terminal).";
            }
            m_srvLogBox->Text = text;
            if (m_srvLogFollow->IsChecked.HasValue && m_srvLogFollow->IsChecked.Value)
            {
                m_srvLogBox->ScrollToEnd();
            }
        }
        catch (Exception^ ex)
        {
            m_srvLogTitle->Text = "LOG - " + name;
            m_srvLogBox->Text = "Could not read the log: " + ex->Message;
        }
    }

    void MainWindow::OnSrvLogOpenFileClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            if (String::IsNullOrEmpty(m_srvLogFile) || !File::Exists(m_srvLogFile)) { SetStatus("No log file selected."); return; }
            System::Diagnostics::Process::Start(m_srvLogFile);
        }
        catch (Exception^ ex) { SetStatus("Could not open the log: " + ex->Message); }
    }

    void MainWindow::OnSrvLogOpenFolderClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            String^ folder = (m_servers == nullptr || m_srvLogIndex < 0) ? nullptr : m_servers->LogFolder(m_srvLogIndex);
            if (String::IsNullOrEmpty(folder) || !Directory::Exists(folder)) { SetStatus("No log folder for this server."); return; }
            System::Diagnostics::Process::Start(folder);
        }
        catch (Exception^ ex) { SetStatus("Could not open the folder: " + ex->Message); }
    }

    void MainWindow::OnServerWorkerDone()
    {
        m_srvBusy = false;

        // The page may have been navigated away from while the worker ran.
        if (m_srvGrid == nullptr)
        {
            return;
        }

        // Keep the selection across the refresh (rows are rebuilt each time).
        HashSet<int>^ selected = gcnew HashSet<int>();
        for each (Object^ item in m_srvGrid->SelectedItems)
        {
            ServerRow^ row = dynamic_cast<ServerRow^>(item);
            if (row != nullptr) selected->Add(row->Index);
        }

        if (m_srvSnapshot != nullptr)
        {
            m_srvSuppressSel = true;   // rebuilding rows must not look like the user changing selection
            try
            {
                m_srvGrid->ItemsSource = m_srvSnapshot;
                for each (ServerRow^ row in m_srvSnapshot)
                {
                    if (selected->Contains(row->Index) ||
                        (selected->Count == 0 && row->Index == m_srvLogIndex && m_srvLogIndex >= 0))
                    {
                        m_srvGrid->SelectedItems->Add(row);
                    }
                }
            }
            finally
            {
                m_srvSuppressSel = false;
            }
            RefreshServerLog(false);   // pick up new log lines every poll
        }

        array<Button^>^ buttons = gcnew array<Button^> { m_srvStartAll, m_srvStopAll, m_srvStart, m_srvStop, m_srvRestart };
        for each (Button^ b in buttons)
        {
            if (b != nullptr) b->IsEnabled = true;
        }

        if (!String::IsNullOrEmpty(m_srvResult) && m_srvStatusText != nullptr)
        {
            m_srvStatusText->Text = m_srvResult;
            SetStatus(m_srvResult);
        }
    }

    // =========================================================================
    // MySQL connection (DbBridge) + Database page
    // =========================================================================

    void MainWindow::LoadDbParamsFromSettings()
    {
        m_dbHost   = m_settings->DbHost;
        m_dbPort   = m_settings->DbPort;
        m_dbUser   = m_settings->DbUser;
        m_dbPass   = m_settings->DbPass;
        m_dbSchema = m_settings->GameSchema;
    }

    // Runs "test" (connect with the m_db* fields) or "query" (m_dbSql) on a worker thread.
    void MainWindow::StartDbTask(String^ action)
    {
        if (m_dbBusy)
        {
            return;
        }
        if (m_db == nullptr)
        {
            m_db = gcnew DbBridge();
        }
        m_dbBusy   = true;
        m_dbAction = action;
        m_dbOk     = false;
        m_dbMessage = String::Empty;
        m_dbTable  = nullptr;

        if (String::Equals(action, "test"))
        {
            m_dbState = "connecting...";
            UpdateDbStatus();
        }

        System::Threading::Thread^ worker = gcnew System::Threading::Thread(
            gcnew System::Threading::ThreadStart(this, &MainWindow::DbWorker));
        worker->IsBackground = true;
        worker->Start();
    }

    void MainWindow::DbWorker()
    {
        try
        {
            String^ message = String::Empty;
            bool needConnect = String::Equals(m_dbAction, "test") || !m_db->Connected;
            bool connected = true;
            if (needConnect)
            {
                connected = m_db->Connect(m_dbHost, m_dbPort, m_dbUser, m_dbPass, m_dbSchema, message);
            }

            if (!connected)
            {
                m_dbOk = false;
                m_dbMessage = message;
            }
            else if (String::Equals(m_dbAction, "test"))
            {
                m_dbOk = true;
                m_dbMessage = message;   // server version
            }
            else if (String::Equals(m_dbAction, "schemas"))
            {
                bool truncated = false;
                long long affected = 0;
                double ms = 0.0;
                System::Data::DataTable^ names = m_db->Query("SHOW DATABASES", 0, truncated, affected, ms);
                System::Collections::Generic::List<String^>^ list = gcnew System::Collections::Generic::List<String^>();
                for each (System::Data::DataRow^ row in names->Rows)
                {
                    String^ schemaName = Convert::ToString(row[0]);
                    if (!DbBrowser::IsHiddenSchema(schemaName)) list->Add(schemaName);
                }
                list->Sort(StringComparer::OrdinalIgnoreCase);
                m_dbSchemas = list;
                m_dbOk = true;
            }
            else
            {
                bool truncated = false;
                long long affected = 0;
                double ms = 0.0;
                if (!String::IsNullOrEmpty(m_dbRunSchema))
                {
                    String^ switchError;
                    if (!m_db->SelectSchema(m_dbRunSchema, switchError))
                    {
                        throw gcnew InvalidOperationException("Cannot use schema '" + m_dbRunSchema + "': " + switchError);
                    }
                }
                m_dbTable = m_db->Query(m_dbSql, 5000, truncated, affected, ms);
                m_dbTruncated = truncated;
                m_dbAffected = affected;
                m_dbMs = ms;
                m_dbOk = true;
            }
        }
        catch (Exception^ ex)
        {
            m_dbOk = false;
            m_dbMessage = ex->Message;
        }

        try
        {
            m_window->Dispatcher->BeginInvoke(System::Windows::Threading::DispatcherPriority::Normal,
                                              gcnew System::Action(this, &MainWindow::OnDbWorkerDone));
        }
        catch (Exception^)
        {
            m_dbBusy = false;   // window is closing
        }
    }

    void MainWindow::OnDbWorkerDone()
    {
        m_dbBusy = false;

        if (String::Equals(m_dbAction, "test"))
        {
            m_dbState = m_dbOk ? ("connected (MySQL " + m_dbMessage + ")") : ("connection failed: " + m_dbMessage);
            UpdateDbStatus();

            if (m_currentPage != nullptr && String::Equals(m_currentPageFile, "Settings.xaml"))
            {
                TextBlock^ status = dynamic_cast<TextBlock^>(m_currentPage->FindName("SettingsStatusText"));
                if (status != nullptr) status->Text = "Database: " + m_dbState;
            }
            SetStatus("Database: " + m_dbState);
        }
        else if (String::Equals(m_dbAction, "schemas"))
        {
            FillSchemaBox();
            if (m_dbStatus != nullptr)
            {
                int schemaCount = (m_dbSchemas == nullptr) ? 0 : m_dbSchemas->Count;
                m_dbStatus->Text = m_dbOk ? String::Format("Schema list loaded ({0}).", schemaCount)
                                          : ("Could not list schemas: " + m_dbMessage);
            }
            if (m_dbRunButton != nullptr) m_dbRunButton->IsEnabled = true;
        }
        else
        {
            if (m_dbOk && (String::IsNullOrEmpty(m_dbState) || !m_dbState->StartsWith("connected")))
            {
                m_dbState = "connected";
                UpdateDbStatus();
            }
            if (m_dbGrid != nullptr && m_dbStatus != nullptr)
            {
                if (!m_dbOk)
                {
                    m_dbGrid->ItemsSource = nullptr;
                    m_dbStatus->Text = "Error: " + m_dbMessage;
                }
                else if (m_dbTable != nullptr && m_dbTable->Columns->Count > 0)
                {
                    m_dbGrid->ItemsSource = m_dbTable->DefaultView;
                    m_dbStatus->Text = String::Format("{0:N0} row(s) in {1:N0} ms", m_dbTable->Rows->Count, m_dbMs) +
                        (m_dbTruncated ? gcnew String("  (limited to the first 5,000 rows)") : String::Empty);
                }
                else
                {
                    m_dbGrid->ItemsSource = nullptr;
                    m_dbStatus->Text = String::Format("OK - {0:N0} row(s) affected in {1:N0} ms", m_dbAffected, m_dbMs);
                }
            }
            if (m_dbRunButton != nullptr) m_dbRunButton->IsEnabled = true;
        }
    }

    void MainWindow::OnTestDbClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_currentPage == nullptr) return;
        try
        {
            TextBox^     host   = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbHostBox"));
            TextBox^     port   = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbPortBox"));
            TextBox^     user   = safe_cast<TextBox^>(FindRequired(m_currentPage, "DbUserBox"));
            PasswordBox^ pass   = safe_cast<PasswordBox^>(FindRequired(m_currentPage, "DbPassBox"));
            TextBox^     schema = safe_cast<TextBox^>(FindRequired(m_currentPage, "GameSchemaBox"));
            TextBlock^   status = safe_cast<TextBlock^>(FindRequired(m_currentPage, "SettingsStatusText"));

            int portNumber = 0;
            if (!Int32::TryParse(port->Text->Trim(), portNumber) || portNumber <= 0 || portNumber > 65535)
            {
                status->Text = "DB port must be a whole number between 1 and 65535.";
                return;
            }
            if (m_dbBusy)
            {
                status->Text = "A database operation is already running - try again in a moment.";
                return;
            }

            // Test the values as typed (not yet saved).
            m_dbHost = host->Text->Trim();  m_dbPort = portNumber;  m_dbUser = user->Text->Trim();
            m_dbPass = pass->Password;      m_dbSchema = schema->Text->Trim();
            status->Text = "Testing connection to " + m_dbHost + ":" + portNumber.ToString() + " ...";
            StartDbTask("test");
        }
        catch (Exception^ ex)
        {
            SetStatus("Test failed to start: " + ex->Message);
        }
    }

    void MainWindow::ClearDatabaseHandles()
    {
        m_dbSqlBox = nullptr;
        m_dbRunButton = nullptr;
        m_dbClearButton = nullptr;
        m_dbGrid = nullptr;
        m_dbStatus = nullptr;
        m_dbSchemaBox = nullptr;
        m_dbSchemaRefresh = nullptr;
    }

    void MainWindow::PopulateDatabasePage(FrameworkElement^ page)
    {
        m_dbSqlBox      = safe_cast<TextBox^>(FindRequired(page, "SqlEditorBox"));
        m_dbRunButton   = safe_cast<Button^>(FindRequired(page, "SqlRunButton"));
        m_dbClearButton = safe_cast<Button^>(FindRequired(page, "SqlClearButton"));
        m_dbGrid        = safe_cast<DataGrid^>(FindRequired(page, "SqlResultsGrid"));
        m_dbStatus      = safe_cast<TextBlock^>(FindRequired(page, "SqlStatusText"));
        m_dbSchemaBox     = safe_cast<ComboBox^>(FindRequired(page, "SqlSchemaBox"));
        m_dbSchemaRefresh = safe_cast<Button^>(FindRequired(page, "SqlSchemaRefreshButton"));
        if (String::IsNullOrEmpty(m_dbRunSchema)) m_dbRunSchema = m_settings->GameSchema;   // default to the game schema
        FillSchemaBox();   // before the handler is attached
        m_dbSchemaBox->SelectionChanged += gcnew SelectionChangedEventHandler(this, &MainWindow::OnDbSchemaChanged);
        m_dbSchemaRefresh->Click += gcnew RoutedEventHandler(this, &MainWindow::OnDbSchemaRefreshClick);

        m_dbRunButton->Click   += gcnew RoutedEventHandler(this, &MainWindow::OnDbRunClick);
        m_dbClearButton->Click += gcnew RoutedEventHandler(this, &MainWindow::OnDbClearClick);
        m_dbSqlBox->KeyDown    += gcnew System::Windows::Input::KeyEventHandler(this, &MainWindow::OnDbSqlKeyDown);
        m_dbGrid->AutoGeneratingColumn += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(this, &MainWindow::OnGdAutoGeneratingColumn);

        m_dbStatus->Text = DbSummary() + "  |  " + (String::IsNullOrEmpty(m_dbState) ? gcnew String("not connected") : m_dbState);
        if (m_dbRunButton != nullptr) m_dbRunButton->IsEnabled = !m_dbBusy;

        if (m_dbSchemas == nullptr && !m_dbBusy)
        {
            LoadDbParamsFromSettings();
            StartDbTask("schemas");   // fills the dropdown
        }
    }

    // Rebuilds the dropdown from the SHOW DATABASES list (or just the current schema until it loads).
    void MainWindow::FillSchemaBox()
    {
        if (m_dbSchemaBox == nullptr) return;
        m_dbSuppressSchema = true;
        try
        {
            m_dbSchemaBox->Items->Clear();
            bool found = false;
            if (m_dbSchemas != nullptr)
            {
                for each (String^ name in m_dbSchemas)
                {
                    m_dbSchemaBox->Items->Add(name);
                    if (String::Equals(name, m_dbRunSchema, StringComparison::OrdinalIgnoreCase)) found = true;
                }
            }
            if (!found && !String::IsNullOrEmpty(m_dbRunSchema)) m_dbSchemaBox->Items->Insert(0, m_dbRunSchema);
            m_dbSchemaBox->SelectedItem = m_dbRunSchema;
            if (m_dbSchemaBox->SelectedIndex < 0) m_dbSchemaBox->SelectedIndex = 0;
        }
        finally
        {
            m_dbSuppressSchema = false;
        }
    }

    void MainWindow::OnDbSchemaChanged(Object^ /*sender*/, SelectionChangedEventArgs^ /*e*/)
    {
        if (m_dbSuppressSchema || m_dbSchemaBox == nullptr) return;
        String^ chosen = dynamic_cast<String^>(m_dbSchemaBox->SelectedItem);
        if (!String::IsNullOrEmpty(chosen))
        {
            m_dbRunSchema = chosen;
            if (m_dbStatus != nullptr) m_dbStatus->Text = "Scripts will run against schema '" + chosen + "'.";
        }
    }

    void MainWindow::OnDbSchemaRefreshClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_dbBusy) { if (m_dbStatus != nullptr) m_dbStatus->Text = "A database operation is already running - try again in a moment."; return; }
        LoadDbParamsFromSettings();
        StartDbTask("schemas");
    }

    void MainWindow::OnDbClearClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_dbSqlBox != nullptr) m_dbSqlBox->Clear();
        if (m_dbGrid != nullptr) m_dbGrid->ItemsSource = nullptr;
        if (m_dbStatus != nullptr) m_dbStatus->Text = "Cleared.";
    }

    void MainWindow::OnDbSqlKeyDown(Object^ /*sender*/, System::Windows::Input::KeyEventArgs^ e)
    {
        bool ctrl = (System::Windows::Input::Keyboard::Modifiers & System::Windows::Input::ModifierKeys::Control) ==
                    System::Windows::Input::ModifierKeys::Control;
        if (ctrl && e->Key == System::Windows::Input::Key::Enter)
        {
            OnDbRunClick(nullptr, nullptr);
            e->Handled = true;
        }
    }

    void MainWindow::OnDbRunClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_dbSqlBox == nullptr || m_dbStatus == nullptr) return;

        // Run the selection if there is one, otherwise the whole box.
        String^ sql = (m_dbSqlBox->SelectionLength > 0) ? m_dbSqlBox->SelectedText : m_dbSqlBox->Text;
        sql = sql->Trim();
        if (sql->Length == 0)
        {
            m_dbStatus->Text = "Type a statement first.";
            return;
        }
        if (m_dbBusy)
        {
            m_dbStatus->Text = "A database operation is already running - try again in a moment.";
            return;
        }

        // Anything that is not a plain read asks first: this is the live game database.
        System::Text::RegularExpressions::Match^ first = System::Text::RegularExpressions::Regex::Match(sql, "^\\s*([A-Za-z]+)");
        String^ word = first->Success ? first->Groups[1]->Value->ToLowerInvariant() : String::Empty;
        bool readOnly = word == "select" || word == "show" || word == "describe" || word == "desc" ||
                        word == "explain" || word == "use" || word == "with";
        if (!readOnly)
        {
            System::Windows::MessageBoxResult answer = System::Windows::MessageBox::Show(
                m_window, "This statement can change data in the game database:\n\n" +
                (sql->Length > 400 ? sql->Substring(0, 400) + "..." : sql) + "\n\nSchema: " + (m_dbSchemaBox == nullptr ? gcnew String("(default)") : Convert::ToString(m_dbSchemaBox->SelectedItem)) + "\n\nRun it?",
                "Confirm SQL", System::Windows::MessageBoxButton::YesNo, System::Windows::MessageBoxImage::Warning);
            if (answer != System::Windows::MessageBoxResult::Yes) return;
        }

        LoadDbParamsFromSettings();
        String^ chosenSchema = (m_dbSchemaBox == nullptr) ? nullptr : dynamic_cast<String^>(m_dbSchemaBox->SelectedItem);
        if (!String::IsNullOrEmpty(chosenSchema)) m_dbRunSchema = chosenSchema;
        m_dbSql = sql;
        m_dbRunButton->IsEnabled = false;
        m_dbStatus->Text = "Running on schema '" + m_dbRunSchema + "...";
        StartDbTask("query");
    }

    // =========================================================================
    // Database browser page: schemas -> objects, with data / columns / indexes / DDL
    // =========================================================================

    static const int kBrowserPageSize = 500;

    void MainWindow::ClearBrowserHandles()
    {
        m_brTree = nullptr;  m_brFilter = nullptr;  m_brRefresh = nullptr;
        m_brTitle = nullptr;  m_brInfo = nullptr;  m_brStatus = nullptr;  m_brPageText = nullptr;
        m_brTabs = nullptr;
        m_brData = nullptr;  m_brCols = nullptr;  m_brIdx = nullptr;
        m_brDdl = nullptr;
        m_brPrev = nullptr;  m_brNext = nullptr;  m_brCopyDdl = nullptr;
    }

    void MainWindow::PopulateBrowserPage(FrameworkElement^ page)
    {
        m_brTree     = safe_cast<TreeView^>(FindRequired(page, "BrowserTree"));
        m_brFilter   = safe_cast<TextBox^>(FindRequired(page, "BrowserFilterBox"));
        m_brRefresh  = safe_cast<Button^>(FindRequired(page, "BrowserRefreshButton"));
        m_brTitle    = safe_cast<TextBlock^>(FindRequired(page, "BrowserTitleText"));
        m_brInfo     = safe_cast<TextBlock^>(FindRequired(page, "BrowserInfoText"));
        m_brStatus   = safe_cast<TextBlock^>(FindRequired(page, "BrowserStatusText"));
        m_brPageText = safe_cast<TextBlock^>(FindRequired(page, "BrowserPageText"));
        m_brTabs     = safe_cast<TabControl^>(FindRequired(page, "BrowserTabs"));
        m_brData     = safe_cast<DataGrid^>(FindRequired(page, "BrowserDataGrid"));
        m_brCols     = safe_cast<DataGrid^>(FindRequired(page, "BrowserColumnsGrid"));
        m_brIdx      = safe_cast<DataGrid^>(FindRequired(page, "BrowserIndexesGrid"));
        m_brDdl      = safe_cast<TextBox^>(FindRequired(page, "BrowserDdlBox"));
        m_brPrev     = safe_cast<Button^>(FindRequired(page, "BrowserPrevButton"));
        m_brNext     = safe_cast<Button^>(FindRequired(page, "BrowserNextButton"));
        m_brCopyDdl  = safe_cast<Button^>(FindRequired(page, "BrowserCopyDdlButton"));

        m_brTree->SelectedItemChanged += gcnew RoutedPropertyChangedEventHandler<Object^>(this, &MainWindow::OnBrTreeSelected);
        m_brFilter->TextChanged       += gcnew TextChangedEventHandler(this, &MainWindow::OnBrFilterChanged);
        m_brRefresh->Click            += gcnew RoutedEventHandler(this, &MainWindow::OnBrRefreshClick);
        m_brPrev->Click               += gcnew RoutedEventHandler(this, &MainWindow::OnBrPrevClick);
        m_brNext->Click               += gcnew RoutedEventHandler(this, &MainWindow::OnBrNextClick);
        m_brCopyDdl->Click            += gcnew RoutedEventHandler(this, &MainWindow::OnBrCopyDdlClick);
        m_brData->CellEditEnding      += gcnew EventHandler<DataGridCellEditEndingEventArgs^>(this, &MainWindow::OnBrCellEditEnding);
        m_brData->AutoGeneratingColumn += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(this, &MainWindow::OnGdAutoGeneratingColumn);
        m_brCols->AutoGeneratingColumn += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(this, &MainWindow::OnGdAutoGeneratingColumn);
        m_brIdx->AutoGeneratingColumn  += gcnew EventHandler<DataGridAutoGeneratingColumnEventArgs^>(this, &MainWindow::OnGdAutoGeneratingColumn);

        if (m_browser == nullptr)
        {
            m_browser = gcnew DbBrowser();
        }
        m_browser->Configure(m_settings->DbHost, m_settings->DbPort, m_settings->DbUser, m_settings->DbPass);

        m_brPrev->IsEnabled = false;
        m_brNext->IsEnabled = false;
        m_brPageText->Text = String::Empty;

        if (m_brSchemas != nullptr)
        {
            BuildBrowserTree();
            m_brStatus->Text = String::Format("{0} schema(s) (cached - Refresh to reload).", m_brSchemas->Count);
        }
        else
        {
            m_brStatus->Text = "Loading schemas...";
            StartBrowserJob("catalog", nullptr, 0);
        }
    }

    void MainWindow::StartBrowserJob(String^ action, BrowseNode^ node, int offset)
    {
        if (m_browser == nullptr) return;

        BrowserJob^ job = gcnew BrowserJob(m_browser, m_window->Dispatcher,
                                           gcnew System::Action<BrowserResult^>(this, &MainWindow::OnBrowserDone));
        job->Action = action;
        job->Offset = offset;
        job->Limit  = kBrowserPageSize;
        if (node != nullptr)
        {
            job->Schema = node->Schema;
            job->Name   = node->Name;
            job->Kind   = node->Kind;
        }
        if (String::Equals(action, "catalog"))      job->Seq = ++m_brSeqCatalog;
        else if (String::Equals(action, "data"))    job->Seq = ++m_brSeqData;
        else if (String::Equals(action, "columns")) job->Seq = ++m_brSeqCols;
        else if (String::Equals(action, "indexes")) job->Seq = ++m_brSeqIdx;
        else                                        job->Seq = ++m_brSeqDdl;
        job->Start();
    }

    // Applies a finished request; answers older than the newest request of their kind are dropped.
    void MainWindow::OnBrowserDone(BrowserResult^ r)
    {
        if (r == nullptr) return;

        if (String::Equals(r->Action, "catalog"))
        {
            if (r->Seq != m_brSeqCatalog) return;
            if (r->Ok) m_brSchemas = r->Schemas;
            if (m_brStatus == nullptr) return;   // page was left; the cache is kept for the next visit
            if (!r->Ok)
            {
                m_brStatus->Text = "Could not load schemas: " + r->Error;
                return;
            }
            BuildBrowserTree();
            m_brStatus->Text = String::Format("{0} schema(s) loaded in {1:N0} ms.", m_brSchemas->Count, r->Ms);
            return;
        }

        if (String::Equals(r->Action, "exec"))
        {
            BrowserEdit^ edit;
            if (m_brPending == nullptr || !m_brPending->TryGetValue(r->Seq, edit)) return;
            m_brPending->Remove(r->Seq);
            if (r->Ok && r->Affected >= 1)
            {
                if (m_brStatus != nullptr) m_brStatus->Text = "Saved: " + edit->Sql;
                return;
            }
            // Not saved: put the old value back so the grid never shows data the database does not have.
            try { edit->Row[edit->Column] = edit->OldValue; } catch (Exception^) {}
            if (m_brStatus != nullptr)
            {
                m_brStatus->Text = r->Ok ? ("No row matched, nothing changed (reverted): " + edit->Sql)
                                         : ("Update failed, reverted: " + r->Error);
            }
            return;
        }

        if (m_brTabs == nullptr) return;   // not on the page any more

        if (String::Equals(r->Action, "data"))
        {
            if (r->Seq != m_brSeqData) return;
            if (!r->Ok)
            {
                m_brData->ItemsSource = nullptr;
                m_brStatus->Text = "Data: " + r->Error;
                m_brPrev->IsEnabled = false;
                m_brNext->IsEnabled = false;
                return;
            }
            m_brOffset = r->Offset;
            m_brData->ItemsSource = r->Table->DefaultView;
            int count = r->Table->Rows->Count;
            m_brPrev->IsEnabled = m_brOffset > 0;
            m_brNext->IsEnabled = r->HasMore;
            m_brPageText->Text = (count == 0) ? gcnew String("no rows")
                                              : String::Format("rows {0:N0} - {1:N0}", m_brOffset + 1, m_brOffset + count);
            m_brStatus->Text = String::Format("{0:N0} row(s) read in {1:N0} ms.", count, r->Ms);
        }
        else if (String::Equals(r->Action, "columns"))
        {
            if (r->Seq != m_brSeqCols) return;
            m_brCols->ItemsSource = r->Ok ? r->Table->DefaultView : nullptr;
            if (!r->Ok) m_brStatus->Text = "Columns: " + r->Error;
            if (r->Ok)
            {
                // Remember the primary key: inline edits use it to address one row.
                if (m_brPk == nullptr) m_brPk = gcnew List<String^>();
                m_brPk->Clear();
                for each (System::Data::DataRow^ row in r->Table->Rows)
                {
                    if (String::Equals(Convert::ToString(row["Key"]), "PRI")) m_brPk->Add(Convert::ToString(row["Column"]));
                }
                m_brColsKnown = true;
            }
        }
        else if (String::Equals(r->Action, "indexes"))
        {
            if (r->Seq != m_brSeqIdx) return;
            m_brIdx->ItemsSource = r->Ok ? r->Table->DefaultView : nullptr;
            if (!r->Ok) m_brStatus->Text = "Indexes: " + r->Error;
        }
        else
        {
            if (r->Seq != m_brSeqDdl) return;
            m_brDdl->Text = r->Ok ? r->Text : ("-- " + r->Error);
        }
    }

    void MainWindow::BuildBrowserTree()
    {
        if (m_brTree == nullptr || m_brSchemas == nullptr) return;

        String^ filter = m_brFilter->Text->Trim();
        bool filtering = filter->Length > 0;

        array<String^>^ kinds  = gcnew array<String^> { "table", "view", "procedure", "function" };
        array<String^>^ labels = gcnew array<String^> { "Tables", "Views", "Procedures", "Functions" };

        m_brSuppress = true;
        try
        {
            m_brTree->Items->Clear();
            for each (BrowseNode^ schema in m_brSchemas)
            {
                TreeViewItem^ schemaItem = gcnew TreeViewItem();
                schemaItem->Tag = schema;
                int shown = 0;

                for (int k = 0; k < kinds->Length; ++k)
                {
                    TreeViewItem^ group = gcnew TreeViewItem();
                    int count = 0;
                    for each (BrowseNode^ child in schema->Children)
                    {
                        if (!String::Equals(child->Kind, kinds[k])) continue;
                        if (filtering && child->Name->IndexOf(filter, StringComparison::OrdinalIgnoreCase) < 0) continue;
                        TreeViewItem^ leaf = gcnew TreeViewItem();
                        leaf->Header = child->Name;
                        leaf->Tag = child;
                        leaf->ToolTip = child->Info;
                        group->Items->Add(leaf);
                        ++count;
                    }
                    if (count == 0) continue;
                    group->Header = String::Format("{0} ({1:N0})", labels[k], count);
                    group->IsExpanded = filtering;
                    schemaItem->Items->Add(group);
                    shown += count;
                }

                if (filtering && shown == 0) continue;   // hide schemas with no match while filtering
                schemaItem->Header = schema->Name;
                schemaItem->IsExpanded = filtering || String::Equals(schema->Name, m_settings->GameSchema, StringComparison::OrdinalIgnoreCase);
                m_brTree->Items->Add(schemaItem);
            }
        }
        finally
        {
            m_brSuppress = false;
        }
    }

    void MainWindow::SelectBrowserNode(BrowseNode^ node)
    {
        m_brSelected = node;
        m_brOffset = 0;
        m_brTitle->Text = node->Schema + "." + node->Name;
        m_brInfo->Text = node->Kind + (String::IsNullOrEmpty(node->Info) ? String::Empty : ("  -  " + node->Info));
        m_brDdl->Text = "Loading...";
        if (m_brPk == nullptr) m_brPk = gcnew List<String^>();
        m_brPk->Clear();
        m_brColsKnown = false;
        m_brData->IsReadOnly = !String::Equals(node->Kind, "table");   // views and routines are not editable

        bool isTable = String::Equals(node->Kind, "table") || String::Equals(node->Kind, "view");
        if (isTable)
        {
            StartBrowserJob("data", node, 0);
            StartBrowserJob("columns", node, 0);
            StartBrowserJob("indexes", node, 0);
        }
        else
        {
            // procedures / functions only have a definition
            ++m_brSeqData; ++m_brSeqCols; ++m_brSeqIdx;
            m_brData->ItemsSource = nullptr;
            m_brCols->ItemsSource = nullptr;
            m_brIdx->ItemsSource = nullptr;
            m_brPrev->IsEnabled = false;
            m_brNext->IsEnabled = false;
            m_brPageText->Text = String::Empty;
            m_brTabs->SelectedIndex = 3;   // DDL
        }
        StartBrowserJob("ddl", node, 0);
    }

    void MainWindow::OnBrTreeSelected(Object^ /*sender*/, RoutedPropertyChangedEventArgs<Object^>^ e)
    {
        if (m_brSuppress || e == nullptr || m_brTree == nullptr) return;
        TreeViewItem^ item = dynamic_cast<TreeViewItem^>(e->NewValue);
        BrowseNode^ node = (item == nullptr) ? nullptr : dynamic_cast<BrowseNode^>(item->Tag);
        if (node == nullptr || String::Equals(node->Kind, "schema")) return;   // groups / schema headers: just expand
        SelectBrowserNode(node);
    }

    void MainWindow::OnBrFilterChanged(Object^ /*sender*/, TextChangedEventArgs^ /*e*/)
    {
        BuildBrowserTree();
    }

    void MainWindow::OnBrRefreshClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_browser == nullptr) return;
        m_browser->Configure(m_settings->DbHost, m_settings->DbPort, m_settings->DbUser, m_settings->DbPass);
        m_brStatus->Text = "Loading schemas...";
        StartBrowserJob("catalog", nullptr, 0);
    }

    void MainWindow::OnBrPrevClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_brSelected == nullptr || m_brOffset <= 0) return;
        StartBrowserJob("data", m_brSelected, Math::Max(0, m_brOffset - kBrowserPageSize));
    }

    void MainWindow::OnBrNextClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        if (m_brSelected == nullptr) return;
        StartBrowserJob("data", m_brSelected, m_brOffset + kBrowserPageSize);
    }

    void MainWindow::OnBrCopyDdlClick(Object^ /*sender*/, RoutedEventArgs^ /*e*/)
    {
        try
        {
            if (m_brDdl != nullptr && !String::IsNullOrEmpty(m_brDdl->Text))
            {
                System::Windows::Clipboard::SetDataObject(m_brDdl->Text, true);
                SetStatus("Copied the definition to the clipboard.");
            }
        }
        catch (Exception^ ex)
        {
            SetStatus("Could not copy: " + ex->Message);
        }
    }

    // ---- inline cell editing: one edited cell -> one UPDATE ... LIMIT 1 ---------------

    static String^ SqlEscapeString(String^ value)
    {
        System::Text::StringBuilder^ sb = gcnew System::Text::StringBuilder();
        for each (wchar_t c in value)
        {
            if (c == L'\\')       sb->Append("\\\\");
            else if (c == L'\'')  sb->Append("''");
            else if (c == L'\0')  sb->Append("\\0");
            else if (c == L'\n')  sb->Append("\\n");
            else if (c == L'\r')  sb->Append("\\r");
            else if (c == L'\x1a') sb->Append("\\Z");
            else                  sb->Append(c);
        }
        return sb->ToString();
    }

    // SQL text for a cell value: NULL, a plain integer, or a quoted/escaped string.
    static String^ SqlLiteralFor(Object^ value)
    {
        if (value == nullptr || value == DBNull::Value) return "NULL";
        if (value->GetType() == Int64::typeid) return Convert::ToString(value, System::Globalization::CultureInfo::InvariantCulture);
        return "'" + SqlEscapeString(Convert::ToString(value)) + "'";
    }

    // Fires when a Data-grid cell edit ends. Enter / leaving the cell commits it: the UPDATE runs at once
    // on a worker thread and the cell is reverted if the database rejects it. Esc cancels (no event work).
    void MainWindow::OnBrCellEditEnding(Object^ /*sender*/, DataGridCellEditEndingEventArgs^ e)
    {
        if (e->EditAction != DataGridEditAction::Commit || m_brSelected == nullptr || m_browser == nullptr) return;

        try
        {
            System::Data::DataRowView^ rowView = dynamic_cast<System::Data::DataRowView^>(e->Row->Item);
            TextBox^ box = dynamic_cast<TextBox^>(e->EditingElement);
            String^ column = e->Column->SortMemberPath;
            if (rowView == nullptr || box == nullptr || String::IsNullOrEmpty(column)) return;

            if (!m_brColsKnown)
            {
                e->Cancel = true;
                m_brStatus->Text = "Column information is still loading - press Enter again in a moment.";
                return;
            }

            System::Data::DataColumn^ dataColumn = rowView->Row->Table->Columns[column];
            Object^ oldValue = rowView[column];
            String^ text = box->Text;

            Object^ newValue;
            if (String::Equals(text, "NULL"))
            {
                newValue = DBNull::Value;
            }
            else if (dataColumn->DataType == Int64::typeid)
            {
                long long number = 0;
                if (!Int64::TryParse(text->Trim(), number))
                {
                    e->Cancel = true;   // stay in the cell
                    m_brStatus->Text = "'" + text + "' is not a whole number (column " + column + "). Esc cancels.";
                    return;
                }
                newValue = number;
            }
            else
            {
                newValue = text;
            }

            // Nothing changed -> nothing to run.
            bool oldNull = (oldValue == DBNull::Value), newNull = (newValue == DBNull::Value);
            if ((oldNull && newNull) || (!oldNull && !newNull && String::Equals(Convert::ToString(oldValue), Convert::ToString(newValue))) ||
                (oldNull && !newNull && newValue->ToString()->Length == 0))
            {
                return;
            }

            // Address exactly one row: by primary key, else (no key) by every column with null-safe equality.
            List<String^>^ conditions = gcnew List<String^>();
            bool usedKey = (m_brPk != nullptr && m_brPk->Count > 0);
            if (usedKey)
            {
                for each (String^ key in m_brPk)
                {
                    conditions->Add(DbBrowser::Quote(key) + " <=> " + SqlLiteralFor(rowView[key]));
                }
            }
            else
            {
                for each (System::Data::DataColumn^ c in rowView->Row->Table->Columns)
                {
                    conditions->Add(DbBrowser::Quote(c->ColumnName) + " <=> " + SqlLiteralFor(rowView[c->ColumnName]));
                }
            }

            String^ sql = "UPDATE " + DbBrowser::Quote(m_brSelected->Schema) + "." + DbBrowser::Quote(m_brSelected->Name) +
                          " SET " + DbBrowser::Quote(column) + " = " + SqlLiteralFor(newValue) +
                          " WHERE " + String::Join(" AND ", conditions) + " LIMIT 1";

            BrowserEdit^ edit = gcnew BrowserEdit();
            edit->Row = rowView;
            edit->Column = column;
            edit->OldValue = oldValue;
            edit->Sql = sql;

            if (m_brPending == nullptr) m_brPending = gcnew Dictionary<int, BrowserEdit^>();
            int seq = ++m_brSeqExec;
            m_brPending[seq] = edit;

            BrowserJob^ job = gcnew BrowserJob(m_browser, m_window->Dispatcher,
                                               gcnew System::Action<BrowserResult^>(this, &MainWindow::OnBrowserDone));
            job->Action = "exec";
            job->Sql = sql;
            job->Seq = seq;
            job->Start();

            m_brStatus->Text = usedKey ? gcnew String("Saving...")
                                       : gcnew String("Saving... (table has no primary key: row matched on all its columns)");
        }
        catch (Exception^ ex)
        {
            e->Cancel = true;
            m_brStatus->Text = "Edit failed: " + ex->Message;
        }
    }

    // =========================================================================
    // Accounts / Characters (PlayerAdmin)
    // =========================================================================

    void MainWindow::EnsurePlayers()
    {
        if (m_browser == nullptr)
        {
            m_browser = gcnew DbBrowser();
        }
        if (m_players == nullptr)
        {
            m_players = gcnew PlayerAdmin(m_window, m_settings, m_browser,
                                          gcnew System::Action<String^>(this, &MainWindow::SetStatus),
                                          gcnew System::Action<String^, String^>(this, &MainWindow::NavigateToPage), m_xamlRoot);
        }
    }

    // Switches to another page (by its nav Tag); `search` is handed to the Characters page.
    void MainWindow::NavigateToPage(String^ pageTag, String^ search)
    {
        m_pendingCharSearch = search;
        for each (Object^ entry in m_navList->Items)
        {
            ListBoxItem^ item = dynamic_cast<ListBoxItem^>(entry);
            if (item == nullptr || item->Tag == nullptr || !String::Equals(item->Tag->ToString(), pageTag)) continue;

            if (Object::ReferenceEquals(m_navList->SelectedItem, item))
            {
                NavigateTo(pageTag, (item->Content == nullptr) ? pageTag : item->Content->ToString());   // already selected: reload it
            }
            else
            {
                m_navList->SelectedItem = item;   // SelectionChanged -> NavigateTo
            }
            return;
        }
    }
}