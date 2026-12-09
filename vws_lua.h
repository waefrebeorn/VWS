/*
 * vws_lua.h -- COMPAT SHIM.  The binding is Wua (vws_wua.h), not Lua:
 * the engine is slerm-Lua (wb_lv_*), there is no PUC Lua dependency.
 * Old hosts that include this header and call vws_lua_* keep working;
 * new code should use vws_wua.h / vws_wua_*.
 */
#ifndef VWS_LUA_H
#define VWS_LUA_H

#include "vws_wua.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef VwsWua VwsLua;

VwsLua *vws_lua_new(const char *title, int width, int height, char *err, size_t err_cap);
VwsLua *vws_lua_open(void *L, const char *title, int width, int height, char *err, size_t err_cap);
void    vws_lua_free(VwsLua *vl);
VwsForm *vws_lua_form(VwsLua *vl);
const char *vws_lua_load(VwsLua *vl, const char *path);
char *vws_lua_emit(VwsLua *vl);
struct wb_lv *vws_lua_state(VwsLua *vl);
const char *vws_lua_error(VwsLua *vl);

#ifdef __cplusplus
}
#endif

#endif /* VWS_LUA_H */
