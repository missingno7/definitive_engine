# Player files

Read complete settings and saves with the bounded text or binary readers.
Use the atomic text and binary writers when the bytes are already available.
For a recording, construct a `StagedFile` with its final path. Write to
`stream()`, finish the recording format, then call
`publish(FilePublish::create_new)`. The stream reference expires with the
writer. Destroying the writer before publication discards its staging file.
`Exists` means an existing destination won. An optional early existence check
can avoid making a recording the caller already knows cannot be published.

Call `cleanup_player_writes(directory)` when opening a separate recording or
save directory. The SDL preferences helper does this for the preferences
directory. The writer rejects destinations beginning with `.def-stage-`
followed by digits and hyphens. Windows checks case and trailing dots and
spaces as filename aliases. Live stages keep an OS lock on desktop and Android. A cleaner
only removes a stage when it can acquire the lock and verify its file identity.
The reader and writer on Vita and Switch also reserve the destination name
with a `.def-backup` suffix. Cleanup there belongs at startup before any writer.

- Windows flushes the file with `FlushFileBuffers` before a same-volume
  `MoveFileExW` with `MOVEFILE_WRITE_THROUGH`. Create-new omits the replace flag.
  Durability depends on the filesystem and storage honoring the flush.
  [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers),
  [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)
- Linux and Android flush the file before rename and flush the parent after
  publication. Linux-family no-replace uses `renameat2` and falls back to one
  exclusive hard link. macOS requests `F_FULLFSYNC` where supported, uses
  exclusive rename or an exclusive hard link, and flushes the parent. A
  filesystem that supports neither exclusive rename nor hard links rejects a
  create-new operation. Prefer Android app-private storage for recording and
  save destinations. [Linux rename](https://www.man7.org/linux/man-pages/man2/renameat2.2.html),
  [Apple exclusive rename capability](https://developer.apple.com/documentation/foundation/urlresourcekey/volumesupportsexclusiverenamingkey)
- `SyncFailed` means the file was published and the final directory flush
  failed. Reopen the published file or report that its directory flush failed.
- Vita and Switch close the stage, move the current file to its backup name,
  then move the stage into place. A failed second move attempts immediate
  restoration. A later read or write restores the backup when the destination
  is absent, or discards the backup if a new destination exists. This recovers
  a killed writer on filesystems that retain completed renames. Use one
  serialized owner per destination on these consoles. The create-new existence
  check and rename can race with an external writer. A simultaneous reader can
  encounter the rename gap. Durable flush and power-loss recovery are unverified.
