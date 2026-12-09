/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/signalfd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Run as the desktop user. Root ConfigureNotify reports changes of the
 * visible X11 geometry, including PB626's RandR mode change. x11vnc can
 * leave its framebuffer stale while no client is attached, even with
 * -xrandr. Replace only that transport, preserving the RDP listener,
 * certificate, PIN verifier and rate-limit state. No periodic polling. */
static pid_t spawn(char **argv, int xfd, int sigfd) {
    pid_t pid=fork();
    if(pid==0){
        sigset_t empty;sigemptyset(&empty);sigprocmask(SIG_SETMASK,&empty,NULL);
        close(xfd);close(sigfd);
        execvp(argv[0],argv);_exit(127);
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
int main(int argc,char **argv){
    if(argc<2)return 2;
    sigset_t mask;sigemptyset(&mask);sigaddset(&mask,SIGCHLD);sigaddset(&mask,SIGTERM);sigaddset(&mask,SIGINT);
    if(sigprocmask(SIG_BLOCK,&mask,NULL)<0)return 1;
    int sigfd=signalfd(-1,&mask,SFD_CLOEXEC|SFD_NONBLOCK);if(sigfd<0)return 1;
    Display *d=XOpenDisplay(NULL);if(!d){close(sigfd);return 1;}
    Window root=DefaultRootWindow(d);XWindowAttributes a;
    XSelectInput(d,root,StructureNotifyMask);XSync(d,False);
    if(!XGetWindowAttributes(d,root,&a)){XCloseDisplay(d);close(sigfd);return 1;}
    int w=a.width,h=a.height,rc=1;
    pid_t child=spawn(argv+1,ConnectionNumber(d),sigfd);
    if(child<0)goto done;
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
                fprintf(stderr,"RDP VNC: framebuffer changed to %dx%d; refreshing transport\n",w,h);
                stop_child(child);child=spawn(argv+1,ConnectionNumber(d),sigfd);if(child<0)break;
            }
        }
        struct pollfd fds[]={{ConnectionNumber(d),POLLIN,0},{sigfd,POLLIN,0}};
        int result=poll(fds,2,-1);
        if(result<0){if(errno==EINTR)continue;break;}
        if(fds[0].revents&(POLLERR|POLLHUP|POLLNVAL))break;
        if(fds[1].revents&(POLLERR|POLLHUP|POLLNVAL))break;
        if(fds[1].revents&POLLIN){
            struct signalfd_siginfo info;
            while(read(sigfd,&info,sizeof info)==(ssize_t)sizeof info){
                if(info.ssi_signo==SIGTERM||info.ssi_signo==SIGINT){rc=0;goto done;}
                if(info.ssi_signo==SIGCHLD){
                    pid_t dead=waitpid(child,NULL,WNOHANG);
                    if(dead==child){child=-1;goto done;}
                }
            }
        }
    }
done:
    stop_child(child);XCloseDisplay(d);close(sigfd);return rc;
}
