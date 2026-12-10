/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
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
static long seconds(void){
    struct timespec ts;if(clock_gettime(CLOCK_BOOTTIME,&ts))return 0;return ts.tv_sec;
}
static int write_marker(const char *path,long first,long second){
    char tmp[PATH_MAX];int n=snprintf(tmp,sizeof tmp,"%s.%ld.tmp",path,(long)getpid());
    if(n<0||(size_t)n>=sizeof tmp)return -1;
    int fd=open(tmp,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);if(fd<0)return -1;
    char buf[80];n=snprintf(buf,sizeof buf,"%ld %ld\n",first,second);
    int rc=write(fd,buf,(size_t)n)==n?0:-1;
    if(close(fd))rc=-1;
    if(!rc&&rename(tmp,path))rc=-1;
    if(rc)unlink(tmp);
    return rc;
}
static long activity_seconds(const char *path,long fallback){
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)return fallback;
    char buf[80]={0};ssize_t n=read(fd,buf,sizeof buf-1);close(fd);
    long value=0,unused;char extra;
    if(n>0&&sscanf(buf,"%ld %ld %c",&value,&unused,&extra)==2&&value>=fallback&&value<=seconds())return value;
    return fallback;
}
/* x11vnc tee forwards events normally. Discard their contents immediately;
 * only a monotonic timestamp is recorded, never keycodes or pointer data. */
static int input_activity(void){
    const char *path=getenv("PB626_RDP_ACTIVITY");if(!path||path[0]!='/')return 2;
    char line[512];long last=-1;
    while(fgets(line,sizeof line,stdin)){
        if(!strchr(line,'\n')){int c;while((c=fgetc(stdin))!=EOF&&c!='\n'){}continue;}
        if(strncmp(line,"Keysym ",7)&&strncmp(line,"Pointer ",8))continue;
        long now=seconds();
        if(now!=last){if(write_marker(path,now,0))return 1;last=now;}
        explicit_bzero(line,sizeof line);
    }
    explicit_bzero(line,sizeof line);return 0;
}
static long audit_peer;
static void audit_event(const char *verb,long started,const char *reason){
    const char *enabled=getenv("PB626_RDP_AUDIT");if(!enabled||strcmp(enabled,"1")||audit_peer<=0)return;
    char pid[32],at[32];snprintf(pid,sizeof pid,"%ld",audit_peer);snprintf(at,sizeof at,"%ld",started);
    pid_t child=fork();
    if(child==0){
        if(reason)execl("/usr/bin/doas","doas","-n","/usr/libexec/pb626/button-actions/control","operation","remote-rdp-audit",verb,pid,at,reason,(char *)NULL);
        else execl("/usr/bin/doas","doas","-n","/usr/libexec/pb626/button-actions/control","operation","remote-rdp-audit",verb,pid,at,(char *)NULL);
        _exit(127);
    }
    if(child>0){int status=0;while(waitpid(child,&status,0)<0&&errno==EINTR){}if(!WIFEXITED(status)||WEXITSTATUS(status))fprintf(stderr,"RDP audit event unavailable\n");}
}
static void close_session(pid_t *child,const char *session,const char *activity,long started,const char *reason){
    if(*child>0){
        const char *why=!strcmp(reason,"input idle timeout")?"idle":!strcmp(reason,"geometry change")?"geometry":!strcmp(reason,"client disconnected")?"client":!strcmp(reason,"marker failed")?"marker":"stopped";
        audit_event("close",started,why);fprintf(stderr,"RDP session closed: %s; duration=%lds\n",reason,seconds()-started);
    }
    audit_peer=0;
    unlink(session);unlink(activity);*child=-1;
}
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
    if(argc==2&&!strcmp(argv[1],"--input-activity"))return input_activity();
    if(argc<3)return 2;
    const char *setting=getenv("PB626_RDP_IDLE_SECONDS");long idle=0;
    if(setting&&*setting){char *end;idle=strtol(setting,&end,10);if(*end||idle<0||idle>86400)return 2;}
    char session[PATH_MAX],activity[PATH_MAX];
    if(snprintf(session,sizeof session,"%s.session",argv[1])>=(int)sizeof session||
       snprintf(activity,sizeof activity,"%s.activity",argv[1])>=(int)sizeof activity)return 2;
    if(setenv("PB626_RDP_ACTIVITY",activity,1))return 1;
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
    pid_t child=-1;long started=0;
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
                stop_child(child);close_session(&child,session,activity,started,"geometry change");
            }
        }
        struct pollfd fds[]={{ConnectionNumber(d),POLLIN,0},{sigfd,POLLIN,0},{listener,POLLIN,0}};
        int timeout=-1;
        if(child>0&&idle){
            long elapsed=seconds()-activity_seconds(activity,started);
            if(elapsed>=idle){stop_child(child);close_session(&child,session,activity,started,"input idle timeout");continue;}
            timeout=1000;
        }
        int result=poll(fds,3,timeout);
        if(result<0){if(errno==EINTR)continue;break;}
        if((fds[0].revents|fds[1].revents|fds[2].revents)&(POLLERR|POLLHUP|POLLNVAL))break;
        if(fds[1].revents&POLLIN){
            struct signalfd_siginfo info;
            while(read(sigfd,&info,sizeof info)==(ssize_t)sizeof info){
                if(info.ssi_signo==SIGTERM||info.ssi_signo==SIGINT){rc=0;goto done;}
                if(info.ssi_signo==SIGCHLD&&child>0){
                    pid_t dead=waitpid(child,NULL,WNOHANG);
                    if(dead==child)close_session(&child,session,activity,started,"client disconnected");
                }
            }
        }
        if(fds[2].revents&POLLIN){
            int client=accept4(listener,NULL,NULL,SOCK_CLOEXEC);
            if(client<0){if(errno==EINTR||errno==EAGAIN)continue;break;}
            if(child>0&&waitpid(child,NULL,WNOHANG)==child)close_session(&child,session,activity,started,"client disconnected");
            if(child<=0){
                struct ucred peer={0};socklen_t size=sizeof peer;
                if(getsockopt(client,SOL_SOCKET,SO_PEERCRED,&peer,&size)||peer.pid<=0){close(client);continue;}
                started=seconds();unlink(activity);
                child=spawn(argv+2,client,listener,ConnectionNumber(d),sigfd);
                if(child>0){
                    if(write_marker(session,(long)peer.pid,started)){stop_child(child);close_session(&child,session,activity,started,"marker failed");}
                    else {audit_peer=(long)peer.pid;audit_event("open",started,NULL);fprintf(stderr,"RDP VNC: private gateway transport attached\n");}
                }
            }
            close(client);
            if(child<0)break;
        }
    }
done:
    stop_child(child);close_session(&child,session,activity,started,"service stopped");close(listener);unlink(argv[1]);XCloseDisplay(d);close(sigfd);return rc;
}
