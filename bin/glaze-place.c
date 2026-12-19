/*
 * glaze-place.exe <processName> <workspace[,workspace...]> <launch command line...>
 *
 * For each workspace in turn: run the launch command, wait for a NEW window of <processName>
 * to appear in GlazeWM, and move that window to the workspace. Used at startup to open
 * several windows of one app on different workspaces (e.g. Zen on 2 and 4), which a window
 * rule can't do. '_' in <processName> stands for a space. GUI-subsystem: no console flash.
 */
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>

#define GLAZE_CLI L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe"
#define MAX_IDS 128

static const wchar_t *skip_ws(const wchar_t *p) { while (*p == L' ' || *p == L'\t') p++; return p; }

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

static char *run_capture(wchar_t *cmd) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd, wr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return NULL;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = { sizeof si };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr; si.hStdError = wr;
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
    return buf;
}

static void run_wait(wchar_t *cmd, DWORD flags) {
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, flags, NULL, NULL, &si, &pi)) {
        if (flags & CREATE_NO_WINDOW) WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
}

/* ---------- minimal JSON walker: collect ids of windows from want_proc ---------- */
static const char *J;
static char want_proc[256];
static char ids[MAX_IDS][128];
static int nids;

static void ws(void) { while (*J == ' ' || *J == '\t' || *J == '\n' || *J == '\r') J++; }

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
    J++;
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
    if (strcmp(type, "window") == 0 && id[0] && _stricmp(proc, want_proc) == 0 && nids < MAX_IDS)
        strcpy(ids[nids++], id);
}

static void array(void) {
    J++;
    ws();
    while (*J && *J != ']') { value(); ws(); if (*J == ',') { J++; ws(); } }
    if (*J == ']') J++;
}

static void value(void) {
    ws();
    if (*J == '{') object();
    else if (*J == '[') array();
    else if (*J == '"') str(NULL, 0);
    else while (*J && *J != ',' && *J != '}' && *J != ']') J++;
}

static void query_ids(void) {
    wchar_t q[512];
    swprintf(q, 512, L"\"%ls\" query windows", GLAZE_CLI);
    nids = 0;
    char *json = run_capture(q);
    if (json) { J = json; value(); free(json); }
}

int WINAPI wWinMain(HINSTANCE a, HINSTANCE b, PWSTR c, int d) {
    (void)a; (void)b; (void)c; (void)d;
    wchar_t self[MAX_PATH], wproc[256], wspaces[128];
    const wchar_t *rest = take_arg(GetCommandLineW(), self, MAX_PATH);
    rest = take_arg(rest, wproc, 256);
    rest = take_arg(rest, wspaces, 128);
    if (!wproc[0] || !wspaces[0] || !*rest) return 2;
    WideCharToMultiByte(CP_UTF8, 0, wproc, -1, want_proc, sizeof want_proc, NULL, NULL);
    for (char *p = want_proc; *p; p++) if (*p == '_') *p = ' ';

    wchar_t *ctx = NULL;
    for (wchar_t *wsname = wcstok(wspaces, L",", &ctx); wsname; wsname = wcstok(NULL, L",", &ctx)) {
        static char before[MAX_IDS][128];
        query_ids();
        int nbefore = nids;
        memcpy(before, ids, sizeof ids);

        wchar_t launch[32768];
        wcsncpy(launch, rest, 32767);
        launch[32767] = 0;
        run_wait(launch, 0);

        char newid[128] = "";
        for (int waited = 0; waited < 30000 && !newid[0]; waited += 300) {
            Sleep(300);
            query_ids();
            for (int i = 0; i < nids && !newid[0]; i++) {
                int seen = 0;
                for (int j = 0; j < nbefore; j++) if (strcmp(ids[i], before[j]) == 0) { seen = 1; break; }
                if (!seen) strcpy(newid, ids[i]);
            }
        }
        if (!newid[0]) continue;

        wchar_t cmd[512];
        swprintf(cmd, 512, L"\"%ls\" command --id %hs move --workspace %ls", GLAZE_CLI, newid, wsname);
        run_wait(cmd, CREATE_NO_WINDOW);
        Sleep(500);
    }
    return 0;
}
