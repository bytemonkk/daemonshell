# DaemonShell (`v0.1`)

> **DAEMONSHELL: Rooted in darkness. Built to serve.**

A custom, lightweight, FHS-compliant Linux HTTP server written from scratch in **C++17** using POSIX sockets, dynamic `.so` plugin loading (`dlopen`/`dlsym`), `systemd` service management, and native Debian (`.deb`) packaging.

---

## Architecture & FHS Layout

DaemonShell mirrors the production layout used by servers like Apache (`apache2`) and Nginx:

| Component | System Path (FHS) | Purpose |
| :--- | :--- | :--- |
| Core Binary | `/usr/sbin/daemonshell` | ELF 64-bit PIE native executable serving HTTP over TCP sockets |
| Config File | `/etc/daemonshell/daemonshell.conf` | Runtime configuration (`port`, `message`, `module`) |
| Dynamic Plugins | `/usr/lib/daemonshell/modules/*.so` | Shared object libraries loaded at runtime via `dlopen()` |
| Systemd Unit | `/usr/lib/systemd/system/daemonshell.service` | Background daemon lifecycle & auto-start on boot |

### Request Flow
1. `systemd` launches `/usr/sbin/daemonshell`.
2. Core binary reads `/etc/daemonshell/daemonshell.conf`.
3. `dlopen()` loads the configured `.so` plugin (e.g., `mod_status.so`) into RAM and `dlsym()` resolves the `handle_request` symbol.
4. POSIX TCP socket listens on `0.0.0.0:<port>` (`9090` by default).
5. Incoming requests are passed to the plugin first; if handled (e.g., `/status`), the plugin returns JSON. Otherwise, the core serves the default plain-text response.

---

## Step-by-Step Build & Command Reference

### 1. Inspect Native Binary & ASLR/PIE
```bash
file daemonshell
ldd daemonshell
```
* `file daemonshell` confirms the binary is an **ELF 64-bit LSB pie executable** targeting `x86-64` (`amd64`).
* `ldd daemonshell` lists linked Linux shared libraries (`libc.so.6`, `libstdc++.so.6`, `ld-linux-x86-64.so.2`). Running it twice shows different hex memory addresses—live proof of **ASLR (Address Space Layout Randomization)** protecting the process, just like Ubuntu's `apache2`.

### 2. Compile the Core Server
```bash
g++ -std=c++17 -O2 -Wall src/main.cpp -o daemonshell -ldl
```
* `-std=c++17`: Uses the C++17 standard.
* `-O2`: Enables production-grade compiler optimizations.
* `-Wall`: Enables compiler warnings so issues (like unchecked `read()` results) are caught early.
* `-ldl`: Links the Linux dynamic loader library (`dlopen`, `dlsym`, `dlclose`).

### 3. Build a Dynamic Plugin (`.so`)
```bash
g++ -std=c++17 -O2 -Wall -shared -fPIC mods/mod_status.cpp -o mods/mod_status.so
```
* `-shared`: Builds a shared object library (`.so`) instead of a standalone executable.
* `-fPIC`: Generates **Position Independent Code**, allowing any running process to load the plugin into any RAM address.

### 4. Configure `/etc/daemonshell/daemonshell.conf`
```bash
sudo mkdir -p /etc/daemonshell
sudo nano /etc/daemonshell/daemonshell.conf
```
```ini
port=9090
message=DAEMONSHELL: Rooted in darkness. Built to serve.
module=/usr/lib/daemonshell/modules/mod_status.so
```
Changes to `port`, `message`, or `module` take effect on service restart with **zero recompilation**.

### 5. Install & Manage with `systemd`
```bash
sudo cp daemonshell /usr/sbin/daemonshell
sudo chmod 755 /usr/sbin/daemonshell
sudo systemctl daemon-reload
sudo systemctl enable --now daemonshell
```
* `daemon-reload`: Tells `systemd` to re-read unit files after adding or editing `/usr/lib/systemd/system/daemonshell.service`.
* `enable --now`: Creates the boot symlink in `/etc/systemd/system/multi-user.target.wants/` and starts the daemon immediately.
* **Updating a running binary:** Linux prevents overwriting an executing file (`Text file busy` / `ETXTBSY`), so stop the service first:
  ```bash
  sudo systemctl stop daemonshell && sudo cp daemonshell /usr/sbin/daemonshell && sudo systemctl start daemonshell
  ```
* **Inspect logs:**
  ```bash
  sudo journalctl -u daemonshell -n 15 --no-pager
  ```

### 6. Package as a Debian Installer (`.deb`)
```bash
dpkg-deb --root-owner-group --build packaging/daemonshell_0.1_amd64
dpkg-deb -c packaging/daemonshell_0.1_amd64.deb
```
* `--root-owner-group`: Ensures all packaged files inside the `.deb` are owned by `root:root` instead of the build user's UID (`1000:1000`).
* `-c`: Inspects the exact FHS directory tree and file permissions inside the archive.

---

## Installation (For End Users — `amd64` Ubuntu/Debian)

```bash
sudo dpkg -i daemonshell_0.1_amd64.deb
sudo systemctl daemon-reload
sudo systemctl enable --now daemonshell
```

Verify the installation:
```bash
dpkg -l daemonshell
curl -i [http://127.0.0.1:9090/](http://127.0.0.1:9090/)
curl -i [http://127.0.0.1:9090/status](http://127.0.0.1:9090/status)
```

* **`/`** → Plain-text response from `/usr/sbin/daemonshell`
* **`/status`** → JSON response from `/usr/lib/daemonshell/modules/mod_status.so`:
  ```json
  {"server":"DaemonShell/0.1","module":"mod_status.so","status":"active"}
  ```

> **Architecture note:** `daemonshell_0.1_amd64.deb` runs on any 64-bit Intel or AMD Linux system. For ARM64 devices (Raspberry Pi, AWS Graviton), compile the same C++ source on an `arm64` host to produce `daemonshell_0.1_arm64.deb`.

---

## Roadmap
- [x] **v0.1:** Core POSIX socket server, `/etc` config parsing, `systemd` service, `dlopen` `.so` plugin architecture (`mod_status.so`), root-owned `.deb` package
- [ ] **v0.2:** Replace home-dir fallback path in `src/main.cpp` with `/usr/lib/daemonshell/modules/mod_status.so` & build `mod_proxy.so` to reverse-proxy Python (Flask/FastAPI) apps
