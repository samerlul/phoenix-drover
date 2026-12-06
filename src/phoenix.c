#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <wchar.h>
#include "phoenix_config.h"

static int make_path(wchar_t *out,const wchar_t *base,const wchar_t *name) {
    if(wcslen(base)+wcslen(name)+2>MAX_PATH) return 0;
    wcscpy(out,base);wcscat(out,L"\\");wcscat(out,name);return 1;
}
int verify_phoenix_download(const wchar_t *path) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(file==INVALID_HANDLE_VALUE) return 2;
    LARGE_INTEGER size;
    if(!GetFileSizeEx(file,&size)||(ULONGLONG)size.QuadPart!=PHOENIX_SETUP_BYTES) {CloseHandle(file);return 2;}
    BCRYPT_ALG_HANDLE algorithm=NULL;BCRYPT_HASH_HANDLE hash=NULL;
    DWORD object_size=0,received=0;void *object=NULL;int result=2;
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,NULL,0)<0) goto done;
    if(BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,(PUCHAR)&object_size,sizeof(object_size),&received,0)<0) goto done;
    object=HeapAlloc(GetProcessHeap(),0,object_size);if(!object) goto done;
    if(BCryptCreateHash(algorithm,&hash,object,object_size,NULL,0,0)<0) goto done;
    unsigned char buffer[65536],digest[32];DWORD count;
    for(;;) {
        if(!ReadFile(file,buffer,sizeof(buffer),&count,NULL)) goto done;
        if(!count) break;
        if(BCryptHashData(hash,buffer,count,0)<0) goto done;
    }
    if(BCryptFinishHash(hash,digest,sizeof(digest),0)<0) goto done;
    char actual[65];
    for(int i=0;i<32;++i) sprintf(actual+i*2,"%02x",(unsigned int)digest[i]);
    if(!_stricmp(actual,PHOENIX_SETUP_SHA256)) result=0;
done:
    if(hash) BCryptDestroyHash(hash);
    if(object) HeapFree(GetProcessHeap(),0,object);
    if(algorithm) BCryptCloseAlgorithmProvider(algorithm,0);
    CloseHandle(file);return result;
}
static int download_setup(const wchar_t *path) {
    if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES) return verify_phoenix_download(path);
    URL_COMPONENTS parts={0};parts.dwStructSize=sizeof(parts);
    parts.dwHostNameLength=(DWORD)-1;parts.dwUrlPathLength=(DWORD)-1;
    if(!WinHttpCrackUrl(PHOENIX_SETUP_URL,0,0,&parts)||parts.nScheme!=INTERNET_SCHEME_HTTPS||
       parts.dwHostNameLength>=256||parts.dwUrlPathLength>=2048) return 2;
    wchar_t host[256],url_path[2048];
    wcsncpy(host,parts.lpszHostName,parts.dwHostNameLength);host[parts.dwHostNameLength]=0;
    wcsncpy(url_path,parts.lpszUrlPath,parts.dwUrlPathLength);url_path[parts.dwUrlPathLength]=0;
    HINTERNET session=WinHttpOpen(L"PhoenixDrover/0.1.2",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session) return 2;
    WinHttpSetTimeouts(session,15000,15000,30000,30000);
    HINTERNET connection=WinHttpConnect(session,host,parts.nPort,0),request=NULL;
    HANDLE file=INVALID_HANDLE_VALUE;int result=2,made_file=0;
    if(!connection) goto done;
    request=WinHttpOpenRequest(connection,L"GET",url_path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if(!request||!WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||
       !WinHttpReceiveResponse(request,NULL)) goto done;
    DWORD status=0,status_size=sizeof(status);
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,
                           &status,&status_size,WINHTTP_NO_HEADER_INDEX)||status!=200) goto done;
    file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) goto done;
    made_file=1;
    unsigned char buffer[65536];DWORD count=0,written=0;ULONGLONG total=0;
    for(;;) {
        if(!WinHttpReadData(request,buffer,sizeof(buffer),&count)) goto done;
        if(!count) break;
        total+=count;
        if(total>PHOENIX_SETUP_BYTES||!WriteFile(file,buffer,count,&written,NULL)||written!=count) goto done;
    }
    CloseHandle(file);file=INVALID_HANDLE_VALUE;
    result=verify_phoenix_download(path);
done:
    if(file!=INVALID_HANDLE_VALUE) CloseHandle(file);
    if(request) WinHttpCloseHandle(request);
    if(connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if(result&&made_file) DeleteFileW(path);
    return result;
}
/* The prerequisite's own installer may launch an unmodified client. Close only
   a matching client created during this fresh install, before Sunbird starts. */
static void close_fresh_client(const wchar_t *folder,FILETIME started) {
    wchar_t executable[MAX_PATH];if(!make_path(executable,folder,L"Discord.exe")) return;
    for(int attempt=0;attempt<20;++attempt) {
        HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(snapshot==INVALID_HANDLE_VALUE) return;
        PROCESSENTRY32W entry={0};entry.dwSize=sizeof(entry);int found=0;
        if(Process32FirstW(snapshot,&entry)) do {
            if(_wcsicmp(entry.szExeFile,L"Discord.exe")) continue;
            HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE|SYNCHRONIZE,FALSE,entry.th32ProcessID);
            if(!process) continue;
            wchar_t path[MAX_PATH];DWORD length=MAX_PATH;FILETIME created,exit_time,kernel,user;
            if(QueryFullProcessImageNameW(process,0,path,&length)&&!_wcsicmp(path,executable)&&
               GetProcessTimes(process,&created,&exit_time,&kernel,&user)&&CompareFileTime(&created,&started)>=0) {
                TerminateProcess(process,0);WaitForSingleObject(process,3000);found=1;
            }
            CloseHandle(process);
        } while(Process32NextW(snapshot,&entry));
        CloseHandle(snapshot);
        if(found) return;
        Sleep(100);
    }
}
int install_phoenix(const wchar_t *home,const wchar_t *folder) {
    wchar_t setup[MAX_PATH];if(!make_path(setup,home,L"PhoenixSetup.exe")||download_setup(setup)) return 2;
    wchar_t command[MAX_PATH+16];swprintf(command,MAX_PATH+16,L"\"%ls\" --silent",setup);
    STARTUPINFOW startup={0};PROCESS_INFORMATION process={0};startup.cb=sizeof(startup);
    FILETIME started;GetSystemTimeAsFileTime(&started);
    if(!CreateProcessW(setup,command,NULL,NULL,FALSE,0,NULL,home,&startup,&process)) return 2;
    CloseHandle(process.hThread);
    /* Keep setup alive until its child exits: NSIS owns the temporary files. */
    DWORD waited=WaitForSingleObject(process.hProcess,INFINITE),code=2;
    if(waited==WAIT_OBJECT_0) GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hProcess);
    if(waited!=WAIT_OBJECT_0||code) return 2;
    close_fresh_client(folder,started);return 0;
}
