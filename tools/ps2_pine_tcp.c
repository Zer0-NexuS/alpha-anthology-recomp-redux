/* Private tracing transport for hosts which allow loopback TCP but no Unix bind.
 * PCSX2's PINE payload and VM execution stay unchanged. Only its named PINE
 * listener is moved to 127.0.0.1. Other bind calls pass through unchanged.
 * Build: cc -shared -fPIC -O2 tools/ps2_pine_tcp.c -ldl -o pine_tcp.so
 * Use only with the isolated oracle; never link into a distributed game.
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

int socket(int domain, int type, int protocol) {
    static int (*original)(int,int,int);
    if (!original) original=dlsym(RTLD_NEXT,"socket");
    int result=original(domain,type,protocol);
    /* Some managed hosts reject Unix sockets at creation, before bind. */
    if (result<0 && errno==EPERM && domain==AF_UNIX &&
        getenv("ALPHA_PS2_PINE_TCP_PORT"))
        return original(AF_INET,type,0);
    return result;
}

int bind(int fd, const struct sockaddr *address, socklen_t length) {
    static int (*original)(int,const struct sockaddr *,socklen_t);
    if (!original) original=dlsym(RTLD_NEXT,"bind");
    const char *port_text=getenv("ALPHA_PS2_PINE_TCP_PORT");
    if (!port_text || !address || address->sa_family!=AF_UNIX ||
        length<=sizeof(sa_family_t)) return original(fd,address,length);
    const struct sockaddr_un *local=(const struct sockaddr_un *)address;
    const char *name=strrchr(local->sun_path,'/');
    name=name ? name+1 : local->sun_path;
    if (strncmp(name,"pcsx2.sock",10)!=0 || (name[10] && name[10]!='.'))
        return original(fd,address,length);
    char *end; long port=strtol(port_text,&end,10);
    if (*end || port<1024 || port>65535) {errno=EINVAL;return -1;}
    int tcp=socket(AF_INET,SOCK_STREAM,0);
    if (tcp<0) return -1;
    const int reuse=1;
    setsockopt(tcp,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
    struct sockaddr_in loopback={.sin_family=AF_INET,.sin_port=htons(port),
                                .sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    if (original(tcp,(const struct sockaddr *)&loopback,sizeof(loopback))<0) {
        int error=errno;close(tcp);errno=error;return -1;
    }
    if (dup2(tcp,fd)<0) {int error=errno;close(tcp);errno=error;return -1;}
    close(tcp);return 0;
}
