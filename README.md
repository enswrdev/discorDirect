[TR](README.tr.md) | **EN** | [RU](README.ru.md)

# DiscordDirect

A custom GoodbyeDPI-based Windows service that applies DPI circumvention only to Discord connections and runs in the background.

- Use your normal Discord shortcut; you do not need to start another app or open a console.
- Administrator rights are requested only during installation, removal, and updates.
- DNS settings, VPN, proxy, firewall, and other network settings are not changed.
- Non-Discord traffic (YouTube, Chrome, Steam, Windows Update, other applications) passes through unchanged.

## Installation

One command in a PowerShell window:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install.ps1 | iex
```

The installer:

1. Checks the Windows version (Windows 10 1809+ / Windows 11, x64).
2. Elevates itself with UAC if administrator rights are missing.
3. Downloads the latest stable release from GitHub Releases.
4. Verifies the SHA-256 hashes of the archive and every file inside it with `SHA256SUMS.txt`.
5. Installs the files to `%ProgramFiles%\DiscordDirect`.
6. Registers and starts the `DiscordDirect` Windows service with automatic startup.
7. Adds `%ProgramFiles%\DiscordDirect\bin` to the system `PATH` so the `discordirect` command is available in new terminals.

Running the installer again stops the existing service and updates the files.

For networks in Russia or networks with DNS poisoning, use the Russia profile installer. It uses the same uninstaller.

## Removal

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

After installation you can also uninstall from a terminal. It asks for confirmation:

```powershell
discordirect uninstall
```

The uninstaller removes only the `DiscordDirect` service, the `%ProgramFiles%\DiscordDirect` folder, and its own `PATH` entry (`%ProgramFiles%\DiscordDirect\bin`). It does not touch other GoodbyeDPI installations, the WinDivert driver, or Windows network/DNS settings.

## Updating and commands

After installation, open a new terminal so it receives the updated `PATH`, then use:

```powershell
discordirect update    # check GitHub Releases and install the latest stable version
discordirect test      # test service, hostlist, WinDivert files, HTTPS, and TCP ping latency
discordirect status    # show service, hostlist, and file status
discordirect autofix   # repair files, service, PATH entry, and active profile
discordirect uninstall # ask [Y/N] and remove DiscordDirect (use -y or --yes to skip)
discordirect version   # print version information
discordirect help      # show command help
```

- `discordirect update` compares the installed version (`%ProgramFiles%\DiscordDirect\VERSION.txt`) with the latest stable GitHub release. If a newer version exists, it runs the installer flow, which verifies SHA-256 checksums and restarts the service. It keeps the active Russia profile. It asks for administrator rights through UAC only when an update is needed. If you are already up to date, it prints the installed version and exits.
- `discordirect test` checks that the `DiscordDirect` service is running, the hostlist loads, `WinDivert.dll` and `WinDivert64.sys` exist, and HTTPS requests to `https://discord.com/` and `https://www.youtube.com/` succeed. It also measures TCP port 443 latency with `discord.com`, `gateway.discord.gg`, `cdn.discordapp.com`, and `discord.media` and prints milliseconds. It does not change traffic and does not replace a full Discord login test. If checks fail, it suggests `discordirect autofix`.
- `discordirect status` prints version, service, hostlist, and file information. It exits with code 0 only when the service is running. `discordirect test` exits with code 0 only when all checks pass.
- `discordirect autofix` repairs a broken or missing installation: it reinstalls the latest stable release with SHA-256 verification, re-registers and starts the service, restores the `PATH` entry, and keeps the active Russia profile. It asks for administrator rights through UAC if needed.
- `discordirect uninstall` prints a `[Y/N]` confirmation prompt. Only `Y`/`y` (or `E`/`e`) continues. Use `discordirect uninstall -y` or `--yes` to skip the question for scripts.
- If your current terminal does not recognize `discordirect`, open a new terminal. Already open terminals do not receive `PATH` changes.

You can also call the binary directly:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" update
```

## Russia profile

Upstream GoodbyeDPI's Russia quick start (`1_russia_blacklist_dnsredir.cmd`) combines DPI circumvention with DNS redirection to Yandex DNS on port 1253 (`77.88.8.8:1253`, `2a02:6b8::feed:0ff:1253`) to avoid DNS poisoning, plus a large Russia blacklist. DiscordDirect keeps its hostlist-only design but adds a Russia profile that performs DNS redirection only for DNS queries whose hostname matches the Discord hostlist. All other DNS queries pass unchanged, and Windows DNS settings are not changed.

Install or switch to the Russia profile:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install-russia.ps1 | iex
```

This runs the same installer with the `--russia` service argument. Uninstall is common:

```powershell
# from an installed DiscordDirect 1.2.0+
discordirect uninstall

# or the standalone uninstaller
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

Notes:

- `discordirect update` and `discordirect autofix` keep the active profile by reading `%ProgramFiles%\DiscordDirect\MODE.txt`.
- Running `install.ps1` without the Russia wrapper switches back to the standard profile (no DNS redirection).
- The Russia profile is covered by DNS parser and filter compilation tests, but it has not been live-tested on a Russian ISP network. For different ISP behavior, run `discordirect test` and, if needed, `discordirect autofix`.

## How it works

DiscordDirect is based on the GoodbyeDPI-Turkey 0.2.3rc3 source code and runs through WinDivert.

### Traffic isolation

The WinDivert filter captures only these packets:

- Outbound TCP port 443 packets whose payload starts with a TLS handshake record (`0x16 0x03`, a TLS ClientHello).
- Outbound TCP port 80 packets whose payload starts with an HTTP method (`GET`, `HEAD`, `POST`, `PUT`, `DELETE`, `CONNECT`, `OPTIONS`).

In the standard profile, inbound packets, UDP/QUIC packets, large data packets, and other ports are never captured. In the Russia profile, outbound UDP/53 DNS queries and replies from Yandex DNS on port 1253 are also captured, but only DNS queries whose hostname matches the Discord hostlist are redirected; all other DNS packets are reinjected unchanged.

For a captured packet:

1. For TLS, the visible SNI field in `ClientHello` is read with a bounds-checked parser (`src/tls_sni.c`).
2. For HTTP, the `Host` header is read.
3. The domain name is compared with the `discord-hosts.txt` list. Matching is case-insensitive; the port and a trailing dot are normalized; subdomains match as well. Matching happens only on label boundaries: `discord.com` matches `cdn.discord.com`, but not `notdiscord.com` or `discord.com.evil.com`.

**If there is a match**, these operations are applied to the Discord connection:

- The TCP ClientHello/HTTP request is split into 2-byte fragments and sent in reverse order (native fragmentation + reverse fragmentation).
- Fake packets with TTL 5 are sent (GoodbyeDPI Fake Request Mode; equivalent to the `-5 --set-ttl 5` setting recommended by GoodbyeDPI-Turkey). This TTL is used only on matched connections.

**If there is no match** or the SNI/Host cannot be read, the packet is reinjected without any change, and without recalculating checksums.

### Disabled global GoodbyeDPI behavior

Some GoodbyeDPI operations apply to all connections. DiscordDirect intentionally disables them and rejects their command-line options:

| GoodbyeDPI feature | Why it is not used |
| --- | --- |
| `-q` / QUIC blocking | Drops all QUIC traffic on UDP 443 regardless of the hostlist. |
| `-p` / passive DPI blocking | Drops inbound RST/HTTP redirect packets without a hostname match and would affect all connections. |
| SYN+ACK window size reduction | No hostname is known during the TCP handshake; it affects all port 80/443 connections. |
| `--dns-addr`, `--dnsv6-addr` | Redirects DNS globally. Custom DNS flags are rejected; the Russia profile (`--russia`) redirects only hostlist-matched Discord DNS queries to Yandex DNS on port 1253. |
| `--allow-no-sni` | Treats connections without a detected SNI as Discord. |

DiscordDirect also does not use process monitoring, DLL injection, firewall rules, VPN, or a proxy. It uses only a domain/hostlist-based WinDivert filter.

### Protocol support and limitations

- **HTTP / HTTPS / TLS SNI / TCP:** Supported. Hostlist matching uses SNI or the Host header.
- **UDP / Voice traffic:** Discord voice streams use UDP with IP/port, and UDP packets have no hostname. This traffic is not changed by DiscordDirect. Voice signaling (WebSocket/TLS, `*.discord.media`) uses the supported TLS path.
- **QUIC / HTTP/3:** The TLS ClientHello part of a QUIC Initial packet is encrypted (keys can be derived from the plaintext DCID, but GoodbyeDPI does not decrypt it). Therefore QUIC traffic cannot be classified as Discord and is **never changed**. When the Discord desktop app uses TCP/TLS for API, gateway, and media connections, those connections are covered by this filter.
- **ECH:** When the real server name is encrypted, only the visible outer SNI can be used. If the visible SNI does not match the Discord list or is missing, the connection is never touched.

## Hostlist

`discord-hosts.txt` is installed with DiscordDirect. A domain on a line matches itself and all its subdomains. Empty lines and comments starting with `#` are ignored.

The list contains only verified Discord domains:

- `discord.com`, `discord.gg`, `discordapp.com`, `discordapp.net`, `discord.media`, `discordsays.com`
- `discord-attachments-uploads-prd.storage.googleapis.com` (only this specific upload host; shared domains such as `googleapis.com` are not added)

Shared infrastructure domains such as `cloudflare.com`, `googleapis.com`, and `amazonaws.com` are intentionally not in the list.

After installation, the list is at `%ProgramFiles%\DiscordDirect\discord-hosts.txt`.

## Diagnostics and logging

No log file is written by default. To log packet decisions for testing or troubleshooting:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --log "$env:TEMP\discorddirect.log"
```

This command requires an administrator PowerShell and opens a second WinDivert instance while the service is running. Log lines look like `MATCH tls host=discord.com ...` or `PASS tls host=www.youtube.com reason=not-in-hostlist`.

Version information:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --version
```

## Building from source

Requirements: MinGW-w64 (x86_64) and WinDivert 2.2.0-D.

```bash
make -C src CPREFIX=x86_64-w64-mingw32- BIT64=1 \
  WINDIVERTHEADERS=../WinDivert-2.2.0-D/include \
  WINDIVERTLIBS=../WinDivert-2.2.0-D/x64 -j4
```

Output: `src/DiscordDirect.exe`. `WinDivert.dll`, `WinDivert64.sys`, and `discord-hosts.txt` must be next to it.

Unit tests (with any C99 compiler on Linux/macOS/Windows):

```bash
bash tests/run_tests.sh
```

GitHub Actions (`Build and Test DiscordDirect`):

- Runs hostlist and TLS SNI/ECH isolation unit tests.
- Builds `DiscordDirect.exe` for Windows x64.
- Verifies on Windows that the filter expression compiles with the real WinDivert DLL.
- Runs CLI checks (`--version`, `version`, `help`).
- When pushed with a `v*` tag, creates a GitHub Release: `DiscordDirect-win64.zip`, `SHA256SUMS.txt`, `VERSION.txt`, `discord-hosts.txt`.

## Note on test coverage

The automated tests verify hostlist matching rules, TLS SNI parsing, skipping ECH/missing-SNI cases, and compilation of the WinDivert filter expression. In live network tests on one ISP environment, `discord.com` matched while `youtube.com`, Cloudflare, and Google connections were verified in the packet log as unchanged. DPI behavior can differ between ISPs; some networks such as Superonline may need a different TTL value (`--set-ttl 3`, for example). End-to-end Discord app login must be tested separately on the target network. The Russia DNS profile is covered by QNAME parser, hostlist isolation, and WinDivert filter compilation tests, but has not been live-tested on a Russian ISP network.

## License and source

This project is based on [GoodbyeDPI-Turkey](https://github.com/cagritaskn/GoodbyeDPI-Turkey) 0.2.3rc3, which in turn is based on [GoodbyeDPI](https://github.com/ValdikSS/GoodbyeDPI). The original license and copyright notices are preserved in `LICENSE`. See `LICENSE` and `docs/Upstream-README.md` for details.
