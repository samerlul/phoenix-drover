#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

static int path_join(wchar_t *out,const wchar_t *folder,const wchar_t *name) {
    if(wcslen(folder)+wcslen(name)+2>MAX_PATH) return 0;
    wcscpy(out,folder);wcscat(out,L"\\");wcscat(out,name);return 1;
}
/* Install unmodified bundled files without replacing an existing installation.
   Used by setup; no third-party executable is run by this operation. */
int install_sunbird(const wchar_t *home,const wchar_t *destination) {
    static const wchar_t *names[]={L"sunbird.exe",L"phoenix.dll",L"version.txt",L"LICENSE-Sunbird.txt",L"NOTICE-PhoenixDrover.txt"};
    wchar_t bundle[MAX_PATH],target[MAX_PATH],source[MAX_PATH];
    if(!path_join(bundle,home,L"sunbird")||!path_join(target,destination,L"sunbird.exe")) return 2;
    DWORD existing=GetFileAttributesW(target);
    if(existing!=INVALID_FILE_ATTRIBUTES) return (existing&FILE_ATTRIBUTE_DIRECTORY)?2:0;
    for(int i=0;i<5;++i) {
        if(!path_join(source,bundle,names[i])) return 2;
        DWORD attributes=GetFileAttributesW(source);
        if(attributes==INVALID_FILE_ATTRIBUTES||(attributes&FILE_ATTRIBUTE_DIRECTORY)) return 2;
    }
    int made_directory=CreateDirectoryW(destination,NULL)!=0;
    if(!made_directory&&GetLastError()!=ERROR_ALREADY_EXISTS) return 2;
    int copied=0;
    for(;copied<5;++copied) {
        if(!path_join(source,bundle,names[copied])||!path_join(target,destination,names[copied])||
           !CopyFileW(source,target,TRUE)) break;
    }
    if(copied==5) return 0;
    /* Only remove files this operation created, never prior user files. */
    for(int i=copied-1;i>=0;--i) {
        if(path_join(target,destination,names[i])) DeleteFileW(target);
    }
    if(made_directory) RemoveDirectoryW(destination);
    return 2;
}
