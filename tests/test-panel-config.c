/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "shell.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void){
    char dir[]="/tmp/pb626-panel-test-XXXXXX";assert(mkdtemp(dir));assert(!setenv("XDG_CONFIG_HOME",dir,1));
    Shell *s=calloc(1,sizeof *s),*t=calloc(1,sizeof *t);assert(s&&t);
    config_load(s);assert(!s->panel_model_active);
    assert(s->status_order[0]==PSO_CLOCK);
    int migrated[PSO_COUNT];assert(pso_parse(migrated,"4 5 6 7 3 2 1 0"));
    assert(migrated[PSO_SSH]==PSO_SSH&&migrated[PSO_RDP]==PSO_RDP);
    assert(pso_parse(migrated,"4 5 6 7 3 2 1 0 8 9 10 11 12 13 14 15"));
    assert(migrated[PSO_SSH]==PSO_SSH&&migrated[PSO_RDP]==PSO_RDP);
    s->panel_model_active=true;s->panel_model.count=1;
    PanelSpec *p=&s->panel_model.panels[0];*p=(PanelSpec){.name="Mixed test",.enabled=1,.edge=3,.thick=80,.hold=750};
    assert(pn_toggle(p,PN_HOME)&&pn_toggle(p,PN_TABS)&&pn_external_toggle(p,"x:0123456789abcdef"));
    p->weights[PN_HOME]=3;assert(pn_spec_valid(p));s->status_order_custom=true;
    int slots[PN_ITEMS]={0};pn_extents(p,600,80,slots);
    assert(slots[0]==257&&slots[1]==257&&slots[2]==86);
    p->weights[PN_HOME]=0;pn_extents(p,600,80,slots);
    assert(slots[0]==80&&slots[1]==440&&slots[2]==80);p->weights[PN_HOME]=3;
    memcpy(s->status_pins[0],"s:fedcba9876543210",19);
    int first=s->status_order[0];s->status_order[0]=s->status_order[7];s->status_order[7]=first;
    assert(config_save(s));config_load(t);
    assert(t->panel_model_active&&t->panel_model.count==1&&pn_spec_valid(&t->panel_model.panels[0]));
    assert(!strcmp(t->panel_model.panels[0].name,p->name));
    assert(pn_external_find(&t->panel_model.panels[0],"x:0123456789abcdef")>=0);
    assert(t->panel_model.panels[0].weights[PN_HOME]==3&&!strcmp(t->status_pins[0],"s:fedcba9876543210"));
    assert(t->status_order_custom&&!memcmp(t->status_order,s->status_order,sizeof s->status_order));
    FILE *f=fopen(s->config,"a");assert(f);fputs("panel_external=0 0 x:0123456789abcdef\n",f);assert(!fclose(f));
    config_load(t);assert(!t->panel_model_active);
    assert(config_reset_visual(t,PANELS)&&!t->panel_model_active);
    assert(config_reset_visual(t,STATUS_LABEL_SETTINGS)&&!t->status_order_custom&&t->status_order[0]==PSO_CLOCK);
    unlink(s->config);char path[512];snprintf(path,sizeof path,"%s/kaarne",dir);rmdir(path);rmdir(dir);
    free(s);free(t);puts("Panel and status layout persistence passed");return 0;
}
