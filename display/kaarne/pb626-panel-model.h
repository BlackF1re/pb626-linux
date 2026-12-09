/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_PANEL_MODEL_H
#define PB626_PANEL_MODEL_H
#include <stdbool.h>
#include <string.h>
enum { PN_LIMIT=6, PN_ITEMS=24, PN_NAME=80 };
enum { PN_HOME, PN_APPS, PN_WINDOWS, PN_KEYBOARD, PN_TABS, PN_SETTINGS,
    PN_QUICK, PN_POWER, PN_REFRESH, PN_SPACER, PN_TRAY, PN_WIDGET_FIRST,
    PN_COUNT=PN_WIDGET_FIRST+W_COUNT };
enum { PN_TAP_NONE, PN_TAP_QUICK, PN_TAP_HOME, PN_TAP_APPS, PN_TAP_WINDOWS, PN_TAP_SETTINGS, PN_TAP_COUNT };
typedef struct {
    char name[PN_NAME];
    int enabled,edge,thick,tap,hold,count;
    int items[PN_ITEMS];
} PanelSpec;
typedef struct { int count; PanelSpec panels[PN_LIMIT]; } PanelModel;
static inline bool pn_item_valid(int id){return id>=0&&id<PN_COUNT;}
static inline bool pn_spec_valid(const PanelSpec *p){
    if(!p->name[0]||!memchr(p->name,0,sizeof p->name)||p->enabled<0||p->enabled>1||
       p->edge<0||p->edge>3||p->thick<24||p->thick>144||p->tap<0||p->tap>=PN_TAP_COUNT||
       p->hold<300||p->hold>5000||p->count<0||p->count>PN_ITEMS)return false;
    for(int i=0;i<p->count;i++){
        if(!pn_item_valid(p->items[i]))return false;
        for(int j=0;j<i;j++)if(p->items[i]==p->items[j])return false;
    }
    return true;
}
static inline int pn_find(const PanelSpec *p,int id){
    for(int i=0;i<p->count;i++)if(p->items[i]==id)return i;
    return -1;
}
static inline bool pn_toggle(PanelSpec *p,int id){
    if(!pn_item_valid(id))return false;
    int i=pn_find(p,id);
    if(i>=0){memmove(p->items+i,p->items+i+1,(size_t)(p->count-i-1)*sizeof p->items[0]);p->count--;return true;}
    if(p->count>=PN_ITEMS)return false;
    p->items[p->count++]=id;return true;
}
static inline bool pn_swap(PanelSpec *p,int a,int b){
    if(a<0||b<0||a>=p->count||b>=p->count)return false;
    int tmp=p->items[a];p->items[a]=p->items[b];p->items[b]=tmp;return true;
}
#endif
