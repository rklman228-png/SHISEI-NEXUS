# WinBridge protocol v1

## Transport
TCP carried by the embedded ZeroTier/libzt network. The Windows companion listens on port `45123`; iPhone connects to the Windows ZeroTier IPv4 address with a libzt socket.

Every connection handles one request. No HTTP server and no public Internet listener are required.

## Framing
Each JSON header is encoded as UTF-8 and prefixed with a 4-byte unsigned big-endian length.

Request sequence:
1. 4-byte request-header length.
2. JSON request header.
3. Optional raw upload bytes when `op` is `upload`; byte count is exactly `length`.

Response sequence:
1. 4-byte response-header length.
2. JSON response header.
3. Optional response payload; byte count is exactly `length`.

Header length is limited to 1 MiB.

## Request header
```json
{
  "op": "list",
  "token": "WINBRIDGE_ACCESS_TOKEN",
  "path": "C:\\Users\\User\\Downloads",
  "query": null,
  "name": null,
  "length": 0
}
```

Fields:
- `op` — operation name.
- `token` — WinBridge access token, separate from ZeroTier identity/authentication.
- `path` — optional Windows path.
- `query` — search text for `search`.
- `name` — file/folder name for `upload`, `folder`, or `rename`.
- `length` — upload payload size in bytes.

## Response header
```json
{
  "status": 200,
  "message": null,
  "length": 1234,
  "fileName": "example.zip",
  "contentType": "application/octet-stream"
}
```

A status of 400 or greater represents an operation error. `length` is the exact number of raw bytes following the response header.

## Operations
- `ping` — connection test.
- `info` — Windows machine, WinBridge version, ZeroTier node/network metadata.
- `drives` — ready Windows drives and capacity metadata.
- `list` — immediate children of a directory; metadata only.
- `search` — recursive filename search, capped server-side.
- `download` — streams one file after the response header.
- `upload` — streams one file to a target directory after the request header.
- `folder` — creates a directory.
- `rename` — renames a file or directory.
- `delete` — deletes a file or directory.

## Directory item shape
```json
{
  "name": "example.zip",
  "path": "C:\\Users\\User\\Downloads\\example.zip",
  "isDirectory": false,
  "size": 1234,
  "modifiedUnixMs": 1786406400000,
  "extension": ".zip",
  "hidden": false
}
```

Directory navigation never transfers file contents. File bytes are transferred only for explicit `download` or `upload` operations.

## Path handling
Windows canonicalizes paths server-side and accepts only paths whose root is a currently ready Windows drive. The client never treats a returned path as a local iPhone filesystem path.
