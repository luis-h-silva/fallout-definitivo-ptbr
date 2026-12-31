#include "plib/gnw/winmain.h"

#include <stdlib.h>

#include <SDL.h>

#ifdef _WIN32
#include <tlhelp32.h>
#else
#include <unistd.h>
#endif

#include "game/main.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/svga.h"

#if __APPLE__ && TARGET_OS_IOS
#include "platform/ios/paths.h"
#endif

namespace fallout {

// 0x53A290
bool GNW95_isActive = false;

#if _WIN32
// 0x53A294
HANDLE GNW95_mutex = NULL;
#endif

// 0x6B0760
char GNW95_title[256];

#if _WIN32
// PT-BR: with `LOG=1` notes when the game was opened and closed. Written directly
// to the file: other copies can use it too, and this one can be closed by some
// other program before the usual log is ready.
static void logProcess(const char* event)
{
    if (GetPrivateProfileIntA("OTHER_SETTINGS", "LOG", 0, ".\\fallout-ptbr.ini") == 0) {
        return;
    }

    HANDLE file = CreateFileA("registro-ptbr.txt", FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }

    SYSTEMTIME time;
    GetLocalTime(&time);

    char text[1024];
    int length = wsprintfA(text, "\r\n==== %04d-%02d-%02d %02d:%02d:%02d.%03d process %lu: %s\r\n",
        time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds,
        GetCurrentProcessId(), event);

    DWORD written;
    WriteFile(file, text, length, &written, NULL);
    CloseHandle(file);
}

// Programs which started this one, from the closest one.
static void logOpened()
{
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    if (GetFileAttributesExA("registro-ptbr.txt", GetFileExInfoStandard, &attributes) && attributes.nFileSizeLow > 1024 * 1024) {
        DeleteFileA("registro-ptbr.txt");
    }

    char event[512];
    int length = wsprintfA(event, "opened");
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        DWORD id = GetCurrentProcessId();
        for (int depth = 0; depth < 4 && id != 0; depth++) {
            PROCESSENTRY32W entry;
            entry.dwSize = sizeof(entry);
            BOOL found = Process32FirstW(snapshot, &entry);
            while (found && entry.th32ProcessID != id) {
                found = Process32NextW(snapshot, &entry);
            }
            if (!found) {
                break;
            }
            entry.szExeFile[60] = L'\0';
            length += wsprintfA(event + length, "%s%ls", depth == 0 ? ", " : " <- ", entry.szExeFile);
            id = entry.th32ParentProcessID;
        }
        CloseHandle(snapshot);
    }
    logProcess(event);
}

// PT-BR: leaves a short report next to the game if it ever crashes.
static LONG WINAPI writeCrashReport(EXCEPTION_POINTERS* info)
{
    HANDLE file = CreateFileA("falha-ptbr.txt", FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        SYSTEMTIME time;
        GetLocalTime(&time);

        char text[512];
        int length = wsprintfA(text, "%04d-%02d-%02d %02d:%02d:%02d versao 1.0 codigo %08lX endereco %p base %p\r\n",
            time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
            info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, GetModuleHandleA(NULL));

        DWORD written;
        SetFilePointer(file, 0, NULL, FILE_END);
        WriteFile(file, text, length, &written, NULL);

#if defined(_M_IX86) || defined(__i386__)
        // Addresses of the code which was running, to find the cause later.
        const DWORD* stack = (const DWORD*)info->ContextRecord->Esp;
        const char* base = (const char*)GetModuleHandleA(NULL);
        const IMAGE_NT_HEADERS* header = (const IMAGE_NT_HEADERS*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
        DWORD first = (DWORD)base + header->OptionalHeader.BaseOfCode;
        DWORD last = first + header->OptionalHeader.SizeOfCode;
        length = wsprintfA(text, "  pilha");
        for (int index = 0, count = 0; index < 1024 && count < 24 && !IsBadReadPtr(stack + index, sizeof(DWORD)); index++) {
            if (stack[index] >= first && stack[index] < last) {
                length += wsprintfA(text + length, " %08lX", stack[index]);
                count++;
            }
        }
        length += wsprintfA(text + length, "\r\n");
        WriteFile(file, text, length, &written, NULL);
#endif
        CloseHandle(file);
    }
    logProcess("crashed, see falha-ptbr.txt");

#ifdef FALLOUT_SELFTEST
    // No error window, nobody is going to close it.
    fprintf(stderr, "SELFTEST CRASH, see falha-ptbr.txt\n");
    fflush(stderr);
    TerminateProcess(GetCurrentProcess(), 9);
#endif

    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

#if _WIN32
// PT-BR: taken while the game is running, until the very end of the process.
// The installer looks for it too.
static HANDLE gRunningMutex = NULL;

// PT-BR: original game closed without a word when there was another copy, even
// when the other one was only finishing. Now the new copy waits for it, or shows
// the window which is already open.
//
// Returns `false` if this copy should not continue.
static bool waitForOtherCopy()
{
    gRunningMutex = CreateMutexA(NULL, TRUE, "FalloutVersaoDefinitivaPTBR");
    if (gRunningMutex == NULL || GetLastError() != ERROR_ALREADY_EXISTS) {
        return true;
    }

    logProcess("waits for the other copy");

    int visible = 0;
    for (DWORD start = GetTickCount(); GetTickCount() - start < 15000;) {
        DWORD rc = WaitForSingleObject(gRunningMutex, 100);
        if (rc == WAIT_OBJECT_0 || rc == WAIT_ABANDONED) {
            return true;
        }

        HWND window = FindWindowW(L"SDL_app", L"Fallout: Vers\x00E3o Definitiva PT-BR");
        if (window == NULL || !IsWindowVisible(window)) {
            visible = 0;
            continue;
        }

        // It is not closing if it stays on the screen.
        visible++;
        if (visible == 8) {
            if (IsIconic(window)) {
                ShowWindow(window, SW_RESTORE);
            }
            SetForegroundWindow(window);
            return false;
        }
    }

    MessageBoxW(NULL,
        L"O Fallout que estava aberto ainda n\x00E3o terminou de fechar.\n\n"
        L"Abra o Gerenciador de Tarefas, finalize falloutwHR.exe e abra o jogo de novo.",
        L"Fallout: Vers\x00E3o Definitiva PT-BR", MB_OK | MB_ICONINFORMATION);
    return false;
}
#endif

int main(int argc, char* argv[])
{
    int rc;

#if _WIN32
    SetUnhandledExceptionFilter(writeCrashReport);
    SetProcessDPIAware();

    // PT-BR: always run from the game folder, whatever shortcut started it.
    char* basePath = SDL_GetBasePath();
    if (basePath != NULL) {
        wchar_t wideBasePath[MAX_PATH];
        if (MultiByteToWideChar(CP_UTF8, 0, basePath, -1, wideBasePath, MAX_PATH) != 0) {
            SetCurrentDirectoryW(wideBasePath);
        }
        SDL_free(basePath);
    }

    logOpened();
    if (!waitForOtherCopy()) {
        logProcess("closed, the other copy is still open");
        return 0;
    }
    // Nothing is written if some other program closes the game.
    atexit([]() { logProcess("closed"); });

    GNW95_mutex = CreateMutexA(0, TRUE, "GNW95MUTEX");
#endif

#if __APPLE__ && TARGET_OS_IOS
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    chdir(iOSGetDocumentsPath());
#endif

#if __APPLE__ && TARGET_OS_OSX
    char* basePath = SDL_GetBasePath();
    chdir(basePath);
    SDL_free(basePath);
#endif

#if __ANDROID__
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    chdir(SDL_AndroidGetExternalStoragePath());
#endif

    SDL_ShowCursor(SDL_DISABLE);

    GNW95_isActive = true;
    rc = gnw_main(argc, argv);

#if _WIN32
    CloseHandle(GNW95_mutex);
#endif

    return rc;
}

} // namespace fallout

int main(int argc, char* argv[])
{
    return fallout::main(argc, argv);
}
