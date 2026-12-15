# TigrZip module map

TigrZip is a standalone Tigr application, not an installable `tigr_*` library.
The application follows the large-application layout from `tigr-anything`.

| Area | Entry points | Responsibility |
|---|---|---|
| `main.tg` | CLI entry | Parses `add`, `list`, `test` and `extract`. |
| `core/` | `core/core.tg` | TZIP v2 metadata, codec selection, archive orchestration and verification. |
| `core/ffi.tg.in` | Native ABI | Generated per-target declarations for `native_logic`. |
| `app/` | `app/gui.tg` | DaoMaiUI window and user interaction. It calls `core` only. |
| `native_logic/` | `bridge.cpp` | C++17 adapter for libarchive, Zstandard and vendored libzpaq. |
| `vendor/zpaq/` | Upstream source | License-compatible upstream ZPAQ implementation. |
| `tests/` | `smoke.sh` | Codec, archive-format, interoperability, corruption and no-overwrite checks. |
| `tools/` | build/run/benchmark scripts | Development and packaging helpers; generated output is ignored. |

Dependency direction:

```text
app/gui.tg ──> core/core.tg ──> core/ffi.tg ──> native_logic/bridge.cpp
main.tg    ──> core/core.tg ──> core/ffi.tg ──> native_logic/bridge.cpp
```

`core/` does not import UI code. `app/` imports `daomaiui` only at the GUI
boundary. The installed `tigr_daomaiui` package is a development dependency and
is excluded from Git by `.gitignore`.
