using System.Net;
using System.Text.RegularExpressions;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public sealed class ContentView : Panel
{
    private WebBrowser? _browser;
    private readonly Label _placeholder;
    private long _generation;

    public ContentView()
    {
        BackColor = UiTheme.Field;
        _placeholder = new Label
        {
            Dock = DockStyle.Fill,
            Text = "正在加载区服信息 …",
            TextAlign = ContentAlignment.MiddleCenter,
            ForeColor = UiTheme.Muted,
            BackColor = UiTheme.Field
        };
        Controls.Add(_placeholder);
    }

    public async Task LoadPageAsync(string? url, HttpClient http, CancellationToken ct)
    {
        var gen = ++_generation;
        if (!Uri.TryCreate(url, UriKind.Absolute, out var uri) || uri.Scheme is not ("http" or "https"))
        {
            _placeholder.Text = "未配置内容链接";
            _placeholder.Visible = true;
            return;
        }

        try
        {
            _placeholder.Text = "正在加载内容 …";
            _placeholder.Visible = true;
            using var deadline = CancellationTokenSource.CreateLinkedTokenSource(ct);
            deadline.CancelAfter(TimeSpan.FromSeconds(8));
            ct = deadline.Token;
            using var response = await http.GetAsync(uri, HttpCompletionOption.ResponseHeadersRead, ct).ConfigureAwait(true);
            response.EnsureSuccessStatusCode();
            if (response.Content.Headers.ContentLength > 2_097_152)
                throw new InvalidDataException("内容页过大。");

            await using var stream = await response.Content.ReadAsStreamAsync(ct).ConfigureAwait(true);
            using var ms = new MemoryStream();
            var buffer = new byte[16384];
            int n;
            while ((n = await stream.ReadAsync(buffer, ct).ConfigureAwait(true)) > 0)
            {
                if (ms.Length + n > 2_097_152)
                    throw new InvalidDataException("内容页过大。");
                ms.Write(buffer, 0, n);
            }

            var html = ServerListService.Decode(ms.ToArray());
            html = Regex.Replace(html, @"<(script|object|iframe)\b[^>]*>.*?</\1\s*>", "", RegexOptions.IgnoreCase | RegexOptions.Singleline);
            html = Regex.Replace(html, @"<embed\b[^>]*>", "", RegexOptions.IgnoreCase);
            html = Regex.Replace(html, @"\s+on\w+\s*=\s*(""[^""]*""|'[^']*'|[^\s>]+)", "", RegexOptions.IgnoreCase);

            var inject = "<meta http-equiv='X-UA-Compatible' content='IE=edge'><meta charset='utf-8'><base href='"
                         + WebUtility.HtmlEncode(uri.AbsoluteUri)
                         + "'><style>html{width:100%!important;height:100%!important;margin:0!important;overflow:auto!important;}body{width:100%!important;height:auto!important;min-height:100%;margin:0!important;overflow:visible!important;box-sizing:border-box;}img{max-width:100%;}</style>";
            html = Regex.IsMatch(html, @"<head[^>]*>", RegexOptions.IgnoreCase)
                ? Regex.Replace(html, @"<head[^>]*>", m => m.Value + inject, RegexOptions.IgnoreCase)
                : "<!DOCTYPE html><html><head>" + inject + "</head><body>" + html + "</body></html>";

            if (IsDisposed || gen != _generation)
                return;

            EnsureBrowser();
            var browser = _browser!;
            var painted = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            void Ready(object? sender, WebBrowserDocumentCompletedEventArgs args)
            {
                if (gen == _generation && browser.ReadyState == WebBrowserReadyState.Complete)
                    painted.TrySetResult(true);
            }
            browser.DocumentCompleted += Ready;
            try
            {
                browser.DocumentText = html;
                _placeholder.Visible = false;
                // Slow third-party images must not block the launcher indefinitely.
                await Task.WhenAny(painted.Task, Task.Delay(TimeSpan.FromSeconds(4), ct));
                if (!IsDisposed && gen == _generation) browser.Update();
            }
            finally { browser.DocumentCompleted -= Ready; }
        }
        catch (OperationCanceledException)
        {
            if (!IsDisposed && gen == _generation)
            {
                _placeholder.Text = $"内容请求超时或取消";
                _placeholder.Visible = true;
            }
        }
        catch (Exception)
        {
            if (!IsDisposed && gen == _generation)
            {
                _placeholder.Text = $"内容加载失败";
                _placeholder.Visible = true;
            }
        }
    }

    private void EnsureBrowser()
    {
        if (_browser is not null)
            return;

        _browser = new WebBrowser
        {
            Dock = DockStyle.Fill,
            ScriptErrorsSuppressed = true,
            AllowWebBrowserDrop = false,
            IsWebBrowserContextMenuEnabled = false,
            WebBrowserShortcutsEnabled = false,
            ScrollBarsEnabled = true
        };
        _browser.NewWindow += (_, e) => e.Cancel = true;
        _browser.Navigating += (_, e) =>
        {
            if (e.Url is null)
                return;
            if (e.Url.Scheme is not ("http" or "https" or "about"))
                e.Cancel = true;
        };
        Controls.Add(_browser);
        _browser.BringToFront();
    }
}
