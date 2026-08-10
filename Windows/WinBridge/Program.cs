using Microsoft.AspNetCore.Http.Features;
using Microsoft.Win32;
using System.Diagnostics;
using System.Net;
using System.Security.Cryptography;
using System.Text.Json;

var baseDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "WinBridge");
Directory.CreateDirectory(baseDir);
var tokenPath = Path.Combine(baseDir, "token.txt");
var token = File.Exists(tokenPath) ? File.ReadAllText(tokenPath).Trim() : Convert.ToHexString(RandomNumberGenerator.GetBytes(24));
if (!File.Exists(tokenPath)) File.WriteAllText(tokenPath, token);

InstallAutostart();

var builder = WebApplication.CreateBuilder(args);
builder.WebHost.UseUrls("http://0.0.0.0:45123");
builder.Services.Configure<FormOptions>(o => { o.MultipartBodyLengthLimit = long.MaxValue; o.ValueLengthLimit = int.MaxValue; });
var app = builder.Build();

app.Use(async (ctx, next) =>
{
    if (ctx.Request.Path == "/health") { await next(); return; }
    var supplied = ctx.Request.Headers.Authorization.ToString();
    if (supplied.StartsWith("Bearer ", StringComparison.OrdinalIgnoreCase)) supplied = supplied[7..].Trim();
    if (!CryptographicOperations.FixedTimeEquals(System.Text.Encoding.UTF8.GetBytes(supplied), System.Text.Encoding.UTF8.GetBytes(token)))
    {
        ctx.Response.StatusCode = 401;
        await ctx.Response.WriteAsync("Unauthorized");
        return;
    }
    await next();
});

app.MapGet("/health", () => Results.Ok(new { ok = true, machine = Environment.MachineName }));
app.MapGet("/api/info", () => Results.Ok(new { machine = Environment.MachineName, port = 45123, version = "0.1.0" }));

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
            if (Path.GetFileName(p).Contains(q, StringComparison.OrdinalIgnoreCase))
            {
                try
                {
                    FileSystemInfo fsi = Directory.Exists(p) ? new DirectoryInfo(p) : new FileInfo(p);
                    results.Add(ToItem(fsi));
                    if (results.Count >= 250) break;
                }
                catch { }
            }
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

WriteConnectionFile();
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

void WriteConnectionFile()
{
    try
    {
        var info = new
        {
            machine = Environment.MachineName,
            localUrl = "http://127.0.0.1:45123",
            lanUrls = Dns.GetHostAddresses(Dns.GetHostName()).Where(x => x.AddressFamily == System.Net.Sockets.AddressFamily.InterNetwork).Select(x => $"http://{x}:45123"),
            token
        };
        File.WriteAllText(Path.Combine(baseDir, "connection.json"), JsonSerializer.Serialize(info, new JsonSerializerOptions { WriteIndented = true }));
    }
    catch { }
}

record FsCreate(string Parent, string Name);
record FsRename(string Path, string Name);
