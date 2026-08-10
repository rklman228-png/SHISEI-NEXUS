using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;
using System.Diagnostics;
using System.Reflection;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace WinBridge;

internal static class BootstrapProgram
{
    [STAThread]
    private static void Main(string[] args)
    {
        Directory.CreateDirectory(Program.BaseDir);

        var forceSetup = args.Any(a => string.Equals(a, "--setup", StringComparison.OrdinalIgnoreCase));
        if (forceSetup || !File.Exists(Program.NetworkPath))
        {
            var current = File.Exists(Program.NetworkPath) ? File.ReadAllText(Program.NetworkPath).Trim() : "";
            using var setup = new ZeroTierCentralSetupForm(current);
            if (setup.ShowDialog() != DialogResult.OK || string.IsNullOrWhiteSpace(setup.SelectedNetworkId))
                return;

            File.WriteAllText(Program.NetworkPath, setup.SelectedNetworkId);

            // Start a fresh process so Program.Main can initialize WinForms normally after
            // the browser window has been disposed.
            try
            {
                var exe = Environment.ProcessPath;
                if (!string.IsNullOrWhiteSpace(exe))
                    Process.Start(new ProcessStartInfo(exe) { UseShellExecute = true });
            }
            catch { }
            return;
        }

        var main = typeof(Program).GetMethod("Main", BindingFlags.Static | BindingFlags.NonPublic);
        if (main is null)
            throw new MissingMethodException("WinBridge Program.Main was not found.");
        main.Invoke(null, null);
    }
}

internal sealed class ZeroTierCentralSetupForm : Form
{
    private const string CentralUrl = "https://central.zerotier.com/";
    private static readonly Regex NetworkIdRegex = new(@"(?<![0-9a-fA-F])[0-9a-fA-F]{16}(?![0-9a-fA-F])", RegexOptions.Compiled);

    private readonly WebView2 _web = new();
    private readonly TextBox _address = new();
    private readonly TextBox _networkId = new();
    private readonly Label _status = new();
    private readonly Button _back = new();
    private readonly Button _forward = new();
    private readonly Button _reload = new();
    private readonly Button _home = new();
    private readonly Button _useId = new();
    private readonly Button _pasteId = new();
    private readonly Button _selectionId = new();

    public string SelectedNetworkId { get; private set; } = "";

    public ZeroTierCentralSetupForm(string currentNetworkId)
    {
        Text = "WinBridge — ZeroTier setup";
        StartPosition = FormStartPosition.CenterScreen;
        MinimumSize = new System.Drawing.Size(980, 680);
        ClientSize = new System.Drawing.Size(1180, 780);
        Icon = System.Drawing.SystemIcons.Application;

        var top = new Panel { Dock = DockStyle.Top, Height = 46, Padding = new Padding(8, 8, 8, 6) };
        _back.Text = "←";
        _forward.Text = "→";
        _reload.Text = "↻";
        _home.Text = "ZeroTier Central";
        foreach (var b in new[] { _back, _forward, _reload })
        {
            b.Width = 40;
            b.Dock = DockStyle.Left;
        }
        _home.Width = 126;
        _home.Dock = DockStyle.Left;
        _address.Dock = DockStyle.Fill;
        _address.Text = CentralUrl;
        _address.ReadOnly = true;
        top.Controls.Add(_address);
        top.Controls.Add(_home);
        top.Controls.Add(_reload);
        top.Controls.Add(_forward);
        top.Controls.Add(_back);

        var left = new Panel { Dock = DockStyle.Left, Width = 320, Padding = new Padding(16) };
        var title = new Label
        {
            Dock = DockStyle.Top,
            Height = 34,
            Font = new System.Drawing.Font(SystemFonts.MessageBoxFont.FontFamily, 13, System.Drawing.FontStyle.Bold),
            Text = "Настройка ZeroTier"
        };
        var help = new Label
        {
            Dock = DockStyle.Top,
            Height = 170,
            Text = "1. Войди в ZeroTier прямо в этом окне.\r\n\r\n2. Создай Organization/Network или открой уже созданную сеть.\r\n\r\n3. Скопируй 16-символьный Network ID.\r\n\r\n4. Вставь его ниже и нажми «Сохранить и запустить WinBridge».\r\n\r\nОтдельный браузер и приложение ZeroTier One на ПК не нужны."
        };
        var idLabel = new Label { Dock = DockStyle.Top, Height = 24, Text = "ZeroTier Network ID:" };
        _networkId.Dock = DockStyle.Top;
        _networkId.Height = 30;
        _networkId.Text = currentNetworkId;
        _networkId.Font = new System.Drawing.Font("Consolas", 11);

        _pasteId.Text = "Вставить из буфера";
        _pasteId.Dock = DockStyle.Top;
        _pasteId.Height = 34;
        _pasteId.Margin = new Padding(0, 8, 0, 0);

        _selectionId.Text = "Взять выделенный ID со страницы";
        _selectionId.Dock = DockStyle.Top;
        _selectionId.Height = 34;

        _useId.Text = "Сохранить и запустить WinBridge";
        _useId.Dock = DockStyle.Bottom;
        _useId.Height = 44;

        _status.Dock = DockStyle.Bottom;
        _status.Height = 78;
        _status.Text = "Откроется официальный ZeroTier Central.";

        left.Controls.Add(_selectionId);
        left.Controls.Add(_pasteId);
        left.Controls.Add(_networkId);
        left.Controls.Add(idLabel);
        left.Controls.Add(help);
        left.Controls.Add(title);
        left.Controls.Add(_status);
        left.Controls.Add(_useId);

        _web.Dock = DockStyle.Fill;
        Controls.Add(_web);
        Controls.Add(left);
        Controls.Add(top);

        _back.Click += (_, _) => { if (_web.CanGoBack) _web.GoBack(); };
        _forward.Click += (_, _) => { if (_web.CanGoForward) _web.GoForward(); };
        _reload.Click += (_, _) => _web.Reload();
        _home.Click += (_, _) => NavigateHome();
        _pasteId.Click += (_, _) => PasteNetworkId();
        _selectionId.Click += async (_, _) => await CaptureSelectionAsync();
        _useId.Click += (_, _) => SaveNetworkId();
        Shown += async (_, _) => await InitializeBrowserAsync();
    }

    private async Task InitializeBrowserAsync()
    {
        try
        {
            var userData = Path.Combine(Program.BaseDir, "central-webview2");
            Directory.CreateDirectory(userData);
            var environment = await CoreWebView2Environment.CreateAsync(userDataFolder: userData);
            await _web.EnsureCoreWebView2Async(environment);
            _web.CoreWebView2.Settings.AreDevToolsEnabled = false;
            _web.CoreWebView2.Settings.IsStatusBarEnabled = false;
            _web.CoreWebView2.Settings.AreBrowserAcceleratorKeysEnabled = true;
            _web.CoreWebView2.NavigationStarting += (_, e) => _address.Text = e.Uri;
            _web.CoreWebView2.NavigationCompleted += async (_, _) =>
            {
                _address.Text = _web.Source?.ToString() ?? CentralUrl;
                _back.Enabled = _web.CanGoBack;
                _forward.Enabled = _web.CanGoForward;
                TryNetworkIdFromText(_address.Text, quiet: true);
                await Task.CompletedTask;
            };
            _web.Source = new Uri(CentralUrl);
        }
        catch (WebView2RuntimeNotFoundException)
        {
            _status.Text = "В Windows не найден компонент Microsoft Edge WebView2 Runtime. На обычной Windows 11 он уже установлен системой.";
            MessageBox.Show(this,
                "Не найден системный компонент Microsoft Edge WebView2 Runtime. WinBridge использует его только как движок встроенного браузера.",
                "WinBridge", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        catch (Exception ex)
        {
            _status.Text = "Не удалось открыть ZeroTier Central: " + ex.Message;
        }
    }

    private void NavigateHome()
    {
        if (_web.CoreWebView2 is not null) _web.CoreWebView2.Navigate(CentralUrl);
    }

    private void PasteNetworkId()
    {
        try
        {
            var text = Clipboard.GetText().Trim();
            if (!TryNetworkIdFromText(text, quiet: false))
                _status.Text = "В буфере нет 16-символьного ZeroTier Network ID.";
        }
        catch { }
    }

    private async Task CaptureSelectionAsync()
    {
        if (_web.CoreWebView2 is null) return;
        try
        {
            var raw = await _web.ExecuteScriptAsync("window.getSelection().toString()");
            var selection = JsonSerializer.Deserialize<string>(raw) ?? "";
            if (!TryNetworkIdFromText(selection, quiet: false) &&
                !TryNetworkIdFromText(_web.Source?.ToString() ?? "", quiet: false))
            {
                _status.Text = "Выдели мышкой Network ID на странице ZeroTier и нажми кнопку ещё раз.";
            }
        }
        catch (Exception ex)
        {
            _status.Text = "Не удалось прочитать выделенный текст: " + ex.Message;
        }
    }

    private bool TryNetworkIdFromText(string text, bool quiet)
    {
        var match = NetworkIdRegex.Match(text ?? "");
        if (!match.Success) return false;
        var candidate = match.Value.ToLowerInvariant();
        if (!Program.TryNormalizeNetworkId(candidate, out var normalized, out _)) return false;
        _networkId.Text = normalized;
        if (!quiet) _status.Text = "Network ID найден: " + normalized;
        return true;
    }

    private void SaveNetworkId()
    {
        if (!Program.TryNormalizeNetworkId(_networkId.Text, out var normalized, out _))
        {
            _status.Text = "Network ID должен состоять ровно из 16 шестнадцатеричных символов.";
            _networkId.Focus();
            return;
        }
        SelectedNetworkId = normalized;
        DialogResult = DialogResult.OK;
        Close();
    }
}
