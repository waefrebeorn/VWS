/*
 * vws_wua.h -- the Wua face of the VWS document model.
 *
 * The designer is written in Wua over .WET (slerm-Lua 5.4 syntax on the
 * wb_lv engine -- there is no PUC Lua anywhere in this stack), and it drives
 * the SAME C document the loader and emitter use.  One model, three surfaces:
 * the designer, the file loader, and the file emitter.  A control added in
 * Wua is a control the emitter will write and the loader will read back.
 *
 * This is what makes the stack circular rather than merely layered: the tool
 * that builds the GUI is built from the GUI framework, in the language the
 * framework exposes.
 *
 * vws_lua.h is the compat shim for hosts written against the old name.
 */
#ifndef VWS_WUA_H
#define VWS_WUA_H

#include "vws.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VwsWua VwsWua;

/* Create the state, register `vws.*` in it, and create an empty document.
 * `path` may be NULL, which starts a new form. */
/* Create a state, register vws.* in it, and create an empty document.
 * `path` may be NULL, which starts a new form. */
VwsWua *vws_wua_new(const char *title, int width, int height,
                    char *err, size_t err_cap);
void    vws_wua_free(VwsWua *vl);

/* Wrap an EXISTING interpreter state -- for a host (a designer applet) that
 * already has a Wua state running .WET and wants the VWS document in it too.
 * The state is not owned: it is not freed by vws_wua_free. */
VwsWua *vws_wua_open(void *L, const char *title, int width, int height,
                     char *err, size_t err_cap);

/* The document, so a C host can reach it too. */
VwsForm *vws_wua_form(VwsWua *vl);

/* Load a .vws file into the Wua document.  Returns NULL on success or a static
 * error string. */
const char *vws_wua_load(VwsWua *vl, const char *path);

/* Emit the document to a .wet Wua script.  malloc'd; caller frees. */
char *vws_wua_emit(VwsWua *vl);

/* The raw interpreter state, for a designer that wants to run a script. */
struct wb_lv *vws_wua_state(VwsWua *vl);

const char *vws_wua_error(VwsWua *vl);

#ifdef __cplusplus
}
#endif

#endif /* VWS_WUA_H */
