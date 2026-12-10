/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-sni.h"
#include <assert.h>
int main(void){
    const guint8 pixels[]={255,255,255,255,255,0,0,0,0,255,255,255,128,255,0,0};
    GVariantBuilder b;g_variant_builder_init(&b,G_VARIANT_TYPE("a(iiay)"));
    g_variant_builder_add(&b,"(ii@ay)",2,2,g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE,pixels,sizeof pixels,1));
    GVariant *v=g_variant_ref_sink(g_variant_builder_end(&b));unsigned char out[PT_ICON*PT_ICON];
    assert(ps_pixels(v,out));assert(out[0]==255);assert(out[PT_ICON-1]==240);
    assert((out[(PT_ICON-1)*PT_ICON]>>4)==0);assert((out[PT_ICON*PT_ICON-1]>>4)==8);
    g_variant_unref(v);
    PtTray tray={0};PsHost host={0};ps_start(&host,&tray);
    for(int i=0;i<100&&!host.owned;i++){struct pollfd p={-1,0,0};ps_poll(&host,&p,1,50);ps_dispatch(&host);}
    assert(host.owned);
    GVariant *list=g_variant_ref_sink(ps_items(&host));assert(g_variant_n_children(list)==0);g_variant_unref(list);
    ps_activate(&host,NULL,1,0,0);ps_stop(&host);
    puts("SNI pixel conversion and session-bus watcher passed");return 0;
}
