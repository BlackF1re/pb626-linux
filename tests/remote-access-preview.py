#!/usr/bin/env python3
"""Render only the remote-access navigation and explicit RDP fixture states.
The test harness uses the original Kaarne draw routines. No synthetic pixels.
"""
import sys
from pathlib import Path
p=Path(sys.argv[1])/"tests/export-shell.c"
s=p.read_text()
anchor="        for(int theme=0;theme<3;theme++){"
assert s.count(anchor)==1
body=r'''
        s->theme=0;apply_theme(s);s->quick=0;s->view=NETWORK_SETTINGS;
        s->app_page=0;body(s);panels(s);
        int last=body_page_max;
        for(int j=0;j<=last;j++){s->app_page=j;body(s);review_snapshot(s,"01-network",j);}
        const char *ids[]={"pb626.remote-access","pb626.ssh","pb626.rdp","pb626.rdp","pb626.rdp","pb626.rdp"};
        const char *names[]={"02-remote-access","03-ssh","04-rdp-off","05-rdp-on","06-rdp-no-pin","07-rdp-blocked"};
        const char *states[]={"",
          "value\tenabled\t1\nvalue\tstatus\tАктивен\n",
          "value\tenabled\t0\nvalue\tstatus\tВыключен\nvalue\taddress\t—\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t1\nvalue\tstatus\tАктивен\nvalue\taddress\t192.168.1.42:3389\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t0\nvalue\tstatus\tВыключен\nvalue\taddress\t—\nvalue\tlogin\treader\nvalue\tauth\tНастрой PIN блокировки\nvalue\tduration\t30 мин или до сна\n",
          "value\tenabled\t1\nvalue\tstatus\tВход заблокирован\nvalue\taddress\t192.168.1.42:3389\nvalue\tlogin\treader\nvalue\tauth\tPIN блокировки\nvalue\tduration\t30 мин или до сна\n"};
        for(int k=0;k<6;k++){
            int idx=ks_find(catalog,ids[k]);assert(idx>=0);
            KsPage *p=catalog->pages[idx];catalog->current=idx;
            if(k)assert(ks_state(p,states[k],strlen(states[k])));
            s->view=EXT_SETTINGS_VIEW;s->app_page=0;s->damage=(KuRect){0};body(s);panels(s);
            int last=body_page_max;
            for(int j=0;j<=last;j++){
                s->app_page=j;body(s);audit_targets(s,names[k],s->targets,s->target_count,s->w,s->body_h);
                review_snapshot(s,names[k],j);
            }
        }
        XCloseDisplay(s->d);return 0;
'''
s=s.replace(anchor,"{\n"+body+"\n}\n"+anchor)
p.write_text(s)
