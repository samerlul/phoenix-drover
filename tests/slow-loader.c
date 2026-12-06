#define WIN32_LEAN_AND_MEAN
#include <windows.h>
/* Controlled test fixture: keep the Windows loader busy during --stop. */
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved) {
    (void)instance;(void)reserved;
    if(reason==DLL_PROCESS_ATTACH) {
        HANDLE ready=CreateEventW(NULL,TRUE,FALSE,L"Local\\DroverPhoenix.TestLoaderBlocked");
        if(ready) SetEvent(ready);
        Sleep(4000);
        if(ready) CloseHandle(ready);
    }
    return TRUE;
}
