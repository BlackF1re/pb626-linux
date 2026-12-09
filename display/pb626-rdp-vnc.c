/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* A single x11vnc -inetd child receives an accepted private Unix socket.
 * No TCP listener or unauthenticated network transport. The idle
 * supervisor is event-driven and has no framebuffer buffers.
 * Geometry changes close the active transport; a fresh client receives
 * current geometry. The socket is accessible to the desktop owner,
 * trusted xrdp group and root only. */
static pid_t spawn(char **argv,int client,int listener,int xfd,int sigfd){
    pid_t pid=fork();
    if(pid==0){
        sigset_t empty;sigemptyset(&empty);sigprocmask(SIG_SETMASK,&empty,NULL);
        close(listener);close(xfd);close(sigfd);
        if(dup2(client,STDIN_FILENO)<0||dup2(client,STDOUT_FILENO)<0)_exit(127);
        close(client);execvp(argv[0],argv);_exit(127);
    }
    return pid;
}
static void stop_child(pid_t pid){
    if(pid<=0)return;
    kill(pid,SIGTERM);
    for(int i=0;i<30;i++){
        pid_t result=waitpid(pid,NULL,WNOHANG);
        if(result==pid||(result<0&&errno==ECHILD))return;
        struct timespec delay={0,100000000};nanosleep(&delay,NULL);
    }
    kill(pid,SIGKILL);
    while(waitpid(pid,NULL,0)<0&&errno==EINTR){}
}
static int listen_private(const char *path){
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(path[0]!='/'||strlen(path)>=sizeof addr.sun_path)return -1;
    strcpy(addr.sun_path,path);
    int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    if(fd<0)return -1;
    umask(0117);
    /* Never replace an existing path. systemd supplies a fresh directory. */
    if(bind(fd,(struct sockaddr *)&addr,sizeof addr)<0){close(fd);return -1;}
    if(chmod(path,0660)<0||listen(fd,1)<0){close(fd);unlink(path);return -1;}
    return fd;
}
int main(int argc,char **argv){
    if(argc<3)return 2;
    sigset_t mask;sigemptyset(&mask);sigaddset(&mask,SIGCHLD);sigaddset(&mask,SIGTERM);sigaddset(&mask,SIGINT);
    if(sigprocmask(SIG_BLOCK,&mask,NULL)<0)return 1;
    int sigfd=signalfd(-1,&mask,SFD_CLOEXEC|SFD_NONBLOCK);if(sigfd<0)return 1;
    Display *d=XOpenDisplay(NULL);if(!d){close(sigfd);return 1;}
    Window root=DefaultRootWindow(d);XWindowAttributes a;
    XSelectInput(d,root,StructureNotifyMask);XSync(d,False);
    if(!XGetWindowAttributes(d,root,&a)){XCloseDisplay(d);close(sigfd);return 1;}
    int listener=listen_private(argv[1]);
    if(listener<0){perror("RDP private VNC socket");XCloseDisplay(d);close(sigfd);return 1;}
    int w=a.width,h=a.height,rc=1;
    pid_t child=-1;
    for(;;){
        int changed=0;
        while(XPending(d)){
            XEvent e;XNextEvent(d,&e);
            if(e.type==ConfigureNotify&&e.xconfigure.window==root)changed=1;
        }
        if(changed){
            if(!XGetWindowAttributes(d,root,&a))break;
            if(w!=a.width||h!=a.height){
                w=a.width;h=a.height;
                fprintf(stderr,"RDP VNC: framebuffer changed to %dx%d; closing active transport\n",w,h);
                stop_child(child);child=-1;
            }
        }
        struct pollfd fds[]={{ConnectionNumber(d),POLLIN,0},{sigfd,POLLIN,0},{listener,POLLIN,0}};
        int result=poll(fds,3,-1);
        if(result<0){if(errno==EINTR)continue;break;}
        if((fds[0].revents|fds[1].revents|fds[2].revents)&(POLLERR|POLLHUP|POLLNVAL))break;
        if(fds[1].revents&POLLIN){
            struct signalfd_siginfo info;
            while(read(sigfd,&info,sizeof info)==(ssize_t)sizeof info){
                if(info.ssi_signo==SIGTERM||info.ssi_signo==SIGINT){rc=0;goto done;}
                if(info.ssi_signo==SIGCHLD&&child>0){
                    pid_t dead=waitpid(child,NULL,WNOHANG);
                    if(dead==child)child=-1;
                }
            }
        }
        if(fds[2].revents&POLLIN){
            int client=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
            if(client<0){if(errno==EINTR||errno==EAGAIN)continue;break;}
            if(child>0&&waitpid(child,NULL,WNOHANG)==child)child=-1;
            if(child<=0){
                child=spawn(argv+2,client,listener,ConnectionNumber(d),sigfd);
                if(child>0)fprintf(stderr,"RDP VNC: private gateway transport attached\n");
            }
            close(client);
            if(child<0)break;
        }
    }
done:
    stop_child(child);close(listener);unlink(argv[1]);XCloseDisplay(d);close(sigfd);return rc;
}
