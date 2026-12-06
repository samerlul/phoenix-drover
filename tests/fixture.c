#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
int wmain(int argc,wchar_t **argv) {
    if(argc>1) LoadLibraryW(argv[1]);
    WSADATA data;
    WSAStartup(MAKEWORD(2,2),&data);
    SOCKET socket_handle = socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    char value = 0;
    struct sockaddr_in address = {0};
    address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    address.sin_port=htons(9);
    /* Keep a genuine Winsock import in this controlled test process. */
    sendto(socket_handle,&value,1,0,(struct sockaddr *)&address,sizeof(address));
    Sleep(30000);
    closesocket(socket_handle);
    WSACleanup();
    return 0;
}
