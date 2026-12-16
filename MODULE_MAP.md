# TigrZip module map

TigrZip is a standalone Tigr application, not an installable `tigr_*` library.
The application follows the large-application layout from `tigr-anything`.

| Area | Entry points | Responsibility |
|---|---|---|
| `main.tg` | CLI entry | Parses archive commands, password options and volume settings. |
| `core/` | `core/core.tg` | TZIP v2 metadata, codec selection, archive orchestration and verification. |
| `core/ffi.tg.in` | Native ABI | Generated per-target declarations for `native_logic`. |
| `app/` | `app/gui.tg` | DaoMaiUI archive manager, Windows file dialogs, and hidden pointer-input tests. |
| `native_logic/` | `bridge.cpp`, `archive_7z.cpp` | C++17 adapters for libarchive, Zstandard, libzpaq, and 7-Zip. |
| `vendor/zpaq/` | Upstream source | License-compatible upstream ZPAQ implementation. |
| `tests/` | `smoke.sh`, `windows-smoke.ps1`, `advanced.py` | Codec checks, cross-extraction with 7-Zip, and hidden GUI input on Windows. |
| `tools/` | build/run/benchmark scripts | Development and packaging helpers; generated output is ignored. |

Dependency direction:

```text
app/gui.tg ──> core/core.tg ──> core/ffi.tg ──> native_logic/bridge.cpp
main.tg    ──> core/core.tg ──> core/ffi.tg ──> native_logic/bridge.cpp
```

The GUI imports `daomaiui` from `tigr_daomaiui`, `dialog_win` from
`tigr_dialog`, and uses `tigr_win32` through the Windows dialog adapter.
The CLI uses the same archive core and native adapter. Tigr module versions
are pinned in `tigr.modules.lock`.
