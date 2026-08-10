using Microsoft.Win32;
using System.Buffers.Binary;
using System.Diagnostics;
using System.Globalization;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Windows.Forms;
using ZeroTier;
using ZtSocket = ZeroTier.Sockets.Socket;

namespace WinBridge;

internal static class Program
{
    internal const int Port = 45123;
    internal static readonly string BaseDir = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "WinBridge");
    internal static readonly string NetworkPath = Path.Combine(BaseDir, "network.txt");
    internal static readonly string TokenPath = Path.Combine(BaseDir, "token.txt");
    internal static readonly string PairingPath = Path.Combine(BaseDir, "pairing.txt");

    [STAThread]
    private static void Main()
    {
        Directory.CreateDirectory(BaseDir);
        ApplicationConfiguration.Initialize();
        InstallAutostart();

        var firstSetup = !File.Exists(NetworkPath);
        var networkText = File.Exists(NetworkPath) ? File.ReadAllText(NetworkPath).Trim() : "";
        if (!TryNormalizeNetworkId(networkText, out var normalizedNetwork, out var networkId))
        {
            normalizedNetwork = NetworkSetupForm.Prompt(networkText);
            if (!TryNormalizeNetworkId(normalizedNetwork, out normalizedNetwork, out networkId))
                return;
            File.WriteAllText(NetworkPath, normalizedNetwork);
            firstSetup = true;
        }

        var token = File.Exists(TokenPath)
            ? File.ReadAllText(TokenPath).Trim()
            : Convert.ToHexString(RandomNumberGenerator.GetBytes(24));
        if (!File.Exists(TokenPath)) File.WriteAllText(TokenPath, token);

        using var service = new BridgeService(normalizedNetwork, networkId, token, firstSetup);
        using var context = new TrayContext(service, normalizedNetwork);
        service.Start();
        Application.Run(context);
    }

    internal static bool TryNormalizeNetworkId(string? input, out string normalized, out ulong value)
    {
        normalized = (input ?? "").Trim().ToLowerInvariant();
        if (normalized.StartsWith("0x")) normalized = normalized[2..];
        if (normalized.Length != 16 || !ulong.TryParse(normalized, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out value))
        {
            value = 0;
            return false;
        }
        return true;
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

    internal static void OpenPairingFile()
    {
        try
        {
            if (!File.Exists(PairingPath))
                File.WriteAllText(PairingPath, "WinBridge is starting. Pairing information will appear here shortly.\r\n");
            Process.Start(new ProcessStartInfo("notepad.exe", $"\"{PairingPath}\"") { UseShellExecute = true });
        }
        catch { }
    }
}

internal sealed class BridgeService : IDisposable
{
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);
    private readonly string _networkText;
    private readonly ulong _networkId;
    private readonly string _token;
    private readonly bool _openPairingOnFirstRun;
    private readonly string _identityDir = Path.Combine(Program.BaseDir, "zerotier");
    private Thread? _worker;
    private volatile bool _stopping;
    private ZeroTier.Core.Node? _node;
    private ZtSocket? _listener;
    private bool _pairingOpened;

    public BridgeService(string networkText, ulong networkId, string token, bool openPairingOnFirstRun)
    {
        _networkText = networkText;
        _networkId = networkId;
        _token = token;
        _openPairingOnFirstRun = openPairingOnFirstRun;
    }

    public void Start()
    {
        _worker = new Thread(Run) { IsBackground = true, Name = "WinBridge ZeroTier" };
        _worker.Start();
    }

    private void Run()
    {
        try
        {
            Directory.CreateDirectory(_identityDir);
            _node = new ZeroTier.Core.Node();
            _node.InitFromStorage(_identityDir);
            _node.InitAllowNetworkCaching(true);
            _node.InitAllowPeerCaching(true);
            _node.InitSetRandomPortRange(40000, 50000);
            _node.Start();

            while (!_stopping && !_node.Online)
            {
                WritePairing("Starting embedded ZeroTier node", null);
                Thread.Sleep(250);
            }
            if (_stopping) return;

            _node.Join(_networkId);
            while (!_stopping && !_node.IsNetworkTransportReady(_networkId))
            {
                WritePairing("Waiting for ZeroTier network authorization / address assignment", null);
                if (_openPairingOnFirstRun && !_pairingOpened)
                {
                    _pairingOpened = true;
                    Program.OpenPairingFile();
                }
                Thread.Sleep(1000);
            }
            if (_stopping) return;

            var ipv4 = _node.GetNetworkAddresses(_networkId)
                .FirstOrDefault(a => a.AddressFamily == AddressFamily.InterNetwork)?.ToString();
            WritePairing("Ready", ipv4);
            if (_openPairingOnFirstRun && !_pairingOpened)
            {
                _pairingOpened = true;
                Program.OpenPairingFile();
            }

            Serve();
        }
        catch (Exception ex)
        {
            WritePairing("ERROR: " + ex.Message, null);
            if (_openPairingOnFirstRun && !_pairingOpened) Program.OpenPairingFile();
        }
    }

    private void Serve()
    {
        _listener = new ZtSocket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
        _listener.Bind(new IPEndPoint(IPAddress.Any, Program.Port));
        _listener.Listen(16);

        while (!_stopping)
        {
            ZtSocket? client = null;
            try
            {
                client = _listener.Accept();
                var captured = client;
                ThreadPool.QueueUserWorkItem(_ => HandleClient(captured));
            }
            catch
            {
                if (_stopping) break;
                TryClose(client);
                Thread.Sleep(200);
            }
        }
    }

    private void HandleClient(ZtSocket client)
    {
        try
        {
            client.ReceiveTimeout = 60_000;
            client.SendTimeout = 60_000;
            client.NoDelay = true;

            var requestBytes = ReceiveFrame(client);
            var request = JsonSerializer.Deserialize<RequestHeader>(requestBytes, Json)
                ?? throw new InvalidDataException("Invalid request header");

            if (!TokenEquals(request.Token))
            {
                SendStatus(client, 401, "Unauthorized");
                return;
            }

            switch ((request.Op ?? "").Trim().ToLowerInvariant())
            {
                case "ping":
                    SendJson(client, new { ok = true, machine = Environment.MachineName });
                    break;
                case "info":
                    SendJson(client, new
                    {
                        machine = Environment.MachineName,
                        nodeId = _node?.IdString ?? "",
                        networkId = _networkText,
                        version = "0.2.0",
                        port = Program.Port
                    });
                    break;
                case "drives": HandleDrives(client); break;
                case "list": HandleList(client, request); break;
                case "search": HandleSearch(client, request); break;
                case "download": HandleDownload(client, request); break;
                case "upload": HandleUpload(client, request); break;
                case "folder": HandleFolder(client, request); break;
                case "rename": HandleRename(client, request); break;
                case "delete": HandleDelete(client, request); break;
                default: SendStatus(client, 400, "Unknown operation"); break;
            }
        }
        catch (UnauthorizedAccessException)
        {
            TrySendStatus(client, 403, "Access denied");
        }
        catch (Exception ex)
        {
            TrySendStatus(client, 500, ex.Message);
        }
        finally
        {
            TryClose(client);
        }
    }

    private void HandleDrives(ZtSocket client)
    {
        var drives = DriveInfo.GetDrives()
            .Where(d => d.IsReady)
            .Select(d => new
            {
                name = d.Name,
                label = Safe(() => d.VolumeLabel, ""),
                type = d.DriveType.ToString(),
                total = Safe(() => d.TotalSize, 0L),
                free = Safe(() => d.AvailableFreeSpace, 0L)
            })
            .ToArray();
        SendJson(client, drives);
    }

    private void HandleList(ZtSocket client, RequestHeader req)
    {
        var path = NormalizeAllowedPath(req.Path);
        if (path is null) { SendStatus(client, 400, "Invalid path"); return; }
        var dir = new DirectoryInfo(path);
        if (!dir.Exists) { SendStatus(client, 404, "Folder not found"); return; }

        var items = new List<object>();
        foreach (var child in dir.EnumerateDirectories())
            try { items.Add(ToItem(child)); } catch { }
        foreach (var child in dir.EnumerateFiles())
            try { items.Add(ToItem(child)); } catch { }

        SendJson(client, new { path = dir.FullName, parent = dir.Parent?.FullName, items });
    }

    private void HandleSearch(ZtSocket client, RequestHeader req)
    {
        var path = NormalizeAllowedPath(req.Path);
        var query = (req.Query ?? "").Trim();
        if (path is null || !Directory.Exists(path) || query.Length == 0)
        {
            SendStatus(client, 400, "Invalid search");
            return;
        }

        var items = new List<object>();
        try
        {
            foreach (var entry in Directory.EnumerateFileSystemEntries(path, "*", SearchOption.AllDirectories))
            {
                if (!Path.GetFileName(entry).Contains(query, StringComparison.OrdinalIgnoreCase)) continue;
                try
                {
                    FileSystemInfo fsi = Directory.Exists(entry) ? new DirectoryInfo(entry) : new FileInfo(entry);
                    items.Add(ToItem(fsi));
                    if (items.Count >= 500) break;
                }
                catch { }
            }
        }
        catch { }
        SendJson(client, items);
    }

    private void HandleDownload(ZtSocket client, RequestHeader req)
    {
        var path = NormalizeAllowedPath(req.Path);
        if (path is null || !File.Exists(path)) { SendStatus(client, 404, "File not found"); return; }

        var file = new FileInfo(path);
        SendResponseHeader(client, new ResponseHeader(200, null, file.Length, file.Name, "application/octet-stream"));
        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1024 * 1024, FileOptions.SequentialScan);
        SendStream(client, stream);
    }

    private void HandleUpload(ZtSocket client, RequestHeader req)
    {
        var folder = NormalizeAllowedPath(req.Path);
        if (folder is null || !Directory.Exists(folder) || req.Length < 0)
        {
            SendStatus(client, 400, "Invalid upload destination");
            return;
        }

        var name = SanitizeName(req.Name ?? "upload.bin");
        if (name.Length == 0) name = "upload.bin";
        var destination = UniquePath(Path.Combine(folder, name));
        using (var stream = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None, 1024 * 1024, FileOptions.SequentialScan))
            ReceiveStream(client, stream, req.Length);
        SendJson(client, ToItem(new FileInfo(destination)));
    }

    private void HandleFolder(ZtSocket client, RequestHeader req)
    {
        var parent = NormalizeAllowedPath(req.Path);
        if (parent is null || !Directory.Exists(parent)) { SendStatus(client, 400, "Invalid parent folder"); return; }
        var name = SanitizeName(req.Name ?? "New folder");
        if (name.Length == 0) { SendStatus(client, 400, "Invalid folder name"); return; }
        var dir = Directory.CreateDirectory(UniquePath(Path.Combine(parent, name), directory: true));
        SendJson(client, ToItem(dir));
    }

    private void HandleRename(ZtSocket client, RequestHeader req)
    {
        var source = NormalizeAllowedPath(req.Path);
        if (source is null || (!File.Exists(source) && !Directory.Exists(source)))
        {
            SendStatus(client, 404, "Item not found");
            return;
        }
        var name = SanitizeName(req.Name ?? "");
        if (name.Length == 0) { SendStatus(client, 400, "Invalid name"); return; }
        var parent = Path.GetDirectoryName(source);
        if (parent is null) { SendStatus(client, 400, "Cannot rename this item"); return; }
        var destination = Path.Combine(parent, name);
        if (File.Exists(destination) || Directory.Exists(destination))
        {
            SendStatus(client, 409, "An item with that name already exists");
            return;
        }
        if (File.Exists(source)) File.Move(source, destination);
        else Directory.Move(source, destination);
        SendJson(client, new { path = destination });
    }

    private void HandleDelete(ZtSocket client, RequestHeader req)
    {
        var path = NormalizeAllowedPath(req.Path);
        if (path is null) { SendStatus(client, 400, "Invalid path"); return; }
        if (File.Exists(path)) File.Delete(path);
        else if (Directory.Exists(path)) Directory.Delete(path, recursive: true);
        else { SendStatus(client, 404, "Item not found"); return; }
        SendJson(client, new { ok = true });
    }

    private bool TokenEquals(string? supplied)
    {
        var a = Encoding.UTF8.GetBytes(supplied ?? "");
        var b = Encoding.UTF8.GetBytes(_token);
        return a.Length == b.Length && CryptographicOperations.FixedTimeEquals(a, b);
    }

    private void WritePairing(string status, string? ipv4)
    {
        try
        {
            var nodeId = _node?.IdString ?? "(starting)";
            var text = new StringBuilder()
                .AppendLine("WinBridge — embedded ZeroTier")
                .AppendLine()
                .AppendLine($"Status: {status}")
                .AppendLine($"ZeroTier Network ID: {_networkText}")
                .AppendLine($"Windows node ID: {nodeId}")
                .AppendLine($"Windows ZeroTier IPv4: {ipv4 ?? "(not assigned yet)"}")
                .AppendLine($"WinBridge port: {Program.Port}")
                .AppendLine($"Access token: {_token}")
                .AppendLine()
                .AppendLine("On iPhone enter the same Network ID, the Windows ZeroTier IPv4, and this access token.")
                .AppendLine("If the ZeroTier network is private, authorize both the Windows node ID and the iPhone node ID once in your ZeroTier network controller.")
                .ToString();
            File.WriteAllText(Program.PairingPath, text);
        }
        catch { }
    }

    private static object ToItem(FileSystemInfo fsi)
    {
        var isDirectory = (fsi.Attributes & FileAttributes.Directory) != 0;
        long? size = null;
        if (!isDirectory && fsi is FileInfo fi) size = fi.Length;
        return new
        {
            name = fsi.Name,
            path = fsi.FullName,
            isDirectory,
            size,
            modifiedUnixMs = new DateTimeOffset(fsi.LastWriteTimeUtc).ToUnixTimeMilliseconds(),
            extension = isDirectory ? "" : Path.GetExtension(fsi.Name),
            hidden = (fsi.Attributes & FileAttributes.Hidden) != 0
        };
    }

    private static string? NormalizeAllowedPath(string? input)
    {
        if (string.IsNullOrWhiteSpace(input)) return null;
        try
        {
            var full = Path.GetFullPath(input);
            var root = Path.GetPathRoot(full);
            if (root is null) return null;
            var allowed = DriveInfo.GetDrives().Any(d => d.IsReady && string.Equals(d.Name, root, StringComparison.OrdinalIgnoreCase));
            return allowed ? full : null;
        }
        catch { return null; }
    }

    private static string SanitizeName(string name)
    {
        foreach (var c in Path.GetInvalidFileNameChars()) name = name.Replace(c, '_');
        return name.Trim().TrimEnd('.');
    }

    private static string UniquePath(string path, bool directory = false)
    {
        if (!File.Exists(path) && !Directory.Exists(path)) return path;
        var parent = Path.GetDirectoryName(path)!;
        var baseName = directory ? Path.GetFileName(path) : Path.GetFileNameWithoutExtension(path);
        var extension = directory ? "" : Path.GetExtension(path);
        for (var i = 2; ; i++)
        {
            var candidate = Path.Combine(parent, $"{baseName} ({i}){extension}");
            if (!File.Exists(candidate) && !Directory.Exists(candidate)) return candidate;
        }
    }

    private static T Safe<T>(Func<T> action, T fallback)
    {
        try { return action(); } catch { return fallback; }
    }

    private static void SendJson(ZtSocket socket, object value)
    {
        var body = JsonSerializer.SerializeToUtf8Bytes(value, Json);
        SendResponseHeader(socket, new ResponseHeader(200, null, body.LongLength, null, "application/json"));
        SendAll(socket, body);
    }

    private static void SendStatus(ZtSocket socket, int status, string message) =>
        SendResponseHeader(socket, new ResponseHeader(status, message, 0, null, null));

    private static void TrySendStatus(ZtSocket socket, int status, string message)
    {
        try { SendStatus(socket, status, message); } catch { }
    }

    private static void SendResponseHeader(ZtSocket socket, ResponseHeader response) =>
        SendFrame(socket, JsonSerializer.SerializeToUtf8Bytes(response, Json));

    private static void SendFrame(ZtSocket socket, byte[] payload)
    {
        if (payload.Length > 1024 * 1024) throw new InvalidDataException("Header too large");
        var prefix = new byte[4];
        BinaryPrimitives.WriteInt32BigEndian(prefix, payload.Length);
        SendAll(socket, prefix);
        SendAll(socket, payload);
    }

    private static byte[] ReceiveFrame(ZtSocket socket)
    {
        var prefix = ReceiveExact(socket, 4);
        var length = BinaryPrimitives.ReadInt32BigEndian(prefix);
        if (length <= 0 || length > 1024 * 1024) throw new InvalidDataException("Invalid header length");
        return ReceiveExact(socket, length);
    }

    private static byte[] ReceiveExact(ZtSocket socket, int count)
    {
        var result = new byte[count];
        var offset = 0;
        while (offset < count)
        {
            var chunk = new byte[count - offset];
            var received = socket.Receive(chunk);
            if (received <= 0) throw new EndOfStreamException();
            Buffer.BlockCopy(chunk, 0, result, offset, received);
            offset += received;
        }
        return result;
    }

    private static void SendAll(ZtSocket socket, byte[] data)
    {
        var offset = 0;
        while (offset < data.Length)
        {
            var remaining = new byte[data.Length - offset];
            Buffer.BlockCopy(data, offset, remaining, 0, remaining.Length);
            var sent = socket.Send(remaining);
            if (sent <= 0) throw new IOException("Socket send failed");
            offset += sent;
        }
    }

    private static void SendStream(ZtSocket socket, Stream source)
    {
        var buffer = new byte[1024 * 1024];
        while (true)
        {
            var read = source.Read(buffer, 0, buffer.Length);
            if (read <= 0) break;
            if (read == buffer.Length) SendAll(socket, buffer);
            else
            {
                var exact = new byte[read];
                Buffer.BlockCopy(buffer, 0, exact, 0, read);
                SendAll(socket, exact);
            }
        }
    }

    private static void ReceiveStream(ZtSocket socket, Stream destination, long length)
    {
        var remaining = length;
        while (remaining > 0)
        {
            var chunkSize = (int)Math.Min(1024 * 1024, remaining);
            var buffer = new byte[chunkSize];
            var received = socket.Receive(buffer);
            if (received <= 0) throw new EndOfStreamException();
            destination.Write(buffer, 0, received);
            remaining -= received;
        }
    }

    private static void TryClose(ZtSocket? socket)
    {
        if (socket is null) return;
        try { socket.Shutdown(SocketShutdown.Both); } catch { }
        try { socket.Close(); } catch { }
    }

    public void Dispose()
    {
        _stopping = true;
        TryClose(_listener);
        try { _node?.Free(); } catch { }
    }

    private sealed record RequestHeader(string? Op, string? Token, string? Path, string? Query, string? Name, long Length);
    private sealed record ResponseHeader(int Status, string? Message, long Length, string? FileName, string? ContentType);
}

internal sealed class TrayContext : ApplicationContext, IDisposable
{
    private readonly BridgeService _service;
    private readonly NotifyIcon _tray;
    private readonly string _currentNetwork;

    public TrayContext(BridgeService service, string currentNetwork)
    {
        _service = service;
        _currentNetwork = currentNetwork;
        var menu = new ContextMenuStrip();
        menu.Items.Add("Open pairing info", null, (_, _) => Program.OpenPairingFile());
        menu.Items.Add("Change ZeroTier network", null, (_, _) => ChangeNetwork());
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("Exit WinBridge", null, (_, _) => ExitThread());

        _tray = new NotifyIcon
        {
            Text = "WinBridge",
            Icon = System.Drawing.SystemIcons.Application,
            ContextMenuStrip = menu,
            Visible = true
        };
        _tray.DoubleClick += (_, _) => Program.OpenPairingFile();
    }

    private void ChangeNetwork()
    {
        var value = NetworkSetupForm.Prompt(_currentNetwork);
        if (!Program.TryNormalizeNetworkId(value, out var normalized, out _)) return;
        File.WriteAllText(Program.NetworkPath, normalized);
        try
        {
            var exe = Environment.ProcessPath;
            if (!string.IsNullOrWhiteSpace(exe)) Process.Start(new ProcessStartInfo(exe) { UseShellExecute = true });
        }
        catch { }
        ExitThread();
    }

    protected override void ExitThreadCore()
    {
        _tray.Visible = false;
        _service.Dispose();
        base.ExitThreadCore();
    }

    public new void Dispose()
    {
        _tray.Dispose();
        base.Dispose();
    }
}

internal static class NetworkSetupForm
{
    public static string Prompt(string current)
    {
        using var form = new Form
        {
            Text = "WinBridge — embedded ZeroTier",
            StartPosition = FormStartPosition.CenterScreen,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            MinimizeBox = false,
            MaximizeBox = false,
            ClientSize = new System.Drawing.Size(460, 190),
            TopMost = true
        };
        var info = new Label
        {
            Left = 18,
            Top = 16,
            Width = 420,
            Height = 62,
            Text = "Enter the 16-character ZeroTier Network ID. WinBridge contains its own ZeroTier node; the separate ZeroTier One app is not required."
        };
        var box = new TextBox { Left = 18, Top = 86, Width = 420, Text = current };
        var ok = new Button { Left = 278, Top = 132, Width = 76, Text = "Save", DialogResult = DialogResult.OK };
        var cancel = new Button { Left = 362, Top = 132, Width = 76, Text = "Cancel", DialogResult = DialogResult.Cancel };
        form.Controls.AddRange(new Control[] { info, box, ok, cancel });
        form.AcceptButton = ok;
        form.CancelButton = cancel;
        return form.ShowDialog() == DialogResult.OK ? box.Text.Trim() : "";
    }
}
