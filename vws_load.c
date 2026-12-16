/*
 * vws_load.c -- turn a .vws file back into a VwsForm.
 *
 * A .vws file is a Wua script, so loading is: read it, run it through .WET,
 * then walk the built widget tree.  The designer's view and the running app
 * therefore agree by construction -- there is no separate design format to
 * deserialise and no chance of the two drifting.
 *
 * Handler bodies come from the SOURCE, not the tree: the tree only knows that a
 * control has a handler function, not its text, and re-emitting from the tree
 * alone would silently delete the user's code.
 */
#include "vws_internal.h"

#include "wet.h"
#include "wet_wua.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The caption a control carries, by class. */
static void read_text(WetWidget *w, char *out, size_t cap) {
    out[0] = '\0';
    if (!w) return;
    const char *s = NULL;
    switch (wet_widget_class(w)) {
    case WET_CLASS_LABEL:    s = wet_label_text(w);    break;
    case WET_CLASS_BUTTON:   s = wet_button_text(w);   break;
    case WET_CLASS_TEXTBOX:  s = wet_textbox_text(w);  break;
    case WET_CLASS_CHECKBOX: s = wet_checkbox_text(w); break;
    case WET_CLASS_GROUPBOX: s = wet_groupbox_text(w); break;
    default: break;
    }
    if (s) snprintf(out, cap, "%s", s);
}

/* The per-class design properties a control carries beyond geometry+caption.
 * Read through the public C API so the loader tracks the framework, and
 * written back by the emitter only when they differ from its defaults. */
static char *lv_cols_fragment(WetWidget *c) {
    int nc = wet_listview_ncols(c);
    if (nc <= 0) return NULL;
    char *b = malloc(16); size_t len = 0; b[0] = '\0';
    for (int k = 0; k < nc; k++) { const char *t = wet_listview_title(c, k); if (!t) t = "";
        char tmp[600]; snprintf(tmp, sizeof tmp, "%s'%s'", k ? "," : "", t);
        size_t add = strlen(tmp); char *nb = realloc(b, len + add + 1); if (!nb) { free(b); return NULL; } b = nb;
        memcpy(b + len, tmp, add + 1); len += add; }
    char *fb = malloc(len + 3); sprintf(fb, "{%s}", b); free(b); return fb;
}
static char *lv_rows_fragment(WetWidget *c) {
    int nr = wet_listview_nrows(c), nc = wet_listview_ncols(c);
    if (nr <= 0 || nc <= 0) return NULL;
    char *b = malloc(16); size_t len = 0; b[0] = '\0';
    for (int r = 0; r < nr; r++) {
        char row[2048] = ""; size_t rl = 0;
        for (int k = 0; k < nc; k++) { const char *cell = wet_listview_cell(c, r, k); if (!cell) cell = "";
            char tmp[700]; snprintf(tmp, sizeof tmp, "%s'%s'", k ? "," : "", cell);
            strncat(row, tmp, sizeof row - rl - 1); rl += strlen(tmp); }
        char tmp[2100]; snprintf(tmp, sizeof tmp, "%s{%s}", r ? "," : "", row);
        size_t add = strlen(tmp); char *nb = realloc(b, len + add + 1); if (!nb) { free(b); return NULL; } b = nb;
        memcpy(b + len, tmp, add + 1); len += add; }
    char *fb = malloc(len + 3); sprintf(fb, "{%s}", b); free(b); return fb;
}
static char *tc_tabs_fragment(WetWidget *c) {
    int n = (int)wet_widget_nchildren(c); char buf[64];
    if (n <= 0) return NULL;
    char *b = malloc(16); size_t len = 0; b[0] = '\0';
    for (int i = 0; i < n; i++) { const char *l = wet_tabcontrol_label(c, i);
        if (!l) { snprintf(buf, sizeof buf, "Tab %d", i + 1); l = buf; }
        char tmp[600]; snprintf(tmp, sizeof tmp, "%s'%s'", i ? "," : "", l);
        size_t add = strlen(tmp); char *nb = realloc(b, len + add + 1); if (!nb) { free(b); return NULL; } b = nb;
        memcpy(b + len, tmp, add + 1); len += add; }
    char *fb = malloc(len + 3); sprintf(fb, "{%s}", b); free(b); return fb;
}
static void read_props(WetWidget *c, VwsControl *vc) {
    switch (wet_widget_class(c)) {
    case WET_CLASS_CHECKBOX:
        vc->checked = wet_checkbox_checked(c);
        break;
    case WET_CLASS_TEXTBOX:
        vc->password = wet_textbox_password(c);
        break;
    case WET_CLASS_LABEL:
        vc->wrap = wet_label_wrap(c);
        break;
    case WET_CLASS_PROGRESS:
        vc->value   = wet_progress_value(c);
        vc->maximum = wet_progress_maximum(c);
        break;
    case WET_CLASS_SLIDER:
        vc->value   = wet_slider_value(c);
        vc->minimum = wet_slider_minimum(c);
        vc->maximum = wet_slider_maximum(c);
        break;
    case WET_CLASS_LISTBOX: {
        vc->selected = wet_listbox_select(c);
        int n = wet_listbox_count(c);
        if (n > 0) {
            size_t cap = 256, len = 0;
            char *joined = (char *)malloc(cap);
            if (joined) {
                joined[0] = '\0';
                for (int i = 0; i < n; i++) {
                    const char *s = wet_listbox_item(c, i);
                    if (!s) s = "";
                    size_t sl = strlen(s);
                    if (len + sl + 2 > cap) {
                        cap = (len + sl + 2) * 2 + 16;
                        joined = (char *)realloc(joined, cap);
                    }
                    if (len) joined[len++] = '\n';
                    memcpy(joined + len, s, sl);
                    len += sl;
                    joined[len] = '\0';
                }
                free(vc->items);
                vc->items = joined;
            }
        }
        break;
    }
    case WET_CLASS_IMAGE: {
        const char *s = wet_image_path(c);
        if (s) snprintf(vc->src, sizeof vc->src, "%s", s);
        break;
    }
    case WET_CLASS_LISTVIEW: {
        vc->selected = wet_listview_selected(c);
        free(vc->columns); vc->columns = NULL; free(vc->rows); vc->rows = NULL;
        vc->columns = lv_cols_fragment(c);
        vc->rows = lv_rows_fragment(c);
        break;
    }
    case WET_CLASS_TABCONTROL: {
        vc->active = wet_tabcontrol_active(c);
        free(vc->tabs); vc->tabs = NULL;
        vc->tabs = tc_tabs_fragment(c);
        break;
    }
    default:
        break;
    }
}

/* Walk the applet's root into the form.  A .vws form's content is a
 * wet.canvas, so its children carry absolute left/top -- VB's model. */
/* Read one WET widget into a VwsControl, attaching it to `parent` (or the
 * form's top-level list when parent is NULL) and recursing into the widget's
 * children -- a tabcontrol's children ARE its pages (WET model), so they come
 * back as nested controls and re-emit as a `children` block. */
static void read_widget(VwsForm *f, VwsControl *parent, WetWidget *w) {
    if (!w) return;
    const char *id = wet_widget_id(w);
    if (!id || !id[0]) return;      /* unnamed controls are not designable */
    WetRect r = wet_widget_rect(w);
    int cw = r.w, ch = r.h;
    wet_canvas_size(w, &cw, &ch);
    VwsControl *vc;
    if (parent) {
        vc = vws_control_new(id, wet_widget_class_name(w),
                             wet_canvas_left(w), wet_canvas_top(w), cw, ch);
        if (!vc) return;
        vws_control_add_child(parent, vc);
    } else {
        vc = vws_form_add(f, id, wet_widget_class_name(w),
                          wet_canvas_left(w), wet_canvas_top(w), cw, ch);
        if (!vc) return;
    }
    read_text(w, vc->text, sizeof vc->text);
    read_props(w, vc);
    vc->handler[0] = '\0';
    int n = (int)wet_widget_nchildren(w);
    for (int i = 0; i < n; i++) {
        WetWidget *wc = wet_widget_child(w, i);
        if (wc) read_widget(f, vc, wc);
    }
}

static void walk(WetApp *app, VwsForm *f) {
    WetWidget *root = wet_app_root_get(app);
    if (!root) return;
    f->width  = wet_app_width(app);
    f->height = wet_app_height(app);
    WetWidget *parent = (wet_widget_nchildren(root) > 0) ? root : NULL;
    int n = parent ? wet_widget_nchildren(parent) : 1;
    for (int i = 0; i < n; i++) {
        WetWidget *c = parent ? wet_widget_child(parent, i) : root;
        if (!c) continue;
        read_widget(f, NULL, c);
    }
}

/* Read a whole file.  Returns NULL on failure. */
static char *read_file(const char *path, long *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    if (out_len) *out_len = (long)got;
    return buf;
}

VwsForm *vws_load_from_app(void *wet_app, VwsSource *src) {
    if (!wet_app) return NULL;
    WetApp *app = (WetApp *)wet_app;

    /* Recover the title the script declared in wet.applet{...}; the form's
     * own size comes from the app.  (Before wet_app_title existed this was
     * hardcoded to "Form1" and every re-save renamed the user's form.) */
    const char *title = wet_app_title(app);
    VwsForm *f = vws_form_new(title[0] ? title : "Form1",
                              wet_app_width(app), wet_app_height(app));
    if (!f) return NULL;

    wet_app_layout(app);   /* real rects before reading geometry */
    walk(app, f);

    if (src && src->src) {
        if (vws_scan_handlers(src, f) < 0) {
            vws_form_set_error("unterminated function body in source");
            vws_form_free(f);
            return NULL;
        }
    }
    return f;
}

VwsForm *vws_form_load(const char *path, char *err, size_t err_cap) {
    vws_form_set_error(NULL);

    long len = 0;
    char *src = read_file(path, &len);
    if (!src) {
        char buf[320];
        snprintf(buf, sizeof buf, "vws: cannot read %s", path ? path : "(null)");
        if (err) snprintf(err, err_cap, "%s", buf);
        vws_form_set_error(buf);
        return NULL;
    }

    WetApp *app = wet_app_new(400, 300);
    if (!app) { free(src); vws_form_set_error("vws: app alloc failed"); return NULL; }

    WetWua *wl = wet_wua_new(app, err, err_cap);
    if (!wl) { wet_app_free(app); free(src); return NULL; }

    const char *e = wet_app_load(app, src, path);
    if (e) {
        char buf[320];
        snprintf(buf, sizeof buf, "vws: %s", e);
        if (err) snprintf(err, err_cap, "%s", buf);
        vws_form_set_error(buf);
        wet_wua_free(wl);
        wet_app_free(app);
        free(src);
        return NULL;
    }

    VwsSource vs;
    vs.src = src;
    vs.len = len;
    VwsForm *f = vws_load_from_app(app, &vs);

    wet_wua_free(wl);
    wet_app_free(app);
    free(src);
    return f;
}
