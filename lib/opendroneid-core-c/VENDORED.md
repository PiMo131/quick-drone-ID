Vendored from https://github.com/opendroneid/opendroneid-core-c (Apache-2.0), upstream
commit 9af94af4f55e90636ddf6499ee20db629622e6f3 (2026-11-28). Only `libopendroneid/` is kept.

Local changes: none to the C sources. `library.json` was added so PlatformIO builds it; it
force-includes `time.h` because upstream `wifi.c` uses `clockid_t` before including it,
which fails with ESP-IDF 5.5 (Arduino core 3.3).
