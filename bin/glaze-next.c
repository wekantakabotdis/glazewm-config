/*
 * glaze-next.exe
 *   Bring the next window on the focused workspace to the front, restoring it if it's minimized.
 *   Repeat to go through all of them. No other window is moved or resized.
 *   Floating windows are skipped. GUI-subsystem: no console flash.
 */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define GLAZE_CLI L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe"
#define MAX_WINS 128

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

/* ---------- minimal JSON walker: collect every workspace's windows ---------- */
typedef struct {
    char id[128], proc[256], state[32];
    long long handle;
    int focus;      /* this window has focus */
    int ws;         /* which workspace it is on */
    int ws_focus;   /* that workspace has focus */
} Win;

static const char *J;
static Win wins[MAX_WINS];
static int nwins, nws;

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

/* type_out, if given, receives the object's "type" (used for a window's state). */
static void object(char *type_out, size_t cap) {
    char type[32] = "", id[128] = "", proc[256] = "", state[32] = "";
    long long handle = 0;
    int focus = 0, first = nwins;
    J++;
    ws();
    while (*J && *J != '}') {
        char key[64];
        if (!str(key, sizeof key)) return;
        ws(); if (*J == ':') J++; ws();
        if (*J == '"' && strcmp(key, "type") == 0) str(type, sizeof type);
        else if (*J == '"' && strcmp(key, "id") == 0) str(id, sizeof id);
        else if (*J == '"' && strcmp(key, "processName") == 0) str(proc, sizeof proc);
        else if (*J == '{' && strcmp(key, "state") == 0) object(state, sizeof state);
        else {
            if (strcmp(key, "hasFocus") == 0) focus = (*J == 't');
            else if (strcmp(key, "handle") == 0) handle = strtoll(J, NULL, 10);
            value();
        }
        ws(); if (*J == ',') { J++; ws(); }
    }
    if (*J == '}') J++;
    if (type_out) { strncpy(type_out, type, cap - 1); type_out[cap - 1] = 0; return; }
    if (strcmp(type, "window") == 0 && id[0] && nwins < MAX_WINS) {
        Win *w = &wins[nwins++];
        memset(w, 0, sizeof *w);
        strcpy(w->id, id); strcpy(w->proc, proc); strcpy(w->state, state);
        w->handle = handle; w->focus = focus;
    } else if (strcmp(type, "workspace") == 0) {
        for (int i = first; i < nwins; i++) { wins[i].ws = nws; wins[i].ws_focus = focus; }
        nws++;
    }
}

static void array(void) {
    J++;
    ws();
    while (*J && *J != ']') { value(); ws(); if (*J == ',') { J++; ws(); } }
    if (*J == ']') J++;
}

static void value(void) {
    ws();
    if (*J == '{') object(NULL, 0);
    else if (*J == '[') array();
    else if (*J == '"') str(NULL, 0);
    else while (*J && *J != ',' && *J != '}' && *J != ']') J++;
}

static int by_handle(const void *a, const void *b) {
    long long x = ((const Win *)a)->handle, y = ((const Win *)b)->handle;
    return (x > y) - (x < y);
}

/* Load all windows, in an order that doesn't change as they are minimized and restored. */
static void query(void) {
    wchar_t q[512];
    swprintf(q, 512, L"\"%ls\" query workspaces", GLAZE_CLI);
    nwins = nws = 0;
    char *json = run_capture(q);
    if (json) { J = json; value(); free(json); }
    qsort(wins, nwins, sizeof *wins, by_handle);
}

static int is(const Win *w, const char *state) { return strcmp(w->state, state) == 0; }

static void on_window(const Win *w, const wchar_t *command) {
    wchar_t cmd[512];
    swprintf(cmd, 512, L"\"%ls\" command --id %hs %ls", GLAZE_CLI, w->id, command);
    run_wait(cmd, CREATE_NO_WINDOW);
}

static void focus_window(const Win *w) {
    wchar_t cmd[512];
    swprintf(cmd, 512, L"\"%ls\" command focus --container-id %hs", GLAZE_CLI, w->id);
    run_wait(cmd, CREATE_NO_WINDOW);
}

int WINAPI wWinMain(HINSTANCE a, HINSTANCE b, PWSTR c, int d) {
    (void)a; (void)b; (void)c; (void)d;
    /* One at a time, so quick repeated key presses don't trip over each other. */
    HANDLE m = CreateMutexW(NULL, FALSE, L"glaze-next");
    if (m) WaitForSingleObject(m, 5000);

    query();
    int cur = -1;
    for (int i = 0; i < nwins; i++)
        if (wins[i].ws_focus && wins[i].focus) cur = i;
    for (int step = 1; step <= nwins; step++) {
        int i = (cur + step) % nwins;
        if (i == cur || !wins[i].ws_focus || is(&wins[i], "floating")) continue;
        if (is(&wins[i], "minimized")) on_window(&wins[i], L"toggle-minimized");
        focus_window(&wins[i]);
        return 0;
    }
    /* No other window here: if the only one is minimized, bring it back. */
    if (cur >= 0 && is(&wins[cur], "minimized")) on_window(&wins[cur], L"toggle-minimized");
    return 0;
}
