using Microsoft.AspNetCore.Http.Features;
using Microsoft.Win32;
using System.Diagnostics;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

const int Port = 45123;
var baseDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "WinBridge");
Directory.CreateDirectory(baseDir);
var tokenPath = Path.Combine(baseDir, "token.txt");
var firstRun = !File.Exists(tokenPath);
var token = firstRun ? Convert.ToHexString(RandomNumberGenerator.GetBytes(24)) : File.ReadAllText(tokenPath).Trim();
if (firstRun) File.WriteAllText(tokenPath, token);

InstallAutostart();

var builder = WebApplication.CreateBuilder(args);
builder.WebHost.UseUrls($"http://0.0.0.0:{Port}");
builder.Services.Configure<FormOptions>(o =>
{
    o.MultipartBodyLengthLimit = long.MaxValue;
    o.ValueLengthLimit = int.MaxValue;
});
var app = builder.Build();

app.Use(async (ctx, next) =>
{
    if (ctx.Request.Path == "/health")
    {
        await next();
        return;
    }

    var supplied = ctx.Request.Headers.Authorization.ToString();
    if (supplied.StartsWith("Bearer ", StringComparison.OrdinalIgnoreCase)) supplied = supplied[7..].Trim();
    var suppliedBytes = Encoding.UTF8.GetBytes(supplied);
    var expectedBytes = Encoding.UTF8.GetBytes(token);
    if (suppliedBytes.Length != expectedBytes.Length || !CryptographicOperations.FixedTimeEquals(suppliedBytes, expectedBytes))
    {
        ctx.Response.StatusCode = 401;
        await ctx.Response.WriteAsync("Unauthorized");
        return;
    }

    await next();
});

app.MapGet("/health", () => Results.Ok(new
{
    ok = true,
    machine = Environment.MachineName,
    port = Port,
    zeroTier = GetZeroTierAddresses()
}));

app.MapGet("/api/info", () => Results.Ok(new
{
    machine = Environment.MachineName,
    port = Port,
    version = "0.2.0",
    zeroTier = GetZeroTierAddresses()
}));

app.MapGet("/api/drives", () =>
{
    var drives = DriveInfo.GetDrives().Where(d => d.IsReady).Select(d => new
    {
        name = d.Name,
        label = d.VolumeLabel,
        type = d.DriveType.ToString(),
        total = d.TotalSize,
        free = d.AvailableFreeSpace
    });
    return Results.Ok(drives);
});

app.MapGet("/api/list", (string? path) =>
{
    path = NormalizePath(path);
    if (path == null) return Results.BadRequest("Invalid path");
    try
    {
        var di = new DirectoryInfo(path);
        if (!di.Exists) return Results.NotFound();
        var items = new List<object>();
        foreach (var dir in di.EnumerateDirectories())
        {
            try { items.Add(ToItem(dir)); } catch { }
        }
        foreach (var file in di.EnumerateFiles())
        {
            try { items.Add(ToItem(file)); } catch { }
        }
        return Results.Ok(new { path = di.FullName, parent = di.Parent?.FullName, items });
    }
    catch (UnauthorizedAccessException) { return Results.StatusCode(403); }
    catch (Exception ex) { return Results.Problem(ex.Message); }
});

app.MapGet("/api/search", (string path, string q) =>
{
    path = NormalizePath(path) ?? "";
    if (!Directory.Exists(path) || string.IsNullOrWhiteSpace(q)) return Results.BadRequest();
    var results = new List<object>();
    try
    {
        foreach (var p in Directory.EnumerateFileSystemEntries(path, "*", SearchOption.AllDirectories))
        {
            if (!Path.GetFileName(p).Contains(q, StringComparison.OrdinalIgnoreCase)) continue;
            try
            {
                FileSystemInfo fsi = Directory.Exists(p) ? new DirectoryInfo(p) : new FileInfo(p);
                results.Add(ToItem(fsi));
                if (results.Count >= 250) break;
            }
            catch { }
        }
    }
    catch { }
    return Results.Ok(results);
});

app.MapGet("/api/download", (string path) =>
{
    path = NormalizePath(path);
    if (path == null || !File.Exists(path)) return Results.NotFound();
    try { return Results.File(path, "application/octet-stream", Path.GetFileName(path), enableRangeProcessing: true); }
    catch (UnauthorizedAccessException) { return Results.StatusCode(403); }
});

app.MapPost("/api/upload", async (HttpRequest req, string path) =>
{
    path = NormalizePath(path);
    if (path == null || !Directory.Exists(path)) return Results.BadRequest("Destination folder not found");
    if (!req.HasFormContentType) return Results.BadRequest("multipart/form-data required");

    var form = await req.ReadFormAsync();
    var saved = new List<object>();
    foreach (var file in form.Files)
    {
        var safeName = Path.GetFileName(file.FileName);
        var destination = UniquePath(Path.Combine(path, safeName));
        await using var fs = new FileStream(destination, FileMode.CreateNew, FileAccess.Write, FileShare.None, 1024 * 1024, true);
        await file.CopyToAsync(fs);
        saved.Add(ToItem(new FileInfo(destination)));
    }
    return Results.Ok(saved);
});

app.MapPost("/api/folder", (FsCreate req) =>
{
    var parent = NormalizePath(req.Parent);
    if (parent == null || !Directory.Exists(parent)) return Results.BadRequest();
    var name = SanitizeName(req.Name);
    if (string.IsNullOrWhiteSpace(name)) return Results.BadRequest();
    var dir = Directory.CreateDirectory(UniquePath(Path.Combine(parent, name), true));
    return Results.Ok(ToItem(dir));
});

app.MapPost("/api/rename", (FsRename req) =>
{
    var source = NormalizePath(req.Path);
    if (source == null || (!File.Exists(source) && !Directory.Exists(source))) return Results.NotFound();
    var name = SanitizeName(req.Name);
    if (string.IsNullOrWhiteSpace(name)) return Results.BadRequest();
    var dest = Path.Combine(Path.GetDirectoryName(source)!, name);
    if (File.Exists(source)) File.Move(source, dest);
    else Directory.Move(source, dest);
    return Results.Ok(new { path = dest });
});

app.MapDelete("/api/item", (string path) =>
{
    path = NormalizePath(path);
    if (path == null) return Results.BadRequest();
    try
    {
        if (File.Exists(path)) File.Delete(path);
        else if (Directory.Exists(path)) Directory.Delete(path, true);
        else return Results.NotFound();
        return Results.Ok();
    }
    catch (UnauthorizedAccessException) { return Results.StatusCode(403); }
});

app.MapGet("/api/token", (HttpContext ctx) =>
{
    if (!IPAddress.IsLoopback(ctx.Connection.RemoteIpAddress ?? IPAddress.None)) return Results.StatusCode(403);
    return Results.Ok(new { token });
});

WriteConnectionFiles();
if (firstRun || args.Contains("--show-pairing", StringComparer.OrdinalIgnoreCase))
{
    _ = Task.Run(async () =>
    {
        await Task.Delay(1200);
        WriteConnectionFiles();
        OpenPairingFile();
    });
}

_ = Task.Run(async () =>
{
    using var timer = new PeriodicTimer(TimeSpan.FromSeconds(15));
    while (await timer.WaitForNextTickAsync()) WriteConnectionFiles();
});

app.Run();

object ToItem(FileSystemInfo fsi)
{
    var isDir = (fsi.Attributes & FileAttributes.Directory) != 0;
    long? size = null;
    if (!isDir && fsi is FileInfo fi) size = fi.Length;
    return new
    {
        name = fsi.Name,
        path = fsi.FullName,
        isDirectory = isDir,
        size,
        modified = fsi.LastWriteTimeUtc,
        extension = isDir ? "" : Path.GetExtension(fsi.Name),
        hidden = (fsi.Attributes & FileAttributes.Hidden) != 0
    };
}

string? NormalizePath(string? p)
{
    if (string.IsNullOrWhiteSpace(p)) return null;
    try { return Path.GetFullPath(p); } catch { return null; }
}

string SanitizeName(string s)
{
    foreach (var c in Path.GetInvalidFileNameChars()) s = s.Replace(c, '_');
    return s.Trim();
}

string UniquePath(string path, bool directory = false)
{
    if (!File.Exists(path) && !Directory.Exists(path)) return path;
    var dir = Path.GetDirectoryName(path)!;
    var name = directory ? Path.GetFileName(path) : Path.GetFileNameWithoutExtension(path);
    var ext = directory ? "" : Path.GetExtension(path);
    for (var i = 2; ; i++)
    {
        var candidate = Path.Combine(dir, $"{name} ({i}){ext}");
        if (!File.Exists(candidate) && !Directory.Exists(candidate)) return candidate;
    }
}

void InstallAutostart()
{
    try
    {
        var exe = Environment.ProcessPath!;
        using var key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Run", true);
        key?.SetValue("WinBridge", $"\"{exe}\"");
    }
    catch { }
}

string[] GetZeroTierAddresses()
{
    try
    {
        return NetworkInterface.GetAllNetworkInterfaces()
            .Where(n => n.OperationalStatus == OperationalStatus.Up &&
                        (n.Name.Contains("ZeroTier", StringComparison.OrdinalIgnoreCase) ||
                         n.Description.Contains("ZeroTier", StringComparison.OrdinalIgnoreCase)))
            .SelectMany(n => n.GetIPProperties().UnicastAddresses)
            .Where(a => a.Address.AddressFamily == AddressFamily.InterNetwork && !IPAddress.IsLoopback(a.Address))
            .Select(a => a.Address.ToString())
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .ToArray();
    }
    catch { return []; }
}

string[] GetLanAddresses()
{
    try
    {
        return Dns.GetHostAddresses(Dns.GetHostName())
            .Where(x => x.AddressFamily == AddressFamily.InterNetwork && !IPAddress.IsLoopback(x))
            .Select(x => x.ToString())
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .ToArray();
    }
    catch { return []; }
}

void WriteConnectionFiles()
{
    try
    {
        var zeroTierAddresses = GetZeroTierAddresses();
        var lanAddresses = GetLanAddresses();
        var zeroTierUrls = zeroTierAddresses.Select(x => $"http://{x}:{Port}").ToArray();
        var lanUrls = lanAddresses.Select(x => $"http://{x}:{Port}").ToArray();
        var preferredUrl = zeroTierUrls.FirstOrDefault() ?? lanUrls.FirstOrDefault() ?? $"http://127.0.0.1:{Port}";

        var info = new
        {
            machine = Environment.MachineName,
            port = Port,
            preferredUrl,
            zeroTierDetected = zeroTierUrls.Length > 0,
            zeroTierUrls,
            lanUrls,
            token
        };

        File.WriteAllText(Path.Combine(baseDir, "connection.json"), JsonSerializer.Serialize(info, new JsonSerializerOptions { WriteIndented = true }));

        var pairing = new StringBuilder()
            .AppendLine("WinBridge pairing")
            .AppendLine($"PC: {Environment.MachineName}")
            .AppendLine()
            .AppendLine(zeroTierUrls.Length > 0 ? "ZeroTier detected: YES" : "ZeroTier detected: NO")
            .AppendLine($"Server: {preferredUrl}")
            .AppendLine($"Access token: {token}")
            .AppendLine()
            .AppendLine("On iPhone: enable the same ZeroTier network, open WinBridge > Connection, enter the Server and Access token above.")
            .AppendLine("Only directory metadata is loaded while browsing. File bytes are transferred only when you explicitly upload or download a file.")
            .ToString();
        File.WriteAllText(Path.Combine(baseDir, "pairing.txt"), pairing);
    }
    catch { }
}

void OpenPairingFile()
{
    try
    {
        Process.Start(new ProcessStartInfo
        {
            FileName = "notepad.exe",
            Arguments = $"\"{Path.Combine(baseDir, "pairing.txt")}\"",
            UseShellExecute = true
        });
    }
    catch { }
}

record FsCreate(string Parent, string Name);
record FsRename(string Path, string Name);
