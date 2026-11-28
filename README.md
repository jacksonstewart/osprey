# Osprey

A lightweight Linux security and threat-detection guard written in C++ and Qt6, continuing the original Osprey (ClamGui) project with a QLAM-inspired architecture.

## Features
- **Multi-Engine Scanning**:
  - **SHA-256 Hash Engine** (OpenSSL `libcrypto`) with built-in test signatures and custom `~/.local/share/osprey/hashes.txt` support.
  - **Heuristic / Pattern Engine** (pure C++ rules for EICAR, `/dev/tcp` reverse shells, `nc -e`, `curl | bash` droppers, `base64 -d | sh`, `LD_PRELOAD` injection, stratum miners, and suspicious `/tmp` executables).
  - **Optional ClamAV Integration** (`clamscan`, `clamdscan`, `freshclam` via `pkexec`).
- **Real-Time Protection**: Linux `fanotify` (when privileged) with automatic `inotify` fallback for user-writable directories (`~/Downloads`, `~/Desktop`, `/tmp`, `/dev/shm`).
- **Startup & Persistence Audit**: Inspects XDG autostart `.desktop` files, systemd user units, shell profiles (`.bashrc`, `.zshrc`, `.profile`, `.bash_profile`), user crontab, and `/etc/ld.so.preload`.
- **"Warn, Don't Force"**: Plain-language explanations for every finding. Files are never deleted automatically — you choose to Quarantine (with restore support), Trust/Allowlist (SQLite-backed), or Delete.

## Dependencies
- Arch: `sudo pacman -S base-devel qt6-base openssl sqlite` (optional: `clamav polkit`)
- Debian/Ubuntu: `sudo apt install build-essential cmake qt6-base-dev libssl-dev libsqlite3-dev` (optional: `clamav clamav-daemon policykit-1`)
- Fedora: `sudo dnf install gcc-c++ cmake qt6-qtbase-devel openssl-devel sqlite-devel` (optional: `clamav clamd clamav-update polkit`)

## Build & Run

Using **qmake6** + **make**:
```bash
qmake6 Osprey.pro -o build/Makefile && make -C build -j$(nproc)
./build/osprey
```

Using **CMake**:
```bash
cmake -B build && cmake --build build
./build/osprey
```

## Running Tests
```bash
qmake6 tests/tests.pro -o build_tests/Makefile && make -C build_tests -j$(nproc)
./build_tests/test_osprey
```
