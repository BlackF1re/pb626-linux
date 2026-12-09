/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PB626_PANEL_MODEL_H
#define PB626_PANEL_MODEL_H
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
enum { PSO_BATTERY, PSO_WIFI, PSO_LIGHT, PSO_TOUCH, PSO_CLOCK, PSO_DATE, PSO_SPACER, PSO_TRAY, PSO_BASE, PSO_PIN_END=PSO_BASE+8, PSO_SSH=PSO_PIN_END, PSO_RDP, PSO_COUNT };
static inline void pso_defaults(int order[PSO_COUNT]){
    const int defaults[]={PSO_CLOCK,PSO_DATE,PSO_SPACER,PSO_TRAY,PSO_TOUCH,PSO_LIGHT,PSO_WIFI,PSO_BATTERY};
    memcpy(order,defaults,sizeof defaults);
    for(int i=PSO_BASE;i<PSO_COUNT;i++)order[i]=i;
}
static inline bool pso_parse(int order[PSO_COUNT],const char *line){
    int next[PSO_COUNT];unsigned seen=0;char *end;
    int i=0;
    for(;i<PSO_COUNT;i++){
        if(!line[strspn(line," \t\r\n")])break;
        long v=strtol(line,&end,10);
        if(end==line||v<0||v>=PSO_COUNT||(seen&(1u<<v)))return false;
        if(*end&&*end!=' '&&*end!='\t'&&*end!='\n'&&*end!='\r')return false;
        next[i]=(int)v;seen|=1u<<v;line=end;
    }
    if(line[strspn(line," \t\r\n")]||(i!=PSO_COUNT&&i!=PSO_PIN_END&&i!=PSO_BASE)||seen!=(1u<<i)-1)return false;
    for(;i<PSO_COUNT;i++)next[i]=i;
    memcpy(order,next,sizeof next);return true;
}
enum { PN_LIMIT=6, PN_ITEMS=24, PN_NAME=80, PN_EXTERNAL_LIMIT=8, PN_KEY=24 };
enum { PN_HOME, PN_APPS, PN_WINDOWS, PN_KEYBOARD, PN_TABS, PN_SETTINGS,
    PN_QUICK, PN_POWER, PN_REFRESH, PN_SPACER, PN_TRAY, PN_WIDGET_FIRST,
    PN_EXTERNAL_FIRST=PN_WIDGET_FIRST+W_COUNT, PN_COUNT=PN_EXTERNAL_FIRST+PN_EXTERNAL_LIMIT };
enum { PN_TAP_NONE, PN_TAP_QUICK, PN_TAP_HOME, PN_TAP_APPS, PN_TAP_WINDOWS, PN_TAP_SETTINGS, PN_TAP_COUNT };
typedef struct {
    char name[PN_NAME];
    int enabled,edge,thick,tap,hold,count;
    int items[PN_ITEMS];
    unsigned char weights[PN_COUNT]; /* zero = automatic, 1..4 = relative size */
    char external[PN_EXTERNAL_LIMIT][PN_KEY];
} PanelSpec;
typedef struct { int count; PanelSpec panels[PN_LIMIT]; } PanelModel;
static inline bool pn_item_valid(int id){return id>=0&&id<PN_COUNT;}
static inline bool pn_key_valid(const char *key){
    if(!key||strlen(key)!=18||(key[0]!='x'&&key[0]!='s'&&key[0]!='w')||key[1]!=':')return false;
    for(int i=2;i<18;i++)if(!((key[i]>='0'&&key[i]<='9')||(key[i]>='a'&&key[i]<='f')))return false;
    return true;
}
static inline bool pn_shape_valid(const PanelSpec *p){
    if(!p->name[0]||!memchr(p->name,0,sizeof p->name)||p->enabled<0||p->enabled>1||
       p->edge<0||p->edge>3||p->thick<24||p->thick>144||p->tap<0||p->tap>=PN_TAP_COUNT||
       p->hold<300||p->hold>5000||p->count<0||p->count>PN_ITEMS)return false;
    for(int i=0;i<PN_COUNT;i++)if(p->weights[i]>4)return false;
    for(int i=0;i<p->count;i++){
        if(!pn_item_valid(p->items[i]))return false;
        for(int j=0;j<i;j++)if(p->items[i]==p->items[j])return false;
    }
    return true;
}
static inline bool pn_spec_valid(const PanelSpec *p){
    if(!pn_shape_valid(p))return false;
    for(int i=0;i<p->count;i++)if(p->items[i]>=PN_EXTERNAL_FIRST){
        const char *key=p->external[p->items[i]-PN_EXTERNAL_FIRST];
        if(!memchr(key,0,PN_KEY)||!pn_key_valid(key))return false;
        for(int j=0;j<i;j++)if(p->items[j]>=PN_EXTERNAL_FIRST&&
            !strcmp(key,p->external[p->items[j]-PN_EXTERNAL_FIRST]))return false;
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
    if(i>=0){memmove(p->items+i,p->items+i+1,(size_t)(p->count-i-1)*sizeof p->items[0]);p->count--;p->weights[id]=0;if(id>=PN_EXTERNAL_FIRST)memset(p->external[id-PN_EXTERNAL_FIRST],0,PN_KEY);return true;}
    if(p->count>=PN_ITEMS)return false;
    p->items[p->count++]=id;return true;
}
static inline int pn_external_find(const PanelSpec *p,const char *key){
    for(int i=0;i<p->count;i++)if(p->items[i]>=PN_EXTERNAL_FIRST&&!strcmp(p->external[p->items[i]-PN_EXTERNAL_FIRST],key))return p->items[i];
    return -1;
}
static inline bool pn_external_toggle(PanelSpec *p,const char *key){
    if(!pn_key_valid(key))return false;
    int id=pn_external_find(p,key);
    if(id>=0)return pn_toggle(p,id);
    for(id=PN_EXTERNAL_FIRST;id<PN_COUNT;id++)if(pn_find(p,id)<0){
        if(!pn_toggle(p,id))return false;
        memcpy(p->external[id-PN_EXTERNAL_FIRST],key,strlen(key)+1);return true;
    }
    return false;
}
static inline bool pn_weighted(const PanelSpec *p){for(int i=0;i<p->count;i++)if(p->weights[p->items[i]])return true;return false;}
static inline int pn_weight(const PanelSpec *p,int id){return p->weights[id]?p->weights[id]:(id==PN_TABS||id==PN_TRAY||id==PN_SPACER?3:1);}
static inline int pso_pin_find(char keys[8][PN_KEY],const char *key){for(int i=0;i<8;i++)if(keys[i][0]&&!strcmp(keys[i],key))return i;return -1;}
static inline bool pn_swap(PanelSpec *p,int a,int b){
    if(a<0||b<0||a>=p->count||b>=p->count)return false;
    int tmp=p->items[a];p->items[a]=p->items[b];p->items[b]=tmp;return true;
}
/* Same slot geometry in the live dock and its editable preview. */
static inline void pn_extents(const PanelSpec *p,int length,int thick,int out[PN_ITEMS]){
    int flex=0,normal=0,used=0,fi=0,weights=0,prior=0;
    bool weighted=pn_weighted(p);
    for(int i=0;i<p->count;i++){
        int id=p->items[i];
        if(id==PN_TABS||id==PN_SPACER||id==PN_TRAY)flex++;else normal++;
        if(weighted)weights+=pn_weight(p,id);
    }
    int fixed=length/(p->count?p->count:1);
    if(flex&&fixed>(thick>64?thick:64))fixed=thick>64?thick:64;
    int remaining=length-fixed*normal;
    for(int i=0;i<p->count;i++){
        int id=p->items[i],extent=fixed;
        if(id==PN_TABS||id==PN_SPACER||id==PN_TRAY){extent=remaining*(fi+1)/flex-remaining*fi/flex;fi++;}
        if(weighted){int w=pn_weight(p,id);extent=length*(prior+w)/weights-length*prior/weights;prior+=w;}
        if(i==p->count-1)extent=length-used;
        out[i]=extent;used+=extent;
    }
}
#endif
