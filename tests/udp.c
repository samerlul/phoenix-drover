#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int transmit(int mode,SOCKET sender,const char *packet,int length,struct sockaddr_in *address) {
    if(mode==0) return sendto(sender,packet,length,0,(struct sockaddr *)address,sizeof(*address));
    if(mode==1) return send(sender,packet,length,0);
    WSABUF buffers[2]={{19,(char *)packet},{(ULONG)(length-19),(char *)packet+19}};
    DWORD sent=0;
    if(mode==2) return WSASend(sender,buffers,2,&sent,0,NULL,NULL)==0?(int)sent:SOCKET_ERROR;
    WSAMSG message={0};message.name=(struct sockaddr *)address;message.namelen=sizeof(*address);
    message.lpBuffers=buffers;message.dwBufferCount=2;
    return WSASendMsg(sender,&message,0,&sent,NULL,NULL)==0?(int)sent:SOCKET_ERROR;
}
static int udp_case(int mode,int padding) {
    SOCKET receiver = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    SOCKET sender = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(receiver, (struct sockaddr *)&address, sizeof(address))) return 2;
    int address_len = sizeof(address);
    getsockname(receiver, (struct sockaddr *)&address, &address_len);
    DWORD timeout = 1000;
    setsockopt(receiver, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));
    if(mode==1 || mode==2) if(connect(sender,(struct sockaddr *)&address,sizeof(address))) return 2;
    char packet[74];
    memset(packet, 42, sizeof(packet));
    if (transmit(mode,sender,packet,74,&address)!=74) return 2;
    if (transmit(mode,sender,packet,74,&address)!=74) return 2;
    if (transmit(mode,sender,packet,73,&address)!=73) return 2;
    const int expected[] = {1, 1, 74, 74, 73};
    char incoming[2048];
    if(padding) {
        int received=recvfrom(receiver,incoming,sizeof(incoming),0,NULL,NULL);
        if(received!=1200) {fprintf(stderr,"FAIL: optional padding length %d\n",received);return 1;}
        for(int i=0;i<1200;++i) if((unsigned char)incoming[i]!=0xa5) return 1;
    }
    for (int i = 0; i < 5; ++i) {
        int received = recvfrom(receiver, incoming, sizeof(incoming), 0, NULL, NULL);
        if (received != expected[i] || (i < 2 && incoming[0] != i) ||
            (i >= 2 && memcmp(incoming, packet, (size_t)received))) {
            fprintf(stderr, "FAIL: packet %d length=%d expected=%d\n", i, received, expected[i]);
            return 1;
        }
    }
    if (recvfrom(receiver, incoming, sizeof(incoming), 0, NULL, NULL) != SOCKET_ERROR || WSAGetLastError() != WSAETIMEDOUT) {
        fprintf(stderr, "FAIL: unexpected extra packet\n"); return 1;
    }
    closesocket(sender); closesocket(receiver);
    printf("PASS: UDP method %d prefix once, scatter/gather and payloads preserved.\n",mode);
    return 0;
}
int main(int argc,char **argv) {
    (void)argv;
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data)) return 2;
    if(!LoadLibraryW(L"PhoenixDroverBridge.dll")) {
        fprintf(stderr,"FAIL: bridge load failed: %lu\n",(unsigned long)GetLastError());return 1;
    }
    for(int mode=0;mode<4;++mode) {int result=udp_case(mode,argc>1);if(result) return result;}
    WSACleanup();return 0;
}
