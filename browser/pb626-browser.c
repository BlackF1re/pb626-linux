/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>

#define MAX_TABS 32
#define MAX_LIVE 2
#define MAX_RECORDS 200

typedef struct {
    GtkWidget *page, *label;
    WebKitWebView *view;
    WebKitWebViewSessionState *session;
    char *uri, *title;
    double zoom;
} Tab;
static GtkApplication *app;
static GtkWidget *win, *tabs, *address, *status, *back, *forward;
static WebKitWebContext *context;
static GKeyFile *records;
static char *record_path;
static gboolean reduce_motion;
static unsigned downloads;

static void msg(const char *s) { gtk_label_set_text(GTK_LABEL(status),s); }
static gboolean web_uri(const char *s) {
    if (!s) return FALSE;
    GUri *u=g_uri_parse(s,G_URI_FLAGS_NONE,NULL);
    if (!u) return FALSE;
    const char *scheme=g_uri_get_scheme(u), *host=g_uri_get_host(u);
    gboolean ok=scheme && host && *host &&
        (!g_ascii_strcasecmp(scheme,"http") || !g_ascii_strcasecmp(scheme,"https"));
    g_uri_unref(u); return ok;
}
static char *resolve(const char *input) {
    char *s=g_strdup(input); g_strstrip(s);
    if (!*s || !strcmp(s,"about:blank")) { g_free(s); return g_strdup("about:blank"); }
    if (web_uri(s)) return s;
    if (strstr(s,"://") || !g_ascii_strncasecmp(s,"javascript:",11) ||
        !g_ascii_strncasecmp(s,"data:",5) || !g_ascii_strncasecmp(s,"file:",5)) {
        g_free(s); return NULL;
    }
    if (!strpbrk(s," \t\r\n") && (strchr(s,'.') ||
        g_str_has_prefix(s,"localhost") || s[0]=='[')) {
        char *u=g_strconcat("https://",s,NULL);
        if (web_uri(u)) { g_free(s); return u; } g_free(u);
    }
    char *q=g_uri_escape_string(s,NULL,FALSE);
    char *u=g_strconcat("https://duckduckgo.com/?q=",q,NULL);
    g_free(s); g_free(q); return u;
}
static int self_test(void) {
    const char *in[]={""," example.org ","https://example.org/a","two words",
        "JavaScript:alert(1)","file:///etc/passwd","https://","localhost:8080"};
    const char *out[]={"about:blank","https://example.org","https://example.org/a",
        "https://duckduckgo.com/?q=two%20words",NULL,NULL,NULL,"https://localhost:8080"};
    for (guint i=0;i<G_N_ELEMENTS(in);i++) {
        char *s=resolve(in[i]);
        if (g_strcmp0(s,out[i])) { g_printerr("Address test %u failed\n",i); g_free(s); return 1; }
        g_free(s);
    }
    return 0;
}
static Tab *tab_at(int i) {
    GtkWidget *p=gtk_notebook_get_nth_page(GTK_NOTEBOOK(tabs),i);
    return p?g_object_get_data(G_OBJECT(p),"tab"):NULL;
}
static Tab *active(void) { return tab_at(gtk_notebook_get_current_page(GTK_NOTEBOOK(tabs))); }
static int count(void) { return gtk_notebook_get_n_pages(GTK_NOTEBOOK(tabs)); }
static int live(void) {
    int n=0; for(int i=0;i<count();i++) if(tab_at(i)->view) n++; return n;
}
static void free_tab(gpointer p) {
    Tab *t=p;
    if(t->session) webkit_web_view_session_state_unref(t->session);
    g_free(t->uri); g_free(t->title); g_free(t);
}
static void save_records(void) {
    gsize n=0; char *s=g_key_file_to_data(records,&n,NULL);
    GError *e=NULL;
    if(!g_file_set_contents_full(record_path,s,n,G_FILE_SET_CONTENTS_CONSISTENT,0600,&e)) {
        msg(e->message); g_error_free(e);
    }
    g_free(s);
}
static void remember(const char *key,const char *uri) {
    if(!web_uri(uri)) return;
    gsize n=0; char **old=g_key_file_get_string_list(records,"Browser",key,&n,NULL);
    GPtrArray *list=g_ptr_array_new(); g_ptr_array_add(list,(gpointer)uri);
    for(gsize i=0;i<n && list->len<MAX_RECORDS;i++)
        if(web_uri(old[i]) && strcmp(old[i],uri)) g_ptr_array_add(list,old[i]);
    g_key_file_set_string_list(records,"Browser",key,(const char *const *)list->pdata,list->len);
    save_records(); g_ptr_array_unref(list); g_strfreev(old);
}
static void refresh(Tab *t,gboolean force) {
    if(t->view) {
        const char *u=webkit_web_view_get_uri(t->view), *s=webkit_web_view_get_title(t->view);
        if(u) { g_free(t->uri); t->uri=g_strdup(u); }
        if(s && *s) { g_free(t->title); t->title=g_strdup(s); }
    }
    const char *s=t->title?t->title:(t->uri?t->uri:"New tab");
    char *caption=t->view?g_strdup(s):g_strdup_printf("[sleep] %s",s);
    gtk_label_set_text(GTK_LABEL(t->label),caption); g_free(caption);
    if(t==active() || force) {
        if(force || !gtk_widget_has_focus(address))
            gtk_entry_set_text(GTK_ENTRY(address),t->uri?t->uri:"");
        gtk_widget_set_sensitive(back,t->view && webkit_web_view_can_go_back(t->view));
        gtk_widget_set_sensitive(forward,t->view && webkit_web_view_can_go_forward(t->view));
        gtk_window_set_title(GTK_WINDOW(win),s);
    }
}
static void changed(WebKitWebView *v,GParamSpec *p,Tab *t) { (void)v;(void)p;refresh(t,FALSE); }
static void loaded(WebKitWebView *v,WebKitLoadEvent e,Tab *t) {
    refresh(t,FALSE);
    if(e==WEBKIT_LOAD_COMMITTED) remember("History",webkit_web_view_get_uri(v));
    if(t==active() && e==WEBKIT_LOAD_STARTED) msg("Loading...");
    if(t==active() && e==WEBKIT_LOAD_COMMITTED) {
        const char *u=webkit_web_view_get_uri(v);
        msg(u && g_str_has_prefix(u,"http://")?"HTTP: not encrypted":"");
    }
}
static gboolean failed(WebKitWebView *v,WebKitLoadEvent event,const char *uri,GError *e,Tab *t) {
    (void)v;(void)event;(void)uri; if(t==active())msg(e->message); return FALSE;
}
static gboolean tls_failed(WebKitWebView *v,const char *uri,GTlsCertificate *c,GTlsCertificateFlags f,Tab *t) {
    (void)v;(void)uri;(void)c;(void)f;
    if(t==active())msg("TLS certificate rejected. Check the system clock.");
    return FALSE;
}
static void terminated(WebKitWebView *v,WebKitWebProcessTerminationReason reason,Tab *t) {
    (void)v;(void)reason;if(t==active())msg("Web process stopped. Reload to retry.");
}
static void apply_motion(Tab *t) {
    if(!t->view)return;
    WebKitUserContentManager *m=webkit_web_view_get_user_content_manager(t->view);
    webkit_user_content_manager_remove_all_style_sheets(m);
    if(reduce_motion) {
        WebKitUserStyleSheet *s=webkit_user_style_sheet_new(
            "* {scroll-behavior:auto!important;animation-duration:0.01ms!important;"
            "animation-iteration-count:1!important;transition-duration:0.01ms!important;}",
            WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,WEBKIT_USER_STYLE_LEVEL_USER,NULL,NULL);
        webkit_user_content_manager_add_style_sheet(m,s);
        webkit_user_style_sheet_unref(s);
    }
}
static Tab *new_tab(const char *uri,WebKitWebView *related);
static void close_tab(Tab *t);
static void ready(WebKitWebView *v,Tab *t) {
    gtk_widget_show(GTK_WIDGET(v));
    gtk_notebook_set_current_page(GTK_NOTEBOOK(tabs),gtk_notebook_page_num(GTK_NOTEBOOK(tabs),t->page));
}
static GtkWidget *popup(WebKitWebView *v,WebKitNavigationAction *a,Tab *t) {
    (void)a;(void)t; Tab *p=new_tab("about:blank",v);
    return p?GTK_WIDGET(p->view):NULL;
}
static void close_requested(WebKitWebView *v,Tab *t) {(void)v;close_tab(t);}
static void setup(Tab *t,WebKitWebView *related) {
    t->view=WEBKIT_WEB_VIEW(related?webkit_web_view_new_with_related_view(related):
        webkit_web_view_new_with_context(context));
    WebKitSettings *s=webkit_web_view_get_settings(t->view);
    webkit_settings_set_hardware_acceleration_policy(s,WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER);
    webkit_settings_set_enable_smooth_scrolling(s,FALSE);
    webkit_settings_set_enable_page_cache(s,FALSE);
    webkit_settings_set_media_playback_requires_user_gesture(s,TRUE);
    webkit_settings_set_javascript_can_open_windows_automatically(s,FALSE);
    webkit_settings_set_enable_site_specific_quirks(s,TRUE);
    webkit_web_view_set_zoom_level(t->view,t->zoom);
    apply_motion(t);
    g_signal_connect(t->view,"notify::title",G_CALLBACK(changed),t);
    g_signal_connect(t->view,"notify::uri",G_CALLBACK(changed),t);
    g_signal_connect(t->view,"load-changed",G_CALLBACK(loaded),t);
    g_signal_connect(t->view,"load-failed",G_CALLBACK(failed),t);
    g_signal_connect(t->view,"load-failed-with-tls-errors",G_CALLBACK(tls_failed),t);
    g_signal_connect(t->view,"web-process-terminated",G_CALLBACK(terminated),t);
    g_signal_connect(t->view,"create",G_CALLBACK(popup),t);
    g_signal_connect(t->view,"close",G_CALLBACK(close_requested),t);
    gtk_box_pack_start(GTK_BOX(t->page),GTK_WIDGET(t->view),TRUE,TRUE,0);
    if(related)g_signal_connect(t->view,"ready-to-show",G_CALLBACK(ready),t);
    else gtk_widget_show(GTK_WIDGET(t->view));
}
static gboolean has_room(void) {
    if(live()<MAX_LIVE)return TRUE;
    msg("Two live tabs maximum. Use Menu > Unload background tabs, or close one.");
    return FALSE;
}
static void unload(Tab *t) {
    if(!t->view)return;
    refresh(t,FALSE);
    if(t->session)webkit_web_view_session_state_unref(t->session);
    t->session=webkit_web_view_get_session_state(t->view);
    t->zoom=webkit_web_view_get_zoom_level(t->view);
    GtkWidget *v=GTK_WIDGET(t->view);t->view=NULL;
    g_signal_handlers_disconnect_by_data(v,t);gtk_widget_destroy(v);
    refresh(t,FALSE);
}
static gboolean restore(Tab *t) {
    if(t->view)return TRUE;
    if(!has_room())return FALSE;
    setup(t,NULL);
    if(t->session) {
        webkit_web_view_restore_session_state(t->view,t->session);
        WebKitBackForwardListItem *item=webkit_back_forward_list_get_current_item(webkit_web_view_get_back_forward_list(t->view));
        webkit_web_view_session_state_unref(t->session);t->session=NULL;
        if(item) {webkit_web_view_go_to_back_forward_list_item(t->view,item);return TRUE;}
    }
    webkit_web_view_load_uri(t->view,t->uri?t->uri:"about:blank");return TRUE;
}
static void switched(GtkNotebook *n,GtkWidget *p,guint i,gpointer data) {
    (void)n;(void)i;(void)data;Tab *t=g_object_get_data(G_OBJECT(p),"tab");
    if(t){refresh(t,TRUE);msg(t->view?"":"Tab unloaded. Tap Reload to restore.");}
}
static Tab *new_tab(const char *uri,WebKitWebView *related) {
    if(count()>=MAX_TABS){msg("Tab limit reached.");return NULL;}
    if(!has_room())return NULL;
    Tab *t=g_new0(Tab,1);t->uri=g_strdup(uri);t->zoom=1;
    t->page=gtk_box_new(GTK_ORIENTATION_VERTICAL,0);t->label=gtk_label_new("New tab");
    gtk_label_set_max_width_chars(GTK_LABEL(t->label),14);
    gtk_label_set_ellipsize(GTK_LABEL(t->label),PANGO_ELLIPSIZE_END);
    g_object_set_data_full(G_OBJECT(t->page),"tab",t,free_tab);
    setup(t,related);
    gtk_widget_show(t->page);gtk_widget_show(t->label);
    int i=gtk_notebook_append_page(GTK_NOTEBOOK(tabs),t->page,t->label);
    if(!related){gtk_notebook_set_current_page(GTK_NOTEBOOK(tabs),i);webkit_web_view_load_uri(t->view,uri);}
    return t;
}
static void close_tab(Tab *t) {
    if(!t)return;
    if(t->view)g_signal_handlers_disconnect_by_data(t->view,t);
    int i=gtk_notebook_page_num(GTK_NOTEBOOK(tabs),t->page);
    if(i>=0)gtk_notebook_remove_page(GTK_NOTEBOOK(tabs),i);
    if(!count())new_tab("about:blank",NULL);
}
static void navigate(const char *uri) {
    Tab *t=active();
    if(!t){new_tab(uri,NULL);return;}
    if(!restore(t))return;
    gtk_widget_grab_focus(GTK_WIDGET(t->view));
    webkit_web_view_load_uri(t->view,uri);
}
static void entered(GtkEntry *e,gpointer data) {
    (void)data;char *u=resolve(gtk_entry_get_text(e));
    if(u){navigate(u);g_free(u);}else msg("Invalid or unsupported address.");
}
static void go(GtkButton *b,gpointer p){(void)b;(void)p;entered(GTK_ENTRY(address),NULL);}
static gboolean confirm(const char *s) {
    GtkWidget *d=gtk_message_dialog_new(GTK_WINDOW(win),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_OK_CANCEL,"%s",s);
    gboolean ok=gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_OK;gtk_widget_destroy(d);return ok;
}
static void list_records(const char *key) {
    gsize n=0;char **list=g_key_file_get_string_list(records,"Browser",key,&n,NULL);
    GtkWidget *d=gtk_dialog_new_with_buttons(key,GTK_WINDOW(win),GTK_DIALOG_MODAL,"Cancel",GTK_RESPONSE_CANCEL,"Open",GTK_RESPONSE_ACCEPT,NULL);
    gtk_window_set_default_size(GTK_WINDOW(d),440,460);
    GtkWidget *scroll=gtk_scrolled_window_new(NULL,NULL),*box=gtk_list_box_new();
    for(gsize i=0;i<n;i++){
        GtkWidget *l=gtk_label_new(list[i]);gtk_label_set_xalign(GTK_LABEL(l),0);
        gtk_label_set_ellipsize(GTK_LABEL(l),PANGO_ELLIPSIZE_END);
        gtk_widget_set_margin_top(l,10);gtk_widget_set_margin_bottom(l,10);
        gtk_container_add(GTK_CONTAINER(box),l);
    }
    gtk_container_add(GTK_CONTAINER(scroll),box);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))),scroll,TRUE,TRUE,0);
    gtk_widget_show_all(d);
    if(gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_ACCEPT){
        GtkListBoxRow *row=gtk_list_box_get_selected_row(GTK_LIST_BOX(box));
        int i=row?gtk_list_box_row_get_index(row):-1;
        if(i>=0 && (gsize)i<n && web_uri(list[i]))navigate(list[i]);
    }
    gtk_widget_destroy(d);g_strfreev(list);
}
static void find_text(void) {
    GtkWidget *d=gtk_dialog_new_with_buttons("Find on page",GTK_WINDOW(win),GTK_DIALOG_MODAL,
        "Cancel",GTK_RESPONSE_CANCEL,"Find",GTK_RESPONSE_ACCEPT,NULL);
    GtkWidget *e=gtk_entry_new();gtk_entry_set_activates_default(GTK_ENTRY(e),TRUE);
    gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_ACCEPT);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(d))),e);
    gtk_widget_show_all(d);
    if(gtk_dialog_run(GTK_DIALOG(d))==GTK_RESPONSE_ACCEPT){
        Tab *t=active();const char *q=gtk_entry_get_text(GTK_ENTRY(e));
        if(t && t->view){
            WebKitFindController *f=webkit_web_view_get_find_controller(t->view);
            if(*q)webkit_find_controller_search(f,q,WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE|WEBKIT_FIND_OPTIONS_WRAP_AROUND,1000);
            else webkit_find_controller_search_finish(f);
        }
    }
    gtk_widget_destroy(d);
}
static void command(GtkWidget *w,gpointer data) {
    (void)w;const char *cmd=data;Tab *t=active();
    if(!strcmp(cmd,"new")){
        if(new_tab("about:blank",NULL)){gtk_widget_grab_focus(address);gtk_editable_select_region(GTK_EDITABLE(address),0,-1);}
    }else if(!strcmp(cmd,"close")){if(!downloads || confirm("Downloads are running. Close tab anyway?"))close_tab(active());}
    else if(!strcmp(cmd,"History")||!strcmp(cmd,"Bookmarks"))list_records(cmd);
    else if(!strcmp(cmd,"bookmark")){if(t && web_uri(t->uri)){remember("Bookmarks",t->uri);msg("Bookmark saved.");}}
    else if(!strcmp(cmd,"motion")){
        reduce_motion=!reduce_motion;for(int i=0;i<count();i++)apply_motion(tab_at(i));
        msg(reduce_motion?"Reduced motion on":"Reduced motion off");
    }else if(!strcmp(cmd,"unload")){
        if(downloads){msg("Wait for downloads to finish.");return;}
        if(confirm("Unload background tabs? Unsaved forms and live page state may be lost."))
            for(int i=0;i<count();i++)if(tab_at(i)!=active())unload(tab_at(i));
    }else if(!strcmp(cmd,"reload")){
        if(t && !t->view)restore(t);
        else if(t && webkit_web_view_is_loading(t->view))webkit_web_view_stop_loading(t->view);
        else if(t)webkit_web_view_reload(t->view);
    }else if(t && t->view){
        if(!strcmp(cmd,"back"))webkit_web_view_go_back(t->view);
        else if(!strcmp(cmd,"forward"))webkit_web_view_go_forward(t->view);
        else if(!strcmp(cmd,"find"))find_text();
        else if(!strcmp(cmd,"find-next"))webkit_find_controller_search_next(webkit_web_view_get_find_controller(t->view));
        else if(!strcmp(cmd,"zoom-in")||!strcmp(cmd,"zoom-out")){
            double z=webkit_web_view_get_zoom_level(t->view);
            webkit_web_view_set_zoom_level(t->view,CLAMP(z+(!strcmp(cmd,"zoom-in")?0.1:-0.1),0.5,2.5));
        }else if(!strcmp(cmd,"page-up")||!strcmp(cmd,"page-down")){
            webkit_web_view_evaluate_javascript(t->view,!strcmp(cmd,"page-up")?
                "window.scrollBy({top:-innerHeight*0.85,behavior:'instant'})":
                "window.scrollBy({top:innerHeight*0.85,behavior:'instant'})",
                -1,"pb626-browser",NULL,NULL,NULL,NULL);
        }
    }
}
static GtkWidget *button(GtkWidget *bar,const char *name,const char *cmd){
    GtkWidget *b=gtk_button_new_with_label(name);gtk_widget_set_size_request(b,48,44);
    gtk_widget_set_tooltip_text(b,cmd);
    g_signal_connect(b,"clicked",G_CALLBACK(command),(gpointer)cmd);
    gtk_box_pack_start(GTK_BOX(bar),b,FALSE,FALSE,0);return b;
}
static void item(GtkWidget *menu,const char *name,const char *cmd){
    GtkWidget *i=gtk_menu_item_new_with_label(name);g_signal_connect(i,"activate",G_CALLBACK(command),(gpointer)cmd);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu),i);
}
static gboolean destination(WebKitDownload *d,const char *name,gpointer p){
    (void)p;GtkWidget *chooser=gtk_file_chooser_dialog_new("Save download",GTK_WINDOW(win),
        GTK_FILE_CHOOSER_ACTION_SAVE,"Cancel",GTK_RESPONSE_CANCEL,"Save",GTK_RESPONSE_ACCEPT,NULL);
    char *base=g_path_get_basename(name && *name?name:"download");
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(chooser),base);g_free(base);
    const char *folder=g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(chooser),folder?folder:g_get_home_dir());
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(chooser),TRUE);
    if(gtk_dialog_run(GTK_DIALOG(chooser))==GTK_RESPONSE_ACCEPT){
        char *dest=gtk_file_chooser_get_uri(GTK_FILE_CHOOSER(chooser));
        webkit_download_set_allow_overwrite(d,FALSE);
        if(dest){webkit_download_set_destination(d,dest);g_free(dest);}else webkit_download_cancel(d);
    }else webkit_download_cancel(d);
    gtk_widget_destroy(chooser);return TRUE;
}
static void dl_finished(WebKitDownload *d,gpointer p){
    (void)p;if(downloads)downloads--;
    if(win && !g_object_get_data(G_OBJECT(d),"failed"))msg("Download finished.");
}
static void dl_failed(WebKitDownload *d,GError *e,gpointer p){
    (void)p;g_object_set_data(G_OBJECT(d),"failed",GINT_TO_POINTER(1));if(win)msg(e->message);
}
static void dl_start(WebKitWebContext *c,WebKitDownload *d,gpointer p){
    (void)c;(void)p;downloads++;
    g_signal_connect(d,"decide-destination",G_CALLBACK(destination),NULL);
    g_signal_connect(d,"finished",G_CALLBACK(dl_finished),NULL);
    g_signal_connect(d,"failed",G_CALLBACK(dl_failed),NULL);
}
static gboolean window_delete(GtkWidget *w,GdkEvent *e,gpointer p){
    (void)w;(void)e;(void)p;return downloads && !confirm("Downloads are running. Quit anyway?");
}
static void make_window(void){
    win=gtk_application_window_new(app);
    gtk_window_set_default_size(GTK_WINDOW(win),758,850);
    g_signal_connect(win,"delete-event",G_CALLBACK(window_delete),NULL);
    GtkWidget *layout=gtk_box_new(GTK_ORIENTATION_VERTICAL,0);
    gtk_container_add(GTK_CONTAINER(win),layout);
    GtkWidget *top=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,2);
    address=gtk_entry_new();gtk_entry_set_placeholder_text(GTK_ENTRY(address),"Address or search");
    gtk_widget_set_size_request(address,100,46);gtk_box_pack_start(GTK_BOX(top),address,TRUE,TRUE,0);
    GtkWidget *g=gtk_button_new_with_label("Go");gtk_widget_set_size_request(g,56,44);
    g_signal_connect(g,"clicked",G_CALLBACK(go),NULL);g_signal_connect(address,"activate",G_CALLBACK(entered),NULL);
    gtk_box_pack_start(GTK_BOX(top),g,FALSE,FALSE,0);gtk_box_pack_start(GTK_BOX(layout),top,FALSE,FALSE,0);
    tabs=gtk_notebook_new();gtk_notebook_set_scrollable(GTK_NOTEBOOK(tabs),TRUE);
    gtk_box_pack_start(GTK_BOX(layout),tabs,TRUE,TRUE,0);
    status=gtk_label_new("");gtk_label_set_xalign(GTK_LABEL(status),0);
    gtk_label_set_ellipsize(GTK_LABEL(status),PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(layout),status,FALSE,FALSE,0);
    GtkWidget *bar=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,1);
    back=button(bar,"←","back");forward=button(bar,"→","forward");button(bar,"↻","reload");
    button(bar,"+","new");button(bar,"×","close");button(bar,"Pg↑","page-up");button(bar,"Pg↓","page-down");
    GtkWidget *menu=gtk_menu_new();
    item(menu,"Bookmarks","Bookmarks");item(menu,"Add bookmark","bookmark");item(menu,"History","History");
    item(menu,"Find on page","find");item(menu,"Find next","find-next");
    item(menu,"Zoom in","zoom-in");item(menu,"Zoom out","zoom-out");
    item(menu,"Reduce motion (toggle)","motion");item(menu,"Unload background tabs","unload");
    GtkWidget *mb=gtk_menu_button_new();gtk_button_set_label(GTK_BUTTON(mb),"Menu");
    gtk_widget_set_size_request(mb,70,44);gtk_menu_button_set_popup(GTK_MENU_BUTTON(mb),menu);
    gtk_widget_show_all(menu);gtk_box_pack_end(GTK_BOX(bar),mb,FALSE,FALSE,0);
    gtk_box_pack_end(GTK_BOX(layout),bar,FALSE,FALSE,0);
    g_signal_connect(tabs,"switch-page",G_CALLBACK(switched),NULL);
    gtk_widget_show_all(win);
    g_object_add_weak_pointer(G_OBJECT(win),(gpointer *)&win);
}
static void startup(GApplication *a,gpointer p){
    (void)a;(void)p;
    GtkSettings *gtk=gtk_settings_get_default();if(gtk)g_object_set(gtk,"gtk-enable-animations",FALSE,NULL);
    char *dir=g_build_filename(g_get_user_data_dir(),"pb626-browser",NULL);
    char *cache=g_build_filename(g_get_user_cache_dir(),"pb626-browser",NULL);
    if(g_mkdir_with_parents(dir,0700)||g_mkdir_with_parents(cache,0700))g_error("Cannot create browser profile");
    records=g_key_file_new();record_path=g_build_filename(dir,"records.ini",NULL);
    g_key_file_load_from_file(records,record_path,G_KEY_FILE_NONE,NULL);
    WebKitMemoryPressureSettings *pressure=webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(pressure,128);
    WebKitWebsiteDataManager *manager=webkit_website_data_manager_new("base-data-directory",dir,"base-cache-directory",cache,NULL);
    context=g_object_new(WEBKIT_TYPE_WEB_CONTEXT,"website-data-manager",manager,"memory-pressure-settings",pressure,NULL);
    webkit_memory_pressure_settings_free(pressure);g_object_unref(manager);
    webkit_web_context_set_sandbox_enabled(context,TRUE);
    webkit_web_context_set_cache_model(context,WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER);
    char *cookies=g_build_filename(dir,"cookies.sqlite",NULL);
    webkit_cookie_manager_set_persistent_storage(webkit_web_context_get_cookie_manager(context),cookies,WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
    g_free(cookies);g_free(dir);g_free(cache);
    g_signal_connect(context,"download-started",G_CALLBACK(dl_start),NULL);
}
static int launch(GApplication *a,GApplicationCommandLine *line,gpointer p){
    (void)a;(void)p;int argc=0;char **argv=g_application_command_line_get_arguments(line,&argc);
    if(argc>2){g_strfreev(argv);return 2;}
    if(!win){make_window();new_tab("about:blank",NULL);}
    gtk_window_present(GTK_WINDOW(win));
    if(argc==2){char *u=resolve(argv[1]);if(u){navigate(u);g_free(u);}else msg("Invalid or unsupported address.");}
    else gtk_widget_grab_focus(address);
    g_strfreev(argv);return 0;
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--self-test"))return self_test();
    if(geteuid()==0){g_printerr("Run as the desktop user, not root.\n");return 1;}
    umask(077);g_setenv("GDK_BACKEND","x11",FALSE);
    app=gtk_application_new("org.pb626.Browser",G_APPLICATION_HANDLES_COMMAND_LINE);
    g_signal_connect(app,"startup",G_CALLBACK(startup),NULL);g_signal_connect(app,"command-line",G_CALLBACK(launch),NULL);
    int rc=g_application_run(G_APPLICATION(app),argc,argv);
    g_object_unref(app);if(context)g_object_unref(context);if(records)g_key_file_unref(records);g_free(record_path);return rc;
}
