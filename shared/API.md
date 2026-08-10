# WinBridge protocol v0

## Transport
HTTPS/WebSocket over an encrypted tunnel or relay. Never expose an unauthenticated file server directly to the public Internet.

## Pairing
1. Windows companion creates a one-time pairing code.
2. iPhone submits the code.
3. Both sides store a revocable device token.
4. Every API request requires the device token.

## Filesystem API

### GET /v1/roots
Returns allowed Windows roots/drives.

### GET /v1/list?path=<encoded path>
Returns directory entries:
```json
{
  "path": "C:\\Users\\User\\Downloads",
  "entries": [
    {"name":"example.zip","kind":"file","size":1234,"modified":"2026-08-11T00:00:00Z"},
    {"name":"Photos","kind":"directory","size":null,"modified":"2026-08-10T00:00:00Z"}
  ]
}
```

### GET /v1/download?path=<encoded path>
Streams a file from Windows to iPhone. Range requests should be supported for large files.

### POST /v1/upload?path=<encoded destination>
Streams a file from iPhone to Windows.

### POST /v1/folder
Creates a directory.

### POST /v1/move
Moves or renames an item.

### DELETE /v1/item?path=<encoded path>
Deletes an item only when the requested path is inside an explicitly allowed root.

### GET /v1/search?root=<encoded root>&q=<query>
Searches recursively within an allowed root.

## Mandatory path security
- Canonicalize every path server-side.
- Reject `..` escapes and symlink/junction escapes outside allowed roots.
- Never trust a path sent by the phone.
- Support read-only roots.
- Rate limit destructive operations.
