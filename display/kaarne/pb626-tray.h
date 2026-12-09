/* SPDX-License-Identifier: GPL-2.0-or-later
 * Bounded XEmbed host. One selection, independent of panel geometry.
 * A registered client is reparented once; its socket moves between surfaces.
 */
#ifndef PB626_TRAY_H
#define PB626_TRAY_H
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum { PT_LIMIT=24, PT_KEY=24, PT_LABEL=96, PT_ICON=32 };
typedef enum { PT_XEMBED,PT_SNI,PT_WIDGET } PtKind;
typedef struct {
    unsigned serial,revision;PtKind kind;
    char key[PT_KEY],label[PT_LABEL],icon[PT_LABEL];
    Window client,socket,parent;Colormap colormap;
    int x,y,size;bool mapped,shown,seen;
    char service[256],path[256],menu[256],registered[512];
    bool pending,again,item_is_menu;
    char value[PT_LABEL],detail[PT_LABEL];int percent;bool actionable;
    unsigned char pixels[PT_ICON*PT_ICON];bool has_pixels;
} PtEntry;
typedef struct {
    Display *d;Window root,manager;Atom selection,opcode,xembed,info,orientation,visual;
    PtEntry entries[PT_LIMIT];unsigned next_serial;bool changed;int last_orientation;
} PtTray;
static inline void pt_key(char out[PT_KEY],char type,const char *a,const char *b){
    uint64_t h=UINT64_C(14695981039346656037);
    const char *parts[]={a,b};
    for(int k=0;k<2;k++){
        for(const unsigned char *p=(const unsigned char *)(parts[k]?parts[k]:"");*p;p++){h^=*p;h*=UINT64_C(1099511628211);}
        h^=255;h*=UINT64_C(1099511628211);
    }
    snprintf(out,PT_KEY,"%c:%016llx",type,(unsigned long long)h);
}
static inline PtEntry *pt_serial(PtTray *t,unsigned serial){
    if(serial)for(int i=0;i<PT_LIMIT;i++)if(t->entries[i].serial==serial)return &t->entries[i];
    return NULL;
}
static inline PtEntry *pt_window(PtTray *t,Window w){
    if(w)for(int i=0;i<PT_LIMIT;i++)if(t->entries[i].serial&&(t->entries[i].client==w||t->entries[i].socket==w))return &t->entries[i];
    return NULL;
}
static inline PtEntry *pt_alloc(PtTray *t){
    for(int i=0;i<PT_LIMIT;i++)if(!t->entries[i].serial){
        PtEntry *e=&t->entries[i];memset(e,0,sizeof *e);
        t->next_serial=t->next_serial%1000000000u+1;e->serial=t->next_serial;return e;
    }
    return NULL;
}
static inline void pt_cardinal(PtTray *t,Atom property,unsigned long v,Atom type){
    XChangeProperty(t->d,t->manager,property,type,32,PropModeReplace,(unsigned char *)&v,1);
}
static inline void pt_orientation(PtTray *t,bool vertical){
    if(t->manager&&t->last_orientation!=(int)vertical){
        t->last_orientation=vertical;pt_cardinal(t,t->orientation,(unsigned long)vertical,XA_CARDINAL);
    }
}
static inline bool pt_start(PtTray *t,Display *d,Window root){
    memset(t,0,sizeof *t);t->d=d;t->root=root;t->last_orientation=-1;
    char name[64];snprintf(name,sizeof name,"_NET_SYSTEM_TRAY_S%d",DefaultScreen(d));
    t->selection=XInternAtom(d,name,False);
    t->opcode=XInternAtom(d,"_NET_SYSTEM_TRAY_OPCODE",False);
    t->xembed=XInternAtom(d,"_XEMBED",False);t->info=XInternAtom(d,"_XEMBED_INFO",False);
    t->orientation=XInternAtom(d,"_NET_SYSTEM_TRAY_ORIENTATION",False);
    t->visual=XInternAtom(d,"_NET_SYSTEM_TRAY_VISUAL",False);
    XGrabServer(d);
    if(XGetSelectionOwner(d,t->selection)!=None){XUngrabServer(d);XFlush(d);return false;}
    t->manager=XCreateSimpleWindow(d,root,0,0,1,1,0,0,0);
    XStoreName(d,t->manager,"Kaarne XEmbed manager");
    pt_cardinal(t,t->visual,XVisualIDFromVisual(DefaultVisual(d,DefaultScreen(d))),XA_VISUALID);
    pt_orientation(t,false);
    XSetSelectionOwner(d,t->selection,t->manager,CurrentTime);
    bool ok=XGetSelectionOwner(d,t->selection)==t->manager;
    XUngrabServer(d);
    if(!ok){XDestroyWindow(d,t->manager);t->manager=None;return false;}
    XEvent m={0};m.xclient.type=ClientMessage;m.xclient.window=root;m.xclient.message_type=XInternAtom(d,"MANAGER",False);m.xclient.format=32;
    m.xclient.data.l[0]=CurrentTime;m.xclient.data.l[1]=(long)t->selection;m.xclient.data.l[2]=(long)t->manager;
    XSendEvent(d,root,False,StructureNotifyMask,&m);XFlush(d);return true;
}
static inline bool pt_mapped(PtTray *t,Window w){
    Atom type=None;int format=0;unsigned long n=0,left=0;unsigned char *data=NULL;
    bool mapped=true;
    if(XGetWindowProperty(t->d,w,t->info,0,2,False,t->info,&type,&format,&n,&left,&data)==Success&&type==t->info&&format==32&&n>=2)
        mapped=(((unsigned long *)data)[1]&1)!=0;
    if(data)XFree(data);
    return mapped;
}
static inline void pt_send(PtTray *t,PtEntry *e,long message,long detail,long data1,long data2){
    XEvent m={0};m.xclient.type=ClientMessage;m.xclient.window=e->client;m.xclient.message_type=t->xembed;m.xclient.format=32;
    m.xclient.data.l[0]=CurrentTime;m.xclient.data.l[1]=message;m.xclient.data.l[2]=detail;m.xclient.data.l[3]=data1;m.xclient.data.l[4]=data2;
    XSendEvent(t->d,e->client,False,NoEventMask,&m);
}
static inline void pt_name(PtTray *t,PtEntry *e,bool identity){
    XClassHint hint={0};char *title=NULL;
    XGetClassHint(t->d,e->client,&hint);XFetchName(t->d,e->client,&title);
    const char *a=hint.res_class&&*hint.res_class?hint.res_class:hint.res_name&&*hint.res_name?hint.res_name:title&&*title?title:"XEmbed";
    if(identity)pt_key(e->key,'x',a,hint.res_name);
    snprintf(e->label,sizeof e->label,"%.95s",title&&*title?title:a);
    if(hint.res_class)XFree(hint.res_class);
    if(hint.res_name)XFree(hint.res_name);
    if(title)XFree(title);
}
static inline bool pt_add(PtTray *t,Window client){
    if(!t->manager||!client||client==t->manager||client==t->root||pt_window(t,client))return false;
    XWindowAttributes a;
    if(!XGetWindowAttributes(t->d,client,&a)||a.root!=t->root||a.class!=InputOutput)return false;
    PtEntry *e=pt_alloc(t);if(!e)return false;
    e->client=client;e->parent=t->manager;e->size=24;e->mapped=pt_mapped(t,client);
    pt_name(t,e,true);
    e->colormap=XCreateColormap(t->d,t->root,a.visual,AllocNone);
    XSetWindowAttributes wa={0};wa.colormap=e->colormap;wa.border_pixel=0;wa.background_pixel=0;
    wa.event_mask=StructureNotifyMask|SubstructureNotifyMask|SubstructureRedirectMask;
    e->socket=XCreateWindow(t->d,t->manager,0,0,24,24,0,a.depth,InputOutput,a.visual,
        CWColormap|CWBorderPixel|CWBackPixel|CWEventMask,&wa);
    if(!e->socket){XFreeColormap(t->d,e->colormap);memset(e,0,sizeof *e);return false;}
    XAddToSaveSet(t->d,client);XSelectInput(t->d,client,StructureNotifyMask|PropertyChangeMask);
    XSetWindowBorderWidth(t->d,client,0);XReparentWindow(t->d,client,e->socket,0,0);XResizeWindow(t->d,client,24,24);
    pt_send(t,e,0,0,(long)e->socket,0);
    if(e->mapped)XMapWindow(t->d,client);else XUnmapWindow(t->d,client);
    t->changed=true;return true;
}
static inline void pt_park(PtTray *t,PtEntry *e){
    if(!e->socket)return;
    if(e->shown){XUnmapWindow(t->d,e->socket);e->shown=false;}
    if(e->parent!=t->manager&&t->manager){XReparentWindow(t->d,e->socket,t->manager,0,0);e->parent=t->manager;e->x=e->y=0;}
}
static inline void pt_place(PtTray *t,PtEntry *e,Window parent,int x,int y,int size){
    if(!e->serial||!e->socket||!parent||size<1)return;
    e->seen=true;
    if(e->parent!=parent){
        if(e->shown)XUnmapWindow(t->d,e->socket);
        e->shown=false;XReparentWindow(t->d,e->socket,parent,x,y);e->parent=parent;e->x=x;e->y=y;
    }
    if(e->x!=x||e->y!=y||e->size!=size){
        XMoveResizeWindow(t->d,e->socket,x,y,(unsigned)size,(unsigned)size);
        if(e->size!=size)XMoveResizeWindow(t->d,e->client,0,0,(unsigned)size,(unsigned)size);
        e->x=x;e->y=y;e->size=size;
    }
    if(!e->shown&&e->mapped){XMapRaised(t->d,e->socket);e->shown=true;}
    if(!e->mapped&&e->shown){XUnmapWindow(t->d,e->socket);e->shown=false;}
}
static inline void pt_begin(PtTray *t,Window parent){
    for(int i=0;i<PT_LIMIT;i++)if(t->entries[i].parent==parent)t->entries[i].seen=false;
}
static inline void pt_end(PtTray *t,Window parent){
    for(int i=0;i<PT_LIMIT;i++)if(t->entries[i].serial&&t->entries[i].parent==parent&&!t->entries[i].seen)pt_park(t,&t->entries[i]);
}
static inline void pt_remove(PtTray *t,PtEntry *e,bool destroyed){
    if(e->socket){
        if(!destroyed){
            Window root,parent,*children=NULL;unsigned n=0;
            if(XQueryTree(t->d,e->client,&root,&parent,&children,&n)&&parent==e->socket)
                XReparentWindow(t->d,e->client,t->root,0,0);
            if(children)XFree(children);
            XRemoveFromSaveSet(t->d,e->client);
        }
        XDestroyWindow(t->d,e->socket);XFreeColormap(t->d,e->colormap);
    }
    memset(e,0,sizeof *e);t->changed=true;
}
static inline void pt_stop(PtTray *t){
    if(!t->d)return;
    for(int i=0;i<PT_LIMIT;i++)if(t->entries[i].serial&&t->entries[i].socket)pt_remove(t,&t->entries[i],false);
    if(t->manager){
        if(XGetSelectionOwner(t->d,t->selection)==t->manager)XSetSelectionOwner(t->d,t->selection,None,CurrentTime);
        XDestroyWindow(t->d,t->manager);t->manager=None;
    }
}
static inline bool pt_event(PtTray *t,XEvent *x){
    if(!t->manager)return false;
    if(x->type==SelectionClear&&x->xselectionclear.selection==t->selection&&x->xselectionclear.window==t->manager){pt_stop(t);return true;}
    Window w=x->xany.window;
    if(x->type==DestroyNotify)w=x->xdestroywindow.window;
    else if(x->type==ReparentNotify)w=x->xreparent.window;
    else if(x->type==ConfigureRequest)w=x->xconfigurerequest.window;
    else if(x->type==MapRequest)w=x->xmaprequest.window;
    else if(x->type==ConfigureNotify)w=x->xconfigure.window;
    else if(x->type==UnmapNotify)w=x->xunmap.window;
    else if(x->type==MapNotify)w=x->xmap.window;
    PtEntry *e=pt_window(t,w);
    if(!e)return w==t->manager;
    if(x->type==DestroyNotify&&w==e->client){pt_remove(t,e,true);return true;}
    if(x->type==ReparentNotify&&w==e->client&&x->xreparent.parent!=e->socket){pt_remove(t,e,false);return true;}
    if(x->type==PropertyNotify&&w==e->client){
        if(x->xproperty.atom==t->info){
            bool mapped=pt_mapped(t,w);if(mapped!=e->mapped){e->mapped=mapped;t->changed=true;}
            if(mapped)XMapWindow(t->d,w);else XUnmapWindow(t->d,w);
        }else if(x->xproperty.atom==XA_WM_NAME){pt_name(t,e,false);t->changed=true;}
    }
    if(x->type==ConfigureRequest&&w==e->client)XMoveResizeWindow(t->d,w,0,0,(unsigned)e->size,(unsigned)e->size);
    if(x->type==MapRequest&&w==e->client&&e->mapped)XMapWindow(t->d,w);
    return true;
}
#endif
