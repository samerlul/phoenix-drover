#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static int (WSAAPI *real_sendto)(SOCKET,const char*,int,int,const struct sockaddr*,int);
static int (WSAAPI *real_send)(SOCKET,const char*,int,int);
static int (WSAAPI *real_close)(SOCKET);
static int (WSAAPI *real_wsasend)(SOCKET,LPWSABUF,DWORD,LPDWORD,DWORD,LPWSAOVERLAPPED,LPWSAOVERLAPPED_COMPLETION_ROUTINE);
static int (WSAAPI *real_wsasendmsg)(SOCKET,LPWSAMSG,DWORD,LPDWORD,LPWSAOVERLAPPED,LPWSAOVERLAPPED_COMPLETION_ROUTINE);
static SRWLOCK socket_lock = SRWLOCK_INIT;
static struct { SOCKET socket; int used; } sockets[256];
static wchar_t packet_path[MAX_PATH], log_path[MAX_PATH];

static void record(const char *message, int detail) {
    char text[256];
    int length = snprintf(text, sizeof(text), "pid=%lu %s %d\r\n", (unsigned long)GetCurrentProcessId(), message, detail);
    HANDLE file = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        if (length > 0 && length < (int)sizeof(text)) WriteFile(file, text, (DWORD)length, &written, NULL);
        CloseHandle(file);
    }
}

static void prefix(SOCKET socket, int length, const struct sockaddr *destination, int destination_length) {
    if (length != 74) return;
    int saved_error = WSAGetLastError(), kind = 0, kind_length = sizeof(kind);
    if (getsockopt(socket, SOL_SOCKET, SO_TYPE, (char *)&kind, &kind_length) || kind != SOCK_DGRAM) {
        WSASetLastError(saved_error); return;
    }
    int slot = -1, already_sent = 0;
    AcquireSRWLockExclusive(&socket_lock);
    for (int i = 0; i < 256; ++i) {
        if (sockets[i].used && sockets[i].socket == socket) { already_sent = 1; break; }
        if (!sockets[i].used && slot < 0) slot = i;
    }
    if (!already_sent && slot >= 0) { sockets[slot].used = 1; sockets[slot].socket = socket; }
    if (already_sent || slot < 0) {
        ReleaseSRWLockExclusive(&socket_lock);
        WSASetLastError(saved_error); return;
    }

    HANDLE file = CreateFileW(packet_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD length_bytes = GetFileSize(file, NULL), read_bytes = 0;
        if (length_bytes > 0 && length_bytes <= 65507) {
            char *packet = HeapAlloc(GetProcessHeap(), 0, length_bytes);
            if (packet && ReadFile(file, packet, length_bytes, &read_bytes, NULL) && read_bytes == length_bytes) {
                if (destination) real_sendto(socket, packet, (int)length_bytes, 0, destination, destination_length);
                else real_send(socket, packet, (int)length_bytes, 0);
            }
            if (packet) HeapFree(GetProcessHeap(), 0, packet);
        }
        CloseHandle(file);
    }
    for (char byte = 0; byte < 2; ++byte) {
        if (destination) real_sendto(socket, &byte, 1, 0, destination, destination_length);
        else real_send(socket, &byte, 1, 0);
    }
    Sleep(50);
    record("voice-discovery prefix sent; payload length", length);
    ReleaseSRWLockExclusive(&socket_lock);
    WSASetLastError(saved_error);
}

static int WSAAPI bridge_sendto(SOCKET socket,const char *data,int length,int flags,const struct sockaddr *destination,int address_length) {
    if (data && flags == 0) prefix(socket, length, destination, address_length);
    return real_sendto(socket, data, length, flags, destination, address_length);
}
static int WSAAPI bridge_send(SOCKET socket,const char *data,int length,int flags) {
    if (data && flags == 0) prefix(socket, length, NULL, 0);
    return real_send(socket, data, length, flags);
}
static int buffer_length(LPWSABUF buffers, DWORD count) {
    if (!buffers) return -1;
    DWORD total = 0;
    for (DWORD i = 0; i < count; ++i) {
        if (!buffers[i].buf || buffers[i].len > 74 - total) return -1;
        total += buffers[i].len;
    }
    return (int)total;
}
static int WSAAPI bridge_wsasend(SOCKET socket,LPWSABUF buffers,DWORD count,LPDWORD sent,DWORD flags,LPWSAOVERLAPPED overlap,LPWSAOVERLAPPED_COMPLETION_ROUTINE completion) {
    if (flags == 0) prefix(socket, buffer_length(buffers, count), NULL, 0);
    return real_wsasend(socket,buffers,count,sent,flags,overlap,completion);
}
static int WSAAPI bridge_wsasendmsg(SOCKET socket,LPWSAMSG message,DWORD flags,LPDWORD sent,LPWSAOVERLAPPED overlap,LPWSAOVERLAPPED_COMPLETION_ROUTINE completion) {
    if (message && flags == 0) prefix(socket, buffer_length(message->lpBuffers,message->dwBufferCount), message->name, message->namelen);
    return real_wsasendmsg(socket,message,flags,sent,overlap,completion);
}
static int WSAAPI bridge_close(SOCKET socket) {
    int result = real_close(socket), error = WSAGetLastError();
    if (result == 0) {
        AcquireSRWLockExclusive(&socket_lock);
        for (int i = 0; i < 256; ++i) if (sockets[i].used && sockets[i].socket == socket) sockets[i].used = 0;
        ReleaseSRWLockExclusive(&socket_lock);
    }
    WSASetLastError(error);
    return result;
}

static int install(void) {
    HMODULE winsock = GetModuleHandleW(L"ws2_32.dll");
    if (!winsock) return 0;
    real_sendto = (void *)GetProcAddress(winsock,"sendto");
    real_send = (void *)GetProcAddress(winsock,"send");
    real_close = (void *)GetProcAddress(winsock,"closesocket");
    real_wsasend = (void *)GetProcAddress(winsock,"WSASend");
    real_wsasendmsg = (void *)GetProcAddress(winsock,"WSASendMsg");
    if (!real_sendto || !real_send || !real_close || !real_wsasend || !real_wsasendmsg) return 0;
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
    DWORD imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!imports) return 0;
    IMAGE_IMPORT_DESCRIPTOR *descriptor = (IMAGE_IMPORT_DESCRIPTOR *)(base + imports);
    struct { ULONG_PTR *address; void *replacement; DWORD protection; } patches[5];
    int patched = 0;
    for (; descriptor->Name; ++descriptor) {
        if (_stricmp((const char *)(base + descriptor->Name), "ws2_32.dll")) continue;
        if (!descriptor->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA64 *names = (IMAGE_THUNK_DATA64 *)(base + descriptor->OriginalFirstThunk);
        IMAGE_THUNK_DATA64 *addresses = (IMAGE_THUNK_DATA64 *)(base + descriptor->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++addresses) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            const char *name = (const char *)((IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name;
            void *replacement = NULL;
            if (!strcmp(name,"sendto")) replacement = (void *)bridge_sendto;
            else if (!strcmp(name,"send")) replacement = (void *)bridge_send;
            else if (!strcmp(name,"closesocket")) replacement = (void *)bridge_close;
            else if (!strcmp(name,"WSASend")) replacement = (void *)bridge_wsasend;
            else if (!strcmp(name,"WSASendMsg")) replacement = (void *)bridge_wsasendmsg;
            if (replacement) {
                if (patched >= 5) return 0;
                patches[patched].address = &addresses->u1.Function;
                patches[patched].replacement = replacement;
                ++patched;
            }
        }
    }
    /* Make every slot writable before changing any pointer: a rejected DLL
       must never leave an import referring to its unloaded code. */
    for (int i = 0; i < patched; ++i) {
        if (!VirtualProtect(patches[i].address, sizeof(void *), PAGE_READWRITE, &patches[i].protection)) {
            DWORD ignored;
            for (int j = i - 1; j >= 0; --j)
                VirtualProtect(patches[j].address, sizeof(void *), patches[j].protection, &ignored);
            return 0;
        }
    }
    for (int i = 0; i < patched; ++i)
        InterlockedExchangePointer((PVOID volatile *)patches[i].address, patches[i].replacement);
    for (int i = patched - 1; i >= 0; --i) {
        DWORD ignored;
        if (!VirtualProtect(patches[i].address, sizeof(void *), patches[i].protection, &ignored))
            record("Cannot restore import-page protection", (int)GetLastError());
    }
    record("Winsock imports bridged", patched);
    return patched > 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(instance);
    wchar_t path[MAX_PATH];
    DWORD path_length = GetModuleFileNameW(instance,path,MAX_PATH);
    if (!path_length || path_length >= MAX_PATH) return FALSE;
    wchar_t *filename = wcsrchr(path,L'\\');
    if (!filename) return FALSE;
    *filename = 0;
    swprintf(packet_path,MAX_PATH,L"%ls\\drover-packet.bin",path);
    swprintf(log_path,MAX_PATH,L"%ls\\phoenix-drover-bridge.log",path);
    return install() ? TRUE : FALSE;
}
