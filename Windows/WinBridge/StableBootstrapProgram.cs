using Microsoft.Win32;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;

namespace WinBridge;

internal static class StableBootstrapProgram
{
    private static readonly string CrashLogPath = Path.Combine(Program.BaseDir, "crash.log");

    [STAThread]
    private static void Main(string[] args)
    {
        Directory.CreateDirectory(Program.BaseDir);
        ApplicationConfiguration.Initialize();

        Application.ThreadException += (_, e) => ReportFatal("UI thread", e.Exception);
        AppDomain.CurrentDomain.UnhandledException += (_, e) =>
        {
            if (e.ExceptionObject is Exception ex) ReportFatal("Unhandled", ex, showMessage: false);
        };

        try
        {
            var forceSetup = args.Any(a => string.Equals(a, "--setup", StringComparison.OrdinalIgnoreCase));
            var silentAutostart = args.Any(a => string.Equals(a, "--autostart", StringComparison.OrdinalIgnoreCase));
            var networkText = File.Exists(Program.NetworkPath)
                ? File.ReadAllText(Program.NetworkPath).Trim()
                : "";
            var firstSetup = false;

            if (forceSetup || !Program.TryNormalizeNetworkId(networkText, out _, out _))
            {
                using var setup = new ZeroTierCentralSetupForm(networkText);
                if (setup.ShowDialog() != DialogResult.OK || string.IsNullOrWhiteSpace(setup.SelectedNetworkId))
                    return;

                networkText = setup.SelectedNetworkId;
                File.WriteAllText(Program.NetworkPath, networkText);
                firstSetup = true;
            }

            RunWinBridge(networkText, firstSetup, silentAutostart);
        }
        catch (Exception ex)
        {
            ReportFatal("Startup", ex);
        }
    }

    private static void RunWinBridge(string networkText, bool firstSetup, bool silentAutostart)
    {
        if (!Program.TryNormalizeNetworkId(networkText, out var normalizedNetwork, out var networkId))
            throw new InvalidDataException("Saved ZeroTier Network ID is invalid.");

        InstallAutostart();

        var token = File.Exists(Program.TokenPath)
            ? File.ReadAllText(Program.TokenPath).Trim()
            : Convert.ToHexString(RandomNumberGenerator.GetBytes(24));
        if (!File.Exists(Program.TokenPath)) File.WriteAllText(Program.TokenPath, token);

        using var service = new BridgeService(normalizedNetwork, networkId, token, firstSetup);
        using var context = new TrayContext(service, normalizedNetwork);

        service.Start();

        if (firstSetup)
        {
            Program.OpenPairingFile();
            MessageBox.Show(
                "Сеть сохранена. WinBridge уже запущен и остаётся работать в фоне.\n\n" +
                "Сейчас встроенный ZeroTier подключается к созданной сети. В pairing.txt появится Node ID компьютера и статус подключения. Значок WinBridge остаётся в системном трее.",
                "WinBridge запущен",
                MessageBoxButtons.OK,
                MessageBoxIcon.Information);
        }
        else if (!silentAutostart)
        {
            MessageBox.Show(
                "WinBridge запущен и работает в фоне.\n\nЗначок приложения находится в системном трее.",
                "WinBridge",
                MessageBoxButtons.OK,
                MessageBoxIcon.Information);
        }

        Application.Run(context);
    }

    private static void InstallAutostart()
    {
        try
        {
            var exe = Environment.ProcessPath;
            if (string.IsNullOrWhiteSpace(exe)) return;
            using var key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Run", true);
            key?.SetValue("WinBridge", $"\"{exe}\" --autostart");
        }
        catch { }
    }

    private static void ReportFatal(string stage, Exception ex, bool showMessage = true)
    {
        try
        {
            Directory.CreateDirectory(Program.BaseDir);
            File.AppendAllText(
                CrashLogPath,
                $"[{DateTime.Now:O}] {stage}\r\n{ex}\r\n\r\n",
                Encoding.UTF8);
        }
        catch { }

        if (!showMessage) return;
        try
        {
            MessageBox.Show(
                $"WinBridge не смог запуститься.\n\n{ex.Message}\n\nЛог: {CrashLogPath}",
                "WinBridge — ошибка запуска",
                MessageBoxButtons.OK,
                MessageBoxIcon.Error);
        }
        catch { }
    }
}
