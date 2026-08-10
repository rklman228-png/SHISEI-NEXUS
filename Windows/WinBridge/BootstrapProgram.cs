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
    private static readonly Regex NetworkIdLabelRegex = new(@"network\s*id[^0-9a-fA-F]{0,48}([0-9a-fA-F]{16})", RegexOptions.Compiled | RegexOptions.IgnoreCase);

    private readonly WebView2 _web = new();
    private readonly Label _stepTitle = new();
    private readonly Label _stepText = new();
    private readonly Label _status = new();
    private readonly Label _foundId = new();
    private readonly Button _createNetwork = new();
    private readonly Button _useNetwork = new();
    private readonly System.Windows.Forms.Timer _scanTimer = new() { Interval = 1200 };
    private string _candidateNetworkId = "";
    private bool _browserReady;

    public string SelectedNetworkId { get; private set; } = "";

    public ZeroTierCentralSetupForm(string currentNetworkId)
    {
        Text = "WinBridge — подключение";
        StartPosition = FormStartPosition.CenterScreen;
        MinimumSize = new System.Drawing.Size(1040, 700);
        ClientSize = new System.Drawing.Size(1220, 800);
        BackColor = System.Drawing.Color.FromArgb(17, 20, 27);
        ForeColor = System.Drawing.Color.White;
        Icon = System.Drawing.SystemIcons.Application;

        if (Program.TryNormalizeNetworkId(currentNetworkId, out var normalized, out _))
            _candidateNetworkId = normalized;

        var header = new Panel
        {
            Dock = DockStyle.Top,
            Height = 66,
            BackColor = System.Drawing.Color.FromArgb(22, 26, 35),
            Padding = new Padding(22, 13, 22, 10)
        };
        var logo = new Label
        {
            Dock = DockStyle.Left,
            Width = 220,
            Text = "▣  WinBridge",
            Font = new System.Drawing.Font("Segoe UI", 17, System.Drawing.FontStyle.Bold),
            ForeColor = System.Drawing.Color.White,
            TextAlign = System.Drawing.ContentAlignment.MiddleLeft
        };
        var secure = new Label
        {
            Dock = DockStyle.Right,
            Width = 320,
            Text = "Защищённое подключение через ZeroTier",
            Font = new System.Drawing.Font("Segoe UI", 9),
            ForeColor = System.Drawing.Color.FromArgb(164, 174, 194),
            TextAlign = System.Drawing.ContentAlignment.MiddleRight
        };
        header.Controls.Add(secure);
        header.Controls.Add(logo);

        var sidebar = new Panel
        {
            Dock = DockStyle.Left,
            Width = 330,
            BackColor = System.Drawing.Color.FromArgb(22, 26, 35),
            Padding = new Padding(24, 28, 24, 24)
        };

        var wizardLabel = new Label
        {
            Dock = DockStyle.Top,
            Height = 28,
            Text = "ПЕРВОЕ ПОДКЛЮЧЕНИЕ",
            Font = new System.Drawing.Font("Segoe UI", 9, System.Drawing.FontStyle.Bold),
            ForeColor = System.Drawing.Color.FromArgb(118, 158, 255)
        };
        _stepTitle.Dock = DockStyle.Top;
        _stepTitle.Height = 46;
        _stepTitle.Text = "1. Войди или зарегистрируйся";
        _stepTitle.Font = new System.Drawing.Font("Segoe UI", 15, System.Drawing.FontStyle.Bold);
        _stepTitle.ForeColor = System.Drawing.Color.White;

        _stepText.Dock = DockStyle.Top;
        _stepText.Height = 120;
        _stepText.Font = new System.Drawing.Font("Segoe UI", 10);
        _stepText.ForeColor = System.Drawing.Color.FromArgb(184, 191, 207);
        _stepText.Text = "Справа открыт только ZeroTier Central. Зарегистрируйся или войди в аккаунт. После входа WinBridge переведёт тебя к созданию сети.";

        var divider = new Panel { Dock = DockStyle.Top, Height = 1, BackColor = System.Drawing.Color.FromArgb(50, 56, 70) };

        _createNetwork.Dock = DockStyle.Top;
        _createNetwork.Height = 44;
        _createNetwork.Text = "Создать сеть";
        _createNetwork.Enabled = false;
        _createNetwork.FlatStyle = FlatStyle.Flat;
        _createNetwork.BackColor = System.Drawing.Color.FromArgb(53, 96, 230);
        _createNetwork.ForeColor = System.Drawing.Color.White;
        _createNetwork.FlatAppearance.BorderSize = 0;
        _createNetwork.Margin = new Padding(0, 18, 0, 0);

        _foundId.Dock = DockStyle.Top;
        _foundId.Height = 72;
        _foundId.Padding = new Padding(0, 18, 0, 0);
        _foundId.Font = new System.Drawing.Font("Consolas", 11, System.Drawing.FontStyle.Bold);
        _foundId.ForeColor = System.Drawing.Color.FromArgb(114, 220, 153);
        _foundId.Text = string.IsNullOrWhiteSpace(_candidateNetworkId)
            ? "Сеть пока не выбрана"
            : "Найдена сеть\r\n" + _candidateNetworkId;

        _useNetwork.Dock = DockStyle.Bottom;
        _useNetwork.Height = 50;
        _useNetwork.Text = "Подключить эту сеть";
        _useNetwork.Enabled = !string.IsNullOrWhiteSpace(_candidateNetworkId);
        _useNetwork.FlatStyle = FlatStyle.Flat;
        _useNetwork.BackColor = System.Drawing.Color.FromArgb(53, 96, 230);
        _useNetwork.ForeColor = System.Drawing.Color.White;
        _useNetwork.FlatAppearance.BorderSize = 0;

        _status.Dock = DockStyle.Bottom;
        _status.Height = 88;
        _status.Padding = new Padding(0, 0, 0, 12);
        _status.Font = new System.Drawing.Font("Segoe UI", 9);
        _status.ForeColor = System.Drawing.Color.FromArgb(145, 154, 174);
        _status.Text = "Загрузка защищённой страницы регистрации…";

        sidebar.Controls.Add(_foundId);
        sidebar.Controls.Add(_createNetwork);
        sidebar.Controls.Add(divider);
        sidebar.Controls.Add(_stepText);
        sidebar.Controls.Add(_stepTitle);
        sidebar.Controls.Add(wizardLabel);
        sidebar.Controls.Add(_status);
        sidebar.Controls.Add(_useNetwork);

        var browserHost = new Panel
        {
            Dock = DockStyle.Fill,
            BackColor = System.Drawing.Color.FromArgb(17, 20, 27),
            Padding = new Padding(18)
        };
        var browserFrame = new Panel
        {
            Dock = DockStyle.Fill,
            BackColor = System.Drawing.Color.White,
            Padding = new Padding(1)
        };
        _web.Dock = DockStyle.Fill;
        browserFrame.Controls.Add(_web);
        browserHost.Controls.Add(browserFrame);

        Controls.Add(browserHost);
        Controls.Add(sidebar);
        Controls.Add(header);

        _createNetwork.Click += async (_, _) => await ClickCreateNetworkAsync();
        _useNetwork.Click += (_, _) => SaveNetwork();
        _scanTimer.Tick += async (_, _) => await ScanPageForNetworkIdAsync();
        Shown += async (_, _) => await InitializeBrowserAsync();
        FormClosed += (_, _) => _scanTimer.Stop();
    }

    private async Task InitializeBrowserAsync()
    {
        try
        {
            var userData = Path.Combine(Program.BaseDir, "central-webview2");
            Directory.CreateDirectory(userData);
            var environment = await CoreWebView2Environment.CreateAsync(userDataFolder: userData);
            await _web.EnsureCoreWebView2Async(environment);

            var core = _web.CoreWebView2;
            core.Settings.AreDevToolsEnabled = false;
            core.Settings.IsStatusBarEnabled = false;
            core.Settings.AreBrowserAcceleratorKeysEnabled = false;
            core.Settings.IsZoomControlEnabled = false;
            core.Settings.AreDefaultContextMenusEnabled = false;

            core.DownloadStarting += (_, e) =>
            {
                e.Cancel = true;
                _status.Text = "Скачивания в мастере WinBridge отключены — они здесь не нужны.";
            };

            core.NewWindowRequested += (_, e) =>
            {
                e.Handled = true;
                if (IsAllowedNavigation(e.Uri)) core.Navigate(e.Uri);
            };

            core.NavigationStarting += (_, e) =>
            {
                if (!IsAllowedNavigation(e.Uri))
                {
                    e.Cancel = true;
                    _status.Text = "WinBridge заблокировал лишний переход. Для настройки нужны только вход и создание сети.";
                }
            };

            core.NavigationCompleted += async (_, _) =>
            {
                _browserReady = true;
                await ApplyWinBridgeSkinAsync();
                await ScanPageForNetworkIdAsync();
                UpdateWizardStage();
            };

            _web.Source = new Uri(CentralUrl);
            _scanTimer.Start();
        }
        catch (WebView2RuntimeNotFoundException)
        {
            _status.Text = "Не найден WebView2 Runtime. На Windows 11 он обычно уже установлен системой.";
            MessageBox.Show(this,
                "На этом ПК отсутствует Microsoft Edge WebView2 Runtime, который нужен встроенному окну регистрации.",
                "WinBridge", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
        catch (Exception ex)
        {
            _status.Text = "Не удалось открыть регистрацию ZeroTier: " + ex.Message;
        }
    }

    private static bool IsAllowedNavigation(string? uriText)
    {
        if (!Uri.TryCreate(uriText, UriKind.Absolute, out var uri)) return false;
        if (!string.Equals(uri.Scheme, Uri.UriSchemeHttps, StringComparison.OrdinalIgnoreCase)) return false;

        var host = uri.Host.ToLowerInvariant();
        if (host == "zerotier.com" || host.EndsWith(".zerotier.com")) return true;

        // Common identity providers used by sign-in flows. They remain inside this same WinBridge window.
        return host is "accounts.google.com"
            or "github.com"
            or "login.microsoftonline.com"
            or "appleid.apple.com"
            || host.EndsWith(".auth0.com");
    }

    private async Task ApplyWinBridgeSkinAsync()
    {
        if (!_browserReady || _web.CoreWebView2 is null) return;
        const string script = """
            (() => {
              const id = '__winbridge_skin';
              if (!document.getElementById(id)) {
                const s = document.createElement('style');
                s.id = id;
                s.textContent = `
                  html, body { background: #ffffff !important; }
                  a[href*="download" i], a[href*="docs" i], a[href*="pricing" i],
                  a[href*="blog" i], a[href*="store" i], a[href*="shop" i],
                  a[href*="support" i] { display:none !important; }
                `;
                document.documentElement.appendChild(s);
              }
              [...document.querySelectorAll('a,button')].forEach(el => {
                const t = ((el.innerText || '') + ' ' + (el.getAttribute('href') || '')).toLowerCase();
                if (/\b(download|documentation|docs|pricing|blog|store|shop)\b/.test(t)) {
                  el.style.setProperty('display','none','important');
                }
              });
              document.title = 'WinBridge setup';
            })();
            """;
        try { await _web.ExecuteScriptAsync(script); } catch { }
    }

    private void UpdateWizardStage()
    {
        var source = _web.Source?.ToString() ?? "";
        if (!string.IsNullOrWhiteSpace(_candidateNetworkId))
        {
            _stepTitle.Text = "3. Подключи сеть";
            _stepText.Text = "WinBridge нашёл Network ID. Нажми «Подключить эту сеть». После этого встроенный ZeroTier на ПК запустится автоматически.";
            _createNetwork.Enabled = true;
            _useNetwork.Enabled = true;
            return;
        }

        var likelyLoggedIn = !source.Contains("login", StringComparison.OrdinalIgnoreCase)
            && !source.Contains("signin", StringComparison.OrdinalIgnoreCase)
            && !source.Contains("auth", StringComparison.OrdinalIgnoreCase);

        if (likelyLoggedIn)
        {
            _stepTitle.Text = "2. Создай сеть";
            _stepText.Text = "Нажми «Создать сеть». WinBridge оставит на экране только нужную часть ZeroTier Central и сам найдёт Network ID после создания.";
            _createNetwork.Enabled = true;
            _status.Text = "Готово к созданию сети.";
        }
        else
        {
            _stepTitle.Text = "1. Войди или зарегистрируйся";
            _stepText.Text = "Заверши регистрацию или вход справа. Никакие страницы скачивания ZeroTier в этом окне не доступны.";
            _createNetwork.Enabled = false;
        }
    }

    private async Task ClickCreateNetworkAsync()
    {
        if (_web.CoreWebView2 is null) return;
        _status.Text = "Ищу кнопку создания сети…";
        const string script = """
            (() => {
              const items = [...document.querySelectorAll('button,a')];
              const el = items.find(x => /create\s+(a\s+)?network|new\s+network/i.test((x.innerText || '').trim()));
              if (!el) return false;
              el.click();
              return true;
            })();
            """;
        try
        {
            var raw = await _web.ExecuteScriptAsync(script);
            var clicked = raw.Contains("true", StringComparison.OrdinalIgnoreCase);
            _status.Text = clicked
                ? "Создай сеть на открывшейся форме — Network ID подхватится автоматически."
                : "На этой странице кнопка создания сети не найдена. Открой список Networks внутри формы ZeroTier и создай сеть там.";
        }
        catch
        {
            _status.Text = "Создай новую сеть на открытой странице ZeroTier Central.";
        }
    }

    private async Task ScanPageForNetworkIdAsync()
    {
        if (!_browserReady || _web.CoreWebView2 is null) return;
        try
        {
            await ApplyWinBridgeSkinAsync();
            var source = _web.Source?.ToString() ?? "";

            // Prefer an ID in a network-detail URL, then an explicitly labelled Network ID in page text.
            var urlMatch = NetworkIdRegex.Match(source);
            if (urlMatch.Success && source.Contains("network", StringComparison.OrdinalIgnoreCase))
            {
                SetCandidate(urlMatch.Value);
                return;
            }

            var raw = await _web.ExecuteScriptAsync("document.body ? document.body.innerText : ''");
            var text = JsonSerializer.Deserialize<string>(raw) ?? "";
            var labelled = NetworkIdLabelRegex.Match(text);
            if (labelled.Success)
            {
                SetCandidate(labelled.Groups[1].Value);
                return;
            }

            UpdateWizardStage();
        }
        catch { }
    }

    private void SetCandidate(string value)
    {
        if (!Program.TryNormalizeNetworkId(value, out var normalized, out _)) return;
        _candidateNetworkId = normalized;
        _foundId.Text = "Сеть найдена ✓\r\n" + normalized;
        _useNetwork.Enabled = true;
        _status.Text = "Network ID получен автоматически. Можно подключать.";
        UpdateWizardStage();
    }

    private void SaveNetwork()
    {
        if (!Program.TryNormalizeNetworkId(_candidateNetworkId, out var normalized, out _))
        {
            _status.Text = "Сначала создай или открой сеть ZeroTier.";
            return;
        }

        SelectedNetworkId = normalized;
        DialogResult = DialogResult.OK;
        Close();
    }
}
