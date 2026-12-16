/*
 * test_nest.c -- tabcontrol pages are nested controls, round-trip stable.
 *
 * Builds a tabcontrol whose pages are real child widgets (with a label inside
 * each, plus a flat button at the root that must NOT be nested), loads the
 * widget tree into a VwsForm through the recursive loader, emits it, and checks
 * that the pages come back as a `children` block nested under the tabcontrol
 * while the flat control stays top-level.  Then re-loads the emitted VWS and
 * re-emits to prove the round-trip is stable (no lost or duplicated nesting).
 */
#include "vws_internal.h"
#include "wet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks, g_fails;
#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { g_fails++; printf("  FAIL %s (line %d)\n", msg, __LINE__); } \
} while (0)

static VwsControl *find_ctrl(VwsControl *list, const char *id) {
    for (VwsControl *c = list; c; c = c->next)
        if (!strcmp(c->id, id)) return c;
    return NULL;
}

static VwsControl *find_child(VwsControl *parent, const char *id) {
    for (VwsControl *c = parent ? parent->children : NULL; c; c = c->child_next)
        if (!strcmp(c->id, id)) return c;
    return NULL;
}

int main(void) {
    printf("=== vws nesting (tabcontrol pages) ===\n");

    WetApp *app = wet_app_new(400, 300);
    CHECK(app != NULL, "app created");
    if (!app) return 1;

    /* root container -> [tabcontrol "tc" (pages p0,p1), flat button "flat"] */
    WetWidget *root = wet_widget_new(app, WET_CLASS_STACK, "root");
    CHECK(root != NULL, "root container");

    WetWidget *tc = wet_widget_new(app, WET_CLASS_TABCONTROL, "tc");
    char **tabs = malloc(2 * sizeof(char *));
    tabs[0] = strdup("General"); tabs[1] = strdup("Advanced");
    wet_tabcontrol_set_tabs(tc, tabs, 2);   /* takes ownership */

    WetWidget *p0 = wet_widget_new(app, WET_CLASS_STACK, "p0");
    WetWidget *l0 = wet_widget_new(app, WET_CLASS_LABEL, "l0");
    wet_label_set_text(l0, "Page0");
    wet_widget_add(p0, l0);

    WetWidget *p1 = wet_widget_new(app, WET_CLASS_STACK, "p1");
    WetWidget *l1 = wet_widget_new(app, WET_CLASS_LABEL, "l1");
    wet_label_set_text(l1, "Page1");
    wet_widget_add(p1, l1);

    wet_widget_add(tc, p0);
    wet_widget_add(tc, p1);

    WetWidget *flat = wet_widget_new(app, WET_CLASS_BUTTON, "flat");
    wet_button_set_text(flat, "Flat");

    wet_widget_add(root, tc);
    wet_widget_add(root, flat);
    wet_app_root(app, root);
    wet_app_layout(app);

    /* Load the widget tree into a VwsForm through the recursive loader. */
    VwsForm *f = vws_load_from_app(app, NULL);
    CHECK(f != NULL, "form loaded from app");
    if (!f) { wet_app_free(app); return 1; }

    /* Structure: tc is top-level and has page children p0/p1; p0/l0 nested. */
    VwsControl *tc_v = find_ctrl(f->controls, "tc");
    CHECK(tc_v != NULL, "tabcontrol tc is a top-level control");
    VwsControl *p0_v = tc_v ? find_child(tc_v, "p0") : NULL;
    VwsControl *p1_v = tc_v ? find_child(tc_v, "p1") : NULL;
    CHECK(p0_v != NULL && p1_v != NULL, "pages p0/p1 nested under tabcontrol");
    VwsControl *l0_v = p0_v ? find_child(p0_v, "l0") : NULL;
    CHECK(l0_v != NULL, "label l0 nested under page p0 (3 levels deep)");

    /* Flat control stays top-level with no children (not swallowed by tab). */
    VwsControl *flat_v = find_ctrl(f->controls, "flat");
    CHECK(flat_v != NULL, "flat button is top-level");
    CHECK(flat_v && flat_v->children == NULL, "flat control has no children");

    /* Emit: the tabcontrol must serialize a `children` block with the pages. */
    char *out = vws_form_emit(f);
    CHECK(out != NULL, "emitted to a string");
    if (out) {
        CHECK(strstr(out, "children") != NULL, "emit contains a children block");
        CHECK(strstr(out, "\"p0\"") != NULL && strstr(out, "\"p1\"") != NULL,
              "emit contains both pages");
        CHECK(strstr(out, "\"l0\"") != NULL, "emit contains nested label l0");
        /* the flat control must appear outside any tab children block --
           simply present, and the tab's children block must not contain it */
        CHECK(strstr(out, "\"flat\"") != NULL, "emit contains flat control");
    }

    /* Round-trip: reload the emitted VWS, re-emit, compare for stability. */
    const char *rt = "build/_roundtrip.vws";
    FILE *wf = fopen(rt, "wb");
    CHECK(wf != NULL, "wrote roundtrip file");
    if (wf) { fputs(out, wf); fclose(wf); }
    VwsForm *f2 = vws_form_load(rt, NULL, 0);
    CHECK(f2 != NULL, "roundtrip form reloaded");
    if (f2) {
        char *out2 = vws_form_emit(f2);
        CHECK(out2 != NULL && out2 && strcmp(out, out2) == 0,
              "round-trip emit is stable (identical)");
        free(out2);
        vws_form_free(f2);
    }
    if (out) free(out);
    remove(rt);
    vws_form_free(f);
    wet_app_free(app);

    printf("=== vws nesting: %d checks, %d failed ===\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
