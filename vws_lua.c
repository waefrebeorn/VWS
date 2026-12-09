/* vws_lua.c -- COMPAT SHIM TU.  The implementation is vws_wua.c; this file
 * exists so hosts that compile vws_lua.c by name (WuBuOS mk/*.mk) link the
 * same code.  Never compile both vws_wua.c and vws_lua.c in one binary. */
#include "vws_wua.c"
