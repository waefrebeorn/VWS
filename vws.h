/*
 * vws.h -- Visual WuBu System.
 *
 * WuBu's Visual Basic: a form designer and code-behind editor over the .WET
 * applet framework.  The language is Wua (slerm-Lua 5.4 syntax on the wb_lv
 * engine, already the .WET surface -- NOT PUC Lua; there is no lua_* C API
 * anywhere in this stack); what VWS adds is the LOOP -- drag a control onto
 * a form, pick an event, write the handler, run it.
 *
 * The file model follows VB's .frm: ONE text file, runnable and editable.
 * A .vws file is a plain .wet Wua script.  The designer loads it by running
 * it through .WET and walking the widget tree; it saves by emitting Wua.
 * There is no second representation to drift.
 *
 * The designer's in-memory document is a VwsForm: an ordered list of controls
 * with a position, a size, a caption and an optional handler name.  Position is
 * absolute, which is exactly VB's model -- a .vws form emits a wet.canvas with
 * left/top on each child, so it reflows as a group but not per-control.
 */
#ifndef VWS_H
#define VWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VwsControl VwsControl;
typedef struct VwsForm   VwsForm;

/* A user handler body recovered from the source.  The .frm guarantee: it is
 * re-emitted verbatim, so a re-save never clobbers user code. */
typedef struct VwsHandler {
    char name[128];
    char *body;
} VwsHandler;

/* --------------------------------------------------------------- controls */

/* One wired event: the .WET handler key ("onclick", "onchange", ...) and the
 * Lua function NAME it points at.  Handler BODIES live on the form (above);
 * this is only the attachment, which is what a designer edits. */
#define VWS_MAX_EVENTS 8
typedef struct {
    char event[24];       /* "onclick", "ontextchanged", ... */
    char fn[128];         /* Wua function name */
} VwsEventHandler;

struct VwsControl {
    VwsControl *next;

    char  id[64];        /* "Button1" -- what the script calls it  */
    char  cls[32];       /* "button", "label", ... -- a .WET element */
    int   left, top;     /* absolute, in form coordinates      */
    int   w, h;          /* size, in form coordinates          */
    char  text[256];     /* caption / initial text             */
    char  handler[128];  /* Wua function name for onclick, or "" (mirror of
                            the "onclick" slot in events[], kept for API
                            compatibility with existing callers) */
    VwsEventHandler events[VWS_MAX_EVENTS];
    int   nevents;

    /* Per-class design properties -- the state a .WET widget carries beyond
     * geometry+caption, which the emitter used to DROP on a round trip.  Each
     * is meaningful only for its class(es); the emitter writes it only when
     * it differs from the .WET constructor default. */
    bool  checked;       /* checkbox                      */
    bool  password;      /* textbox                       */
    bool  wrap;          /* label                         */
    int   value;         /* slider, progress              */
    int   minimum;       /* slider (default 0)            */
    int   maximum;       /* slider, progress (default 100) */
    int   selected;      /* listbox index, -1 = none      */
    char *items;         /* listbox items, '\n'-separated, owned; NULL = none */
    char  src[256];      /* image path                    */
    char *columns;       /* listview column titles as a Lua array fragment, e.g. {'Name','Size'}; owned */
    char *rows;          /* listview rows as a Lua 2D array fragment, e.g. {{'a','1'}}; owned */
    char *tabs;          /* tabcontrol labels as a Lua array fragment; owned */
    int   active;        /* tabcontrol active page, -1 = none */
    struct VwsControl *children;    /* nested controls (e.g. tabcontrol pages); owned */
    struct VwsControl *child_next;  /* sibling link within a parent's children */
};

/* ------------------------------------------------------------------ form */

struct VwsForm {
    char        title[128];
    int         width, height;
    VwsControl *controls;      /* in z-order, bottom first */
    int         count;

    /* Top-level `function NAME(...)` bodies found in the source, kept so a
     * re-emit never clobbers user code.  This is the VB .frm guarantee. */
    VwsHandler *handlers;
    int         nhandlers;
};

/* -------------------------------------------------------------- lifecycle */

VwsForm *vws_form_new(const char *title, int width, int height);
void     vws_form_free(VwsForm *f);

/* --------------------------------------------------------- designer edits */

VwsControl *vws_form_add(VwsForm *f, const char *id, const char *cls,
                         int left, int top, int w, int h);
VwsControl *vws_control_new(const char *id, const char *cls, int left, int top, int w, int h);
void vws_control_add_child(VwsControl *parent, VwsControl *child);
VwsControl *vws_form_find(VwsForm *f, const char *id);
VwsControl *vws_form_at(VwsForm *f, int x, int y);   /* topmost control */
bool        vws_form_move(VwsForm *f, const char *id, int left, int top);
bool        vws_form_resize(VwsForm *f, const char *id, int w, int h);
bool        vws_form_set_text(VwsForm *f, const char *id, const char *text);
bool        vws_form_set_handler(VwsForm *f, const char *id, const char *fn);
/* Wire (or unwire, fn "") one named .WET event ("onclick", ...) on a control.
 * vws_form_set_handler is the onclick special case. */
bool        vws_form_set_event(VwsForm *f, const char *id, const char *event, const char *fn);
const char *vws_form_event(const VwsForm *f, const char *id, const char *event);
bool        vws_form_remove(VwsForm *f, const char *id);
void        vws_form_bring_front(VwsForm *f, const char *id);

/* ---------------------------------------------------------- file handling */

/* Emit the form as a runnable .wet Wua script.  malloc'd; caller frees. */
char *vws_form_emit(const VwsForm *f);

/* Load a .vws file: run it through .WET, walk the tree back into a form, and
 * collect any user function bodies so a re-emit preserves them. */
VwsForm *vws_form_load(const char *path, char *err, size_t err_cap);

/* Populate a form from a template in the library (the designer's
 * "New from template").  Sets the title, the size, every control and its
 * handler name.  Returns false for an unknown template name or a NULL form. */
bool vws_form_load_template(const char *name, VwsForm *f);

/* The last load/emit error, or NULL. */
const char *vws_form_error(void);

/* -------------------------------------------------------------- metadata */

/* The palette: the control classes a designer offers, in display order. */
typedef struct { const char *cls; const char *label; int def_w, def_h; } VwsPaletteItem;
const VwsPaletteItem *vws_palette(int *count);

/* The design properties a class carries in the document model, as .WET/Wua
 * property names ("checked", "value", ...), geometry first.  A designer
 * builds its properties grid from this instead of hard-coding a field list
 * that drifts from the model. */
const char *const *vws_fields_for_class(const char *cls, int *count);

/* The .WET event keys a designer can wire ("onclick", "onchange", ...). */
const char *const *vws_event_names(int *count);

#ifdef __cplusplus
}
#endif

#endif /* VWS_H */
