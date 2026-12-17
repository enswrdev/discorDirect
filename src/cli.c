/*
 * DiscordDirect command-line entry points.
 *
 * Commands:
 *   version  - print version information
 *   status   - show service, hostlist and file status
 *   test     - check service, hostlist, WinDivert files and HTTPS connectivity
 *   update   - run the GitHub updater script (update.ps1)
 *   help     - show command help
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wchar.h>
#include "version.h"
#include "blackwhitelist.h"
#include "cli.h"

#define DD_SERVICE_NAME L"DiscordDirect"
#define DD_PS_SCRIPT_PREFIX \
    L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command " \
    L"\"irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/"
#define DD_PS_SCRIPT_SUFFIX L" | iex\""

enum dd_service_state {
    DD_SVC_ERROR = 0,
    DD_SVC_NOT_INSTALLED,
    DD_SVC_STOPPED,
    DD_SVC_RUNNING,
    DD_SVC_PENDING
};

static int dd_strieq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int dd_get_exe_dir(char *buf, size_t bufsize) {
    char exe_path[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    char *slash;

    if (len == 0 || len >= MAX_PATH) return 0;
    slash = strrchr(exe_path, '\\');
    if (!slash) return 0;
    *slash = '\0';
    if (strlen(exe_path) + 1 > bufsize) return 0;
    strcpy(buf, exe_path);
    return 1;
}

static int dd_file_exists(const char *path) {
    DWORD attrs = GetFileAttributesA(path);
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static void dd_print_version(void) {
    printf("DiscordDirect " DISCORDDIRECT_VERSION
           " (GoodbyeDPI " GOODBYEDPI_VERSION ")\n");
}

static const char *dd_service_state_name(DWORD state) {
    switch (state) {
        case SERVICE_STOPPED: return "Stopped";
        case SERVICE_START_PENDING: return "Start-pending";
        case SERVICE_STOP_PENDING: return "Stop-pending";
        case SERVICE_RUNNING: return "Running";
        case SERVICE_CONTINUE_PENDING: return "Continue-pending";
        case SERVICE_PAUSE_PENDING: return "Pause-pending";
        case SERVICE_PAUSED: return "Paused";
        default: return "Unknown";
    }
}

static enum dd_service_state dd_query_service(DWORD *state_out, DWORD *err_out) {
    SC_HANDLE hSCM, hSvc;
    SERVICE_STATUS st;

    *state_out = 0;
    *err_out = 0;
    hSCM = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) {
        *err_out = GetLastError();
        return DD_SVC_ERROR;
    }
    hSvc = OpenServiceW(hSCM, DD_SERVICE_NAME, SERVICE_QUERY_STATUS);
    if (!hSvc) {
        *err_out = GetLastError();
        CloseServiceHandle(hSCM);
        if (*err_out == ERROR_SERVICE_DOES_NOT_EXIST)
            return DD_SVC_NOT_INSTALLED;
        return DD_SVC_ERROR;
    }
    if (!QueryServiceStatus(hSvc, &st)) {
        *err_out = GetLastError();
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hSCM);
        return DD_SVC_ERROR;
    }
    CloseServiceHandle(hSvc);
    CloseServiceHandle(hSCM);
    *state_out = st.dwCurrentState;
    if (st.dwCurrentState == SERVICE_RUNNING) return DD_SVC_RUNNING;
    if (st.dwCurrentState == SERVICE_STOPPED) return DD_SVC_STOPPED;
    return DD_SVC_PENDING;
}

static int dd_https_status(const wchar_t *host, DWORD *status_out, DWORD *error_out) {
    HINTERNET hSession = NULL, hConnect = NULL, hRequest = NULL;
    DWORD status = 0, size = sizeof(status);

    *status_out = 0;
    *error_out = 0;

    hSession = WinHttpOpen(L"DiscordDirect-Test/1.0",
                           WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        *error_out = GetLastError();
        return 0;
    }
    WinHttpSetTimeouts(hSession, 5000, 5000, 5000, 10000);

    hConnect = WinHttpConnect(hSession, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        *error_out = GetLastError();
        goto done;
    }
    hRequest = WinHttpOpenRequest(hConnect, L"GET", L"/", NULL,
                                  WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        *error_out = GetLastError();
        goto done;
    }
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        *error_out = GetLastError();
        goto done;
    }
    if (!WinHttpQueryHeaders(hRequest,
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                             WINHTTP_NO_HEADER_INDEX)) {
        *error_out = GetLastError();
        goto done;
    }
    *status_out = status;

done:
    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    if (hSession) WinHttpCloseHandle(hSession);
    return *status_out != 0;
}

static int dd_test_https(const char *label, const wchar_t *host) {
    DWORD status = 0, err = 0;
    int pass = 0;

    if (dd_https_status(host, &status, &err)) {
        pass = status >= 200 && status < 400;
        printf("[%s] %s -> HTTP %lu\n", pass ? "PASS" : "FAIL", label,
               (unsigned long)status);
    } else {
        printf("[FAIL] %s -> baglanti hatasi (WinHTTP hata %lu)\n", label,
               (unsigned long)err);
    }
    fflush(stdout);
    return pass;
}

static int dd_tcp_ping(const char *host, unsigned short port, unsigned long *ms_out) {
    WSADATA wsa;
    struct addrinfo hints, *res = NULL, *p;
    char portstr[8];
    SOCKET sock = INVALID_SOCKET;
    ULONGLONG start;
    int ok = 0;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 0;
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    snprintf(portstr, sizeof(portstr), "%u", (unsigned)port);

    if (getaddrinfo(host, portstr, &hints, &res) == 0) {
        for (p = res; p != NULL; p = p->ai_next) {
            u_long nonblocking = 1;
            sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (sock == INVALID_SOCKET) continue;
            ioctlsocket(sock, (long)FIONBIO, &nonblocking);
            start = GetTickCount64();
            if (connect(sock, p->ai_addr, (int)p->ai_addrlen) == 0) {
                *ms_out = (unsigned long)(GetTickCount64() - start);
                ok = 1;
            } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
                fd_set wfds, efds;
                struct timeval tv;
                FD_ZERO(&wfds);
                FD_ZERO(&efds);
                FD_SET(sock, &wfds);
                FD_SET(sock, &efds);
                tv.tv_sec = 3;
                tv.tv_usec = 0;
                if (select(0, NULL, &wfds, &efds, &tv) > 0 && FD_ISSET(sock, &wfds)) {
                    int soerr = 0, optlen = (int)sizeof(soerr);
                    if (getsockopt(sock, SOL_SOCKET, SO_ERROR, (char *)&soerr, &optlen) == 0 &&
                        soerr == 0) {
                        *ms_out = (unsigned long)(GetTickCount64() - start);
                        ok = 1;
                    }
                }
            }
            closesocket(sock);
            sock = INVALID_SOCKET;
            if (ok) break;
        }
    }
    if (res) freeaddrinfo(res);
    WSACleanup();
    return ok;
}

static int cli_status(void) {
    char exe_dir[MAX_PATH];
    char path[MAX_PATH + 64];
    DWORD state = 0, err = 0;
    enum dd_service_state svc;
    int have_dir = dd_get_exe_dir(exe_dir, sizeof(exe_dir));

    dd_print_version();
    if (have_dir) printf("Kurulum dizini: %s\n", exe_dir);
    else printf("Kurulum dizini: bilinmiyor\n");

    svc = dd_query_service(&state, &err);
    if (svc == DD_SVC_ERROR)
        printf("Servis: sorgulanamadi (Win32 hata %lu)\n", (unsigned long)err);
    else if (svc == DD_SVC_NOT_INSTALLED)
        printf("Servis: kurulu degil\n");
    else
        printf("Servis: %s\n", dd_service_state_name(state));

    if (have_dir) {
        snprintf(path, sizeof(path), "%s\\discord-hosts.txt", exe_dir);
        if (blackwhitelist_load_list(path)) {
            printf("Hostlist: %u kayit (%s)\n", blackwhitelist_count(), path);
            blackwhitelist_free();
        } else {
            printf("Hostlist: yuklenemedi (%s)\n", path);
        }
        snprintf(path, sizeof(path), "%s\\WinDivert.dll", exe_dir);
        printf("WinDivert.dll: %s\n", dd_file_exists(path) ? "OK" : "EKSIK");
        snprintf(path, sizeof(path), "%s\\WinDivert64.sys", exe_dir);
        printf("WinDivert64.sys: %s\n", dd_file_exists(path) ? "OK" : "EKSIK");
    } else {
        printf("Hostlist: yol cozulemedi\n");
        printf("WinDivert.dll: EKSIK\nWinDivert64.sys: EKSIK\n");
    }
    return svc == DD_SVC_RUNNING ? 0 : 1;
}

static int cli_test(void) {
    int failures = 0;
    char exe_dir[MAX_PATH];
    char path[MAX_PATH + 64];
    DWORD state = 0, err = 0;
    enum dd_service_state svc;

    printf("DiscordDirect test\n");
    dd_print_version();
    printf("\n");

    svc = dd_query_service(&state, &err);
    if (svc == DD_SVC_RUNNING) {
        printf("[PASS] Servis calisiyor (DiscordDirect)\n");
    } else if (svc == DD_SVC_NOT_INSTALLED) {
        printf("[FAIL] Servis kurulu degil (DiscordDirect)\n");
        failures++;
    } else if (svc == DD_SVC_STOPPED) {
        printf("[FAIL] Servis durdurulmus (DiscordDirect)\n");
        failures++;
    } else if (svc == DD_SVC_PENDING) {
        printf("[FAIL] Servis calismiyor (durum: %s)\n",
               dd_service_state_name(state));
        failures++;
    } else {
        printf("[FAIL] Servis sorgulanamadi (Win32 hata %lu)\n",
               (unsigned long)err);
        failures++;
    }

    if (dd_get_exe_dir(exe_dir, sizeof(exe_dir))) {
        snprintf(path, sizeof(path), "%s\\discord-hosts.txt", exe_dir);
        if (blackwhitelist_load_list(path) && blackwhitelist_count() > 0) {
            printf("[PASS] Hostlist yuklendi: %u kayit\n", blackwhitelist_count());
        } else {
            printf("[FAIL] Hostlist yuklenemedi veya bos: %s\n", path);
            failures++;
        }
        blackwhitelist_free();

        snprintf(path, sizeof(path), "%s\\WinDivert.dll", exe_dir);
        if (dd_file_exists(path)) {
            printf("[PASS] WinDivert.dll mevcut\n");
        } else {
            printf("[FAIL] WinDivert.dll eksik: %s\n", path);
            failures++;
        }
        snprintf(path, sizeof(path), "%s\\WinDivert64.sys", exe_dir);
        if (dd_file_exists(path)) {
            printf("[PASS] WinDivert64.sys mevcut\n");
        } else {
            printf("[FAIL] WinDivert64.sys eksik: %s\n", path);
            failures++;
        }
    } else {
        printf("[FAIL] Kurulum dizini cozulemedi\n");
        failures++;
    }

    if (!dd_test_https("https://discord.com/", L"discord.com")) failures++;
    if (!dd_test_https("https://www.youtube.com/", L"www.youtube.com")) failures++;

    {
        static const char *ping_hosts[] = {
            "discord.com", "gateway.discord.gg", "cdn.discordapp.com", "discord.media"
        };
        size_t pi;
        for (pi = 0; pi < sizeof(ping_hosts) / sizeof(ping_hosts[0]); pi++) {
            unsigned long ms = 0;
            if (dd_tcp_ping(ping_hosts[pi], 443, &ms)) {
                printf("[PASS] TCP ping %s:443 -> %lu ms\n", ping_hosts[pi], ms);
            } else {
                printf("[FAIL] TCP ping %s:443 -> baglanti kurulamadi\n", ping_hosts[pi]);
                failures++;
            }
        }
    }

    if (failures == 0) {
        printf("\nSonuc: TUM TESTLER BASARILI\n");
        return 0;
    }
    printf("\nSonuc: %d test basarisiz\n", failures);
    printf("Onarim icin deneyin: discordirect autofix\n");
    return 1;
}

static int dd_run_powershell_script(const wchar_t *script_name) {
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    wchar_t cmdline[640];
    DWORD exit_code = 1;
    size_t needed;

    needed = wcslen(DD_PS_SCRIPT_PREFIX) + wcslen(script_name) +
             wcslen(DD_PS_SCRIPT_SUFFIX) + 1;
    if (needed > sizeof(cmdline) / sizeof(cmdline[0])) {
        printf("ERROR: Komut cok uzun.\n");
        return 1;
    }
    wcscpy(cmdline, DD_PS_SCRIPT_PREFIX);
    wcscat(cmdline, script_name);
    wcscat(cmdline, DD_PS_SCRIPT_SUFFIX);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    ZeroMemory(&pi, sizeof(pi));

    fflush(NULL);
    if (!CreateProcessW(NULL, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        printf("ERROR: PowerShell baslatilamadi (Win32 hata %lu)\n",
               (unsigned long)GetLastError());
        return 1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    if (!GetExitCodeProcess(pi.hProcess, &exit_code))
        exit_code = 1;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)exit_code;
}

static int cli_update(void) {
    printf("DiscordDirect guncellemesi kontrol ediliyor...\n");
    fflush(stdout);
    return dd_run_powershell_script(L"update.ps1");
}

static int cli_autofix(void) {
    printf("DiscordDirect otomatik onarim baslatiliyor...\n");
    fflush(stdout);
    return dd_run_powershell_script(L"autofix.ps1");
}

static int cli_uninstall(int assume_yes) {
    if (!assume_yes) {
        char answer[64];
        size_t i = 0;
        printf("DiscordDirect servisi, dosyalari ve PATH girdisi kaldirilacak.\n");
        printf("Devam etmek istiyor musunuz? [Y/N]: ");
        fflush(stdout);
        if (!fgets(answer, sizeof(answer), stdin)) {
            printf("\nKaldirma iptal edildi.\n");
            return 1;
        }
        while (answer[i] == ' ' || answer[i] == '\t') i++;
        if (answer[i] != 'y' && answer[i] != 'Y' &&
            answer[i] != 'e' && answer[i] != 'E') {
            printf("Kaldirma iptal edildi.\n");
            return 0;
        }
    }
    printf("DiscordDirect kaldiriliyor...\n");
    fflush(stdout);
    return dd_run_powershell_script(L"uninstall.ps1");
}

void cli_print_help(void) {
    dd_print_version();
    printf(
        "\nKullanim:\n"
        "  discordirect update     en son surumu kontrol et ve guncelle\n"
        "  discordirect test       servis, hostlist, HTTPS ve TCP ping gecikmesini test et\n"
        "  discordirect status     servis, hostlist ve dosya durumunu goster\n"
        "  discordirect autofix    kurulumu, servisi ve PATH girdisini onar\n"
        "  discordirect uninstall  [Y/N] sorarak kaldir (-y veya --yes ile sormadan)\n"
        "  discordirect version    surum bilgisini yazdir\n"
        "  discordirect help       bu yardimi goster\n"
        "\n"
        "Not: Kurulumdan sonra yeni bir terminalde 'discordirect' komutu kullanilabilir.\n"
        "Servis secenekleri: DiscordDirect.exe --version, --russia, --log <dosya>, ...\n");
}

int cli_handle_command(int argc, char *argv[]) {
    const char *command;

    if (argc < 2 || argv[1] == NULL || argv[1][0] == '-' || argv[1][0] == '\0')
        return -1;

    command = argv[1];
    if (dd_strieq(command, "uninstall")) {
        int assume_yes = 0;
        if (argc == 3 && (dd_strieq(argv[2], "-y") || dd_strieq(argv[2], "--yes"))) {
            assume_yes = 1;
        } else if (argc > 2) {
            printf("ERROR: 'uninstall' komutu yalnizca -y / --yes parametresini kabul eder.\n");
            return 1;
        }
        return cli_uninstall(assume_yes);
    }
    if (argc > 2) {
        printf("ERROR: '%s' komutu ek parametre kabul etmez.\n", command);
        return 1;
    }
    if (dd_strieq(command, "version")) {
        dd_print_version();
        return 0;
    }
    if (dd_strieq(command, "status"))
        return cli_status();
    if (dd_strieq(command, "test"))
        return cli_test();
    if (dd_strieq(command, "update"))
        return cli_update();
    if (dd_strieq(command, "autofix"))
        return cli_autofix();
    if (dd_strieq(command, "help")) {
        cli_print_help();
        return 0;
    }
    printf("ERROR: Bilinmeyen komut: %s\n", command);
    cli_print_help();
    return 1;
}
