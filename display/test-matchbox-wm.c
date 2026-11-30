/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>

static void pause_tick(void){struct timespec t={0,50000000};nanosleep(&t,NULL);}
static Window get_window(Display *d,Window root,Atom prop){
    Atom actual;int format;unsigned long count,left;unsigned char *p=NULL;Window w=None;
    if(XGetWindowProperty(d,root,prop,0,1,False,XA_WINDOW,&actual,&format,&count,&left,&p)==Success&&actual==XA_WINDOW&&format==32&&count==1)w=*(Window *)p;
    if(p)XFree(p);
    return w;
}
static int wait_active(Display *d,Window root,Atom active,Window w){
    for(int i=0;i<100;i++){if(get_window(d,root,active)==w)return 1;pause_tick();}
    return 0;
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    pid_t pid=fork();
    if(pid==0){execl(argv[1],argv[1],"-use_titlebar","no",(char *)NULL);_exit(127);}
    if(pid<0)return 1;
    Display *d=XOpenDisplay(NULL);int ok=0;
    if(!d)goto done;
    Window root=DefaultRootWindow(d);
    Atom check=XInternAtom(d,"_NET_SUPPORTING_WM_CHECK",False),active=XInternAtom(d,"_NET_ACTIVE_WINDOW",False);
    int ready=0;
    for(int i=0;i<100;i++){if(get_window(d,root,check)){ready=1;break;}pause_tick();}
    if(!ready)goto close;
    Window a=XCreateSimpleWindow(d,root,0,0,300,300,0,0,0);
    Window b=XCreateSimpleWindow(d,root,0,0,200,200,0,0,0);
    XStoreName(d,a,"Untyped undecorated");XStoreName(d,b,"Regular application");
    Atom motif=XInternAtom(d,"_MOTIF_WM_HINTS",False);unsigned long hints[]={2,0,0,0,0};
    XChangeProperty(d,a,motif,motif,32,PropModeReplace,(unsigned char *)hints,5);
    XMapWindow(d,a);XFlush(d);
    if(!wait_active(d,root,active,a))goto close;
    XMapWindow(d,b);XFlush(d);
    if(!wait_active(d,root,active,b))goto close;
    Window focus;int revert;
    XGetInputFocus(d,&focus,&revert);
    ok=focus==b;
    if(ok)puts("Matchbox: untyped undecorated window does not obscure a new application");
close:
    XCloseDisplay(d);
done:
    kill(pid,SIGTERM);waitpid(pid,NULL,0);
    if(!ok)fputs("Matchbox window classification or focus regression\n",stderr);
    return ok?0:1;
}
