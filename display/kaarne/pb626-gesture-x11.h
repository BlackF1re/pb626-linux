/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_GESTURE_X11_H
#define PB626_GESTURE_X11_H
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <stdint.h>
#include "pb626-gesture.h"
static inline bool pg_touch_tag(Display *d,Window w,Time time){
    Atom tag=XInternAtom(d,"_PB626_TOUCH_BEGIN",True),type;int format;
    unsigned long count,rest;unsigned char *data=NULL;bool touch=false;
    if(tag!=None&&XGetWindowProperty(d,w,tag,0,1,True,XA_CARDINAL,&type,&format,&count,&rest,&data)==Success&&
       type==XA_CARDINAL&&format==32&&count==1)
        touch=(uint32_t)*(unsigned long *)data==(uint32_t)time;
    if(data)XFree(data);
    return touch;
}
#endif
