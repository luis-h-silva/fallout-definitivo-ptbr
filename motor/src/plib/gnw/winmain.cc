#include "plib/gnw/winmain.h"

#include <stdlib.h>

#include <SDL.h>

#ifndef _WIN32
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

    if (!waitForOtherCopy()) {
        return 0;
    }

    GNW95_mutex = CreateMutexA(0, TRUE, "GNW95MUTEX");

    // PT-BR: always run from the game folder, whatever shortcut started it.
    char* basePath = SDL_GetBasePath();
    if (basePath != NULL) {
        wchar_t wideBasePath[MAX_PATH];
        if (MultiByteToWideChar(CP_UTF8, 0, basePath, -1, wideBasePath, MAX_PATH) != 0) {
            SetCurrentDirectoryW(wideBasePath);
        }
        SDL_free(basePath);
    }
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
