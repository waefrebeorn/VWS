/*
 * vws_emit.c -- turn a VwsForm into a runnable .wet Wua script.
 *
 * The output is a plain .WET applet, so the designer's save is also the
 * runnable file.  Handler bodies are emitted verbatim from what the loader
 * captured, which is what makes a re-emit safe: user code is never regenerated.
 */
#include "vws_internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------- string escape */

/* Emit a Wua double-quoted literal. */
static void emit_lua_string(char **out, size_t *cap, size_t *len, const char *s) {
    static const char hex[] = "0123456789abcdef";
    #define PUSH(ch) do { \
        if (*len + 1 >= *cap) { *cap = *cap ? *cap * 2 : 256; \
            *out = (char *)realloc(*out, *cap); } \
        (*out)[(*len)++] = (ch); \
    } while (0)

    PUSH('"');
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        switch (*p) {
        case '"':  PUSH('\\'); PUSH('"');  break;
        case '\\': PUSH('\\'); PUSH('\\'); break;
        case '\n': PUSH('\\'); PUSH('n');  break;
        case '\r': PUSH('\\'); PUSH('r');  break;
        case '\t': PUSH('\\'); PUSH('t');  break;
        default:
            if (*p < 0x20) {
                PUSH('\\'); PUSH('x');
                PUSH(hex[*p >> 4]); PUSH(hex[*p & 0xF]);
            } else {
                PUSH((char)*p);
            }
        }
    }
    PUSH('"');
    #undef PUSH
}

static void emit_line(char **out, size_t *cap, size_t *len, const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n >= sizeof buf) n = sizeof buf - 1;
    if (*len + (size_t)n + 1 >= *cap) {
        *cap = (*cap ? *cap : 256) + (size_t)n + 256;
        *out = (char *)realloc(*out, *cap);
    }
    memcpy(*out + *len, buf, (size_t)n);
    *len += (size_t)n;
}

/* ---------------------------------------------------------------- emitter */


/* Emit one control definition (with nested children as a `children = {}`
 * block) at the given indent.  Flat controls emit exactly as before. */
static void emit_control(char **out, size_t *cap, size_t *len, const VwsControl *c, int indent) {
    for (int z = 0; z < indent; z++) emit_line(out, cap, len, " ");
    emit_line(out, cap, len, "wet.%s { id=", c->cls);
    emit_lua_string(out, cap, len, c->id);
    emit_line(out, cap, len, ", left=%d, top=%d, w=%d, h=%d", c->left, c->top, c->w, c->h);
    if (c->text[0]) { emit_line(out, cap, len, ", text="); emit_lua_string(out, cap, len, c->text); }
    if (c->checked)  emit_line(out, cap, len, ", checked=true");
    if (c->password) emit_line(out, cap, len, ", password=true");
    if (c->wrap)     emit_line(out, cap, len, ", wrap=true");
    if (c->value)    emit_line(out, cap, len, ", value=%d", c->value);
    if (c->minimum)  emit_line(out, cap, len, ", minimum=%d", c->minimum);
    if (c->maximum != 100) emit_line(out, cap, len, ", maximum=%d", c->maximum);
    if (c->selected >= 0) emit_line(out, cap, len, ", selected=%d", c->selected);
    if (c->src[0]) { emit_line(out, cap, len, ", src="); emit_lua_string(out, cap, len, c->src); }
    if (c->items && c->items[0]) {
        emit_line(out, cap, len, ", items={");
        const char *pp = c->items; bool first = true;
        while (*pp) {
            const char *e = strchr(pp, '\n'); size_t n = e ? (size_t)(e - pp) : strlen(pp);
            char item[512]; if (n >= sizeof item) n = sizeof item - 1;
            memcpy(item, pp, n); item[n] = '\0';
            if (!first) emit_line(out, cap, len, ", "); first = false;
            emit_lua_string(out, cap, len, item);
            if (!e) break; pp = e + 1;
        }
        emit_line(out, cap, len, "}");
    }
    if (strcmp(c->cls, "listview") == 0) {
        if (c->columns) emit_line(out, cap, len, ", columns=%s", c->columns);
        if (c->rows)    emit_line(out, cap, len, ", rows=%s", c->rows);
    } else if (strcmp(c->cls, "tabcontrol") == 0) {
        if (c->tabs)    emit_line(out, cap, len, ", tabs=%s", c->tabs);
        if (c->active >= 0) emit_line(out, cap, len, ", active=%d", c->active);
    }
    if (c->nevents > 0) { for (int i = 0; i < c->nevents; i++) emit_line(out, cap, len, ", %s=%s", c->events[i].event, c->events[i].fn); }
    else if (c->handler[0]) emit_line(out, cap, len, ", onclick=%s", c->handler);
    if (c->children) {
        emit_line(out, cap, len, ", children = {");
        int first = 1;
        for (VwsControl *ch = c->children; ch; ch = ch->child_next) {
            emit_line(out, cap, len, "\n");
            for (int z = 0; z < indent + 1; z++) emit_line(out, cap, len, " ");
            emit_control(out, cap, len, ch, indent + 1);
            if (!first) emit_line(out, cap, len, ",");
            first = 0;
        }
        emit_line(out, cap, len, "\n");
        for (int z = 0; z < indent; z++) emit_line(out, cap, len, " ");
        emit_line(out, cap, len, "}");
    }
    emit_line(out, cap, len, " }");
}
void vws_emit_applet(const VwsForm *f, VwsSource *handlers, char **out) {
    if (!f || !out) return;

    size_t cap = 1024, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return;

    emit_line(&buf, &cap, &len,
              "-- %s.vws -- Visual WuBu System\n"
              "-- Generated by the designer.  Edit here or in VWS; handler\n"
              "-- bodies below are preserved verbatim across re-emits.\n\n",
              f->title);

    /* User handlers first, exactly as they were written. */
    for (int i = 0; i < f->nhandlers; i++) {
        emit_line(&buf, &cap, &len, "function %s(self)\n%s\nend\n\n",
                  f->handlers[i].name, f->handlers[i].body ? f->handlers[i].body : "");
    }
    (void)handlers;

    /* The applet.  Absolute positions -> wet.canvas, which is VB's model. */
    emit_line(&buf, &cap, &len, "wet.applet {\n");
    emit_line(&buf, &cap, &len, "  title = ");
    emit_lua_string(&buf, &cap, &len, f->title);
    emit_line(&buf, &cap, &len, ",\n");
    emit_line(&buf, &cap, &len, "  width = %d, height = %d,\n", f->width, f->height);
    emit_line(&buf, &cap, &len, "  content = wet.canvas {\n");
    if (f->count == 0) {
        emit_line(&buf, &cap, &len, "    children = {},\n");
    } else {
        emit_line(&buf, &cap, &len, "    children = {\n");
        for (VwsControl *c = f->controls; c; c = c->next) {
            emit_control(&buf, &cap, &len, c, 6);
            emit_line(&buf, &cap, &len, ",\n");
        }
        emit_line(&buf, &cap, &len, "    },\n");
    }
    emit_line(&buf, &cap, &len, "  }\n");
    emit_line(&buf, &cap, &len, "}\n");

    /* Terminate. */
    if (len + 1 > cap) { cap = len + 1; buf = (char *)realloc(buf, cap); }
    buf[len] = '\0';
    *out = buf;
}

char *vws_form_emit(const VwsForm *f) {
    char *out = NULL;
    vws_emit_applet(f, NULL, &out);
    return out;
}
