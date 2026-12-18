using System.Runtime.InteropServices;

using System.Security.Cryptography;

using System.Text;

using Microsoft.Win32;

using Wushuang.Launcher.Core;



namespace Wushuang.Launcher;



internal class BorderlessDialog : Form

{

    [DllImport("user32.dll")] private static extern bool ReleaseCapture();

    [DllImport("user32.dll")] private static extern IntPtr SendMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);



    public BorderlessDialog(string title, Size size)

    {

        Text = title;

        ClientSize = size;

        Font = new Font(UiTheme.FontName, 10f);

        ForeColor = UiTheme.Text;

        BackColor = UiTheme.Panel;

        FormBorderStyle = FormBorderStyle.None;

        StartPosition = FormStartPosition.CenterParent;

        MaximizeBox = false;

        MinimizeBox = false;

        ShowInTaskbar = false;

        AutoScaleMode = AutoScaleMode.Dpi;



        var close = new SkinButton

        {

            WindowGlyph = WindowButtonGlyph.Close,

            Bounds = new Rectangle(size.Width - 44, 10, 28, 28),

            Name = "dialogClose",

            Anchor = AnchorStyles.Top | AnchorStyles.Right,

            AccessibleName = "关闭窗口",

            TabStop = false,

            DialogResult = DialogResult.Cancel

        };

        close.Click += (_, _) => Close();

        Controls.Add(close);

        CancelButton = close;

        MouseDown += (_, e) =>

        {

            if (e.Button == MouseButtons.Left)

            {

                ReleaseCapture();

                SendMessage(Handle, 161, (IntPtr)2, IntPtr.Zero);

            }

        };

    }



    protected override void OnPaint(PaintEventArgs e)

    {

        base.OnPaint(e);

        using var pen = new Pen(UiTheme.Border);

        e.Graphics.DrawRectangle(pen, 0, 0, Width - 1, Height - 1);

    }

}



internal sealed class RegisterDialog : BorderlessDialog

{

    private readonly TextBox _account = UiTheme.MakeTextBox();

    private readonly TextBox _password = UiTheme.MakeTextBox(true);

    private readonly TextBox _confirm = UiTheme.MakeTextBox(true);

    private readonly TextBox _answer = UiTheme.MakeTextBox(true);

    private readonly TextBox _referral = UiTheme.MakeTextBox();

    private readonly ComboBox _question = new()

    {

        BackColor = UiTheme.Field,

        ForeColor = UiTheme.Text,

        Font = new Font(UiTheme.FontName, 10f),

        FlatStyle = FlatStyle.Flat,

        DropDownStyle = ComboBoxStyle.DropDownList,

        DrawMode = DrawMode.OwnerDrawFixed,

        ItemHeight = 28

    };

    private readonly Label _status;

    private readonly SkinButton _submit;

    private readonly ServerEndpoint _accountServer;

    private readonly GameServer _server;

    private readonly LauncherSettings _settings;

    private CancellationTokenSource? _cts;

    private bool _closing;



    public string CreatedAccount { get; private set; } = "";



    public RegisterDialog(ServerEndpoint accountServer, GameServer server, LauncherSettings settings)

        : base("注册账号", new Size(500, 640))

    {

        _accountServer = accountServer;

        _server = server;

        _settings = settings;



        Controls.Add(UiTheme.MakeLabel("创建你的账号", 20f, UiTheme.Accent, new Rectangle(28, 24, 440, 42), FontStyle.Bold));

        Controls.Add(UiTheme.MakeLabel("注册区服：" + MainForm.PlayerServerName(server.DisplayName), 9f, UiTheme.Muted, new Rectangle(30, 73, 440, 24)));



        _question.Items.AddRange([

            "你母亲的姓名是？",

            "你最喜欢的游戏是？",

            "你最喜欢的角色是？"

        ]);

        _question.SelectedIndex = 0;

        _question.DrawItem += (_, e) =>

        {

            e.DrawBackground();

            if (e.Index < 0) return;

            var text = _question.Items[e.Index]?.ToString() ?? "";

            TextRenderer.DrawText(e.Graphics, text, e.Font!, e.Bounds, _question.ForeColor,

                TextFormatFlags.VerticalCenter | TextFormatFlags.Left);

        };



        void AddField(string label, int y, Control box, int height = 42)

        {

            Controls.Add(UiTheme.MakeLabel(label, 10f, UiTheme.Muted, new Rectangle(30, y, 440, 22)));

            if (box is TextBox tb)

                Controls.Add(UiTheme.WrapField(tb, new Rectangle(30, y + 24, 440, height)));

            else

            {

                box.Bounds = new Rectangle(30, y + 24, 440, height);

                Controls.Add(box);

            }

        }



        AddField("账号（6–12 位，英文字母开头）", 105, _account);

        AddField("密码（6–18 位）", 185, _password);

        AddField("确认密码", 265, _confirm);

        AddField("密保问题", 345, _question, 36);

        AddField("密保答案", 415, _answer);

        AddField("推荐码（可选）", 495, _referral);



        _status = UiTheme.MakeLabel("", 9f, UiTheme.Accent, new Rectangle(30, 560, 280, 40));

        Controls.Add(_status);



        _submit = new SkinButton { Text = "注册账号", Bounds = new Rectangle(250, 565, 220, 44) };

        _submit.Click += async (_, _) => await SubmitAsync();

        Controls.Add(_submit);

        AcceptButton = _submit;



        FormClosing += (_, e) =>

        {

            // 注册成功主动关闭时不要当成「用户取消」

            if (_closing || _cts is null) return;

            e.Cancel = true;

            _cts.Cancel();

            _status.Text = "正在取消注册 …";

        };

    }



    private async Task SubmitAsync()

    {

        if (_cts is not null) return;

        using var cts = new CancellationTokenSource();

        _cts = cts;

        _submit.Enabled = false;

        _status.Text = "正在注册 …";

        try

        {

            var request = new RegistrationRequest(

                _account.Text.Trim(),

                _password.Text,

                _confirm.Text,

                _question.SelectedItem?.ToString() ?? "",

                _answer.Text.Trim(),

                _referral.Text.Trim(),

                GetDeviceCode(),

                _settings.PromotionUuid,

                _server.Endpoint);



            await new AccountRegistrationService().RegisterAsync(

                _accountServer,

                request,

                TimeSpan.FromSeconds(_settings.NetworkTimeoutSeconds),

                cts.Token);



            CreatedAccount = request.Account;

            _status.Text = "注册成功！";

            // 必须先标记成功关闭：设置 DialogResult 会立刻触发 FormClosing

            _closing = true;

            _cts = null;

            DialogResult = DialogResult.OK;

            Close();

        }

        catch (OperationCanceledException) when (_closing)

        {

            // 成功关闭过程中的取消令牌清理，忽略

        }

        catch (OperationCanceledException)

        {

            _status.Text = "注册已取消或超时；若提示账号已存在，说明此前可能已注册成功。";

        }

        catch (Exception)

        {

            _status.Text = "注册失败，请检查填写内容或更换账号后重试。";

            MessageBox.Show(this, _status.Text, "注册失败", MessageBoxButtons.OK, MessageBoxIcon.Exclamation);

        }

        finally

        {

            _cts = null;

            if (!_closing)

                _submit.Enabled = true;

        }

    }



    private static string GetDeviceCode()

    {

        try

        {

            using var key = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Cryptography");

            var guid = key?.GetValue("MachineGuid") as string;

            if (!string.IsNullOrWhiteSpace(guid))

                return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(guid)))[..32];

        }

        catch

        {

            // ignore

        }



        return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(Environment.MachineName)))[..32];

    }

}



internal sealed class SwvenGameLoginDialog : BorderlessDialog

{

    private readonly TextBox _account = UiTheme.MakeTextBox();

    private readonly TextBox _password = UiTheme.MakeTextBox(true);



    public string Account => _account.Text.Trim();

    public string Password => _password.Text;



    public SwvenGameLoginDialog(string defaultAccount, bool rejected = false)
        : base("账号登录", new Size(460, 320))
    {
        Controls.Add(UiTheme.MakeLabel("请输入本服账号密码",
            10f, UiTheme.Muted, new Rectangle(24, 46, 416, 24)));
        Controls.Add(UiTheme.MakeLabel(rejected ? "账号服拒绝登录（1281），请核对账号和密码后重试。" : "验证通过后启动游戏",
            10f, rejected ? UiTheme.Accent : UiTheme.Muted, new Rectangle(24, 74, 416, 25)));
        AddField("账号", 116, _account);
        AddField("密码", 164, _password);
        _account.Text = defaultAccount;
        _password.ImeMode = ImeMode.Disable;
        var show = new CheckBox { Text = "显示密码", AutoSize = true, ForeColor = UiTheme.Muted, Location = new Point(108, 194) };
        show.CheckedChanged += (_, _) => _password.UseSystemPasswordChar = !show.Checked;
        Controls.Add(show);
        var hint = UiTheme.MakeLabel("", 9f, UiTheme.Accent, new Rectangle(25, 224, 420, 24));
        Controls.Add(hint);
        void Hints()
        {
            var warnings = new List<string>();
            if (Control.IsKeyLocked(Keys.CapsLock)) warnings.Add("大写锁定已开启");
            if (_password.Text.Length != _password.Text.Trim().Length) warnings.Add("密码首尾含空格，将按原样提交");
            hint.Text = string.Join("  ", warnings);
        }
        _password.TextChanged += (_, _) => Hints();
        _password.KeyUp += (_, _) => Hints();
        Shown += (_, _) => { Hints(); if (defaultAccount.Length > 0) _password.Focus(); };
        var ok = new SkinButton { Text = rejected ? "重新登录" : "登录并启动", Bounds = new Rectangle(244, 260, 178, 40) };
        ok.Click += (_, _) =>
        {
            if (!System.Text.RegularExpressions.Regex.IsMatch(Account, @"\A[a-zA-Z0-9_]{1,32}\z"))
            { hint.Text = "账号仅支持 1 至 32 位字母、数字或下划线"; _account.Focus(); return; }
            if (Password.Length == 0 || Password.Any(c => char.IsControl(c) || c == '/'))
            { hint.Text = "请输入密码，不能含斜杠或控制符"; _password.Focus(); return; }
            DialogResult = DialogResult.OK;
        };
        var cancel = new SkinButton { Text = "取消", Bounds = new Rectangle(36, 260, 178, 40), DialogResult = DialogResult.Cancel };
        AcceptButton = ok;
        CancelButton = cancel;
        Controls.Add(ok);
        Controls.Add(cancel);
    }
    private void AddField(string label, int top, TextBox box)

    {

        Controls.Add(UiTheme.MakeLabel(label, 10f, UiTheme.Text, new Rectangle(28, top, 80, 24)));

        box.SetBounds(110, top - 2, 270, 32);

        Controls.Add(box);

    }

}

