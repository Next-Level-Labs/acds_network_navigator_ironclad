/*
 * Copyright (c) 2026 2027 [Jonathan Sabourin Prop. /  Next Level Labs (Canada Inc.) ]
 *.All Rights Reserved.
 *
 * Licensed under the Custom Non-Commercial & Civil Critical Infrastructure License.
 * Free use is strictly limited to personal hobbyists, accredited academic
 * institutions, and approved Civil Critical Infrastructure operators.
 *
 * Telecoms, 5G vendors, military/defense, general government, and commercial
 * entities require a separate paid commercial license.
 *
 * See the LICENSE file in the project root for full terms and disclaimers.
 */

/* acds_hud.inc - v18
 *   1. a light bulb on every tab for the AI level of that tab's site (dark = off, whitish = read-only, yellow = may click and type)
 *   2. two tiny flashers on every tab (yellow = medium, red = high) with a running tally of the alerts on that tab's site
 *   3. the tab's right-click menu: the three AI levels, "Save as default for this site", this site's alerts, Ask AI
 *   4. the Security HUD in the header bar (where the old title was): web pages / files / cookies with counts and intensity,
 *      a hover card with the first details and links to the drawer pages, and 2-second balloons for every medium or high alert,
 *      each explained in plain words, each with an "Ask AI" button.
 * Included from acds_ab_new_browser_v16.c after acds_header.inc.  Reads SEC (acds_security.inc) and the AI state A (acds_ai.inc). */

enum { HA_WEB, HA_FILES, HA_COOKIES, HA_N };

typedef struct { int sev, area; char *cat, *host, *detail; guint count; } HudBal;

static struct {
    BrowserApp *app;
    gboolean ready, phase;
    GtkWidget *area, *name;
    guint cnt_h[HA_N], cnt_m[HA_N], cnt_l[HA_N], occ[HA_N];       /* distinct alerts per area, all sites */
    guint site_h[HA_N], site_m[HA_N];                             /* the same for the site of the current tab */
    char *site;                                                   /* registrable host of the current tab */
    gint64 pulse_until[HA_N];
    guint tick_src, recompute_src;
    /* hover card */
    GtkWidget *pop;
    int pop_area, hover;
    guint pop_show_src, pop_hide_src;
    gboolean pop_inside;
    /* balloons */
    GtkWidget *bal;
    GQueue *q;
    guint dropped, bal_src, bal_next_src;
    gboolean bal_hover, bal_open;
    HudBal *bal_cur;
} HUD;

static const char *const HUD_LABEL[HA_N] = { "WEB", "FILES", "COOKIES" };
static const char *const HUD_TITLE[HA_N] = { "Web pages", "File downloads", "Cookies" };

static int hud_area_of(const char *cat) { return !strcmp(cat, "download") ? HA_FILES : !strcmp(cat, "cookie") ? HA_COOKIES : HA_WEB; }

/* ================================================================ tabs: lookups */
static BrowserTab *hud_tab_by_serial(BrowserApp *app, guint serial) {
    if (!serial || !app->notebook) return NULL;
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (gint i = 0; i < n; i++) { BrowserTab *t = tab_at(app, i); if (t && t->serial == serial) return t; }
    return NULL;
}
static BrowserTab *hud_tab_for_host(BrowserApp *app, const char *host) {
    if (!host || !app->notebook) return NULL;
    char *reg = registrable(host);
    BrowserTab *found = NULL, *cur = current_tab(app);   /* app->notebook is checked above */
    gint n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (gint i = -1; i < n && !found; i++) {
        BrowserTab *t = i < 0 ? cur : tab_at(app, i);
        if (!t) continue;
        char *h = tab_host(t), *r = h ? registrable(h) : NULL;
        if (r && !strcmp(r, reg)) found = t;
        g_free(h); g_free(r);
    }
    g_free(reg);
    return found;
}
/* AI level for a site name (the tab showing it when there is one, else the saved rule) */
static int hud_site_ai_level(const char *host) {
    BrowserTab *t = hud_tab_for_host(HUD.app, host);
    return t ? tab_ai_level(t) : policy_lookup(HUD.app, host)->ai;
}

/* ================================================================ 1+2. the little icons on a tab */
static void hud_rrect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

/* the AI icon: a small light bulb and the letters AI on a dark pill.  Dark bulb = off, pale bulb = read-only, glowing yellow = interact */
static gboolean tab_ai_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    int lvl = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "lvl")) - 1;
    if (lvl < 0) lvl = 1;
    double W = gtk_widget_get_allocated_width(w), Hh = gtk_widget_get_allocated_height(w);
    double y0 = (Hh - 16) / 2;
    static const double bulb[3][3] = { { 0.30, 0.33, 0.35 }, { 0.82, 0.85, 0.88 }, { 1.00, 0.83, 0.10 } };
    static const double ink[3][3] = { { 0.38, 0.41, 0.43 }, { 0.84, 0.87, 0.90 }, { 1.00, 0.86, 0.25 } };
    hud_rrect(cr, 0.5, y0 + 0.5, W - 1, 15, 7.5);
    cairo_set_source_rgba(cr, 0.10, 0.12, 0.13, lvl == 0 ? 0.90 : 0.94); cairo_fill_preserve(cr);
    if (lvl == 2) cairo_set_source_rgba(cr, 1.0, 0.83, 0.10, 0.65); else if (lvl == 1) cairo_set_source_rgba(cr, 0.82, 0.85, 0.88, 0.40); else cairo_set_source_rgba(cr, 0.35, 0.38, 0.40, 0.55);
    cairo_set_line_width(cr, 1); cairo_stroke(cr);
    double cx = 9, cy = y0 + 6.4;
    if (lvl == 2) {                                           /* glow and three rays */
        cairo_pattern_t *g = cairo_pattern_create_radial(cx, cy, 1, cx, cy, 8.5);
        cairo_pattern_add_color_stop_rgba(g, 0, 1, 0.85, 0.2, 0.75); cairo_pattern_add_color_stop_rgba(g, 1, 1, 0.85, 0.2, 0);
        cairo_set_source(cr, g); cairo_arc(cr, cx, cy, 8.5, 0, 2 * G_PI); cairo_fill(cr); cairo_pattern_destroy(g);
    }
    if (lvl == 1) {                                           /* read-only: the bulb is lit only part of the way */
        cairo_set_source_rgb(cr, 0.28, 0.31, 0.33); cairo_arc(cr, cx, cy, 3.9, 0, 2 * G_PI); cairo_fill(cr);
        cairo_save(cr); cairo_arc(cr, cx, cy, 3.9, 0, 2 * G_PI); cairo_clip(cr);
        cairo_set_source_rgb(cr, bulb[1][0], bulb[1][1], bulb[1][2]); cairo_rectangle(cr, cx - 5, cy - 1, 10, 6); cairo_fill(cr); cairo_restore(cr);
    } else {
        cairo_set_source_rgb(cr, bulb[lvl][0], bulb[lvl][1], bulb[lvl][2]); cairo_arc(cr, cx, cy, 3.9, 0, 2 * G_PI); cairo_fill(cr);
    }
    cairo_set_source_rgb(cr, bulb[lvl][0] * 0.8, bulb[lvl][1] * 0.8, bulb[lvl][2] * 0.8);   /* neck and cap */
    cairo_rectangle(cr, cx - 2, cy + 3.4, 4, 1.6); cairo_fill(cr);
    cairo_rectangle(cr, cx - 1.4, cy + 5.4, 2.8, 1.3); cairo_fill(cr);
    if (lvl == 2) {
        cairo_set_source_rgba(cr, 1, 0.86, 0.25, 0.9); cairo_set_line_width(cr, 1);
        for (int i = -1; i <= 1; i++) { double a = -G_PI / 2 + i * 0.75; cairo_move_to(cr, cx + cos(a) * 5.6, cy + sin(a) * 5.6); cairo_line_to(cr, cx + cos(a) * 7.4, cy + sin(a) * 7.4); cairo_stroke(cr); }
    }
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 9.5);
    cairo_set_source_rgb(cr, ink[lvl][0], ink[lvl][1], ink[lvl][2]);
    cairo_move_to(cr, 16.5, y0 + 11.6); cairo_show_text(cr, "AI");
    return FALSE;
}

/* the alert flashers: yellow pill (medium) and red pill (high), each with its count; they blink while the news is fresh */
static int hud_pill_w(guint n) { return n > 99 ? 24 : n > 9 ? 19 : 14; }
static gboolean tab_alert_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    TabGuard *g = d; BrowserTab *t = g->tab;
    if (!t) return FALSE;
    double Hh = gtk_widget_get_allocated_height(w), x = 0.5, ph = 12, y = (Hh - ph) / 2;
    gboolean fresh = g_get_real_time() < t->flash_until_us;
    double a = fresh ? (HUD.phase ? 1.0 : 0.28) : 1.0;
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 8);
    for (int k = 0; k < 2; k++) {
        guint n = k == 0 ? t->n_med : t->n_high;
        if (!n) continue;
        double pw = hud_pill_w(n);
        char txt[8]; g_snprintf(txt, sizeof txt, n > 99 ? "99+" : "%u", n);
        hud_rrect(cr, x, y, pw, ph, 5);
        if (k == 0) cairo_set_source_rgba(cr, 0.98, 0.74, 0.04, a); else cairo_set_source_rgba(cr, 0.93, 0.18, 0.14, a);
        cairo_fill(cr);
        cairo_text_extents_t ex; cairo_text_extents(cr, txt, &ex);
        if (k == 0) cairo_set_source_rgba(cr, 0.16, 0.11, 0.0, a); else cairo_set_source_rgba(cr, 1, 1, 1, a);
        cairo_move_to(cr, x + (pw - ex.width) / 2 - ex.x_bearing, y + (ph + ex.height) / 2 - 0.5); cairo_show_text(cr, txt);
        x += pw + 2;
    }
    return FALSE;
}

static void tab_ind_build(BrowserTab *t) {
    t->ai_icon = gtk_drawing_area_new();
    gtk_widget_set_size_request(t->ai_icon, 31, 17);
    gtk_widget_set_valign(t->ai_icon, GTK_ALIGN_CENTER);
    g_object_set_data(G_OBJECT(t->ai_icon), "lvl", GINT_TO_POINTER(2));
    g_signal_connect(t->ai_icon, "draw", G_CALLBACK(tab_ai_draw), NULL);
    t->alert_ind = gtk_drawing_area_new();
    gtk_widget_set_size_request(t->alert_ind, 16, 17);
    gtk_widget_set_valign(t->alert_ind, GTK_ALIGN_CENTER);
    gtk_widget_set_no_show_all(t->alert_ind, TRUE);
    g_signal_connect(t->alert_ind, "draw", G_CALLBACK(tab_alert_draw), t->guard);
    gtk_box_pack_start(GTK_BOX(t->tab_hbox), t->ai_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(t->tab_hbox), t->alert_ind, FALSE, FALSE, 0);
    tab_ind_refresh(t);
}

static void tab_ind_refresh(BrowserTab *t) {
    if (!t->ai_icon) return;
    char *host = tab_host(t), *reg = host ? registrable(host) : NULL;
    int lvl = tab_ai_level(t);
    gboolean saved = FALSE;
    {   SitePolicy *p = policy_lookup(t->app, host);
        saved = !p->builtin && strcmp(p->host, "*") && g_hash_table_lookup(t->app->policies, p->host) == p && p->ai_saved && p->ai == lvl; }
    g_object_set_data(G_OBJECT(t->ai_icon), "lvl", GINT_TO_POINTER(lvl + 1));
    static const char *const nm[3] = { "OFF", "READ-ONLY", "FULL (may click and type)" };
    static const char *const ex[3] = { "The assistant cannot see or touch this site.", "The assistant can read the page and asks you before it clicks or types.", "The assistant may read, click and type here without asking each time." };
    char *tip = g_strdup_printf("AI for %s: %s\n%s\n%s\nRight-click the tab to change it.", reg ? reg : "this tab", nm[lvl], ex[lvl], saved ? "Saved as this site's default." : "Not saved as a default: only this tab, and only until it leaves the site.");
    if (!saved && t->ai_ovr < 0) { g_free(tip); tip = g_strdup_printf("AI for %s: %s\n%s\nThis is the site's rule. Right-click the tab to change it.", reg ? reg : "this tab", nm[lvl], ex[lvl]); }
    gtk_widget_set_tooltip_text(t->ai_icon, tip); g_free(tip);
    gtk_widget_queue_draw(t->ai_icon);
    if (t->n_med || t->n_high) {
        int w = 1; if (t->n_med) w += hud_pill_w(t->n_med) + 2; if (t->n_high) w += hud_pill_w(t->n_high) + 2;
        gtk_widget_set_size_request(t->alert_ind, w, 17);
        char *tt = g_strdup_printf("Alerts on %s: %u medium (yellow), %u high (red).\nThey blink while new. Right-click the tab to see them or to ask the AI.", t->alert_site ? t->alert_site : "this site", t->n_med, t->n_high);
        gtk_widget_set_tooltip_text(t->alert_ind, tt); g_free(tt);
        gtk_widget_show(t->alert_ind); gtk_widget_queue_draw(t->alert_ind);
    } else gtk_widget_hide(t->alert_ind);
    g_free(host); g_free(reg);
}
static void tab_ind_refresh_all(BrowserApp *app) {
    if (!app->notebook) return;
    for (gint i = 0; i < gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook)); i++) { BrowserTab *t = tab_at(app, i); if (t) tab_ind_refresh(t); }
}
/* called when a page commits: a tab that moved to another site starts that site's tally from zero */
static void tab_ind_site_committed(BrowserTab *t) {
    char *host = tab_host(t), *reg = host ? registrable(host) : NULL;
    if (reg && t->alert_site && strcmp(reg, t->alert_site)) { t->n_med = t->n_high = 0; t->flash_until_us = 0; g_clear_pointer(&t->alert_site, g_free); }
    g_free(host); g_free(reg);
    tab_ind_refresh(t);
}

/* ================================================================ 3. the tab's right-click menu */
static void tab_say(BrowserTab *t, const char *msg) {
    if (t->app->status_label) { gtk_label_set_ellipsize(GTK_LABEL(t->app->status_label), PANGO_ELLIPSIZE_END); gtk_label_set_text(GTK_LABEL(t->app->status_label), msg); }
}
static void tab_set_ai(BrowserTab *t, int lvl) {
    char *host = tab_host(t);
    t->ai_ovr = lvl; g_free(t->ai_ovr_site); t->ai_ovr_site = registrable(host);
    SitePolicy *p = policy_lookup(t->app, host);       /* when the site's saved rule already says this, there is nothing to override */
    if (!p->builtin && strcmp(p->host, "*") && g_hash_table_lookup(t->app->policies, p->host) == p && p->ai == lvl) t->ai_ovr = -1;
    static const char *const nm[3] = { "OFF", "READ-ONLY", "FULL (click and type)" };
    char *m = g_strdup_printf("AI is %s for this tab on %s. Tick \"Save as default for this site\" in the tab menu to keep it for every tab on this site.", nm[lvl], t->ai_ovr_site);
    tab_say(t, m);
    char *lg = g_strdup_printf("AI %s on %s (this tab)", nm[lvl], t->ai_ovr_site); append_security_log(t->app, "AI ACCESS", lg, 0); g_free(lg);
    g_free(m); g_free(host);
    tab_ind_refresh_all(t->app);
}
static void on_tab_menu_ai(GtkCheckMenuItem *mi, gpointer d) {
    TabGuard *g = d; if (!g->tab || !gtk_check_menu_item_get_active(mi)) return;      /* clicking the ticked one again keeps it */
    tab_set_ai(g->tab, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(mi), "lvl")));
}
static void on_tab_menu_ai_save(GtkCheckMenuItem *mi, gpointer d) {
    TabGuard *g = d; if (!g->tab) return;
    BrowserTab *t = g->tab; BrowserApp *app = t->app;
    char *host = tab_host(t);
    if (gtk_check_menu_item_get_active(mi)) {                     /* save what this tab has now as the site's default */
        int lvl = tab_ai_level(t);
        SitePolicy *p = ai_policy_for_edit(t);
        p->ai = lvl; p->ai_saved = TRUE; p->rev = ++app->policy_rev;
        t->ai_ovr = -1;
        policies_save(app); site_saved_refresh(app);
        static const char *const nm[3] = { "off", "read-only", "full" };
        char *m = g_strdup_printf("Saved: AI is %s by default on %s (in site_policies.conf). Untick the same item to undo.", nm[lvl], p->host);
        tab_say(t, m); g_free(m);
    } else {                                                      /* undo: the site goes back to the normal default (read-only) */
        SitePolicy *p = policy_lookup(app, host);
        if (!p->builtin && strcmp(p->host, "*") && g_hash_table_lookup(app->policies, p->host) == p) {
            p->ai = 1; p->ai_saved = FALSE; p->rev = ++app->policy_rev; policies_save(app); site_saved_refresh(app);
            char *m = g_strdup_printf("Default removed: %s goes back to AI read-only.", p->host); tab_say(t, m); g_free(m);
        }
    }
    g_free(host);
    tab_ind_refresh_all(app);
}
static void on_tab_menu_sec(GtkMenuItem *mi, gpointer d) {
    TabGuard *g = d; if (!g->tab) return;
    gint pn = gtk_notebook_page_num(GTK_NOTEBOOK(g->tab->app->notebook), g->tab->page);
    if (pn >= 0) gtk_notebook_set_current_page(GTK_NOTEBOOK(g->tab->app->notebook), pn);
    sec_open(FALSE, NULL, 0);
}
static void on_tab_menu_ask(GtkMenuItem *mi, gpointer d) {
    TabGuard *g = d; if (!g->tab) return;
    char *host = tab_host(g->tab), *reg = host ? registrable(host) : NULL, *c = sec_clean(reg ? reg : "this page", 80);
    char *q = g_strdup_printf("Review the security alerts for %s (use the security tool with site %s). Explain the most serious ones in plain words, how serious they are, and whether it is safe to keep using this site.", c, c);
    ai_ask_about(reg, q); g_free(q); g_free(c); g_free(host); g_free(reg);
}
static void on_tab_menu_clear_alerts(GtkMenuItem *mi, gpointer d) {
    TabGuard *g = d; if (!g->tab) return;
    g->tab->n_med = g->tab->n_high = 0; g->tab->flash_until_us = 0;
    tab_ind_refresh(g->tab);
}
static void tab_menu_hud_items(GtkWidget *menu, BrowserTab *t) {
    char *host = tab_host(t), *reg = host ? registrable(host) : NULL;
    int lvl = tab_ai_level(t);
    gboolean saved = FALSE;
    {   SitePolicy *p = policy_lookup(t->app, host);
        saved = !p->builtin && strcmp(p->host, "*") && g_hash_table_lookup(t->app->policies, p->host) == p && p->ai_saved && p->ai == lvl; }
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    char *hd = g_strdup_printf("AI assistant on %s", reg && strcmp(reg, "*") ? reg : "this tab");
    GtkWidget *h = gtk_menu_item_new_with_label(hd); g_free(hd);
    gtk_widget_set_sensitive(h, FALSE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), h);
    static const char *const lab[3] = { "AI off  (cannot see or touch this site)", "AI read-only  (reads; asks before clicking)", "AI full  (may click and type)" };
    for (int i = 0; i < 3; i++) {
        GtkWidget *it = gtk_check_menu_item_new_with_label(lab[i]);
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(it), i == lvl);
        g_object_set_data(G_OBJECT(it), "lvl", GINT_TO_POINTER(i));
        g_signal_connect(it, "toggled", G_CALLBACK(on_tab_menu_ai), t->guard);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), it);
    }
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    GtkWidget *sv = gtk_check_menu_item_new_with_label("Save as default for this site");
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(sv), saved);
    gtk_widget_set_tooltip_text(sv, "Tick to keep the level above for every tab on this site, now and next time. Untick to undo.");
    g_signal_connect(sv, "toggled", G_CALLBACK(on_tab_menu_ai_save), t->guard);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), sv);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    GtkWidget *i1 = gtk_menu_item_new_with_label("Show this site's security events");
    GtkWidget *i2 = gtk_menu_item_new_with_label("Ask AI about this site's alerts");
    char *cl = g_strdup_printf("Clear this tab's alert counters  (%u medium, %u high)", t->n_med, t->n_high);
    GtkWidget *i3 = gtk_menu_item_new_with_label(cl); g_free(cl);
    gtk_widget_set_sensitive(i3, t->n_med || t->n_high);
    g_signal_connect(i1, "activate", G_CALLBACK(on_tab_menu_sec), t->guard);
    g_signal_connect(i2, "activate", G_CALLBACK(on_tab_menu_ask), t->guard);
    g_signal_connect(i3, "activate", G_CALLBACK(on_tab_menu_clear_alerts), t->guard);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), i1);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), i2);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), i3);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    g_free(host); g_free(reg);
}

/* ================================================================ 4. the Security HUD */
static const double HUD_GREEN[3] = { 0.18, 0.80, 0.44 }, HUD_AMBER[3] = { 0.98, 0.70, 0.05 }, HUD_RED[3] = { 1.0, 0.28, 0.22 };
static const double HUD_SEG[5][3] = { { 0.18, 0.80, 0.44 }, { 0.55, 0.82, 0.25 }, { 0.98, 0.78, 0.05 }, { 0.98, 0.52, 0.10 }, { 1.0, 0.25, 0.20 } };
static const double *hud_level_color(int a) { return HUD.cnt_h[a] ? HUD_RED : HUD.cnt_m[a] ? HUD_AMBER : HUD_GREEN; }
static int hud_segments(int a) {
    guint score = HUD.cnt_h[a] * 3 + HUD.cnt_m[a];
    int s = 0; while (s < 5 && (1u << s) <= score) s++;           /* 1->1, 2-3->2, 4-7->3, 8-15->4, 16+->5 */
    return s;
}

static void hud_recompute(void) {
    if (!SEC.list) return;
    memset(HUD.cnt_h, 0, sizeof HUD.cnt_h); memset(HUD.cnt_m, 0, sizeof HUD.cnt_m); memset(HUD.cnt_l, 0, sizeof HUD.cnt_l);
    memset(HUD.occ, 0, sizeof HUD.occ); memset(HUD.site_h, 0, sizeof HUD.site_h); memset(HUD.site_m, 0, sizeof HUD.site_m);
    BrowserTab *t = HUD.app->notebook ? current_tab(HUD.app) : NULL; char *host = t ? tab_host(t) : NULL;
    g_free(HUD.site); HUD.site = host ? registrable(host) : NULL; g_free(host);
    for (guint i = 0; i < SEC.list->len; i++) {
        Anomaly *a = SEC.list->pdata[i];
        int ar = hud_area_of(a->cat);
        gboolean here = HUD.site && sec_site_match(a, HUD.site);
        if (a->sev >= 3) { HUD.cnt_h[ar]++; HUD.occ[ar] += a->count; if (here) HUD.site_h[ar]++; }
        else if (a->sev == 2) { HUD.cnt_m[ar]++; HUD.occ[ar] += a->count; if (here) HUD.site_m[ar]++; }
        else if (a->sev == 1) HUD.cnt_l[ar]++;
    }
    if (HUD.area) gtk_widget_queue_draw(HUD.area);
}
static gboolean hud_recompute_cb(gpointer d) { HUD.recompute_src = 0; hud_recompute(); return G_SOURCE_REMOVE; }
static void hud_schedule(void) { if (HUD.ready && !HUD.recompute_src) HUD.recompute_src = g_timeout_add(150, hud_recompute_cb, NULL); }

/* ---- drawing ---- */
static void hud_tile_rect(int i, double W, double *x, double *w) {
    double gap = 4; *w = (W - gap * (HA_N - 1)) / HA_N; *x = i * (*w + gap);
}
static gboolean hud_draw(GtkWidget *wd, cairo_t *cr, gpointer d) {
    double W = gtk_widget_get_allocated_width(wd), Hh = gtk_widget_get_allocated_height(wd);
    gint64 now = g_get_real_time();
    for (int i = 0; i < HA_N; i++) {
        double x, w; hud_tile_rect(i, W, &x, &w);
        const double *col = hud_level_color(i);
        gboolean pulse = now < HUD.pulse_until[i];
        double glow = pulse ? (HUD.phase ? 1.0 : 0.35) : 0.0;
        hud_rrect(cr, x + 0.5, 0.5, w - 1, Hh - 1, 6);
        cairo_set_source_rgba(cr, 0.09, 0.11, 0.12, 0.92); cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, col[0], col[1], col[2], (HUD.cnt_h[i] || HUD.cnt_m[i]) ? 0.55 + 0.45 * glow : 0.45);
        cairo_set_line_width(cr, pulse ? 2 : 1); cairo_stroke(cr);
        if (pulse) { hud_rrect(cr, x + 0.5, 0.5, w - 1, Hh - 1, 6); cairo_set_source_rgba(cr, col[0], col[1], col[2], 0.20 * glow); cairo_fill(cr); }
        guint alerts = HUD.cnt_h[i] + HUD.cnt_m[i];
        char num[12]; g_snprintf(num, sizeof num, alerts > 999 ? "999+" : "%u", alerts);
        gboolean roomy = w >= 62;
        cairo_select_font_face(cr, "Monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, roomy ? 16 : 14);
        cairo_text_extents_t ex; cairo_text_extents(cr, num, &ex);
        cairo_set_source_rgb(cr, col[0], col[1], col[2]);
        cairo_move_to(cr, roomy ? x + w - 5 - ex.width - ex.x_bearing : x + (w - ex.width) / 2 - ex.x_bearing, roomy ? 20 : 23);
        cairo_show_text(cr, num);
        {   /* the name of the area: beside the number when there is room, above it when the header is tight */
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, roomy ? 8.5 : 7); cairo_set_source_rgba(cr, 0.80, 0.84, 0.86, 0.95);
            cairo_text_extents_t lx; cairo_text_extents(cr, HUD_LABEL[i], &lx);
            cairo_move_to(cr, roomy ? x + 7 : x + (w - lx.width) / 2 - lx.x_bearing, roomy ? 15 : 11);
            cairo_show_text(cr, HUD_LABEL[i]);
        }
        int seg = hud_segments(i);
        double sw = (w - 12 - 4 * 1.5) / 5.0;
        for (int s = 0; s < 5; s++) {
            double sx = x + 6 + s * (sw + 1.5), sy = Hh - 11;
            hud_rrect(cr, sx, sy, sw, 5, 1.8);
            if (s < seg) cairo_set_source_rgb(cr, HUD_SEG[s][0], HUD_SEG[s][1], HUD_SEG[s][2]); else cairo_set_source_rgba(cr, 0.5, 0.55, 0.58, 0.35);
            cairo_fill(cr);
        }
    }
    return FALSE;
}
static int hud_tile_at(double px) {
    double W = gtk_widget_get_allocated_width(HUD.area);
    for (int i = 0; i < HA_N; i++) { double x, w; hud_tile_rect(i, W, &x, &w); if (px >= x && px <= x + w + 2) return i; }
    return -1;
}

/* ---- jumping to the deeper pages (the drawer tabs) ---- */
static void hud_open_details(int area) {
    if (area == HA_FILES) show_right_page(HUD.app, "vault");
    else if (area == HA_COOKIES) { show_right_page(HUD.app, "cookies"); cookies_page_shown(); }
    else sec_open(TRUE, NULL, 2);
}
static void hud_ask_area(int area) {
    const char *what = area == HA_FILES ? "file download" : area == HA_COOKIES ? "cookie" : "web page";
    char *q = g_strdup_printf("Give me a short plain-language overview of the %s security alerts in this browser right now (%u high, %u medium). Use the security tool with site all, explain the most serious ones and what I should do.",
                              what, HUD.cnt_h[area], HUD.cnt_m[area]);
    ai_ask_about(NULL, q); g_free(q);
}

/* ---- the card that opens when you point at a counter ---- */
static void hud_pop_hide_now(void) {
    if (HUD.pop_show_src) { g_source_remove(HUD.pop_show_src); HUD.pop_show_src = 0; }
    if (HUD.pop_hide_src) { g_source_remove(HUD.pop_hide_src); HUD.pop_hide_src = 0; }
    if (HUD.pop) gtk_widget_hide(HUD.pop);
}
static gboolean hud_pop_hide_cb(gpointer d) { HUD.pop_hide_src = 0; if (!HUD.pop_inside) { if (HUD.pop) gtk_widget_hide(HUD.pop); HUD.hover = -1; } return G_SOURCE_REMOVE; }
static void hud_pop_hide_later(void) { if (!HUD.pop_hide_src) HUD.pop_hide_src = g_timeout_add(380, hud_pop_hide_cb, NULL); }
static void on_hud_pop_details(GtkButton *b, gpointer d) { int a = GPOINTER_TO_INT(d); hud_pop_hide_now(); hud_open_details(a); }
static void on_hud_pop_ask(GtkButton *b, gpointer d) { int a = GPOINTER_TO_INT(d); hud_pop_hide_now(); hud_ask_area(a); }
static gboolean on_hud_pop_enter(GtkWidget *w, GdkEventCrossing *e, gpointer d) { HUD.pop_inside = TRUE; if (HUD.pop_hide_src) { g_source_remove(HUD.pop_hide_src); HUD.pop_hide_src = 0; } return FALSE; }
static gboolean on_hud_pop_leave(GtkWidget *w, GdkEventCrossing *e, gpointer d) {
    if (e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    HUD.pop_inside = FALSE; hud_pop_hide_later(); return FALSE;
}
static const char *hud_sevcol(int sev) { return sev >= 3 ? "#ff5a4d" : sev == 2 ? "#f5b301" : sev == 1 ? "#9fb0a6" : "#7a8a80"; }

static void hud_bal_hide_now(void);
static gboolean hud_pop_show_cb(gpointer d) {
    HUD.pop_show_src = 0;
    int a = HUD.hover; if (a < 0) return G_SOURCE_REMOVE;
    hud_bal_hide_now();
    if (!HUD.pop) {
        HUD.pop = gtk_popover_new(HUD.area);
        gtk_popover_set_modal(GTK_POPOVER(HUD.pop), FALSE);
        gtk_popover_set_position(GTK_POPOVER(HUD.pop), GTK_POS_BOTTOM);
        gtk_widget_add_events(HUD.pop, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(HUD.pop, "enter-notify-event", G_CALLBACK(on_hud_pop_enter), NULL);
        g_signal_connect(HUD.pop, "leave-notify-event", G_CALLBACK(on_hud_pop_leave), NULL);
    }
    GtkWidget *old = gtk_bin_get_child(GTK_BIN(HUD.pop)); if (old) gtk_widget_destroy(old);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_widget_set_size_request(box, 330, -1);
    const double *col = hud_level_color(a);
    guint alerts = HUD.cnt_h[a] + HUD.cnt_m[a];
    char *t1 = g_markup_printf_escaped("<span size='large' weight='bold'>%s</span>   <span foreground='#%02x%02x%02x' weight='bold'>%u alert%s</span>", HUD_TITLE[a],
                                       (int)(col[0] * 255), (int)(col[1] * 255), (int)(col[2] * 255), alerts, alerts == 1 ? "" : "s");
    GtkWidget *l1 = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(l1), t1); gtk_label_set_xalign(GTK_LABEL(l1), 0); g_free(t1);
    gtk_box_pack_start(GTK_BOX(box), l1, FALSE, FALSE, 0);
    char *t2 = g_markup_printf_escaped("<span foreground='#ff5a4d'>\xE2\x97\x8F</span> <b>%u</b> high    <span foreground='#f5b301'>\xE2\x97\x8F</span> <b>%u</b> medium    <span foreground='#9fb0a6'>\xE2\x97\x8F</span> %u low",
                                       HUD.cnt_h[a], HUD.cnt_m[a], HUD.cnt_l[a]);
    GtkWidget *l2 = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(l2), t2); gtk_label_set_xalign(GTK_LABEL(l2), 0); g_free(t2);
    gtk_box_pack_start(GTK_BOX(box), l2, FALSE, FALSE, 0);
    const char *meaning = a == HA_WEB ? "Odd things websites did: bad certificates, errors, hung scripts, popups, permission requests."
                        : a == HA_FILES ? "Downloads that were blocked, or came back suspicious or dangerous after inspection."
                        : "Cookies that break the rules, last too long, or can leak your sign-in.";
    GtkWidget *lm = gtk_label_new(meaning); gtk_label_set_xalign(GTK_LABEL(lm), 0); gtk_label_set_line_wrap(GTK_LABEL(lm), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(lm), 42); gtk_widget_set_opacity(lm, 0.78);
    gtk_box_pack_start(GTK_BOX(box), lm, FALSE, FALSE, 0);
    if (HUD.site) {
        char *t3 = g_markup_printf_escaped("This tab's site <b>%s</b>:  %u high, %u medium", HUD.site, HUD.site_h[a], HUD.site_m[a]);
        GtkWidget *l3 = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(l3), t3); gtk_label_set_xalign(GTK_LABEL(l3), 0); g_free(t3);
        gtk_box_pack_start(GTK_BOX(box), l3, FALSE, FALSE, 2);
    }
    guint shown = 0;
    for (gint i = (gint)SEC.list->len - 1; i >= 0 && shown < 3; i--) {
        Anomaly *an = SEC.list->pdata[i];
        if (hud_area_of(an->cat) != a || an->sev < 2) continue;
        if (!shown) { GtkWidget *lh = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(lh), "<small><b>Latest</b></small>"); gtk_label_set_xalign(GTK_LABEL(lh), 0); gtk_box_pack_start(GTK_BOX(box), lh, FALSE, FALSE, 0); }
        char *m = g_markup_printf_escaped("<span foreground='%s' weight='bold'>%s</span>  <small>%s: %.90s</small>", hud_sevcol(an->sev), sec_sev_name(an->sev), an->host, an->detail);
        GtkWidget *ll = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(ll), m); gtk_label_set_xalign(GTK_LABEL(ll), 0);
        gtk_label_set_line_wrap(GTK_LABEL(ll), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(ll), 46); g_free(m);
        gtk_box_pack_start(GTK_BOX(box), ll, FALSE, FALSE, 0); shown++;
    }
    if (!shown) { GtkWidget *ok = gtk_label_new("Nothing serious so far."); gtk_label_set_xalign(GTK_LABEL(ok), 0); gtk_box_pack_start(GTK_BOX(box), ok, FALSE, FALSE, 0); }
    GtkWidget *br = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *bd = gtk_button_new_with_label(a == HA_FILES ? "Open Downloads \xE2\x96\xB8" : a == HA_COOKIES ? "Open Cookies \xE2\x96\xB8" : "Open Security \xE2\x96\xB8"), *ba = gtk_button_new_with_label("Ask AI");
    gtk_widget_set_tooltip_text(bd, "Open the drawer page with the full details");
    gtk_widget_set_tooltip_text(ba, "Have the assistant explain these alerts in plain words");
    g_signal_connect(bd, "clicked", G_CALLBACK(on_hud_pop_details), GINT_TO_POINTER(a));
    g_signal_connect(ba, "clicked", G_CALLBACK(on_hud_pop_ask), GINT_TO_POINTER(a));
    gtk_box_pack_start(GTK_BOX(br), bd, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(br), ba, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), br, FALSE, FALSE, 4);
    gtk_widget_show_all(box);
    gtk_container_add(GTK_CONTAINER(HUD.pop), box);
    double x, w; hud_tile_rect(a, gtk_widget_get_allocated_width(HUD.area), &x, &w);
    GdkRectangle r = { (int)x, 0, (int)w, gtk_widget_get_allocated_height(HUD.area) };
    gtk_popover_set_pointing_to(GTK_POPOVER(HUD.pop), &r);
    HUD.pop_area = a;
    gtk_widget_show(HUD.pop);
    return G_SOURCE_REMOVE;
}
static gboolean on_hud_motion(GtkWidget *w, GdkEventMotion *e, gpointer d) {
    int a = hud_tile_at(e->x);
    if (a < 0) return FALSE;
    if (a != HUD.hover || !gtk_widget_get_visible(HUD.pop ? HUD.pop : w)) {
        gboolean open = HUD.pop && gtk_widget_get_visible(HUD.pop);
        if (a != HUD.hover || !open) {
            HUD.hover = a;
            if (HUD.pop_show_src) g_source_remove(HUD.pop_show_src);
            HUD.pop_show_src = g_timeout_add(open ? 60 : 220, hud_pop_show_cb, NULL);
        }
    }
    if (HUD.pop_hide_src) { g_source_remove(HUD.pop_hide_src); HUD.pop_hide_src = 0; }
    return FALSE;
}
static gboolean on_hud_leave(GtkWidget *w, GdkEventCrossing *e, gpointer d) {
    if (HUD.pop_show_src) { g_source_remove(HUD.pop_show_src); HUD.pop_show_src = 0; }
    if (HUD.pop && gtk_widget_get_visible(HUD.pop)) hud_pop_hide_later(); else HUD.hover = -1;
    return FALSE;
}
static gboolean on_hud_press(GtkWidget *w, GdkEventButton *e, gpointer d) {
    if (e->button != 1) return FALSE;
    int a = hud_tile_at(e->x); if (a < 0) return FALSE;
    hud_pop_hide_now(); hud_open_details(a);
    return TRUE;
}

/* ---- balloons: every new medium or high alert pops up for two seconds ---- */
static void hud_bal_free(HudBal *b) { if (!b) return; g_free(b->cat); g_free(b->host); g_free(b->detail); g_free(b); }
static void hud_bal_pump(void);
static void hud_bal_hide_now(void) {
    if (HUD.bal_src) { g_source_remove(HUD.bal_src); HUD.bal_src = 0; }
    if (HUD.bal) gtk_widget_hide(HUD.bal);
    if (HUD.bal_open) { HUD.bal_open = FALSE; hud_bal_free(HUD.bal_cur); HUD.bal_cur = NULL; }
}
static gboolean hud_bal_next_cb(gpointer d) { HUD.bal_next_src = 0; hud_bal_pump(); return G_SOURCE_REMOVE; }
static gboolean hud_bal_timeout(gpointer d) {
    HUD.bal_src = 0;
    if (HUD.bal_hover) return G_SOURCE_REMOVE;                    /* the pointer is on it: let the person read */
    hud_bal_hide_now();
    if (!HUD.bal_next_src) HUD.bal_next_src = g_timeout_add(220, hud_bal_next_cb, NULL);
    return G_SOURCE_REMOVE;
}
static gboolean on_hud_bal_enter(GtkWidget *w, GdkEventCrossing *e, gpointer d) { HUD.bal_hover = TRUE; if (HUD.bal_src) { g_source_remove(HUD.bal_src); HUD.bal_src = 0; } return FALSE; }
static gboolean on_hud_bal_leave(GtkWidget *w, GdkEventCrossing *e, gpointer d) {
    if (e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    HUD.bal_hover = FALSE;
    if (HUD.bal_open && !HUD.bal_src) HUD.bal_src = g_timeout_add(1100, hud_bal_timeout, NULL);
    return FALSE;
}
static void on_hud_bal_ask(GtkButton *b, gpointer d) {
    HudBal *x = HUD.bal_cur; if (!x) return;
    char *t = sec_ask_text(sec_sev_name(x->sev), sec_cat_label(x->cat), x->host, x->detail, x->count);
    char *host = g_strdup(x->host);
    HUD.bal_hover = FALSE; hud_bal_hide_now();
    ai_ask_about(host, t); g_free(t); g_free(host);
}
static void on_hud_bal_more(GtkButton *b, gpointer d) {
    int a = HUD.bal_cur ? HUD.bal_cur->area : HA_WEB;
    HUD.bal_hover = FALSE; hud_bal_hide_now(); hud_open_details(a);
}
static void hud_bal_pump(void) {
    if (!HUD.ready || HUD.bal_open || !HUD.q || g_queue_is_empty(HUD.q)) return;
    if (HUD.pop && gtk_widget_get_visible(HUD.pop)) { if (!HUD.bal_next_src) HUD.bal_next_src = g_timeout_add(900, hud_bal_next_cb, NULL); return; }
    if (!gtk_widget_get_mapped(HUD.area)) { g_queue_clear_full(HUD.q, (GDestroyNotify)hud_bal_free); return; }
    HudBal *x = g_queue_pop_head(HUD.q);
    HUD.bal_cur = x; HUD.bal_open = TRUE;
    if (!HUD.bal) {
        HUD.bal = gtk_popover_new(HUD.area);
        gtk_popover_set_modal(GTK_POPOVER(HUD.bal), FALSE);
        gtk_popover_set_position(GTK_POPOVER(HUD.bal), GTK_POS_BOTTOM);
        gtk_widget_add_events(HUD.bal, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(HUD.bal, "enter-notify-event", G_CALLBACK(on_hud_bal_enter), NULL);
        g_signal_connect(HUD.bal, "leave-notify-event", G_CALLBACK(on_hud_bal_leave), NULL);
    }
    GtkWidget *old = gtk_bin_get_child(GTK_BIN(HUD.bal)); if (old) gtk_widget_destroy(old);
    const char *what, *why; sec_explain(x->cat, x->sev, x->detail, &what, &why);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_widget_set_size_request(box, 340, -1);
    char *hd = g_markup_printf_escaped("<span background='%s' foreground='%s' weight='bold'> %s </span>  <b>%s</b>  <small>%s</small>", x->sev >= 3 ? "#d9381e" : "#e0a100", x->sev >= 3 ? "#ffffff" : "#1b1400",
                                       sec_sev_name(x->sev), sec_cat_label(x->cat), x->host);
    GtkWidget *l1 = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(l1), hd); gtk_label_set_xalign(GTK_LABEL(l1), 0); gtk_label_set_ellipsize(GTK_LABEL(l1), PANGO_ELLIPSIZE_END); g_free(hd);
    gtk_box_pack_start(GTK_BOX(box), l1, FALSE, FALSE, 0);
    GtkWidget *l2 = gtk_label_new(x->detail); gtk_label_set_xalign(GTK_LABEL(l2), 0); gtk_label_set_line_wrap(GTK_LABEL(l2), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l2), 46);
    gtk_label_set_lines(GTK_LABEL(l2), 3); gtk_label_set_ellipsize(GTK_LABEL(l2), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(box), l2, FALSE, FALSE, 0);
    char *nt = g_markup_printf_escaped("<small><b>What is going on:</b> %s\n<b>Why it matters:</b> %s</small>", what, why);
    GtkWidget *l3 = gtk_label_new(NULL); gtk_label_set_markup(GTK_LABEL(l3), nt); gtk_label_set_xalign(GTK_LABEL(l3), 0); gtk_label_set_line_wrap(GTK_LABEL(l3), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l3), 50); g_free(nt);
    gtk_box_pack_start(GTK_BOX(box), l3, FALSE, FALSE, 2);
    if (HUD.dropped) {
        char *m = g_strdup_printf("+%u more new alert%s since (see Security)", HUD.dropped, HUD.dropped == 1 ? "" : "s");
        GtkWidget *lm = gtk_label_new(m); gtk_label_set_xalign(GTK_LABEL(lm), 0); gtk_widget_set_opacity(lm, 0.8); g_free(m);
        gtk_box_pack_start(GTK_BOX(box), lm, FALSE, FALSE, 0); HUD.dropped = 0;
    }
    GtkWidget *br = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *ba = gtk_button_new_with_label("Ask AI"), *bm = gtk_button_new_with_label("Details \xE2\x96\xB8");
    gtk_widget_set_tooltip_text(ba, "Have the assistant explain this alert and what to do (keep the pointer here to stop the balloon closing)");
    g_signal_connect(ba, "clicked", G_CALLBACK(on_hud_bal_ask), NULL);
    g_signal_connect(bm, "clicked", G_CALLBACK(on_hud_bal_more), NULL);
    gtk_box_pack_start(GTK_BOX(br), ba, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(br), bm, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), br, FALSE, FALSE, 2);
    gtk_widget_show_all(box);
    gtk_container_add(GTK_CONTAINER(HUD.bal), box);
    double bx, bw; hud_tile_rect(x->area, gtk_widget_get_allocated_width(HUD.area), &bx, &bw);
    GdkRectangle r = { (int)bx, 0, (int)bw, gtk_widget_get_allocated_height(HUD.area) };
    gtk_popover_set_pointing_to(GTK_POPOVER(HUD.bal), &r);
    gtk_widget_show(HUD.bal);
    HUD.bal_hover = FALSE;
    HUD.bal_src = g_timeout_add(2000, hud_bal_timeout, NULL);
}
static void hud_bal_enqueue(const Anomaly *a) {
    if (!HUD.q) HUD.q = g_queue_new();
    HudBal *x = g_new0(HudBal, 1);
    x->sev = a->sev; x->area = hud_area_of(a->cat); x->cat = g_strdup(a->cat); x->host = g_strdup(a->host); x->detail = g_strdup(a->detail); x->count = a->count;
    g_queue_push_tail(HUD.q, x);
    while (g_queue_get_length(HUD.q) > 4) {                         /* a flood: keep the most serious, say how many were folded away */
        guint worst = 0; HudBal *lowest = NULL;
        for (GList *l = HUD.q->head; l; l = l->next) { HudBal *y = l->data; if (!lowest || y->sev < lowest->sev) lowest = y; }
        (void)worst;
        g_queue_remove(HUD.q, lowest); hud_bal_free(lowest); HUD.dropped++;
    }
    hud_bal_pump();
}

/* ---- events from anomaly_add ---- */
static void hud_on_event(BrowserApp *app, guint tab, const Anomaly *a, gboolean fresh) {
    if (!HUD.ready || !a) return;
    if (a->sev >= 2) {
        BrowserTab *t = hud_tab_by_serial(app, tab);
        if (t) {
            char *reg = registrable(a->host);
            if (!t->alert_site || strcmp(t->alert_site, reg)) { t->n_med = t->n_high = 0; g_free(t->alert_site); t->alert_site = g_strdup(reg); }
            g_free(reg);
            if (a->sev >= 3) t->n_high++; else t->n_med++;
            t->flash_until_us = g_get_real_time() + 12 * G_USEC_PER_SEC;
            tab_ind_refresh(t);
        }
        HUD.pulse_until[hud_area_of(a->cat)] = g_get_real_time() + 2500000;
        if (fresh) hud_bal_enqueue(a);
    }
    hud_schedule();
}

/* one timer: blinking phase for the tab flashers, HUD pulses */
static gboolean hud_tick(gpointer d) {
    HUD.phase = !HUD.phase;
    gint64 now = g_get_real_time();
    gboolean any = FALSE;
    for (int i = 0; i < HA_N; i++) if (HUD.pulse_until[i] && now < HUD.pulse_until[i] + 600000) { any = TRUE; if (now >= HUD.pulse_until[i]) HUD.pulse_until[i] = 0; }
    if (any && HUD.area) gtk_widget_queue_draw(HUD.area);
    if (HUD.app->notebook)
        for (gint i = 0; i < gtk_notebook_get_n_pages(GTK_NOTEBOOK(HUD.app->notebook)); i++) {
            BrowserTab *t = tab_at(HUD.app, i);
            if (t && t->alert_ind && (t->n_med || t->n_high) && t->flash_until_us && now < t->flash_until_us + 600000) {
                gtk_widget_queue_draw(t->alert_ind);
                if (now >= t->flash_until_us) t->flash_until_us = 0;
            }
        }
    return G_SOURCE_CONTINUE;
}

/* the area gets its own size request so the header bar can squeeze it on narrow windows (min 128, wants 236) */
typedef struct { GtkDrawingArea parent; } HudArea;
typedef struct { GtkDrawingAreaClass parent; } HudAreaClass;
GType hud_area_get_type(void);
G_DEFINE_TYPE(HudArea, hud_area, GTK_TYPE_DRAWING_AREA)
static void hud_area_pw(GtkWidget *w, gint *min, gint *nat) { *min = 150; *nat = 300; }
static void hud_area_class_init(HudAreaClass *k) { GTK_WIDGET_CLASS(k)->get_preferred_width = hud_area_pw; }
static void hud_area_init(HudArea *a) {}

static GtkWidget *hud_widget_build(BrowserApp *app) {
    HUD.app = app; HUD.hover = -1;
    if (!SEC.list) {                                      /* the Security page builds these; the HUD may be built first */
        SEC.list = g_ptr_array_new_with_free_func(anomaly_free);
        SEC.idx = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
        SEC.load_timers = g_hash_table_new(g_direct_hash, g_direct_equal);
    }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    HUD.area = g_object_new(hud_area_get_type(), NULL);
    gtk_widget_set_size_request(HUD.area, -1, 38);       /* v18: the title label is gone, so the tiles use its space */
    gtk_widget_add_events(HUD.area, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_PRESS_MASK);
    g_signal_connect(HUD.area, "draw", G_CALLBACK(hud_draw), NULL);
    g_signal_connect(HUD.area, "motion-notify-event", G_CALLBACK(on_hud_motion), NULL);
    g_signal_connect(HUD.area, "leave-notify-event", G_CALLBACK(on_hud_leave), NULL);
    g_signal_connect(HUD.area, "button-press-event", G_CALLBACK(on_hud_press), NULL);
    {   AtkObject *ao = gtk_widget_get_accessible(HUD.area);
        if (ao) atk_object_set_name(ao, "Security heads-up display: web page, file and cookie alerts. Point at a counter for details, click to open the page."); }
    gtk_box_pack_start(GTK_BOX(box), HUD.area, FALSE, FALSE, 0);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    HUD.ready = TRUE;
    HUD.tick_src = g_timeout_add(450, hud_tick, NULL);
    hud_recompute();
    return box;
}
