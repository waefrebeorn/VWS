/*
 * vws_form.c -- the designer's document: the form, its controls, and the
 * edits a designer surface makes.  Nothing here knows about Wua or .WET; the
 * emitter and the loader are separate concerns.
 */
#include "vws_internal.h"
#include "vws_templates.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ form */

VwsForm *vws_form_new(const char *title, int width, int height) {
    VwsForm *f = (VwsForm *)calloc(1, sizeof *f);
    if (!f) return NULL;
    snprintf(f->title, sizeof f->title, "%s", title ? title : "Form1");
    f->width  = width  > 0 ? width  : 400;
    f->height = height > 0 ? height : 300;
    return f;
}

/* ---------------------------------------------------- new from a template */

/* Build one template control (root via vws_form_add, child via
 * vws_control_new/add_child) and configure it exactly as add_template_ctrl
 * did, but directly on the control (vws_form_set_* only finds top-level, so
 * children must be configured in place). */
typedef struct { VwsForm *f; struct { char id[64]; VwsControl *c; } *v; int n, cap; } TplBuild;

static VwsControl *tpl_find(TplBuild *b, const char *id) {
    for (int i = 0; i < b->n; i++) if (!strcmp(b->v[i].id, id)) return b->v[i].c;
    return NULL;
}

static void tpl_configure(VwsControl *c, const char *text, const char *handler,
                          const char *columns, const char *rows, const char *tabs, int active) {
    if (text && text[0]) snprintf(c->text, sizeof c->text, "%s", text);
    if (handler && handler[0]) {
        int slot = -1;
        for (int i = 0; i < c->nevents; i++) if (!strcmp(c->events[i].event, "onclick")) { slot = i; break; }
        if (slot >= 0) snprintf(c->events[slot].fn, sizeof c->events[slot].fn, "%s", handler);
        else { snprintf(c->events[c->nevents].event, sizeof c->events[c->nevents].event, "onclick");
               snprintf(c->events[c->nevents].fn, sizeof c->events[c->nevents].fn, "%s", handler); c->nevents++; }
        snprintf(c->handler, sizeof c->handler, "%s", handler);
    }
    free(c->columns); c->columns = columns ? strdup(columns) : NULL;
    free(c->rows);    c->rows    = rows    ? strdup(rows)    : NULL;
    free(c->tabs);    c->tabs    = tabs    ? strdup(tabs)    : NULL;
    c->active = active;
}

static void tpl_add(void *ud, const char *id, const char *cls, const char *text,
                    const char *handler, int left, int top, int w, int h,
                    const char *columns, const char *rows, const char *tabs, int active,
                    const char *parent_id, int depth) {
    TplBuild *b = (TplBuild *)ud;
    VwsControl *c;
    (void)depth;
    if (parent_id && parent_id[0]) {
        VwsControl *p = tpl_find(b, parent_id);
        if (!p) return;
        c = vws_control_new(id, cls, left, top, w, h);
        if (!c) return;
        tpl_configure(c, text, handler, columns, rows, tabs, active);
        vws_control_add_child(p, c);
    } else {
        c = vws_form_add(b->f, id, cls, left, top, w, h);
        if (!c) return;
        tpl_configure(c, text, handler, columns, rows, tabs, active);
    }
    if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 32; b->v = realloc(b->v, (size_t)b->cap * sizeof *b->v); if (!b->v) return; }
    snprintf(b->v[b->n].id, sizeof b->v[b->n].id, "%s", id);
    b->v[b->n].c = c; b->n++;
}

bool vws_form_load_template(const char *name, VwsForm *f) {
    if (!f) return false;
    const VwsTemplate *t = vws_template_find(name);
    if (!t) return false;
    snprintf(f->title, sizeof f->title, "%s", vws_template_title(name));
    f->width  = t->def_w;
    f->height = t->def_h;
    TplBuild b = { f, NULL, 0, 0 };
    vws_template_foreach_ctrl_p(name, tpl_add, &b);   /* pre-order: parent before child */
    free(b.v);
    return true;
}
static void free_handlers(VwsForm *f) {
    for (int i = 0; i < f->nhandlers; i++) free(f->handlers[i].body);
    free(f->handlers);
    f->handlers = NULL;
    f->nhandlers = 0;
}

static void free_control_tree(VwsControl *c) {
    if (!c) return;
    free(c->items); free(c->columns); free(c->rows); free(c->tabs);
    for (VwsControl *k = c->children; k; k = k->child_next) free_control_tree(k);
    free(c);
}

void vws_form_free(VwsForm *f) {
    if (!f) return;
    VwsControl *c = f->controls;
    while (c) { VwsControl *n = c->next; free_control_tree(c); c = n; }
    free_handlers(f);
    free(f);
}

/* --------------------------------------------------------------- controls */

/* Create a control not yet in any list (for nested children); vws_form_add
 * adds to the top-level list, the loader uses this directly for children. */
VwsControl *vws_control_new(const char *id, const char *cls,
                           int left, int top, int w, int h) {
    VwsControl *c = (VwsControl *)calloc(1, sizeof *c);
    if (!c) return NULL;
    snprintf(c->id,   sizeof c->id,   "%s", id);
    snprintf(c->cls,  sizeof c->cls,  "%s", cls);
    c->left = left; c->top = top;
    c->w = w > 0 ? w : 80;
    c->h = h > 0 ? h : 24;
    c->maximum = 100;
    c->selected = -1;
    return c;
}

/* Attach an existing control as a child of parent (e.g. a tabcontrol page). */
void vws_control_add_child(VwsControl *parent, VwsControl *child) {
    if (!parent || !child) return;
    child->child_next = NULL;
    if (!parent->children) parent->children = child;
    else { VwsControl *p = parent->children; while (p->child_next) p = p->child_next; p->child_next = child; }
}

VwsControl *vws_form_add(VwsForm *f, const char *id, const char *cls,
                         int left, int top, int w, int h) {
    if (!f || !id || !cls) return NULL;
    /* Ids are how the script reaches a control, so they must be unique. */
    if (vws_form_find(f, id)) return NULL;

    VwsControl *c = (VwsControl *)calloc(1, sizeof *c);
    if (!c) return NULL;
    snprintf(c->id,   sizeof c->id,   "%s", id);
    snprintf(c->cls,  sizeof c->cls,  "%s", cls);
    c->left = left; c->top = top;
    c->w = w > 0 ? w : 80;
    c->h = h > 0 ? h : 24;
    /* .WET constructor defaults, so "differs from default" emit rules in
     * vws_emit.c and the loader agree on what must be written. */
    c->maximum = 100;
    c->selected = -1;

    /* Append: the last control is the topmost, which is how a designer paints. */
    if (!f->controls) {
        f->controls = c;
    } else {
        VwsControl *p = f->controls;
        while (p->next) p = p->next;
        p->next = c;
    }
    f->count++;
    return c;
}

VwsControl *vws_form_find(VwsForm *f, const char *id) {
    if (!f || !id) return NULL;
    for (VwsControl *c = f->controls; c; c = c->next)
        if (strcmp(c->id, id) == 0) return c;
    return NULL;
}

/* Topmost control whose rect contains the point.  Controls are in z-order,
 * bottom first, so the last match wins. */
VwsControl *vws_form_at(VwsForm *f, int x, int y) {
    if (!f) return NULL;
    VwsControl *hit = NULL;
    for (VwsControl *c = f->controls; c; c = c->next) {
        if (x >= c->left && x < c->left + c->w &&
            y >= c->top  && y < c->top  + c->h) hit = c;
    }
    return hit;
}

bool vws_form_move(VwsForm *f, const char *id, int left, int top) {
    VwsControl *c = vws_form_find(f, id);
    if (!c) return false;
    c->left = left; c->top = top;
    return true;
}

bool vws_form_resize(VwsForm *f, const char *id, int w, int h) {
    VwsControl *c = vws_form_find(f, id);
    if (!c) return false;
    if (w > 0) c->w = w;
    if (h > 0) c->h = h;
    return true;
}

bool vws_form_set_text(VwsForm *f, const char *id, const char *text) {
    VwsControl *c = vws_form_find(f, id);
    if (!c) return false;
    snprintf(c->text, sizeof c->text, "%s", text ? text : "");
    return true;
}

bool vws_form_set_event(VwsForm *f, const char *id, const char *event, const char *fn) {
    VwsControl *c = vws_form_find(f, id);
    if (!c || !event || !event[0]) return false;
    if (!fn) fn = "";
    int slot = -1;
    for (int i = 0; i < c->nevents; i++) {
        if (strcmp(c->events[i].event, event) == 0) { slot = i; break; }
    }
    if (fn[0] == '\0') {
        if (slot < 0) return true;             /* already unwired */
        for (int i = slot + 1; i < c->nevents; i++) c->events[i - 1] = c->events[i];
        c->nevents--;
    } else if (slot >= 0) {
        snprintf(c->events[slot].fn, sizeof c->events[slot].fn, "%s", fn);
    } else {
        if (c->nevents >= VWS_MAX_EVENTS) return false;
        snprintf(c->events[c->nevents].event, sizeof c->events[c->nevents].event, "%s", event);
        snprintf(c->events[c->nevents].fn, sizeof c->events[c->nevents].fn, "%s", fn);
        c->nevents++;
    }
    /* The legacy handler field mirrors the onclick slot. */
    if (strcmp(event, "onclick") == 0)
        snprintf(c->handler, sizeof c->handler, "%s", fn);
    return true;
}

const char *vws_form_event(const VwsForm *f, const char *id, const char *event) {
    VwsControl *c = vws_form_find(f, id);
    if (!c || !event) return NULL;
    for (int i = 0; i < c->nevents; i++)
        if (strcmp(c->events[i].event, event) == 0) return c->events[i].fn;
    return NULL;
}

bool vws_form_set_handler(VwsForm *f, const char *id, const char *fn) {
    return vws_form_set_event(f, id, "onclick", fn);
}

bool vws_form_remove(VwsForm *f, const char *id) {
    if (!f || !id) return false;
    VwsControl **pp = &f->controls;
    while (*pp) {
        if (strcmp((*pp)->id, id) == 0) {
            VwsControl *dead = *pp;
            *pp = dead->next;
            free(dead->items);
            free(dead);
            f->count--;
            return true;
        }
        pp = &(*pp)->next;
    }
    return false;
}

/* Reorder: move a control to the top of the z-order (the end of the list). */
void vws_form_bring_front(VwsForm *f, const char *id) {
    if (!f || !id) return;
    VwsControl **pp = &f->controls;
    while (*pp && strcmp((*pp)->id, id) != 0) pp = &(*pp)->next;
    if (!*pp || !(*pp)->next) return;         /* not found, or already last */
    VwsControl *c = *pp;
    *pp = c->next;                            /* unlink */
    VwsControl *p = f->controls;
    while (p->next) p = p->next;
    p->next = c;
    c->next = NULL;
}

/* --------------------------------------------------------------- palette */

const VwsPaletteItem *vws_palette(int *count) {
    static const VwsPaletteItem pal[] = {
        { "label",    "Label",    80, 20 },
        { "button",   "Button",   96, 28 },
        { "textbox",  "TextBox", 120, 24 },
        { "checkbox", "CheckBox",120, 24 },
        { "listbox",  "ListBox", 140, 96 },
        { "listview", "ListView",160, 96 },
        { "tabcontrol","TabControl",160, 96 },
        { "progress", "Progress",140, 20 },
        { "slider",   "Slider",  140, 24 },
        { "groupbox", "GroupBox",160, 96 },
        { "image",    "Image",    96, 96 },
        { "separator","Separator",120,  8 },
    };
    if (count) *count = (int)(sizeof pal / sizeof pal[0]);
    return pal;
}

/* ------------------------------------------------------ fields and events */

const char *const *vws_fields_for_class(const char *cls, int *count) {
    static const char *geom[]      = { "left", "top", "w", "h" };
    static const char *with_text[] = { "left", "top", "w", "h", "text" };
    static const char *label[]     = { "left", "top", "w", "h", "text", "wrap" };
    static const char *textbox[]   = { "left", "top", "w", "h", "text", "password" };
    static const char *checkbox[]  = { "left", "top", "w", "h", "text", "checked" };
    static const char *listbox[]   = { "left", "top", "w", "h", "items", "selected" };
    static const char *listview[]  = { "left", "top", "w", "h", "columns", "rows", "selected" };
    static const char *tabcontrol[]= { "left", "top", "w", "h", "tabs", "active" };
    static const char *progress[]  = { "left", "top", "w", "h", "value", "maximum" };
    static const char *slider[]    = { "left", "top", "w", "h", "value", "minimum", "maximum" };
    static const char *image[]     = { "left", "top", "w", "h", "src" };
    const char *const *tab = with_text;
    int n = (int)(sizeof with_text / sizeof with_text[0]);
    if (cls) {
        if (strcmp(cls, "label") == 0)        { tab = label;     n = (int)(sizeof label / sizeof label[0]); }
        else if (strcmp(cls, "separator") == 0)      { tab = geom;      n = (int)(sizeof geom / sizeof geom[0]); }
        else if (strcmp(cls, "textbox") == 0)   { tab = textbox;   n = (int)(sizeof textbox / sizeof textbox[0]); }
        else if (strcmp(cls, "checkbox") == 0)  { tab = checkbox;  n = (int)(sizeof checkbox / sizeof checkbox[0]); }
        else if (strcmp(cls, "listbox") == 0)   { tab = listbox;   n = (int)(sizeof listbox / sizeof listbox[0]); }
        else if (strcmp(cls, "listview") == 0)  { tab = listview;  n = (int)(sizeof listview / sizeof listview[0]); }
        else if (strcmp(cls, "tabcontrol") == 0) { tab = tabcontrol; n = (int)(sizeof tabcontrol / sizeof tabcontrol[0]); }
        else if (strcmp(cls, "progress") == 0)  { tab = progress;  n = (int)(sizeof progress / sizeof progress[0]); }
        else if (strcmp(cls, "slider") == 0)    { tab = slider;    n = (int)(sizeof slider / sizeof slider[0]); }
        else if (strcmp(cls, "image") == 0)     { tab = image;     n = (int)(sizeof image / sizeof image[0]); }
    }
    if (count) *count = n;
    return tab;
}

const char *const *vws_event_names(int *count) {
    /* The .WET event keys, in wet_wua.c's kind order. */
    static const char *ev[] = {
        "onclick", "ondblclick", "onchange", "ontextchanged", "onselect",
        "onfocus", "onblur", "onkeydown", "onkeyup",
        "onmousedown", "onmouseup", "onmousemove", "onpaint"
    };
    if (count) *count = (int)(sizeof ev / sizeof ev[0]);
    return ev;
}

/* ------------------------------------------------------------ error sink */

static char g_err[256];

const char *vws_form_error(void) { return g_err[0] ? g_err : NULL; }

void vws_form_set_error(const char *msg) {
    if (!msg) { g_err[0] = '\0'; return; }
    snprintf(g_err, sizeof g_err, "%s", msg);
}

/* ------------------------------------------------------- handler scanning */
/*
 * Find every top-level `function NAME(` in the source and capture its body up
 * to the matching `end`.  This is deliberately not a Wua parser: it counts
 * block openers (`function`, `if`, `for`, `while`, `do`) against `end`, which
 * is enough to find the extent of a handler without misreading strings.
 *
 * Returns the number captured, or -1 on an unterminated block.
 */

static bool matches_word(const char *s, long len, long i, const char *word) {
    long n = (long)strlen(word);
    if (i + n > len) return false;
    if (strncmp(s + i, word, (size_t)n) != 0) return false;
    /* must not be a longer identifier */
    if (i > 0) {
        char p = s[i - 1];
        if ((p >= 'a' && p <= 'z') || (p >= 'A' && p <= 'Z') ||
            (p >= '0' && p <= '9') || p == '_') return false;
    }
    if (i + n < len) {
        char q = s[i + n];
        if ((q >= 'a' && q <= 'z') || (q >= 'A' && q <= 'Z') ||
            (q >= '0' && q <= '9') || q == '_') return false;
    }
    return true;
}

/* Skip a string literal starting at s[i] (which must be a quote). */
static long skip_string(const char *s, long len, long i) {
    char q = s[i];
    i++;
    while (i < len) {
        if (s[i] == '\\') { i += 2; continue; }
        if (s[i] == q) return i + 1;
        i++;
    }
    return len;
}

int vws_scan_handlers(VwsSource *src, VwsForm *f) {
    if (!src || !src->src || !f) return -1;
    const char *s = src->src;
    long len = src->len;

    for (long i = 0; i < len; i++) {
        if (s[i] == '"' || s[i] == '\'') { i = skip_string(s, len, i) - 1; continue; }
        if (s[i] == '-' && i + 1 < len && s[i+1] == '-') {
            while (i < len && s[i] != '\n') i++;
            continue;
        }
        if (!matches_word(s, len, i, "function")) continue;

        long j = i + 8;
        while (j < len && (s[j] == ' ' || s[j] == '\t')) j++;
        long ns = j;
        while (j < len && ((s[j] >= 'a' && s[j] <= 'z') ||
                           (s[j] >= 'A' && s[j] <= 'Z') ||
                           (s[j] >= '0' && s[j] <= '9') || s[j] == '_')) j++;
        if (j == ns) { i = j; continue; }
        char name[128];
        long nlen = j - ns;
        if (nlen >= (long)sizeof name) nlen = sizeof name - 1;
        memcpy(name, s + ns, (size_t)nlen);
        name[nlen] = '\0';

        /* Find the extent of the body. */
        /* The body ends at the first line that is just `end` at column 0 --
         * the function's own closing keyword; nested blocks are indented.
         * Counting blocks instead broke twice: a counter starting at 0 ended
         * the scan at the first single-line `if ... end`, and one starting at 1
         * ran to EOF because `elseif` was counted as an `if`. The line itself
         * is the boundary here and needs no counting. */
        long k = j;
        bool terminated = false;
        while (k < len) {
            long e = k;
            while (e < len && s[e] != '\n') e++;
            /* Column 0 only: an indented `end` closes a nested block and must
             * not end the function. */
            if (k + 2 < e && s[k] == 'e' && s[k+1] == 'n' && s[k+2] == 'd') {
                long r = k + 3;
                if (r >= e || s[r] == '\r' || s[r] == '\n' || s[r] == ' ' || s[r] == '\t' ||
                    (r + 1 < e && s[r] == '-' && s[r+1] == '-')) {
                    /* k stays on the `end` line: the body stops BEFORE the
             * closing keyword, and the emitter writes it. */
                    terminated = true;
                    break;
                }
            }
            if (e >= len) break;
            k = e + 1;
        }
        if (!terminated) return -1;

        /* Store the body (without the `function NAME(` line). */
        /* The emitter writes one newline before the closing keyword, so the
         * body must not carry its own final newline: drop exactly one. */
        if (k > j && s[k-1] == '\n') {
            k--;
            if (k > j && s[k-1] == '\r') k--;
        }

        long body_start = j;
        /* Skip to the end of the parameter list / line. */
        while (body_start < len && s[body_start] != '\n') body_start++;
        if (body_start < len) body_start++;

        char *body = (char *)malloc((size_t)(k - body_start) + 1);
        if (!body) return -1;
        long blen = k - body_start;
        if (blen > 0) memcpy(body, s + body_start, (size_t)blen);
        body[blen] = '\0';

        VwsHandler *grown = (VwsHandler *)realloc(f->handlers,
                              (size_t)(f->nhandlers + 1) * sizeof *grown);
        if (!grown) { free(body); return -1; }
        f->handlers = grown;
        snprintf(f->handlers[f->nhandlers].name, 128, "%s", name);
        f->handlers[f->nhandlers].body = body;
        f->nhandlers++;
        i = k;
    }
    return f->nhandlers;
}

void vws_source_free(VwsSource *src) {
    if (!src) return;
    free(src->src);
    src->src = NULL;
    src->len = 0;
}
