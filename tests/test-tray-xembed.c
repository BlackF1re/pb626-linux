/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include "pb626-tray.h"
static int errors;
static int err(Display *d,XErrorEvent *e){(void)d;(void)e;errors++;return 0;}
int main(void){
    Display *host=XOpenDisplay(NULL),*app=XOpenDisplay(NULL);assert(host&&app);
    XSetErrorHandler(err);
    Window root=DefaultRootWindow(host);PtTray t;assert(pt_start(&t,host,root));
    PtTray competitor;assert(!pt_start(&competitor,app,root));
    Window a=XCreateSimpleWindow(app,root,0,0,10,10,0,0,0);
    XClassHint hint={(char *)"test-tray",(char *)"TestTray"};XSetClassHint(app,a,&hint);XStoreName(app,a,"Test icon");
    Atom info=XInternAtom(app,"_XEMBED_INFO",False);unsigned long property[2]={0,1};
    XChangeProperty(app,a,info,info,32,PropModeReplace,(unsigned char *)property,2);XMapWindow(app,a);XSync(app,False);
    assert(pt_add(&t,a));XSync(host,False);
    PtEntry *e=pt_window(&t,a);assert(e&&e->socket&&e->mapped&&!strcmp(e->label,"Test icon"));
    Window parent=XCreateSimpleWindow(host,root,0,0,120,64,0,0,0);
    XMapWindow(host,parent);pt_begin(&t,parent);pt_place(&t,e,parent,10,8,32);pt_end(&t,parent);XSync(host,False);
    XWindowAttributes wa;assert(XGetWindowAttributes(app,a,&wa)&&wa.width==32&&wa.height==32&&wa.map_state==IsViewable);
    Window old=e->socket;pt_park(&t,e);pt_place(&t,e,parent,20,8,24);XSync(host,False);
    assert(e->socket==old&&e->client==a&&e->parent==parent);
    pt_stop(&t);XSync(host,False);
    Window rr,pp,*children=NULL;unsigned n=0;
    assert(XQueryTree(app,a,&rr,&pp,&children,&n)&&pp==root);
    if(children)XFree(children);
    assert(!errors);XCloseDisplay(app);XCloseDisplay(host);return 0;
}
