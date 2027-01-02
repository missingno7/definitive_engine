# Open questions

| Place | Missing observation |
| --- | --- |
| Vita and Switch files | The backup protocol is exercised on the host. A kill between the two native renames needs a target run to verify restart recovery on the actual filesystem. Storage flush and cross-process exclusion are unverified on both SDKs. |
| Android files | Native code passes NDK compilation. A device run must verify replacement, exclusive publication and directory flush on app-private and emulated external storage. The latter may reject no-replace operations. |
| Desktop files | Windows tests cover a terminated writer, exclusive publication and a busy destination. A storage-limited volume and a write-denied directory are needed to observe those native failures. Linux and macOS still need a native run of file and directory flush and the exclusive-rename fallback. |
| Mobile lifecycle | Dummy SDL checks admission, paused reasons, keyboard session state and clock reanchoring. A phone run must observe the logical device ID through disconnect/reopen, the first audible buffer after foreground, and the IME's actual visibility after a suspend. |
| Renderer and insets | Dummy/software tests cover reset invalidation, texture limits, rotation and asymmetric safe areas. Hardware tests still need actual device/target reset events and notch and IME inset values before and after foreground. |
