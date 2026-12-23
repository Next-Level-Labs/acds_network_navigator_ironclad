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

/* acds_about.inc - v18: the application logo, the About window (a ship's manifest of names and ranks) and its
 *   editor in the Options page.
 *   - The Freedom Network Navigator medal is built into the program (acds_logo_data.h), so it shows from any folder.
 *   - A round logo button sits in the header bar beside the Security HUD.  Click it: a sliding panel (the same kind
 *     as the AI assistant) opens, about 30 cm x 25 cm on any monitor (shrunk to fit small screens), with the big logo
 *     centred at the top and a hand-lettered "Ship's Manifest" scroll underneath.  It scrolls when the list grows.
 *   - Names, ranks and duties live in ~/.config/acds_browser/crew.conf and are edited in Options > Crew manifest,
 *     where the logo can also be swapped for any picture from the hard drive (copied to crew_logo.png).
 * Included from acds_ab_new_browser_v16.c after acds_hud.inc.  Uses the panels (acds_panels.inc) and Options cards. */

#include "acds_logo_data.h"

#define AB_MAX_CREW 400
#define AB_CAL "Z003,URW Chancery L,Apple Chancery,Lucida Calligraphy,Monotype Corsiva,Cardo,Crimson Text,Gelasio,serif"
#define AB_SER "Cardo,Crimson Text,Gelasio,Palatino Linotype,Georgia,serif"

typedef struct { char *name, *rank, *note; } CrewMember;

static struct {
    BrowserApp *app;
    GPtrArray *crew;                 /* CrewMember * */
    gboolean loaded, custom_logo;
    GdkPixbuf *logo_big;             /* the logo used by the About window: the user's picture or the embedded medal */
    Panel *pn;
    GtkWidget *area, *hdr_img, *lead_img;
    /* Options > Crew manifest */
    GtkWidget *o_card, *o_list, *o_name, *o_rank, *o_note, *o_status, *o_logo_lbl;
    gboolean o_busy;
} AB;

/* ------------------------------------------------------------------ files */
static char *ab_dir(void) { return g_build_filename(g_get_user_config_dir(), "acds_browser", NULL); }
static char *ab_crew_path(void) { return g_build_filename(g_get_user_config_dir(), "acds_browser", "crew.conf", NULL); }
static char *ab_logo_path(void) { return g_build_filename(g_get_user_config_dir(), "acds_browser", "crew_logo.png", NULL); }

static void crew_free(gpointer p) { CrewMember *m = p; g_free(m->name); g_free(m->rank); g_free(m->note); g_free(m); }
static CrewMember *crew_new(const char *n, const char *r, const char *o) {
    CrewMember *m = g_new0(CrewMember, 1);
    m->name = g_strdup(n ? n : ""); m->rank = g_strdup(r ? r : ""); m->note = g_strdup(o ? o : "");
    return m;
}
static char *ab_clean(const char *s, int maxchars) {      /* one line, trimmed, limited: the text is only ever drawn as plain text */
    char *c = g_strdup(s ? s : "");
    for (char *p = c; *p; p++) if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
    g_strstrip(c);
    if (g_utf8_strlen(c, -1) > maxchars) { char *e = g_utf8_offset_to_pointer(c, maxchars); *e = 0; }
    if (!g_utf8_validate(c, -1, NULL)) c[0] = 0;
    return c;
}
static void ab_crew_load(void) {
    if (AB.loaded) return;
    AB.loaded = TRUE;
    AB.crew = g_ptr_array_new_with_free_func(crew_free);
    GKeyFile *kf = g_key_file_new(); char *p = ab_crew_path();
    if (g_key_file_load_from_file(kf, p, G_KEY_FILE_NONE, NULL)) {
        int n = CLAMP(g_key_file_get_integer(kf, "crew", "count", NULL), 0, AB_MAX_CREW);
        for (int i = 0; i < n; i++) {
            char g[24]; g_snprintf(g, sizeof g, "m%d", i);
            char *nm = g_key_file_get_string(kf, g, "name", NULL), *rk = g_key_file_get_string(kf, g, "rank", NULL), *nt = g_key_file_get_string(kf, g, "note", NULL);
            char *a = ab_clean(nm, 60), *b = ab_clean(rk, 40), *c = ab_clean(nt, 90);
            if (*a) g_ptr_array_add(AB.crew, crew_new(a, b, c));
            g_free(nm); g_free(rk); g_free(nt); g_free(a); g_free(b); g_free(c);
        }
    }
    g_key_file_free(kf); g_free(p);
}
static void ab_crew_save(void) {
    GKeyFile *kf = g_key_file_new();
    g_key_file_set_integer(kf, "crew", "count", (int)AB.crew->len);
    for (guint i = 0; i < AB.crew->len; i++) {
        CrewMember *m = AB.crew->pdata[i]; char g[24]; g_snprintf(g, sizeof g, "m%u", i);
        g_key_file_set_string(kf, g, "name", m->name); g_key_file_set_string(kf, g, "rank", m->rank); g_key_file_set_string(kf, g, "note", m->note);
    }
    char *d = ab_dir(), *p = ab_crew_path(); g_mkdir_with_parents(d, 0700);
    g_key_file_save_to_file(kf, p, NULL);
    g_free(d); g_free(p); g_key_file_free(kf);
}

/* ------------------------------------------------------------------ the logo */
static GdkPixbuf *ab_pb_mem(const unsigned char *d, gsize n) {
    GInputStream *s = g_memory_input_stream_new_from_data(d, (gssize)n, NULL);
    GdkPixbuf *pb = gdk_pixbuf_new_from_stream(s, NULL, NULL);
    g_object_unref(s);
    return pb;
}
static GdkPixbuf *ab_pb_fit(GdkPixbuf *src, int px) {      /* scaled to fit a px x px box, aspect kept */
    int w = gdk_pixbuf_get_width(src), h = gdk_pixbuf_get_height(src);
    if (w < 1 || h < 1) return NULL;
    double s = (double)px / MAX(w, h);
    return gdk_pixbuf_scale_simple(src, MAX(1, (int)(w * s + 0.5)), MAX(1, (int)(h * s + 0.5)), GDK_INTERP_HYPER);
}
static void ab_logo_reload(void) {
    if (AB.logo_big) { g_object_unref(AB.logo_big); AB.logo_big = NULL; }
    AB.custom_logo = FALSE;
    char *p = ab_logo_path();
    if (g_file_test(p, G_FILE_TEST_IS_REGULAR)) {
        GdkPixbuf *pb = gdk_pixbuf_new_from_file(p, NULL);
        if (pb) { AB.logo_big = pb; AB.custom_logo = TRUE; }
    }
    g_free(p);
    if (!AB.logo_big) AB.logo_big = ab_pb_mem(ACDS_LOGO_ABOUT, sizeof ACDS_LOGO_ABOUT);
}
/* a small version for the header bar and the window icon (the embedded small ones are used while the logo is the stock medal) */
static GdkPixbuf *ab_logo_small(int px) {
    if (!AB.logo_big) ab_logo_reload();
    if (!AB.custom_logo) {
        gboolean big = px > 48;
        GdkPixbuf *pb = big ? ab_pb_mem(ACDS_LOGO_HDR, sizeof ACDS_LOGO_HDR) : ab_pb_mem(ACDS_LOGO_WIN, sizeof ACDS_LOGO_WIN);
        if (pb) { GdkPixbuf *r = ab_pb_fit(pb, px); g_object_unref(pb); if (r) return r; }
    }
    return ab_pb_fit(AB.logo_big, px);
}
static void ab_set_image(GtkWidget *img, int px) {
    if (!img) return;
    GdkPixbuf *pb = ab_logo_small(px * gtk_widget_get_scale_factor(img));
    if (pb) {
        cairo_surface_t *sf = gdk_cairo_surface_create_from_pixbuf(pb, gtk_widget_get_scale_factor(img), gtk_widget_get_window(img));
        gtk_image_set_from_surface(GTK_IMAGE(img), sf);
        if (sf) cairo_surface_destroy(sf);
        g_object_unref(pb);
    }
}
static void ab_refresh_icons(void) {
    ab_set_image(AB.hdr_img, 40);
    ab_set_image(AB.lead_img, 28);
    if (AB.app && AB.app->window) {
        GdkPixbuf *pb = ab_logo_small(64);
        if (pb) { gtk_window_set_icon(GTK_WINDOW(AB.app->window), pb); g_object_unref(pb); }
    }
    if (AB.area) gtk_widget_queue_draw(AB.area);
}

/* ------------------------------------------------------------------ drawing helpers */
static const double AB_GOLD[3] = { 0.86, 0.69, 0.30 }, AB_GOLD_L[3] = { 0.97, 0.86, 0.55 }, AB_PALE[3] = { 0.74, 0.82, 0.96 },
                    AB_INK[3] = { 0.20, 0.13, 0.06 }, AB_NAVY[3] = { 0.10, 0.20, 0.45 }, AB_BROWN[3] = { 0.47, 0.31, 0.12 };

static PangoLayout *ab_pl(cairo_t *cr, const char *s, const char *fam, gboolean it, gboolean bold, double px, double wpx, PangoAlignment al, double ls, gboolean one_line) {
    PangoLayout *l = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string(fam);
    pango_font_description_set_style(fd, it ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    pango_font_description_set_weight(fd, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_font_description_set_absolute_size(fd, px * PANGO_SCALE);
    pango_layout_set_font_description(l, fd);
    pango_font_description_free(fd);
    if (ls > 0) { PangoAttrList *al2 = pango_attr_list_new(); pango_attr_list_insert(al2, pango_attr_letter_spacing_new((int)(ls * PANGO_SCALE))); pango_layout_set_attributes(l, al2); pango_attr_list_unref(al2); }
    pango_layout_set_text(l, s ? s : "", -1);                 /* plain text, never markup */
    pango_layout_set_width(l, (int)(MAX(wpx, 8) * PANGO_SCALE));
    pango_layout_set_alignment(l, al);
    if (one_line) pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END); else pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
    return l;
}
static double ab_text(cairo_t *cr, gboolean draw, const char *s, const char *fam, gboolean it, gboolean bold, double px, double x, double y, double w,
                      PangoAlignment al, const double *c, double alpha, double ls) {
    PangoLayout *l = ab_pl(cr, s, fam, it, bold, px, w, al, ls, FALSE);
    int pw, ph; pango_layout_get_pixel_size(l, &pw, &ph);
    if (draw) { cairo_set_source_rgba(cr, c[0], c[1], c[2], alpha); cairo_move_to(cr, x, y); pango_cairo_show_layout(cr, l); }
    g_object_unref(l);
    return ph;
}
static void ab_rule(cairo_t *cr, double x1, double x2, double y, const double *c, double alpha, double S, gboolean diamond) {
    cairo_set_source_rgba(cr, c[0], c[1], c[2], alpha); cairo_set_line_width(cr, 1.2 * S);
    double mid = (x1 + x2) / 2, gap = diamond ? 14 * S : 0;
    cairo_move_to(cr, x1, y); cairo_line_to(cr, mid - gap, y); cairo_move_to(cr, mid + gap, y); cairo_line_to(cr, x2, y); cairo_stroke(cr);
    if (diamond) {
        double d = 5.5 * S;
        cairo_move_to(cr, mid, y - d); cairo_line_to(cr, mid + d, y); cairo_line_to(cr, mid, y + d); cairo_line_to(cr, mid - d, y); cairo_close_path(cr); cairo_fill(cr);
        for (int k = -1; k <= 1; k += 2) { cairo_arc(cr, mid + k * (gap - 2 * S), y, 1.6 * S, 0, 2 * G_PI); cairo_fill(cr); }
    }
}
static void ab_dots(cairo_t *cr, double x1, double x2, double y, double S, double alpha) {
    cairo_set_source_rgba(cr, AB_BROWN[0], AB_BROWN[1], AB_BROWN[2], alpha);
    for (double x = x1; x < x2; x += 6.5 * S) { cairo_arc(cr, x, y, 0.95 * S, 0, 2 * G_PI); cairo_fill(cr); }
}

/* one line of the roll: "1.  Name .................. RANK" with the duty in small italics underneath */
static double ab_row(cairo_t *cr, gboolean draw, int idx, const CrewMember *m, double x, double y, double w, double S, gboolean band) {
    double numw = 46 * S, rankw = MIN(w * 0.34, 250 * S);
    char num[16]; g_snprintf(num, sizeof num, "%d.", idx + 1);
    char *up = m ? g_utf8_strup(m->rank, -1) : g_strdup("");
    PangoLayout *ln = ab_pl(cr, m ? m->name : "", AB_CAL, TRUE, FALSE, 26 * S, w - numw - rankw - 20 * S, PANGO_ALIGN_LEFT, 0, TRUE);
    PangoLayout *lr = ab_pl(cr, up, AB_SER, FALSE, TRUE, 13 * S, rankw, PANGO_ALIGN_RIGHT, 1.2 * S, TRUE);
    PangoLayout *lo = ab_pl(cr, m ? m->note : "", AB_SER, TRUE, FALSE, 14 * S, w - numw - 6 * S, PANGO_ALIGN_LEFT, 0, FALSE);
    PangoLayout *lnum = ab_pl(cr, num, AB_SER, FALSE, TRUE, 14 * S, numw, PANGO_ALIGN_LEFT, 0, TRUE);
    int nw, nh, rw, rh, ow, oh; pango_layout_get_pixel_size(ln, &nw, &nh); pango_layout_get_pixel_size(lr, &rw, &rh); pango_layout_get_pixel_size(lo, &ow, &oh);
    gboolean has_note = m && m->note[0];
    double top = 7 * S, rowh = top + MAX(nh, 30 * S) + (has_note ? oh + 2 * S : 0) + 9 * S;
    if (draw) {
        if (band) { cairo_set_source_rgba(cr, 0.45, 0.28, 0.05, 0.07); cairo_rectangle(cr, x - 6 * S, y, w + 12 * S, rowh); cairo_fill(cr); }
        double bn = pango_layout_get_baseline(ln) / (double)PANGO_SCALE;
        double by = y + top + bn;
        cairo_set_source_rgba(cr, AB_BROWN[0], AB_BROWN[1], AB_BROWN[2], m ? 0.9 : 0.4);
        cairo_move_to(cr, x + 4 * S, by - pango_layout_get_baseline(lnum) / (double)PANGO_SCALE); pango_cairo_show_layout(cr, lnum);
        if (m) {
            cairo_set_source_rgba(cr, AB_INK[0], AB_INK[1], AB_INK[2], 1);
            cairo_move_to(cr, x + numw, y + top); pango_cairo_show_layout(cr, ln);
            cairo_set_source_rgba(cr, AB_NAVY[0], AB_NAVY[1], AB_NAVY[2], 1);
            cairo_move_to(cr, x + w - rankw, by - pango_layout_get_baseline(lr) / (double)PANGO_SCALE); pango_cairo_show_layout(cr, lr);
            ab_dots(cr, x + numw + nw + 10 * S, x + w - rw - 10 * S, by - 2 * S, S, 0.5);
            if (has_note) {
                cairo_set_source_rgba(cr, AB_BROWN[0], AB_BROWN[1], AB_BROWN[2], 0.95);
                cairo_move_to(cr, x + numw + 4 * S, y + top + nh + 1 * S); pango_cairo_show_layout(cr, lo);
            }
        } else ab_dots(cr, x + numw, x + w, by - 2 * S, S, 0.4);
    }
    g_object_unref(ln); g_object_unref(lr); g_object_unref(lo); g_object_unref(lnum); g_free(up);
    return rowh;
}
/* everything written on the parchment; returns its height */
static double ab_scroll_text(cairo_t *cr, gboolean draw, double x, double y, double w, double S) {
    double y0 = y;
    y += 30 * S;
    y += ab_text(cr, draw, "Ship\xE2\x80\x99s Manifest", AB_CAL, TRUE, FALSE, 46 * S, x, y, w, PANGO_ALIGN_CENTER, AB_INK, 1, 0) + 0;
    y += ab_text(cr, draw, "Names & Ranks of the Ship\xE2\x80\x99s Company", AB_CAL, TRUE, FALSE, 22 * S, x, y, w, PANGO_ALIGN_CENTER, AB_BROWN, 1, 0) + 8 * S;
    if (draw) ab_rule(cr, x + w * 0.08, x + w * 0.92, y + 6 * S, AB_BROWN, 0.85, S, TRUE);
    y += 24 * S;
    if (draw) {                                       /* ledger heading */
        ab_text(cr, TRUE, "NO.", AB_SER, FALSE, TRUE, 11 * S, x + 4 * S, y, 60 * S, PANGO_ALIGN_LEFT, AB_BROWN, 0.9, 1.5 * S);
        ab_text(cr, TRUE, "NAME", AB_SER, FALSE, TRUE, 11 * S, x + 46 * S, y, w, PANGO_ALIGN_LEFT, AB_BROWN, 0.9, 1.5 * S);
        ab_text(cr, TRUE, "RANK", AB_SER, FALSE, TRUE, 11 * S, x, y, w, PANGO_ALIGN_RIGHT, AB_BROWN, 0.9, 1.5 * S);
    }
    y += 18 * S;
    if (draw) { cairo_set_source_rgba(cr, AB_BROWN[0], AB_BROWN[1], AB_BROWN[2], 0.8); cairo_set_line_width(cr, 1.4 * S); cairo_move_to(cr, x, y); cairo_line_to(cr, x + w, y); cairo_stroke(cr); }
    y += 4 * S;
    guint n = AB.crew ? AB.crew->len : 0;
    if (n == 0) {
        for (int k = 0; k < 3; k++) y += ab_row(cr, draw, k, NULL, x, y, w, S, k % 2 == 0);
        y += 8 * S;
        y += ab_text(cr, draw, "The roll lies open and no names have been signed yet.", AB_CAL, TRUE, FALSE, 22 * S, x, y, w, PANGO_ALIGN_CENTER, AB_INK, 0.95, 0);
        y += ab_text(cr, draw, "Add names in Options \xE2\x96\xB8 Crew manifest.", AB_SER, TRUE, FALSE, 14 * S, x, y + 2 * S, w, PANGO_ALIGN_CENTER, AB_BROWN, 0.95, 0) + 4 * S;
    } else {
        for (guint i = 0; i < n; i++) y += ab_row(cr, draw, (int)i, AB.crew->pdata[i], x, y, w, S, i % 2 == 0);
    }
    y += 8 * S;
    if (draw) ab_rule(cr, x + w * 0.08, x + w * 0.92, y + 4 * S, AB_BROWN, 0.85, S, TRUE);
    y += 20 * S;
    char *cnt = g_strdup_printf(n == 1 ? "%u soul aboard" : "%u souls aboard", n);
    y += ab_text(cr, draw, cnt, AB_CAL, TRUE, FALSE, 24 * S, x, y, w, PANGO_ALIGN_CENTER, AB_INK, 1, 0);
    g_free(cnt);
    y += ab_text(cr, draw, "Entered upon the free network, fair winds to all hands.", AB_SER, TRUE, FALSE, 13 * S, x, y + 1 * S, w, PANGO_ALIGN_CENTER, AB_BROWN, 0.95, 0);
    y += 30 * S;
    return y - y0;
}
static void ab_roller(cairo_t *cr, double x, double y0, double y1, double w, double S) {
    cairo_pattern_t *g = cairo_pattern_create_linear(x, 0, x + w, 0);
    cairo_pattern_add_color_stop_rgb(g, 0.00, 0.30, 0.19, 0.07);
    cairo_pattern_add_color_stop_rgb(g, 0.22, 0.72, 0.52, 0.22);
    cairo_pattern_add_color_stop_rgb(g, 0.42, 0.97, 0.86, 0.55);
    cairo_pattern_add_color_stop_rgb(g, 0.70, 0.66, 0.46, 0.18);
    cairo_pattern_add_color_stop_rgb(g, 1.00, 0.27, 0.17, 0.06);
    cairo_set_source(cr, g); cairo_rectangle(cr, x, y0, w, y1 - y0); cairo_fill(cr); cairo_pattern_destroy(g);
    for (int k = 0; k < 2; k++) {                     /* the turned end knobs */
        double cy = k ? y1 : y0, kw = w * 1.18, kh = 13 * S;
        cairo_save(cr); cairo_translate(cr, x + w / 2, cy); cairo_scale(cr, kw / 2, kh / 2);
        cairo_arc(cr, 0, 0, 1, 0, 2 * G_PI); cairo_restore(cr);
        cairo_pattern_t *kg = cairo_pattern_create_linear(x, 0, x + w, 0);
        cairo_pattern_add_color_stop_rgb(kg, 0, 0.45, 0.30, 0.10); cairo_pattern_add_color_stop_rgb(kg, 0.4, 0.98, 0.88, 0.58); cairo_pattern_add_color_stop_rgb(kg, 1, 0.38, 0.24, 0.08);
        cairo_set_source(cr, kg); cairo_fill_preserve(cr); cairo_pattern_destroy(kg);
        cairo_set_source_rgba(cr, 0.25, 0.15, 0.04, 0.9); cairo_set_line_width(cr, 1.1 * S); cairo_stroke(cr);
    }
}
static void ab_wavy(cairo_t *cr, double x1, double x2, double y, double amp, double phase, gboolean fwd) {
    int steps = 48;
    for (int i = 0; i <= steps; i++) {
        double t = fwd ? i / (double)steps : 1 - i / (double)steps;
        double px = x1 + (x2 - x1) * t, py = y + amp * sin(t * 6.0 * G_PI + phase) + amp * 0.5 * sin(t * 15.0 + phase * 2);
        if (i == 0 && fwd) cairo_move_to(cr, px, py); else cairo_line_to(cr, px, py);
    }
}
/* the whole page: layout when draw is FALSE (returns the height needed for width W), paint when TRUE */
static double ab_page(cairo_t *cr0, double W, double H, gboolean draw) {
    cairo_surface_t *ms = NULL; cairo_t *cr = cr0;
    if (!cr) { ms = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1); cr = cairo_create(ms); }
    if (!AB.logo_big) ab_logo_reload();
    ab_crew_load();
    double S = CLAMP(W / 900.0, 0.72, 1.3), M = CLAMP(W * 0.04, 14, 46), y = M;
    if (draw) {
        cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, 0, H);
        cairo_pattern_add_color_stop_rgb(bg, 0, 0.04, 0.09, 0.20); cairo_pattern_add_color_stop_rgb(bg, 0.5, 0.06, 0.15, 0.33); cairo_pattern_add_color_stop_rgb(bg, 1, 0.03, 0.08, 0.19);
        cairo_set_source(cr, bg); cairo_paint(cr); cairo_pattern_destroy(bg);
        guint32 sd = 2463534242u;                       /* a fixed sprinkle of stars, like the medal's night sky */
        int ns = (int)CLAMP(W * H / 5200.0, 30, 900);
        for (int i = 0; i < ns; i++) {
            sd = sd * 1664525u + 1013904223u; double sx = (sd >> 8) / (double)(1 << 24) * W;
            sd = sd * 1664525u + 1013904223u; double sy = (sd >> 8) / (double)(1 << 24) * H;
            sd = sd * 1664525u + 1013904223u; double r = 0.4 + (sd >> 8) / (double)(1 << 24) * 1.2, a = 0.25 + r * 0.35;
            cairo_set_source_rgba(cr, 0.95, 0.92, 0.80, a); cairo_arc(cr, sx, sy, r, 0, 2 * G_PI); cairo_fill(cr);
        }
    }
    /* logo, centred at the top of everything */
    double L = MIN(CLAMP(W * 0.40, 200, 440), W - 2 * M);
    if (draw && AB.logo_big) {
        double cx = W / 2, cy = y + L / 2;
        cairo_pattern_t *gl = cairo_pattern_create_radial(cx, cy, L * 0.40, cx, cy, L * 0.78);
        cairo_pattern_add_color_stop_rgba(gl, 0, 0.95, 0.75, 0.30, 0.30); cairo_pattern_add_color_stop_rgba(gl, 1, 0.95, 0.75, 0.30, 0);
        cairo_set_source(cr, gl); cairo_arc(cr, cx, cy, L * 0.78, 0, 2 * G_PI); cairo_fill(cr); cairo_pattern_destroy(gl);
        int pw = gdk_pixbuf_get_width(AB.logo_big), ph = gdk_pixbuf_get_height(AB.logo_big);
        double s = L / MAX(pw, ph);
        cairo_save(cr); cairo_translate(cr, cx - pw * s / 2, cy - ph * s / 2); cairo_scale(cr, s, s);
        gdk_cairo_set_source_pixbuf(cr, AB.logo_big, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
        cairo_paint(cr); cairo_restore(cr);
    }
    y += L + 16 * S;
    y += ab_text(cr, draw, "FREEDOM NETWORK NAVIGATOR", AB_SER, FALSE, TRUE, 21 * S, M, y, W - 2 * M, PANGO_ALIGN_CENTER, AB_GOLD_L, 1, 3.5 * S) + 3 * S;
    y += ab_text(cr, draw, "ACDS Unified Auditing Navigation Engine  \xC2\xB7  version 18", AB_SER, TRUE, FALSE, 14 * S, M, y, W - 2 * M, PANGO_ALIGN_CENTER, AB_PALE, 0.9, 0.5 * S);
    y += 14 * S;
    if (draw) ab_rule(cr, W * 0.22, W * 0.78, y, AB_GOLD, 0.9, S, TRUE);
    y += 26 * S;
    /* the scroll */
    double sw = MIN(W - 2 * M, 880 * S), sx = (W - sw) / 2, roller = 26 * S;
    double tx = sx + roller * 1.1 + 22 * S, tw = sw - roller * 2.2 - 44 * S;
    double th = ab_scroll_text(cr, FALSE, tx, 0, tw, S), sy = y;
    if (draw) {
        double x1 = sx + roller * 0.5, x2 = sx + sw - roller * 0.5, r0 = sy - 12 * S, r1 = sy + th + 12 * S;
        cairo_set_source_rgba(cr, 0, 0, 0, 0.35);                       /* shadow */
        cairo_rectangle(cr, sx + 8 * S, r0 + 10 * S, sw, r1 - r0); cairo_fill(cr);
        cairo_new_path(cr); ab_wavy(cr, x1, x2, sy, 3.2 * S, 0.4, TRUE); ab_wavy(cr, x1, x2, sy + th, 3.2 * S, 1.9, FALSE); cairo_close_path(cr);
        cairo_pattern_t *pg = cairo_pattern_create_linear(x1, 0, x2, 0);
        cairo_pattern_add_color_stop_rgb(pg, 0.0, 0.80, 0.65, 0.38); cairo_pattern_add_color_stop_rgb(pg, 0.10, 0.93, 0.84, 0.60);
        cairo_pattern_add_color_stop_rgb(pg, 0.5, 0.97, 0.91, 0.74); cairo_pattern_add_color_stop_rgb(pg, 0.90, 0.93, 0.84, 0.60); cairo_pattern_add_color_stop_rgb(pg, 1.0, 0.79, 0.63, 0.36);
        cairo_set_source(cr, pg); cairo_fill_preserve(cr); cairo_pattern_destroy(pg);
        cairo_set_source_rgba(cr, 0.35, 0.22, 0.07, 0.8); cairo_set_line_width(cr, 1.2 * S); cairo_stroke(cr);
        /* double ruled border with corner curls */
        double bx = x1 + 12 * S, bx2 = x2 - 12 * S, by = sy + 12 * S, by2 = sy + th - 12 * S;
        cairo_set_source_rgba(cr, AB_BROWN[0], AB_BROWN[1], AB_BROWN[2], 0.85);
        cairo_set_line_width(cr, 2.2 * S); cairo_rectangle(cr, bx, by, bx2 - bx, by2 - by); cairo_stroke(cr);
        cairo_set_line_width(cr, 0.9 * S); cairo_rectangle(cr, bx + 5 * S, by + 5 * S, bx2 - bx - 10 * S, by2 - by - 10 * S); cairo_stroke(cr);
        for (int k = 0; k < 4; k++) {
            double cx = (k & 1) ? bx2 : bx, cy = (k & 2) ? by2 : by, dx = (k & 1) ? -1 : 1, dy = (k & 2) ? -1 : 1;
            cairo_set_line_width(cr, 1.3 * S);
            cairo_arc(cr, cx + dx * 14 * S, cy + dy * 14 * S, 9 * S, 0, 2 * G_PI); cairo_stroke(cr);
            cairo_arc(cr, cx + dx * 14 * S, cy + dy * 14 * S, 3 * S, 0, 2 * G_PI); cairo_fill(cr);
        }
        ab_scroll_text(cr, TRUE, tx, sy, tw, S);
        ab_roller(cr, sx, r0, r1, roller, S);
        ab_roller(cr, sx + sw - roller, r0, r1, roller, S);
    }
    y = sy + th + 12 * S + 6 * S;
    y += M;
    if (ms) { cairo_destroy(cr); cairo_surface_destroy(ms); }
    return y;
}

/* ---- the drawing area that holds all of it: its height follows its width, so the panel scrolls when the list grows ---- */
typedef struct { GtkDrawingArea parent; } AboutArea;
typedef struct { GtkDrawingAreaClass parent; } AboutAreaClass;
GType about_area_get_type(void);
G_DEFINE_TYPE(AboutArea, about_area, GTK_TYPE_DRAWING_AREA)
static void about_area_gpw(GtkWidget *w, gint *min, gint *nat) { *min = 340; *nat = 760; }
static void about_area_ghfw(GtkWidget *w, gint width, gint *min, gint *nat) { *min = *nat = (gint)ceil(ab_page(NULL, MAX(width, 340), 0, FALSE)); }
static void about_area_ghh(GtkWidget *w, gint *min, gint *nat) { *min = *nat = (gint)ceil(ab_page(NULL, 760, 0, FALSE)); }
static GtkSizeRequestMode about_area_mode(GtkWidget *w) { return GTK_SIZE_REQUEST_HEIGHT_FOR_WIDTH; }
static void about_area_class_init(AboutAreaClass *k) {
    GtkWidgetClass *wc = GTK_WIDGET_CLASS(k);
    wc->get_request_mode = about_area_mode;
    wc->get_preferred_width = about_area_gpw; wc->get_preferred_height_for_width = about_area_ghfw; wc->get_preferred_height = about_area_ghh;
}
static void about_area_init(AboutArea *a) {}
static gboolean about_draw(GtkWidget *w, cairo_t *cr, gpointer d) {
    ab_page(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w), TRUE);
    return FALSE;
}

/* ------------------------------------------------------------------ the About panel */
static double ab_ppmm(GtkWidget *w) {                 /* logical pixels per millimetre of the monitor the window is on */
    double v = 96.0 / 25.4;
    GdkDisplay *d = gtk_widget_get_display(w); GdkWindow *gw = gtk_widget_get_window(w);
    GdkMonitor *m = gw ? gdk_display_get_monitor_at_window(d, gw) : gdk_display_get_primary_monitor(d);
    if (m) { GdkRectangle g; gdk_monitor_get_geometry(m, &g); int mm = gdk_monitor_get_width_mm(m); if (mm > 0) { double r = (double)g.width / mm; if (r >= 2.4 && r <= 9.0) v = r; } }
    return v;
}
static void ab_changed(void);
static void ab_to_options(GtkButton *b, gpointer d);
static void ab_build_panel(void) {
    GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    AB.area = g_object_new(about_area_get_type(), NULL);
    g_signal_connect(AB.area, "draw", G_CALLBACK(about_draw), NULL);
    {   AtkObject *ao = gtk_widget_get_accessible(AB.area);
        if (ao) atk_object_set_name(ao, "About Freedom Network Navigator and the ship's manifest of names and ranks"); }
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sw), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(sw), AB.area);
    gtk_box_pack_start(GTK_BOX(col), sw, TRUE, TRUE, 0);
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 6);
    GtkWidget *hint = gtk_label_new("Add, change or remove names, and change the logo, in Options \xE2\x96\xB8 Crew manifest.");
    gtk_label_set_xalign(GTK_LABEL(hint), 0); gtk_label_set_ellipsize(GTK_LABEL(hint), PANGO_ELLIPSIZE_END);
    GtkWidget *go = gtk_button_new_with_label("Edit names and logo \xE2\x96\xB8");
    gtk_widget_set_tooltip_text(go, "Open the Crew manifest controls in the Options page");
    g_signal_connect(go, "clicked", G_CALLBACK(ab_to_options), NULL);
    gtk_box_pack_start(GTK_BOX(bar), hint, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(bar), go, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(col), bar, FALSE, FALSE, 0);
    gtk_widget_show_all(col);
    AB.pn = pn_generic_new(AB.app, "About Freedom Network Navigator", col, 900, 760);
    AB.pn->state = PS_HIDDEN; gtk_widget_hide(AB.pn->frame);
}
static void ab_open(void) {
    if (!AB.app) return;
    if (!AB.pn) ab_build_panel();
    int ow, oh; pn_stage(&ow, &oh);
    double ppmm = ab_ppmm(AB.app->window);
    int w = (int)MIN(300 * ppmm, ow * 0.94), h = (int)MIN(250 * ppmm, oh * 0.94);     /* 30 cm x 25 cm, shrunk to fit small screens */
    w = MAX(w, PN_MIN_W + 60); h = MAX(h, PN_MIN_H + 120);
    if (AB.pn->state == PS_HIDDEN) {
        AB.pn->sw = w; AB.pn->sh = h; AB.pn->sx = MAX(0, (ow - w) / 2); AB.pn->sy = MAX(0, (oh - h) / 2);
    }
    gtk_widget_queue_resize(AB.area);
    pn_show(AB.pn);
    pn_raise(AB.pn);
}
static void on_ab_logo_click(GtkButton *b, gpointer d) { ab_open(); }
static GtkWidget *about_logo_button(BrowserApp *app) {
    AB.app = app;
    GtkWidget *b = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_focus_on_click(b, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "ab-logo-btn");
    AB.hdr_img = gtk_image_new();
    ab_set_image(AB.hdr_img, 40);
    gtk_container_add(GTK_CONTAINER(b), AB.hdr_img);
    gtk_widget_set_tooltip_text(b, "About Freedom Network Navigator \xE2\x80\x94 click to open the ship's manifest");
    {   AtkObject *ao = gtk_widget_get_accessible(b); if (ao) atk_object_set_name(ao, "About Freedom Network Navigator"); }
    g_signal_connect(b, "clicked", G_CALLBACK(on_ab_logo_click), NULL);
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}
/* the small non-clickable logo at the far left of the header bar, and the window icon */
static GtkWidget *about_lead_icon(BrowserApp *app) {
    AB.app = app;
    AB.lead_img = gtk_image_new();
    ab_set_image(AB.lead_img, 28);
    return AB.lead_img;
}

/* ------------------------------------------------------------------ Options > Crew manifest */
static void ab_opt_fill(void) {
    if (!AB.o_list) return;
    int keep = -1;
    GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(AB.o_list));
    if (sel) keep = gtk_list_box_row_get_index(sel);
    AB.o_busy = TRUE;
    GList *kids = gtk_container_get_children(GTK_CONTAINER(AB.o_list));
    for (GList *k = kids; k; k = k->next) gtk_widget_destroy(k->data);
    g_list_free(kids);
    for (guint i = 0; i < AB.crew->len; i++) {
        CrewMember *m = AB.crew->pdata[i];
        char *t = g_strdup_printf("%u.  %s%s%s%s%s", i + 1, m->name, m->rank[0] ? "  \xE2\x80\x94  " : "", m->rank, m->note[0] ? "   \xC2\xB7 " : "", m->note);
        GtkWidget *l = gtk_label_new(t);
        gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
        gtk_widget_set_margin_start(l, 6); gtk_widget_set_margin_end(l, 6); gtk_widget_set_margin_top(l, 3); gtk_widget_set_margin_bottom(l, 3);
        gtk_container_add(GTK_CONTAINER(AB.o_list), l);
        g_free(t);
    }
    if (!AB.crew->len) {
        GtkWidget *l = gtk_label_new("No names yet. Type a name and rank below, then press Add.");
        gtk_widget_set_opacity(l, 0.7); gtk_widget_set_margin_top(l, 8); gtk_widget_set_margin_bottom(l, 8);
        gtk_container_add(GTK_CONTAINER(AB.o_list), l);
        gtk_widget_set_sensitive(l, FALSE);
    }
    gtk_widget_show_all(AB.o_list);
    if (keep >= 0 && keep < (int)AB.crew->len) gtk_list_box_select_row(GTK_LIST_BOX(AB.o_list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(AB.o_list), keep));
    AB.o_busy = FALSE;
    if (AB.o_logo_lbl) gtk_label_set_text(GTK_LABEL(AB.o_logo_lbl), AB.custom_logo ? "Logo: your own picture" : "Logo: the Freedom Network Navigator medal (default)");
}
static void ab_opt_say(const char *m) { if (AB.o_status) gtk_label_set_text(GTK_LABEL(AB.o_status), m); }
static void ab_changed(void) {
    ab_crew_save();
    ab_opt_fill();
    if (AB.area) { gtk_widget_queue_resize(AB.area); gtk_widget_queue_draw(AB.area); }
}
static int ab_sel(void) {
    GtkListBoxRow *r = AB.o_list ? gtk_list_box_get_selected_row(GTK_LIST_BOX(AB.o_list)) : NULL;
    int i = r ? gtk_list_box_row_get_index(r) : -1;
    return i >= 0 && i < (int)AB.crew->len ? i : -1;
}
static const char *ab_rank_text(void) { return gtk_entry_get_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank)))); }
static void ab_on_row_selected(GtkListBox *lb, GtkListBoxRow *row, gpointer d) {
    if (AB.o_busy) return;
    int i = ab_sel();
    if (i < 0) return;
    CrewMember *m = AB.crew->pdata[i];
    gtk_entry_set_text(GTK_ENTRY(AB.o_name), m->name);
    gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank))), m->rank);
    gtk_entry_set_text(GTK_ENTRY(AB.o_note), m->note);
    ab_opt_say("Change the boxes and press \xE2\x80\x9CUpdate selected\xE2\x80\x9D, or press Remove.");
}
static void ab_on_add(GtkButton *b, gpointer d) {
    char *n = ab_clean(gtk_entry_get_text(GTK_ENTRY(AB.o_name)), 60), *r = ab_clean(ab_rank_text(), 40), *o = ab_clean(gtk_entry_get_text(GTK_ENTRY(AB.o_note)), 90);
    if (!*n) ab_opt_say("Type a name first.");
    else if (AB.crew->len >= AB_MAX_CREW) ab_opt_say("The roll is full.");
    else {
        g_ptr_array_add(AB.crew, crew_new(n, r, o));
        gtk_entry_set_text(GTK_ENTRY(AB.o_name), ""); gtk_entry_set_text(GTK_ENTRY(AB.o_note), "");
        ab_changed();
        char *m = g_strdup_printf("Signed: %s.", n); ab_opt_say(m); g_free(m);
        gtk_widget_grab_focus(AB.o_name);
    }
    g_free(n); g_free(r); g_free(o);
}
static void ab_on_update(GtkButton *b, gpointer d) {
    int i = ab_sel();
    if (i < 0) { ab_opt_say("Pick a name in the list first."); return; }
    char *n = ab_clean(gtk_entry_get_text(GTK_ENTRY(AB.o_name)), 60), *r = ab_clean(ab_rank_text(), 40), *o = ab_clean(gtk_entry_get_text(GTK_ENTRY(AB.o_note)), 90);
    if (!*n) ab_opt_say("A name cannot be empty. Use Remove to take it off the roll.");
    else {
        CrewMember *m = AB.crew->pdata[i];
        g_free(m->name); g_free(m->rank); g_free(m->note); m->name = n; m->rank = r; m->note = o; n = r = o = NULL;
        ab_changed(); ab_opt_say("Updated.");
    }
    g_free(n); g_free(r); g_free(o);
}
static void ab_on_remove(GtkButton *b, gpointer d) {
    int i = ab_sel();
    if (i < 0) { ab_opt_say("Pick a name in the list first."); return; }
    g_ptr_array_remove_index(AB.crew, (guint)i);
    gtk_entry_set_text(GTK_ENTRY(AB.o_name), ""); gtk_entry_set_text(GTK_ENTRY(AB.o_note), "");
    gtk_list_box_unselect_all(GTK_LIST_BOX(AB.o_list));
    ab_changed(); ab_opt_say("Removed from the roll.");
}
static void ab_on_move(GtkButton *b, gpointer d) {
    int i = ab_sel(), dir = GPOINTER_TO_INT(d), j = i + dir;
    if (i < 0) { ab_opt_say("Pick a name in the list first."); return; }
    if (j < 0 || j >= (int)AB.crew->len) return;
    gpointer a = AB.crew->pdata[i]; AB.crew->pdata[i] = AB.crew->pdata[j]; AB.crew->pdata[j] = a;
    ab_changed();
    AB.o_busy = TRUE; gtk_list_box_select_row(GTK_LIST_BOX(AB.o_list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(AB.o_list), j)); AB.o_busy = FALSE;
}
static void ab_on_logo_choose(GtkButton *b, gpointer d) {
    GtkWidget *dlg = gtk_file_chooser_dialog_new("Choose a picture for the About window", GTK_WINDOW(AB.app->window), GTK_FILE_CHOOSER_ACTION_OPEN,
                                                 "_Cancel", GTK_RESPONSE_CANCEL, "_Use this picture", GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, "Pictures (PNG, JPEG, GIF, SVG, WebP...)");
    gtk_file_filter_add_pixbuf_formats(f);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dlg), f);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *fn = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        GdkPixbuf *pb = fn ? gdk_pixbuf_new_from_file(fn, NULL) : NULL;
        GdkPixbuf *fit = pb ? ab_pb_fit(pb, 768) : NULL;
        char *dir = ab_dir(), *lp = ab_logo_path();
        g_mkdir_with_parents(dir, 0700);
        if (fit && gdk_pixbuf_save(fit, lp, "png", NULL, NULL)) { ab_logo_reload(); ab_refresh_icons(); ab_changed(); ab_opt_say("Logo changed."); }
        else ab_opt_say("That file is not a picture this browser can read.");
        g_free(dir); g_free(lp); g_free(fn);
        if (pb) g_object_unref(pb);
        if (fit) g_object_unref(fit);
    }
    gtk_widget_destroy(dlg);
}
static void ab_on_logo_default(GtkButton *b, gpointer d) {
    char *lp = ab_logo_path(); g_unlink(lp); g_free(lp);
    ab_logo_reload(); ab_refresh_icons(); ab_changed(); ab_opt_say("Back to the default logo.");
}
static void ab_on_open_about(GtkButton *b, gpointer d) { ab_open(); }
static gboolean ab_scroll_idle(gpointer d) {
    if (!AB.o_card) return G_SOURCE_REMOVE;
    GtkWidget *sw = gtk_widget_get_ancestor(AB.o_card, GTK_TYPE_SCROLLED_WINDOW), *page = gtk_widget_get_parent(AB.o_card);
    int x, y;
    if (sw && page && gtk_widget_translate_coordinates(AB.o_card, page, 0, 0, &x, &y)) {
        GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
        gtk_adjustment_set_value(a, CLAMP((double)y - 6, 0, MAX(0, gtk_adjustment_get_upper(a) - gtk_adjustment_get_page_size(a))));
    }
    return G_SOURCE_REMOVE;
}
static void ab_to_options(GtkButton *b, gpointer d) {
    show_right_page(AB.app, "opts");
    g_timeout_add(120, ab_scroll_idle, NULL);
}
static GtkWidget *ab_labeled(const char *label, GtkWidget *w) {
    GtkWidget *bx = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *l = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_widget_set_opacity(l, 0.75);
    gtk_box_pack_start(GTK_BOX(bx), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(bx), w, FALSE, FALSE, 0);
    return bx;
}
static GtkWidget *about_options_card(void) {
    ab_crew_load();
    GtkWidget *c;
    GtkWidget *card = opt_card("Crew manifest and logo", "The names and ranks shown on the scroll in the About window (click the round logo in the header bar), and the picture shown at its top.", &c);
    AB.o_card = card;
    AB.o_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(AB.o_list), GTK_SELECTION_SINGLE);
    g_signal_connect(AB.o_list, "row-selected", G_CALLBACK(ab_on_row_selected), NULL);
    GtkWidget *lsw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(lsw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(lsw), GTK_SHADOW_IN);
    gtk_widget_set_size_request(lsw, -1, 150);
    gtk_container_add(GTK_CONTAINER(lsw), AB.o_list);
    gtk_box_pack_start(GTK_BOX(c), lsw, FALSE, FALSE, 0);

    AB.o_name = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(AB.o_name), 60); gtk_entry_set_placeholder_text(GTK_ENTRY(AB.o_name), "e.g. Jane Smith");
    AB.o_rank = gtk_combo_box_text_new_with_entry();
    static const char *ranks[] = { "Captain", "First Mate", "Second Mate", "Navigator", "Quartermaster", "Boatswain", "Helmsman", "Chief Engineer", "Engineer", "Gunner", "Purser", "Surgeon", "Ship's Cook", "Able Seaman", "Deckhand", "Lookout", "Cabin Boy", "Cabin Girl", "Ship's Cat", NULL };
    for (int i = 0; ranks[i]; i++) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(AB.o_rank), ranks[i]);
    gtk_entry_set_max_length(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank))), 40);
    gtk_entry_set_placeholder_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(AB.o_rank))), "pick or type a rank");
    AB.o_note = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(AB.o_note), 90); gtk_entry_set_placeholder_text(GTK_ENTRY(AB.o_note), "optional: duty, station or a few words");
    g_signal_connect(AB.o_name, "activate", G_CALLBACK(ab_on_add), NULL);
    g_signal_connect(AB.o_note, "activate", G_CALLBACK(ab_on_add), NULL);
    gtk_box_pack_start(GTK_BOX(c), ab_labeled("Name", AB.o_name), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(c), ab_labeled("Rank", AB.o_rank), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(c), ab_labeled("Duty or note", AB.o_note), FALSE, FALSE, 0);

    GtkWidget *fb = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(fb), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(fb), 3);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(fb), TRUE);
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Add to the roll", "Sign the name above onto the end of the list (or press Enter in the Name box)", G_CALLBACK(ab_on_add), NULL));
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Update selected", "Replace the selected entry with what is in the boxes above", G_CALLBACK(ab_on_update), NULL));
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Remove selected", "Take the selected name off the roll", G_CALLBACK(ab_on_remove), NULL));
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Move up \xE2\x96\xB2", "Move the selected name up the list", G_CALLBACK(ab_on_move), GINT_TO_POINTER(-1)));
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Move down \xE2\x96\xBC", "Move the selected name down the list", G_CALLBACK(ab_on_move), GINT_TO_POINTER(1)));
    gtk_container_add(GTK_CONTAINER(fb), opt_btn("Open the manifest", "Show the About window", G_CALLBACK(ab_on_open_about), NULL));
    gtk_box_pack_start(GTK_BOX(c), fb, FALSE, FALSE, 2);

    gtk_box_pack_start(GTK_BOX(c), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
    AB.o_logo_lbl = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(AB.o_logo_lbl), 0);
    gtk_box_pack_start(GTK_BOX(c), AB.o_logo_lbl, FALSE, FALSE, 0);
    GtkWidget *lr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(lr), opt_btn("Choose a picture\xE2\x80\xA6", "Use any picture from your hard drive as the logo (header button, window icon and About window)", G_CALLBACK(ab_on_logo_choose), NULL), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(lr), opt_btn("Use the default logo", "Go back to the built-in Freedom Network Navigator medal", G_CALLBACK(ab_on_logo_default), NULL), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(c), lr, FALSE, FALSE, 0);
    AB.o_status = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(AB.o_status), 0); gtk_label_set_line_wrap(GTK_LABEL(AB.o_status), TRUE);
    gtk_box_pack_start(GTK_BOX(c), AB.o_status, FALSE, FALSE, 0);
    if (!AB.logo_big) ab_logo_reload();
    ab_opt_fill();
    return card;
}
