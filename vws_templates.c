/*
 * vws_templates.c -- the template library's data and its emitter.
 *
 * Templates are DATA, not eight copy-pasted scripts: one table of controls,
 * one table of handler stubs, and one generic emitter.  Adding a template is
 * adding rows.  The emitter's output shape mirrors vws_emit.c exactly, so a
 * template loads back through vws_form_load and re-saves unchanged.
 *
 * PURE C11 over stdlib only -- no Wua, no .WET, no VWS document model.  The IDE
 * links this file directly and emits byte-identical template text to the
 * designer; there is no second copy of a template anywhere.
 */
#include "vws_templates.h"

#include <stdarg.h>
#include <stdio.h>    /* vsnprintf -- putf() needs the prototype */
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------- template data */

typedef struct TCtrl {
    const char *id;
    const char *cls;
    const char *text;
    const char *handler;     /* Wua function name, or NULL */
    int         left, top, w, h;
    const char *columns;   /* listview: Lua array fragment, or NULL */
    const char *rows;      /* listview: Lua 2D fragment, or NULL */
    const char *tabs;      /* tabcontrol: Lua array fragment, or NULL */
    int         active;    /* tabcontrol: active page, -1 = none */
    const struct TCtrl *children; /* nested controls (tabcontrol pages); NULL = none */
    int          nchildren;
} TCtrl;

typedef struct {
    const char *name;
    const char *body;        /* emitted verbatim between function/end */
} THandler;

typedef struct {
    /* The leading fields are byte-for-byte VwsTemplate: the accessors hand
     * a TDef* out as a VwsTemplate*, so the public struct MUST lead. */
    const char *name;
    const char *label;
    const char *description;
    int         def_w, def_h;
    const char *title;       /* applet title                       */
    const TCtrl     *ctrls;
    int              nctrls;
    const THandler  *handlers;
    int              nhandlers;
} TDef;

/* --- Blank ------------------------------------------------------------- */
static const TDef T_BLANK = {
    "blank", "Blank Applet", "An empty applet: a title, a canvas, nothing else.",
    320, 200, "Untitled", NULL, 0, NULL, 0,
};

/* --- Dialog ------------------------------------------------------------ */
static const TCtrl DIALOG_CTRLS[] = {
    { "Prompt",  "label",    "Your text here", NULL,         32,  40, 200, 20 , NULL, NULL, NULL, -1},
    { "Answer",  "textbox",  "",               NULL,         32,  68, 296, 24 , NULL, NULL, NULL, -1},
    { "OK",      "button",   "OK",             "OK_Click",   200, 116,  64, 28 , NULL, NULL, NULL, -1},
    { "Cancel",  "button",   "Cancel",         "Cancel_Click",272,116,  64, 28 , NULL, NULL, NULL, -1},
};
static const THandler DIALOG_HANDLERS[] = {
    { "OK_Click",     "  wet.messagebox(\"OK\", wet.find(\"Answer\").text or \"\")\n" },
    { "Cancel_Click", "  wet.messagebox(\"Cancelled\", \"Dialog\")\n" },
};
static const TDef T_DIALOG = {
    "dialog", "Dialog", "A prompt, a text box, and OK / Cancel.",
    360, 160, "Dialog",
    DIALOG_CTRLS, (int)(sizeof DIALOG_CTRLS / sizeof DIALOG_CTRLS[0]),
    DIALOG_HANDLERS, (int)(sizeof DIALOG_HANDLERS / sizeof DIALOG_HANDLERS[0]),
};

/* --- List and detail --------------------------------------------------- */
static const TCtrl LIST_CTRLS[] = {
    { "Items",   "listbox",  "",          "Items_Select", 16,  16, 200, 200 , NULL, NULL, NULL, -1},
    { "Detail",  "groupbox", "Detail",    NULL,           232, 16, 232, 120 , NULL, NULL, NULL, -1},
    { "DetailText", "label", "",          NULL,           248, 48, 200, 60 , NULL, NULL, NULL, -1},
    { "Add",     "button",   "Add",       "Add_Click",    232, 152, 110, 28 , NULL, NULL, NULL, -1},
    { "Remove",  "button",   "Remove",    "Remove_Click", 354, 152, 110, 28 , NULL, NULL, NULL, -1},
    { "Status",  "label",    "0 items",   NULL,           16, 240, 448, 20 , NULL, NULL, NULL, -1},
};
static const THandler LIST_HANDLERS[] = {
    { "Items_Select", "  wet.find(\"DetailText\").text = wet.find(\"Items\").text\n" },
    { "Add_Click",    "  wet.messagebox(\"Add\", \"Template stub\")\n" },
    { "Remove_Click", "  wet.messagebox(\"Remove\", \"Template stub\")\n" },
};
static const TDef T_LIST = {
    "listdetail", "List and Detail", "A list box beside a detail pane.",
    480, 320, "Browser",
    LIST_CTRLS, (int)(sizeof LIST_CTRLS / sizeof LIST_CTRLS[0]),
    LIST_HANDLERS, (int)(sizeof LIST_HANDLERS / sizeof LIST_HANDLERS[0]),
};

/* --- Settings ---------------------------------------------------------- */
static const TCtrl SETTINGS_CTRLS[] = {
    { "LblName",  "label",   "Name:",   NULL,           24,  28,  80, 20 , NULL, NULL, NULL, -1},
    { "Name",     "textbox", "",        NULL,           120, 24, 260, 24 , NULL, NULL, NULL, -1},
    { "LblTheme", "label",   "Theme:",  NULL,           24,  68,  80, 20 , NULL, NULL, NULL, -1},
    { "Theme",    "textbox", "",        NULL,           120, 64, 260, 24 , NULL, NULL, NULL, -1},
    { "Dark",     "checkbox","Dark",    NULL,           120, 104, 200, 24 , NULL, NULL, NULL, -1},
    { "LblVol",   "label",   "Volume:", NULL,           24,  148, 80, 20 , NULL, NULL, NULL, -1},
    { "Volume",   "slider",  "",        NULL,           120, 144, 200, 24 , NULL, NULL, NULL, -1},
    { "Apply",    "button",  "Apply",   "Apply_Click",  200, 240,  88, 28 , NULL, NULL, NULL, -1},
    { "Cancel",   "button",  "Cancel",  "Cancel_Click", 300, 240,  88, 28 , NULL, NULL, NULL, -1},
};
static const THandler SETTINGS_HANDLERS[] = {
    { "Apply_Click",  "  wet.messagebox(\"Saved\", \"Settings\")\n" },
    { "Cancel_Click", "  wet.messagebox(\"Cancelled\", \"Settings\")\n" },
};
static const TDef T_SETTINGS = {
    "settings", "Settings Page", "Labelled fields with Apply and Cancel.",
    420, 300, "Settings",
    SETTINGS_CTRLS, (int)(sizeof SETTINGS_CTRLS / sizeof SETTINGS_CTRLS[0]),
    SETTINGS_HANDLERS, (int)(sizeof SETTINGS_HANDLERS / sizeof SETTINGS_HANDLERS[0]),
};

/* --- Toolbar workspace ------------------------------------------------- */
static const TCtrl TOOLBAR_CTRLS[] = {
    { "New",    "button", "New",    "New_Click",    16,  16, 88, 28 , NULL, NULL, NULL, -1},
    { "Open",   "button", "Open",   "Open_Click",   112, 16, 88, 28 , NULL, NULL, NULL, -1},
    { "Save",   "button", "Save",   "Save_Click",   208, 16, 88, 28 , NULL, NULL, NULL, -1},
    { "Workspace", "groupbox", "Workspace", NULL,   16,  60, 488, 264 , NULL, NULL, NULL, -1},
};
static const THandler TOOLBAR_HANDLERS[] = {
    { "New_Click",  "  wet.messagebox(\"New\", \"Toolbar\")\n" },
    { "Open_Click", "  wet.messagebox(\"Open\", \"Toolbar\")\n" },
    { "Save_Click", "  wet.messagebox(\"Save\", \"Toolbar\")\n" },
};
static const TDef T_TOOLBAR = {
    "toolbar", "Toolbar Workspace", "A button row over a large workspace.",
    520, 360, "Workbench",
    TOOLBAR_CTRLS, (int)(sizeof TOOLBAR_CTRLS / sizeof TOOLBAR_CTRLS[0]),
    TOOLBAR_HANDLERS, (int)(sizeof TOOLBAR_HANDLERS / sizeof TOOLBAR_HANDLERS[0]),
};

/* --- Input form -------------------------------------------------------- */
static const TCtrl FORM_CTRLS[] = {
    { "LblFirst", "label",  "First:",  NULL,            24,  28, 90, 20 , NULL, NULL, NULL, -1},
    { "First",    "textbox","",        NULL,            120, 24, 240, 24 , NULL, NULL, NULL, -1},
    { "LblLast",  "label",  "Last:",   NULL,            24,  68, 90, 20 , NULL, NULL, NULL, -1},
    { "Last",     "textbox","",        NULL,            120, 64, 240, 24 , NULL, NULL, NULL, -1},
    { "LblEmail", "label",  "Email:",  NULL,            24, 108, 90, 20 , NULL, NULL, NULL, -1},
    { "Email",    "textbox","",        NULL,            120, 104, 240, 24 , NULL, NULL, NULL, -1},
    { "Submit",   "button", "Submit",  "Submit_Click",  240, 160, 120, 28 , NULL, NULL, NULL, -1},
};
static const THandler FORM_HANDLERS[] = {
    { "Submit_Click",
      "  wet.messagebox(\"Hello \" .. (wet.find(\"First\").text or \"\"),\n"
      "                 \"Form\")\n" },
};
static const TDef T_FORM = {
    "inputform", "Input Form", "Three labelled fields and a submit button.",
    400, 220, "Form",
    FORM_CTRLS, (int)(sizeof FORM_CTRLS / sizeof FORM_CTRLS[0]),
    FORM_HANDLERS, (int)(sizeof FORM_HANDLERS / sizeof FORM_HANDLERS[0]),
};

/* --- Image viewer ------------------------------------------------------ */
static const TCtrl IMAGE_CTRLS[] = {
    { "Picture", "image",  "",           NULL,            16,  16, 256, 256 , NULL, NULL, NULL, -1},
    { "ZoomIn",  "button", "Zoom In",    "ZoomIn_Click",  288, 180,  64, 28 , NULL, NULL, NULL, -1},
    { "ZoomOut", "button", "Zoom Out",   "ZoomOut_Click", 360, 180,  64, 28 , NULL, NULL, NULL, -1},
    { "Caption", "label",  "No image",   NULL,            16,  288, 408, 20 , NULL, NULL, NULL, -1},
};
static const THandler IMAGE_HANDLERS[] = {
    { "ZoomIn_Click",  "  wet.messagebox(\"Zoom in\", \"Viewer\")\n" },
    { "ZoomOut_Click", "  wet.messagebox(\"Zoom out\", \"Viewer\")\n" },
};
static const TDef T_IMAGE = {
    "imageviewer", "Image Viewer", "A picture with zoom controls and a caption.",
    440, 340, "Viewer",
    IMAGE_CTRLS, (int)(sizeof IMAGE_CTRLS / sizeof IMAGE_CTRLS[0]),
    IMAGE_HANDLERS, (int)(sizeof IMAGE_HANDLERS / sizeof IMAGE_HANDLERS[0]),
};

/* --- Progress ---------------------------------------------------------- */
static const TCtrl PROGRESS_CTRLS[] = {
    { "Progress", "progress", "",          NULL,           24, 32, 352, 20 , NULL, NULL, NULL, -1},
    { "Status",   "label",    "Idle",      NULL,           24, 72, 352, 20 , NULL, NULL, NULL, -1},
    { "Start",    "button",   "Start",     "Start_Click",  150, 112, 88, 28 , NULL, NULL, NULL, -1},
    { "Cancel",   "button",   "Cancel",    "Cancel_Click", 250, 112, 88, 28 , NULL, NULL, NULL, -1},
};
static const THandler PROGRESS_HANDLERS[] = {
    { "Start_Click",  "  wet.find(\"Status\").text = \"Working...\"\n" },
    { "Cancel_Click", "  wet.find(\"Status\").text = \"Idle\"\n" },
};
static const TDef T_PROGRESS = {
    "progress", "Task with Progress", "A progress bar, a status line, Start and Cancel.",
    400, 180, "Progress",
    PROGRESS_CTRLS, (int)(sizeof PROGRESS_CTRLS / sizeof PROGRESS_CTRLS[0]),
    PROGRESS_HANDLERS, (int)(sizeof PROGRESS_HANDLERS / sizeof PROGRESS_HANDLERS[0]),
};

/* --- Calculator -------------------------------------------------------- */
/*
 * A whole working PROGRAM, not just a layout: a four-function calculator whose
 * buttons feed a display and whose '=' evaluates the expression.  The evaluator
 * lives INSIDE the handler (a nested local) because a template's handler stubs
 * are emitted as separate functions -- there is nowhere else to put a helper.
 *
 * Buttons share one handler and are distinguished by self.text, so adding a
 * key is a one-line change to the control table.
 */
static const TCtrl CALC_CTRLS[] = {
    { "Display", "label", "0",  NULL,  16,  16, 368, 40 , NULL, NULL, NULL, -1},
    /* row 1 */ { "KeyC",   "button", "C", "Key",  16,  72, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyPct", "button", "%", "Key", 112,  72, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyDiv", "button", "/", "Key", 208,  72, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyMul", "button", "*", "Key", 304,  72, 72, 44 , NULL, NULL, NULL, -1},
    /* row 2 */ { "Key7",   "button", "7", "Key",  16, 124, 72, 44 , NULL, NULL, NULL, -1},
                { "Key8",   "button", "8", "Key", 112, 124, 72, 44 , NULL, NULL, NULL, -1},
                { "Key9",   "button", "9", "Key", 208, 124, 72, 44 , NULL, NULL, NULL, -1},
                { "KeySub", "button", "-", "Key", 304, 124, 72, 44 , NULL, NULL, NULL, -1},
    /* row 3 */ { "Key4",   "button", "4", "Key",  16, 176, 72, 44 , NULL, NULL, NULL, -1},
                { "Key5",   "button", "5", "Key", 112, 176, 72, 44 , NULL, NULL, NULL, -1},
                { "Key6",   "button", "6", "Key", 208, 176, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyAdd", "button", "+", "Key", 304, 176, 72, 44 , NULL, NULL, NULL, -1},
    /* row 4 */ { "Key1",   "button", "1", "Key",  16, 228, 72, 44 , NULL, NULL, NULL, -1},
                { "Key2",   "button", "2", "Key", 112, 228, 72, 44 , NULL, NULL, NULL, -1},
                { "Key3",   "button", "3", "Key", 208, 228, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyEq",  "button", "=", "Key", 304, 228, 72, 44 , NULL, NULL, NULL, -1},
    /* row 5 */ { "Key0",   "button", "0", "Key",  16, 280, 72, 44 , NULL, NULL, NULL, -1},
                { "KeyDot", "button", ".", "Key", 112, 280, 72, 44 , NULL, NULL, NULL, -1},
};
static const THandler CALC_HANDLERS[] = {
    { "Key",
      "  local d = wet.find('Display')\n"
      "  local k = self.text\n"
      "  if k == 'C' then d.text = '0'; return end\n"
      "  if k == '%' then d.text = tostring(tonumber(d.text) / 100); return end\n"
      "  if k == '=' then\n"
      "    local nums, ops, cur = {}, {}, ''\n"
      "    for c in d.text:gmatch('.') do\n"
      "      if c == '+' or c == '-' or c == '*' or c == '/' then\n"
      "        nums[#nums + 1] = tonumber(cur); ops[#ops + 1] = c; cur = ''\n"
      "      else cur = cur .. c end\n"
      "    end\n"
      "    nums[#nums + 1] = tonumber(cur)\n"
      "    local n2, o2 = { nums[1] }, {}\n"
      "    for i = 1, #ops do\n"
      "      if ops[i] == '*' then n2[#n2] = n2[#n2] * nums[i + 1]\n"
      "      elseif ops[i] == '/' then n2[#n2] = n2[#n2] / nums[i + 1]\n"
      "      else n2[#n2 + 1] = nums[i + 1]; o2[#o2 + 1] = ops[i] end\n"
      "    end\n"
      "    local acc = n2[1]\n"
      "    for i = 1, #o2 do\n"
      "      if o2[i] == '+' then acc = acc + n2[i + 1] else acc = acc - n2[i + 1] end\n"
      "    end\n"
      "    d.text = tostring(acc)\n"
      "    return\n"
      "  end\n"
      "  d.text = (d.text == '0' and k) or (d.text .. k)\n" },
};
static const TDef T_CALC = {
    "calculator", "Calculator", "A working four-function calculator.",
    400, 340, "Calculator",
    CALC_CTRLS, (int)(sizeof CALC_CTRLS / sizeof CALC_CTRLS[0]),
    CALC_HANDLERS, (int)(sizeof CALC_HANDLERS / sizeof CALC_HANDLERS[0]),
};

/* --- Theme Studio ------------------------------------------------------ */
/*
 * A program that restyles the WHOLE desktop from inside a .wet applet: it
 * calls wet.theme(name), the same binding the shell uses.  One shared handler,
 * dispatched on self.text, so adding a theme is one control-table line.
 */
static const TCtrl THEME_CTRLS[] = {
    { "Current", "label", "Theme: light", NULL,            16,  16, 348, 24 , NULL, NULL, NULL, -1},
    { "TLight",  "button", "Light", "Pick",                16,  60,  66, 36 , NULL, NULL, NULL, -1},
    { "TWin98",  "button", "Win98", "Pick",                86,  60,  66, 36 , NULL, NULL, NULL, -1},
    { "TXP",     "button", "XP",    "Pick",               156,  60,  66, 36 , NULL, NULL, NULL, -1},
    { "TWuBu",   "button", "WuBu",  "Pick",               226,  60,  66, 36 , NULL, NULL, NULL, -1},
    { "TDark",   "button", "Dark",  "Pick",               296,  60,  66, 36 , NULL, NULL, NULL, -1},
    { "Hint",    "label", "The whole desktop restyles.", NULL, 16, 116, 348, 20 , NULL, NULL, NULL, -1},
};
static const THandler THEME_HANDLERS[] = {
    { "Pick",
      "  local name = string.lower(self.text)\n"
      "  local active = wet.theme(name)\n"
      "  wet.find('Current').text = active and ('Theme: ' .. active)\n"
      "                                 or ('No theme: ' .. name)" },
};
static const TDef T_THEME = {
    "themes", "Theme Studio", "Restyle the whole desktop from one applet.",
    380, 160, "Theme Studio",
    THEME_CTRLS, (int)(sizeof THEME_CTRLS / sizeof THEME_CTRLS[0]),
    THEME_HANDLERS, (int)(sizeof THEME_HANDLERS / sizeof THEME_HANDLERS[0]),
};

/* --- Windows Application ----------------------------------------------- */
static const TCtrl WINAPP_CTRLS[] = {
    { "File",   "button", "File",   NULL, 8,   8,  64, 28, NULL, NULL, NULL, -1 },
    { "Edit",   "button", "Edit",   NULL, 76,  8,  64, 28, NULL, NULL, NULL, -1 },
    { "View",   "button", "View",   NULL, 144, 8,  64, 28, NULL, NULL, NULL, -1 },
    { "Help",   "button", "Help",   NULL, 212, 8,  64, 28, NULL, NULL, NULL, -1 },
    { "files",  "listview", "", NULL, 8, 44, 384, 220,
                  "{'Name','Size','Modified'}",
                  "{{'README.md','2 KB','today'},{'main.c','24 KB','yesterday'},{'wubert.exe','1.2 MB','today'}}",
                  NULL, -1 },
    { "status", "label",   "Ready",  NULL, 8, 272, 384, 20, NULL, NULL, NULL, -1 },
};
static const TDef T_WINAPP = {
    "winapp", "Windows Application", "A desktop-style app: menu bar, file list (listview), status bar.",
    400, 300, "Windows Application",
    WINAPP_CTRLS, (int)(sizeof WINAPP_CTRLS / sizeof WINAPP_CTRLS[0]),
    NULL, 0,
};

/* --- Tabs (tabcontrol with pages) -------------------------------------- */
static const TCtrl TABS_L0 = { "l0", "label", "General contents", NULL, 16, 24, 260, 40, NULL, NULL, NULL, -1, NULL, 0 };
static const TCtrl TABS_L1 = { "l1", "label", "Advanced contents", NULL, 16, 24, 260, 40, NULL, NULL, NULL, -1, NULL, 0 };
static const TCtrl TABS_P0_ITEMS[] = { TABS_L0 };
static const TCtrl TABS_P1_ITEMS[] = { TABS_L1 };
static const TCtrl TABS_P0 = { "p0", "groupbox", "General", NULL, 8, 8, 284, 184, NULL, NULL, NULL, -1, TABS_P0_ITEMS, 1 };
static const TCtrl TABS_P1 = { "p1", "groupbox", "Advanced", NULL, 8, 8, 284, 184, NULL, NULL, NULL, -1, TABS_P1_ITEMS, 1 };
static const TCtrl TABS_PAGES[] = { TABS_P0, TABS_P1 };
static const TCtrl TABS_CTRLS[] = {
    { "Tabs", "tabcontrol", "", NULL, 16, 16, 448, 264,
      NULL, NULL, "{'General','Advanced'}", 0, TABS_PAGES, 2 },
};
static const TDef T_TABS = {
    "tabs", "Tabbed Pages", "A tabcontrol with two pages, each holding a label.",
    480, 320, "Tabs",
    TABS_CTRLS, (int)(sizeof TABS_CTRLS / sizeof TABS_CTRLS[0]),
    NULL, 0,
};
/* --- the library, in picker order -------------------------------------- */
static const TDef *const TEMPLATES[] = {
    &T_BLANK, &T_DIALOG, &T_LIST, &T_SETTINGS,
    &T_TOOLBAR, &T_FORM, &T_IMAGE, &T_PROGRESS, &T_CALC, &T_THEME, &T_WINAPP, &T_TABS,
};

#define TEMPLATE_COUNT ((int)(sizeof TEMPLATES / sizeof TEMPLATES[0]))

static const TDef *find(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < TEMPLATE_COUNT; i++)
        if (strcmp(TEMPLATES[i]->name, name) == 0) return TEMPLATES[i];
    return NULL;
}

/* ------------------------------------------------------------- accessors */

int                vws_template_count(void) { return TEMPLATE_COUNT; }

const VwsTemplate *vws_template_at(int i) {
    if (i < 0 || i >= TEMPLATE_COUNT) return NULL;
    return (const VwsTemplate *)TEMPLATES[i];   /* name/label/description */
}

const VwsTemplate *vws_template_find(const char *name) {
    const TDef *t = find(name);
    return t ? (const VwsTemplate *)t : NULL;
}

const char *vws_template_label(const char *name) {
    const TDef *t = find(name);
    return t ? t->label : NULL;
}

const char *vws_template_description(const char *name) {
    const TDef *t = find(name);
    return t ? t->description : NULL;
}

const char *vws_template_title(const char *name) {
    const TDef *t = find(name);
    return t ? t->title : NULL;
}


/* Pre-order (parent before children) walk with the parent id and depth, so a
 * builder can attach nested controls.  foreach_ctrl stays top-level-only for
 * flat consumers; this is the full tree view. */
typedef void (*VwsTemplateCtrlPNFn)(void *ud, const char *id, const char *cls,
                                   const char *text, const char *handler,
                                   int left, int top, int w, int h,
                                   const char *columns, const char *rows,
                                   const char *tabs, int active,
                                   const char *parent_id, int depth);
static void foreach_p_rec(const TCtrl *c, const char *parent_id, int depth,
                          VwsTemplateCtrlPNFn fn, void *ud) {
    if (!c) return;
    fn(ud, c->id, c->cls, c->text, c->handler, c->left, c->top, c->w, c->h,
       c->columns, c->rows, c->tabs, c->active, parent_id, depth);
    for (int i = 0; i < c->nchildren; i++)
        foreach_p_rec(&c->children[i], c->id, depth + 1, fn, ud);
}
void vws_template_foreach_ctrl_p(const char *name, VwsTemplateCtrlPNFn fn, void *ud) {
    const TDef *t = find(name);
    if (!t || !fn) return;
    for (int i = 0; i < t->nctrls; i++)   /* every top-level control, then its subtree */
        foreach_p_rec(&t->ctrls[i], NULL, 0, fn, ud);
}
void vws_template_foreach_ctrl(const char *name, VwsTemplateCtrlFn fn, void *ud) {
    const TDef *t = find(name);
    if (!t || !fn) return;
    for (int i = 0; i < t->nctrls; i++) {
        const TCtrl *c = &t->ctrls[i];
                fn(ud, c->id, c->cls, c->text, c->handler,
           c->left, c->top, c->w, c->h,
           c->columns, c->rows, c->tabs, c->active);
    }
}

/* --------------------------------------------------------------- emitter */

typedef struct { char *data; size_t len, cap; } Buf;

static bool reserve(Buf *b, size_t extra) {
    if (b->len + extra + 1 <= b->cap) return true;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->len + extra + 1) cap *= 2;
    char *grown = (char *)realloc(b->data, cap);
    if (!grown) return false;
    b->data = grown;
    b->cap = cap;
    return true;
}

static bool put(Buf *b, const char *s) {
    size_t n = strlen(s);
    if (!reserve(b, n)) return false;
    memcpy(b->data + b->len, s, n);
    b->len += n;
    return true;
}

static bool putf(Buf *b, const char *fmt, ...) {
    va_list ap;

    /* First pass: how long is this piece?  vsnprintf(NULL, 0, ...) is C99 and
     * returns the length without writing. */
    va_start(ap, fmt);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n <= 0) return n == 0;   /* an empty piece is a success, not a failure */

    /* A single piece can be long -- a big handler body, a wide control table.
     * reserve() guarantees n bytes plus the NUL, so the second pass writes
     * straight into the destination.  (The old fixed 512-byte stack buffer
     * silently truncated anything longer.) */
    if (!reserve(b, (size_t)n)) return false;

    va_start(ap, fmt);
    vsnprintf(b->data + b->len, (size_t)n + 1, fmt, ap);
    va_end(ap);
    b->len += (size_t)n;
    return true;
}

/* A Wua double-quoted literal. */
static bool put_lit(Buf *b, const char *s) {
    static const char hex[] = "0123456789abcdef";
    if (!put(b, "\"")) return false;
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        bool ok = true;
        switch (*p) {
        case '"':  ok = put(b, "\\\""); break;
        case '\\': ok = put(b, "\\\\"); break;
        case '\n': ok = put(b, "\\n");  break;
        case '\r': ok = put(b, "\\r");  break;
        case '\t': ok = put(b, "\\t");  break;
        default:
            if (*p < 0x20) ok = putf(b, "\\x%c%c", hex[*p >> 4], hex[*p & 0xF]);
            else           ok = putf(b, "%c", (char)*p);
        }
        if (!ok) return false;
    }
    return put(b, "\"");
}


/* Emit one template control (and, when it has children, a `children = {}`
 * block) at the given indent.  For a control with no children this emits
 * byte-identical output to the old flat loop, so flat templates are
 * unchanged. */
static bool emit_ctrl(Buf *b, const TCtrl *c, int indent) {
    for (int z = 0; z < indent; z++) if (!put(b, " ")) return false;
    if (!putf(b, "wet.%s { id=", c->cls)) return false;
    if (!put_lit(b, c->id)) return false;
    if (!putf(b, ", left=%d, top=%d, w=%d, h=%d", c->left, c->top, c->w, c->h)) return false;
    if (c->text && c->text[0]) { if (!put(b, ", text=")) return false; if (!put_lit(b, c->text)) return false; }
    if (c->handler && c->handler[0]) { if (!putf(b, ", onclick=%s", c->handler)) return false; }
    if (strcmp(c->cls, "listview") == 0) {
        if (c->columns) { if (!put(b, ", columns=")) return false; if (!put(b, c->columns)) return false; }
        if (c->rows)    { if (!put(b, ", rows="))    return false; if (!put(b, c->rows))    return false; }
    } else if (strcmp(c->cls, "tabcontrol") == 0) {
        if (c->tabs)    { if (!put(b, ", tabs="))    return false; if (!put(b, c->tabs))    return false; }
        if (c->active >= 0) { if (!putf(b, ", active=%d", c->active)) return false; }
    }
    if (c->nchildren > 0) {
        if (!put(b, ", children = {")) return false;
        for (int k = 0; k < c->nchildren; k++) {
            if (!put(b, "\n")) return false;
            for (int z = 0; z < indent + 1; z++) if (!put(b, " ")) return false;
            if (!emit_ctrl(b, &c->children[k], indent + 1)) return false;
            if (k + 1 < c->nchildren) { if (!put(b, ",")) return false; }
        }
        if (!put(b, "\n")) return false;
        for (int z = 0; z < indent; z++) if (!put(b, " ")) return false;
        if (!put(b, "}")) return false;
    }
    return put(b, " }");
}
char *vws_template_emit(const char *name) {
    const TDef *t = find(name);
    if (!t) return NULL;

    Buf b = {0};
    bool ok = true;

    ok = ok && putf(&b,
        "-- %s.vws -- Visual WuBu System\n"
        "-- Created from the \"%s\" template.  Edit here or in VWS; the\n"
        "-- handler bodies below are preserved verbatim across re-emits.\n\n",
        t->title, t->label);

    /* Handler stubs first, exactly as a designer re-emit would. */
    for (int i = 0; i < t->nhandlers && ok; i++) {
        ok = putf(&b, "function %s(self)\n%s\nend\n\n",
                  t->handlers[i].name,
                  t->handlers[i].body ? t->handlers[i].body : "");
    }

    ok = ok && putf(&b, "wet.applet {\n  title = ");
    ok = ok && put_lit(&b, t->title);
    ok = ok && putf(&b, ",\n  width = %d, height = %d,\n", t->def_w, t->def_h);
    ok = ok && putf(&b, "  content = wet.canvas {\n");

    if (t->nctrls == 0) {
        ok = ok && put(&b, "    children = {},\n");
    } else {
        ok = ok && put(&b, "    children = {\n");
        for (int i = 0; i < t->nctrls && ok; i++) {
            ok = ok && emit_ctrl(&b, &t->ctrls[i], 6);
            ok = ok && put(&b, ",\n");
        }
        ok = ok && put(&b, "    },\n");
    }

    ok = ok && put(&b, "  },\n}\n");

    if (!ok) { free(b.data); return NULL; }
    if (!reserve(&b, 0)) { free(b.data); return NULL; }
    b.data[b.len] = '\0';
    return b.data;
}
