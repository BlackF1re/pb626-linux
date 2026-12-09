/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "pb626-dbusmenu.h"
#include "pb626-panel-provider.h"
#include <assert.h>
static GVariant *node(int id,const char *label,bool enabled,bool visible,bool submenu){
    GVariantBuilder props,kids;g_variant_builder_init(&props,G_VARIANT_TYPE_VARDICT);g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
    g_variant_builder_add(&props,"{sv}","label",g_variant_new_string(label));
    g_variant_builder_add(&props,"{sv}","enabled",g_variant_new_boolean(enabled));
    g_variant_builder_add(&props,"{sv}","visible",g_variant_new_boolean(visible));
    if(submenu)g_variant_builder_add(&props,"{sv}","children-display",g_variant_new_string("submenu"));
    return g_variant_new("(i@a{sv}@av)",id,g_variant_builder_end(&props),g_variant_builder_end(&kids));
}
int main(void){
    PmMenu menu={0};GVariantBuilder props,kids;g_variant_builder_init(&props,G_VARIANT_TYPE_VARDICT);g_variant_builder_init(&kids,G_VARIANT_TYPE("av"));
    g_variant_builder_add(&kids,"v",node(1,"_Open",true,true,false));
    g_variant_builder_add(&kids,"v",node(2,"Sub__menu",false,true,true));
    g_variant_builder_add(&kids,"v",node(3,"Hidden",true,false,false));
    GVariant *root=g_variant_ref_sink(g_variant_new("(i@a{sv}@av)",0,g_variant_builder_end(&props),g_variant_builder_end(&kids)));
    assert(pm_decode(&menu,root)&&menu.count==2&&!strcmp(menu.items[0].label,"Open")&&menu.items[0].enabled);
    assert(menu.items[1].submenu&&!menu.items[1].enabled&&!strcmp(menu.items[1].label,"Sub_menu"));g_variant_unref(root);
    assert(pw_identity_valid("org.example.Sensor","weather")&&!pw_identity_valid(":1.23","weather")&&!pw_identity_valid("org.example.Sensor","bad/id"));
    assert(pw_text_valid("Temperature",PT_LABEL)&&!pw_text_valid("bad\nline",PT_LABEL));
    puts("DBusMenu decoding and widget protocol validation passed");return 0;
}
