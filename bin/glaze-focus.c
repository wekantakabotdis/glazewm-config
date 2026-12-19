/*
 * glaze-focus.exe <processName> <launch command line...>
 *
 * If GlazeWM manages a window whose process name equals <processName> (case-insensitive),
 * focus it (switching workspace/monitor as needed). Otherwise run the launch command.
 * Built as a GUI-subsystem exe so no console window flashes.
 *
 * Example GlazeWM binding:
 *   shell-exec C:\Users\Cheny\.glzr\glazewm\bin\glaze-focus.exe Discord explorer.exe shell:AppsFolder\com.discord.libdiscord
 */
#include <windows.h>
#include <string.h>
#include <stdio.h>

#define GLAZE_CLI L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe"

/* ---------- command line ---------- */
static const wchar_t *skip_ws(const wchar_t *p) { while (*p == L' ' || *p == L'\t') p++; return p; }

/* Copy one argument into out (without quotes); return pointer after it and its trailing spaces. */
static const wchar_t *take_arg(const wchar_t *p, wchar_t *out, size_t cap) {
    size_t n = 0;
    p = skip_ws(p);
    if (*p == L'"') {
        p++;
        while (*p && *p != L'"') { if (n + 1 < cap) out[n++] = *p; p++; }
        if (*p) p++;
    } else {
        while (*p && *p != L' ' && *p != L'\t') { if (n + 1 < cap) out[n++] = *p; p++; }
    }
    out[n] = 0;
    return skip_ws(p);
}

/* ---------- run a process and capture stdout ---------- */
static char *run_capture(wchar_t *cmd, DWORD *outLen) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return NULL;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = { sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = NULL;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr); return NULL;
    }
    CloseHandle(wr);
    size_t cap = 65536, len = 0;
    char *buf = (char *)malloc(cap);
    DWORD got;
    while (ReadFile(rd, buf + len, (DWORD)(cap - len - 1), &got, NULL) && got) {
        len += got;
        if (cap - len < 4096) { cap *= 2; buf = (char *)realloc(buf, cap); }
    }
    buf[len] = 0;
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    *outLen = (DWORD)len;
    return buf;
}

static void run_detached(wchar_t *cmd, DWORD flags) {
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, flags, NULL, NULL, &si, &pi)) {
        if (flags & CREATE_NO_WINDOW) WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
}

/* ---------- minimal JSON walker ---------- */
static const char *J;           /* cursor */
static char want_proc[256];     /* process name to find (ASCII, compared case-insensitively) */
static char found_id[128];      /* container id of the first matching window */

static void ws(void) { while (*J == ' ' || *J == '\t' || *J == '\n' || *J == '\r') J++; }

/* Parse a JSON string at J; copy up to cap-1 bytes (escapes simplified) into out if out != NULL. */
static int str(char *out, size_t cap) {
    if (*J != '"') return 0;
    J++;
    size_t n = 0;
    while (*J && *J != '"') {
        char c = *J++;
        if (c == '\\' && *J) {
            c = *J++;
            if (c == 'u') { for (int i = 0; i < 4 && *J; i++) J++; c = '?'; }
            else if (c == 'n') c = '\n'; else if (c == 't') c = '\t';
        }
        if (out && n + 1 < cap) out[n++] = c;
    }
    if (*J == '"') J++;
    if (out) out[n] = 0;
    return 1;
}

static void value(void);

static void object(void) {
    char type[32] = "", id[128] = "", proc[256] = "";
    J++; /* { */
    ws();
    while (*J && *J != '}') {
        char key[64];
        if (!str(key, sizeof key)) return;
        ws(); if (*J == ':') J++; ws();
        if (*J == '"' && strcmp(key, "type") == 0) str(type, sizeof type);
        else if (*J == '"' && strcmp(key, "id") == 0) str(id, sizeof id);
        else if (*J == '"' && strcmp(key, "processName") == 0) str(proc, sizeof proc);
        else value();
        ws(); if (*J == ',') { J++; ws(); }
    }
    if (*J == '}') J++;
    if (!found_id[0] && strcmp(type, "window") == 0 && id[0] && _stricmp(proc, want_proc) == 0)
        strcpy(found_id, id);
}

static void array(void) {
    J++; /* [ */
    ws();
    while (*J && *J != ']') { value(); ws(); if (*J == ',') { J++; ws(); } }
    if (*J == ']') J++;
}

static void value(void) {
    ws();
    if (*J == '{') object();
    else if (*J == '[') array();
    else if (*J == '"') str(NULL, 0);
    else while (*J && *J != ',' && *J != '}' && *J != ']') J++; /* number, true, false, null */
}

/* Ask GlazeWM for its windows; set found_id to the first one from want_proc. */
static int find_window(void) {
    wchar_t q[512];
    swprintf(q, 512, L"\"%ls\" query windows", GLAZE_CLI);
    DWORD len = 0;
    found_id[0] = 0;
    char *json = run_capture(q, &len);
    if (json) { J = json; value(); free(json); }
    return found_id[0] != 0;
}

static void focus_found(void) {
    wchar_t cmd[512];
    swprintf(cmd, 512, L"\"%ls\" command focus --container-id %hs", GLAZE_CLI, found_id);
    run_detached(cmd, CREATE_NO_WINDOW);
}

int WINAPI wWinMain(HINSTANCE a, HINSTANCE b, PWSTR c, int d) {
    (void)a; (void)b; (void)c; (void)d;
    wchar_t self[MAX_PATH], wproc[256];
    const wchar_t *rest = take_arg(GetCommandLineW(), self, MAX_PATH);
    rest = take_arg(rest, wproc, 256);
    if (!wproc[0]) return 2;
    WideCharToMultiByte(CP_UTF8, 0, wproc, -1, want_proc, sizeof want_proc, NULL, NULL);
    /* GlazeWM can't pass quoted arguments, so '_' stands for a space ("Riot_Client"). */
    for (char *p = want_proc; *p; p++) if (*p == '_') *p = ' ';

    if (find_window()) { focus_found(); return 0; }
    if (!*rest) return 1;

    /* Not managed by GlazeWM (not running, or hidden in the tray): launch it. Let the
       launched app take the foreground itself, and once GlazeWM manages its window, have
       GlazeWM focus it so it comes to the front instead of flashing in the taskbar. */
    AllowSetForegroundWindow(ASFW_ANY);
    wchar_t launch[32768];
    wcsncpy(launch, rest, 32767);
    launch[32767] = 0;
    run_detached(launch, 0);

    for (int waited = 0; waited < 10000; waited += 150) {
        Sleep(150);
        if (find_window()) { focus_found(); return 0; }
    }
    return 0;
}
