/* 仙剑奇侠传四 · PAL4Plus 原生 MOD：后台不最小化
 *
 * 原版游戏在主窗口收到 WM_ACTIVATE(WA_INACTIVE) 时，会调用
 * ShowWindow(hwnd, SW_SHOWMINIMIZED) 把自己最小化。本 MOD：
 *   1. 替换主模块 IAT 中的 ShowWindow 指针；
 *   2. 给游戏主窗口挂 WndProc 子类，仅在原版处理 WA_INACTIVE 期间置位；
 *   3. 此时拦掉最小化调用并返回成功，窗口留在桌面后台；其他消息与手动
 *      最小化按钮仍走原函数。
 *
 * 编译目标：Win32 x86，PAL4 RW 1.1 (pal4_rw_11)
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <pal4mods/host.h>

typedef BOOL (WINAPI *ShowWindowFn)(HWND, int);

static const Pal4ModHostV1* g_host = NULL;
static ShowWindowFn g_orig_show_window = NULL;
static void** g_iat_slot = NULL;
static HWND g_game_hwnd = NULL;
static WNDPROC g_orig_wndproc = NULL;
static volatile LONG g_activate_inactive_depth = 0;
static volatile LONG g_blocked_count = 0;
static volatile LONG g_should_stop = 0;

static void log_line(const char* text) {
    if (g_host && g_host->log) {
        g_host->log(g_host->context, 0, text);
    }
}

static BOOL WINAPI hook_show_window(HWND hwnd, int nCmdShow) {
    if (!g_orig_show_window) {
        return FALSE;
    }
    if (g_activate_inactive_depth > 0 && hwnd == g_game_hwnd) {
        if (nCmdShow == SW_SHOWMINIMIZED || nCmdShow == SW_MINIMIZE ||
            nCmdShow == SW_SHOWMINNOACTIVE || nCmdShow == SW_FORCEMINIMIZE) {
            LONG n = InterlockedIncrement(&g_blocked_count);
            if (n <= 3) {
                char buf[192];
                wsprintfA(buf,
                    "no_minimize: blocked background minimize hwnd=%p cmd=%d (#%ld)",
                    hwnd, nCmdShow, n);
                log_line(buf);
            }
            return TRUE;
        }
    }
    return g_orig_show_window(hwnd, nCmdShow);
}

static LRESULT CALLBACK hook_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!g_orig_wndproc) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    if (msg == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE && hwnd == g_game_hwnd) {
        InterlockedIncrement(&g_activate_inactive_depth);
        LRESULT result = CallWindowProcW(g_orig_wndproc, hwnd, msg, wParam, lParam);
        InterlockedDecrement(&g_activate_inactive_depth);
        return result;
    }
    return CallWindowProcW(g_orig_wndproc, hwnd, msg, wParam, lParam);
}

static int patch_show_window_iat(void) {
    BYTE* base = (BYTE*)GetModuleHandleW(NULL);
    if (!base) {
        return 0;
    }
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return 0;
    }
    IMAGE_NT_HEADERS32* nt = (IMAGE_NT_HEADERS32*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        return 0;
    }
    DWORD import_rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!import_rva) {
        return 0;
    }
    IMAGE_IMPORT_DESCRIPTOR* desc = (IMAGE_IMPORT_DESCRIPTOR*)(base + import_rva);
    for (; desc->Name; desc++) {
        const char* dll = (const char*)(base + desc->Name);
        if (lstrcmpiA(dll, "USER32.dll") != 0) {
            continue;
        }
        DWORD thunk_rva = desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk;
        IMAGE_THUNK_DATA32* names = (IMAGE_THUNK_DATA32*)(base + thunk_rva);
        IMAGE_THUNK_DATA32* iat = (IMAGE_THUNK_DATA32*)(base + desc->FirstThunk);
        for (DWORD i = 0; names[i].u1.AddressOfData; i++) {
            if (IMAGE_SNAP_BY_ORDINAL32(names[i].u1.Ordinal)) {
                continue;
            }
            IMAGE_IMPORT_BY_NAME* entry = (IMAGE_IMPORT_BY_NAME*)(base + names[i].u1.AddressOfData);
            if (strcmp((const char*)entry->Name, "ShowWindow") == 0) {
                void** slot = (void**)&iat[i].u1.Function;
                g_orig_show_window = (ShowWindowFn)(*slot);
                DWORD old_protect = 0;
                if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_protect)) {
                    return 0;
                }
                *slot = (void*)hook_show_window;
                DWORD ignored = 0;
                VirtualProtect(slot, sizeof(void*), old_protect, &ignored);
                FlushInstructionCache(GetCurrentProcess(), slot, sizeof(void*));
                g_iat_slot = slot;
                return 1;
            }
        }
    }
    return 0;
}

static BOOL CALLBACK enum_game_window(HWND hwnd, LPARAM param) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd)) {
        return TRUE;
    }
    if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_CHILD) != 0) {
        return TRUE;
    }
    RECT rc;
    if (!GetWindowRect(hwnd, &rc)) {
        return TRUE;
    }
    LONG w = rc.right - rc.left;
    LONG h = rc.bottom - rc.top;
    if (w < 200 || h < 150) {
        return TRUE;
    }
    HWND* best = (HWND*)param;
    RECT best_rc;
    if (!*best || !GetWindowRect(*best, &best_rc)) {
        *best = hwnd;
        return TRUE;
    }
    LONG area = w * h;
    LONG best_area = (best_rc.right - best_rc.left) * (best_rc.bottom - best_rc.top);
    if (area > best_area) {
        *best = hwnd;
    }
    return TRUE;
}

static void try_subclass_game_window(void) {
    HWND best = NULL;
    EnumWindows(enum_game_window, (LPARAM)&best);
    if (!best) {
        return;
    }
    WNDPROC old = (WNDPROC)SetWindowLongW(best, GWL_WNDPROC, (LONG_PTR)hook_wndproc);
    if (!old) {
        return;
    }
    g_orig_wndproc = old;
    g_game_hwnd = best;
    char cls[64] = {0};
    GetClassNameA(best, cls, sizeof(cls) - 1);
    char buf[256];
    wsprintfA(buf, "no_minimize: subclassed game window hwnd=%p wndproc=%p class=%s",
        best, old, cls);
    log_line(buf);
}

static DWORD WINAPI watch_thread(LPVOID unused) {
    (void)unused;
    while (!g_should_stop) {
        if (g_game_hwnd && !IsWindow(g_game_hwnd)) {
            g_game_hwnd = NULL;
            g_orig_wndproc = NULL;
        }
        if (!g_game_hwnd) {
            try_subclass_game_window();
        }
        Sleep(200);
    }
    return 0;
}

int32_t PAL4_MOD_CALL pal4_mod_register_v1(const Pal4ModHostV1* host) {
    if (!host || host->abi_version != PAL4_MOD_ABI_VERSION ||
        host->struct_size < PAL4_MOD_HOST_V1_BASE_SIZE) {
        return 0;
    }
    g_host = host;
    if (!patch_show_window_iat()) {
        log_line("no_minimize: failed to find/patch ShowWindow IAT; mod inactive");
        return 0;
    }
    HANDLE thread = CreateThread(NULL, 0, watch_thread, NULL, 0, NULL);
    if (!thread) {
        log_line("no_minimize: CreateThread failed; mod inactive");
        return 0;
    }
    CloseHandle(thread);
    char buf[160];
    wsprintfA(buf, "no_minimize: v1.0.0 active; ShowWindow IAT slot=%p original=%p",
        g_iat_slot, g_orig_show_window);
    log_line(buf);
    return 1;
}