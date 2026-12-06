#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>
#include <wctype.h>

static wchar_t home[MAX_PATH], folder[MAX_PATH], target[MAX_PATH], dll[MAX_PATH], ini[MAX_PATH];
static wchar_t event_name[80], mutex_name[80];
static FILE *log_file;
static int runtime_seen;
int install_sunbird(const wchar_t *home,const wchar_t *destination);
int install_phoenix(const wchar_t *home,const wchar_t *folder);
int verify_phoenix_download(const wchar_t *path);
static int join(wchar_t *out,const wchar_t *base,const wchar_t *name) {
    if(wcslen(base)+wcslen(name)+2>MAX_PATH) return 0;
    wcscpy(out,base);wcscat(out,L"\\");wcscat(out,name);return 1;
}
static void record(const char *message,DWORD pid,DWORD code) {
    if(log_file) {fprintf(log_file,"%s pid=%lu code=%lu\n",message,(unsigned long)pid,(unsigned long)code);fflush(log_file);}
}
static int fail(const wchar_t *message,int quiet) {
    if(!quiet) MessageBoxW(NULL,message,L"Drover for Phoenix",MB_OK|MB_ICONERROR);
    return 2;
}
static int amd64_file(const wchar_t *path) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(file==INVALID_HANDLE_VALUE) return 0;
    IMAGE_DOS_HEADER dos;DWORD read=0,signature=0;WORD machine=0;
    int valid=ReadFile(file,&dos,sizeof(dos),&read,NULL)&&read==sizeof(dos)&&dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>0;
    if(valid) {
        LARGE_INTEGER offset;offset.QuadPart=dos.e_lfanew;
        valid=SetFilePointerEx(file,offset,NULL,FILE_BEGIN)&&ReadFile(file,&signature,4,&read,NULL)&&read==4&&
              signature==IMAGE_NT_SIGNATURE&&ReadFile(file,&machine,2,&read,NULL)&&read==2&&machine==IMAGE_FILE_MACHINE_AMD64;
    }
    CloseHandle(file);return valid;
}
static int phoenix_product(const wchar_t *path) {
    DWORD ignored=0,size=GetFileVersionInfoSizeW(path,&ignored);
    if(!size||size>1024*1024) return 0;
    void *data=HeapAlloc(GetProcessHeap(),0,size);if(!data) return 0;
    int valid=0;
    if(GetFileVersionInfoW(path,0,size,data)) {
        struct translation {WORD language,codepage;} *translations=NULL;UINT length=0;
        if(VerQueryValueW(data,L"\\VarFileInfo\\Translation",(void **)&translations,&length)) {
            for(UINT i=0;i<length/sizeof(*translations);++i) {
                wchar_t key[128],*value=NULL;UINT count=0;
                swprintf(key,128,L"\\StringFileInfo\\%04x%04x\\FileDescription",translations[i].language,translations[i].codepage);
                if(VerQueryValueW(data,key,(void **)&value,&count)&&count&&
                    (wcsstr(value,L"Discord Phoenix")||wcsstr(value,L"Discord Development"))) valid=1;
            }
        }
    }
    HeapFree(GetProcessHeap(),0,data);return valid&&amd64_file(path);
}
static int select_target(const wchar_t *path) {
    static const wchar_t *names[]={L"Discord.exe",L"DiscordDevelopment.exe",L"DiscordCanary.exe",L"DiscordPTB.exe"};
    DWORD length=GetFullPathNameW(path,MAX_PATH,folder,NULL);
    if(!length||length>=MAX_PATH) return 0;
    size_t used=wcslen(folder);
    while(used>3&&(folder[used-1]==L'\\'||folder[used-1]==L'/')) folder[--used]=0;
    for(int i=0;i<4;++i) if(join(target,folder,names[i])&&phoenix_product(target)) return 1;
    return 0;
}
static int same_process(HANDLE process) {
    wchar_t path[MAX_PATH];DWORD count=MAX_PATH;
    return QueryFullProcessImageNameW(process,0,path,&count)&&_wcsicmp(path,target)==0;
}
static uintptr_t module_address(DWORD pid,const wchar_t *name,int full_path) {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snapshot==INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W entry={0};entry.dwSize=sizeof(entry);uintptr_t result=0;
    if(Module32FirstW(snapshot,&entry)) do {
        if(!_wcsicmp(full_path?entry.szExePath:entry.szModule,name)) {result=(uintptr_t)entry.modBaseAddr;break;}
    } while(Module32NextW(snapshot,&entry));
    CloseHandle(snapshot);return result;
}
static int load_bridge(DWORD pid) {
    if(module_address(pid,dll,1)) return 1;
    if(module_address(pid,L"phoenix-drover-bridge.dll",0)||module_address(pid,L"phoenix-drover-bridge-v2.dll",0)) return 1;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_CREATE_THREAD|PROCESS_VM_OPERATION|PROCESS_VM_WRITE|PROCESS_VM_READ,FALSE,pid);
    if(!process) {record("OpenProcess failed",pid,GetLastError());return 0;}
    if(!same_process(process)) {CloseHandle(process);return 0;}
    FARPROC load=GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"LoadLibraryW");
    HMODULE owner=NULL;wchar_t owner_path[MAX_PATH];
    if(!load||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)(uintptr_t)load,&owner)||!GetModuleFileNameW(owner,owner_path,MAX_PATH)) {CloseHandle(process);return 0;}
    const wchar_t *name=wcsrchr(owner_path,L'\\');name=name?name+1:owner_path;
    uintptr_t remote_owner=module_address(pid,name,0);
    if(!remote_owner) {CloseHandle(process);return 0;}
    SIZE_T bytes=(wcslen(dll)+1)*sizeof(wchar_t),written=0;
    void *memory=VirtualAllocEx(process,NULL,bytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!memory||!WriteProcessMemory(process,memory,dll,bytes,&written)||written!=bytes) {
        record("Cannot supply bridge path",pid,GetLastError());
        if(memory) VirtualFreeEx(process,memory,0,MEM_RELEASE);
        CloseHandle(process);return 0;
    }
    HANDLE thread=CreateRemoteThread(process,NULL,0,(LPTHREAD_START_ROUTINE)(remote_owner+(uintptr_t)load-(uintptr_t)owner),memory,0,NULL);
    if(!thread) {VirtualFreeEx(process,memory,0,MEM_RELEASE);CloseHandle(process);return 0;}
    DWORD wait=WaitForSingleObject(thread,8000);CloseHandle(thread);
    if(wait!=WAIT_OBJECT_0) {
        /* A pending loader may still need its argument. Do not retry it. */
        record("Bridge loader timeout; no retry",pid,wait);CloseHandle(process);return -1;
    }
    VirtualFreeEx(process,memory,0,MEM_RELEASE);
    int loaded=module_address(pid,dll,1)!=0;
    record(loaded?"Bridge loaded":"Bridge load failed",pid,0);
    CloseHandle(process);return loaded;
}
static int scan(int mode,int *found) {
    *found=0;runtime_seen=0;int loaded=0;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W entry={0};entry.dwSize=sizeof(entry);
    if(Process32FirstW(snapshot,&entry)) do {
        const wchar_t *basename=wcsrchr(target,L'\\');basename=basename?basename+1:target;
        if(_wcsicmp(entry.szExeFile,basename)) continue;
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,entry.th32ProcessID);
        if(!process) continue;
        int matches=same_process(process);CloseHandle(process);if(!matches) continue;
        ++*found;
        if(module_address(entry.th32ProcessID,L"phoenix.dll",0)) runtime_seen=1;
        if(mode==2) {if(module_address(entry.th32ProcessID,dll,1)) ++loaded;}
        else if(mode==1) {
            int status=load_bridge(entry.th32ProcessID);
            if(status<0) {CloseHandle(snapshot);return -1;}
            if(status>0) ++loaded;
        }
    } while(Process32NextW(snapshot,&entry));
    CloseHandle(snapshot);return loaded;
}
static int start(const wchar_t *path) {
    wchar_t command[MAX_PATH+4];swprintf(command,MAX_PATH+4,L"\"%ls\"",path);
    STARTUPINFOW startup={0};PROCESS_INFORMATION process={0};startup.cb=sizeof(startup);
    if(!CreateProcessW(path,command,NULL,NULL,FALSE,0,NULL,folder,&startup,&process)) return 0;
    CloseHandle(process.hThread);CloseHandle(process.hProcess);return 1;
}
static int bridge_in_use(void) {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE) return 1;
    PROCESSENTRY32W entry={0};entry.dwSize=sizeof(entry);int found=0;
    if(Process32FirstW(snapshot,&entry)) do {
        if(_wcsicmp(entry.szExeFile,L"Discord.exe")&&_wcsicmp(entry.szExeFile,L"DiscordDevelopment.exe")&&
           _wcsicmp(entry.szExeFile,L"DiscordCanary.exe")&&_wcsicmp(entry.szExeFile,L"DiscordPTB.exe")) continue;
        if(module_address(entry.th32ProcessID,dll,1)) {found=1;break;}
    } while(Process32NextW(snapshot,&entry));
    CloseHandle(snapshot);return found;
}
static int stop_monitors(void) {
    HANDLE event=OpenEventW(EVENT_MODIFY_STATE,FALSE,event_name);
    if(event) {SetEvent(event);CloseHandle(event);}
    wchar_t own_path[MAX_PATH];
    if(!GetModuleFileNameW(NULL,own_path,MAX_PATH)) return 2;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE) return 2;
    PROCESSENTRY32W entry={0};entry.dwSize=sizeof(entry);int result=0;
    const wchar_t *basename=wcsrchr(own_path,L'\\');basename=basename?basename+1:own_path;
    if(Process32FirstW(snapshot,&entry)) do {
        if(entry.th32ProcessID==GetCurrentProcessId()||_wcsicmp(entry.szExeFile,basename)) continue;
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,entry.th32ProcessID);
        if(!process) continue;
        wchar_t path[MAX_PATH];DWORD count=MAX_PATH;
        if(QueryFullProcessImageNameW(process,0,path,&count)&&!_wcsicmp(path,own_path)) {
            if(WaitForSingleObject(process,10000)!=WAIT_OBJECT_0) result=2;
        }
        CloseHandle(process);
    } while(Process32NextW(snapshot,&entry));
    CloseHandle(snapshot);return result;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,LPWSTR ignored,int show) {
    (void)instance;(void)previous;(void)ignored;(void)show;
    DWORD length=GetModuleFileNameW(NULL,home,MAX_PATH);
    if(!length||length>=MAX_PATH) return 2;
    wchar_t *filename=wcsrchr(home,L'\\');if(!filename) return 2;*filename=0;
    if(!join(ini,home,L"settings.ini")||!join(dll,home,L"PhoenixDroverBridge.dll")) return 2;
    unsigned long hash=2166136261UL;
    for(const wchar_t *at=home;*at;++at) hash=(hash^(unsigned long)towupper(*at))*16777619UL;
    swprintf(event_name,80,L"Local\\DroverPhoenix.Stop.%08lx",hash);
    swprintf(mutex_name,80,L"Local\\DroverPhoenix.Run.%08lx",hash);
    int argc=0;wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv) return 2;
    int quiet=argc>1,once=quiet&&!wcscmp(argv[1],L"--once");
    if(argc>1&&!wcscmp(argv[1],L"--verify-phoenix-download")) {
        int result=argc==3?verify_phoenix_download(argv[2]):2;LocalFree(argv);return result;
    }
    if(argc>1&&!wcscmp(argv[1],L"--ensure-phoenix")) {
        wchar_t local[MAX_PATH],standard[MAX_PATH];
        DWORD size=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
        if(argc!=2||!size||size>=MAX_PATH||!join(standard,local,L"DiscordPhoenix\\app")) {LocalFree(argv);return 2;}
        if(select_target(standard)) {LocalFree(argv);return 0;}
        static const wchar_t *names[]={L"Discord.exe",L"DiscordDevelopment.exe",L"DiscordCanary.exe",L"DiscordPTB.exe"};
        wchar_t existing[MAX_PATH];
        for(int i=0;i<4;++i) if(join(existing,standard,names[i])&&GetFileAttributesW(existing)!=INVALID_FILE_ATTRIBUTES) {
            LocalFree(argv);return 2;
        }
        int result=install_phoenix(home,standard);
        if(!result&&!select_target(standard)) result=2;
        LocalFree(argv);return result;
    }
    if(argc>1&&!wcscmp(argv[1],L"--install-sunbird")) {
        int result=argc==3?install_sunbird(home,argv[2]):2;
        LocalFree(argv);return result;
    }
    if(argc>1&&!wcscmp(argv[1],L"--validate-folder")) {
        int result=argc==3&&select_target(argv[2]);LocalFree(argv);return result?0:2;
    }
    if(argc>1&&!wcscmp(argv[1],L"--stop")) {
        int result=stop_monitors();LocalFree(argv);return result;
    }
    if(argc>1&&!wcscmp(argv[1],L"--in-use")) {int used=bridge_in_use();LocalFree(argv);return used?1:0;}
    wchar_t configured[MAX_PATH];GetPrivateProfileStringW(L"Phoenix",L"Folder",L"",configured,MAX_PATH,ini);
    if(!*configured||!select_target(configured)) {LocalFree(argv);return fail(L"Choose a Windows x64 Discord Phoenix folder by running the installer again.",quiet);}
    int sunbird=GetPrivateProfileIntW(L"Integration",L"Sunbird",0,ini)!=0;
    wchar_t sunbird_path[MAX_PATH],local[MAX_PATH],standard[MAX_PATH];
    if(sunbird) {
        length=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
        if(!length||length>=MAX_PATH||!join(sunbird_path,local,L"Sunbird\\sunbird.exe")||
           !join(standard,local,L"DiscordPhoenix\\app")||_wcsicmp(folder,standard)||
           GetFileAttributesW(sunbird_path)==INVALID_FILE_ATTRIBUTES) {
            LocalFree(argv);return fail(L"Sunbird integration requires Sunbird installed and Phoenix in its standard AppData folder. Run setup again to change this option.",quiet);
        }
    }
    if(argc>1&&!wcscmp(argv[1],L"--check")) {LocalFree(argv);return GetFileAttributesW(dll)!=INVALID_FILE_ATTRIBUTES?0:2;}
    if(argc>1&&!once) {LocalFree(argv);return 2;}
    LocalFree(argv);
    if(GetFileAttributesW(dll)==INVALID_FILE_ATTRIBUTES) return fail(L"The voice bridge is missing. Reinstall Drover for Phoenix.",quiet);
    HANDLE mutex=CreateMutexW(NULL,FALSE,mutex_name);
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS) {if(mutex) CloseHandle(mutex);return 0;}
    HANDLE stop=CreateEventW(NULL,TRUE,FALSE,event_name);
    if(!stop) {CloseHandle(mutex);return fail(L"Could not start the background helper.",quiet);}
    ResetEvent(stop);
    wchar_t log_path[MAX_PATH];
    if(join(log_path,home,L"launcher.log")) log_file=_wfopen(log_path,L"w");
    int found=0;scan(0,&found);
    if((sunbird&&!runtime_seen)||(!sunbird&&!found)) {
        if(!start(sunbird?sunbird_path:target)) {
            record("Client start failed",0,GetLastError());
            if(log_file) fclose(log_file);
            CloseHandle(stop);CloseHandle(mutex);
            return fail(L"Could not start Phoenix. Check its folder in the installer.",quiet);
        }
    }
    int attached=0,stable=0,empty=0,result=0;
    for(int initial=0;;++initial) {
        if(WaitForSingleObject(stop,500)==WAIT_OBJECT_0) break;
        scan(0,&found);
        if(found&&(!sunbird||runtime_seen)) {
            empty=0;int loaded=scan(1,&found);
            if(loaded<0) {result=2;break;}
            if(found>0&&loaded==found) {attached=1;++stable;} else stable=0;
            if(once&&stable>=3) break;
        } else if(attached&&++empty>=30) break;
        if(!attached&&initial>=119) {result=2;break;}
    }
    record("Helper stopped",0,(DWORD)result);
    if(log_file) fclose(log_file);
    CloseHandle(stop);CloseHandle(mutex);
    if(result) return fail(L"The voice bridge could not finish loading. Open Phoenix, then retry the Drover shortcut. Details are in launcher.log beside the launcher.",quiet);
    return 0;
}
