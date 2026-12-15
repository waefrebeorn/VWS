/*
 * vws_run.c -- run and build a .vws project, headless.
 *
 * build/vws is deliberately a thin template tool: it links the pure template
 * library so the IDE can shell out to it with nothing heavy.  This binary is
 * the other half -- it links the .WET toolkit and Wua, because running a
 * project means executing its script and reading the document back.
 *
 *   vws_run --run  <file.vws>                  print the widget tree
 *   vws_run --build <file.vws> --out <dir>      re-emit with handlers intact
 *
 * Exit codes: 0 ok, 1 load/build failure, 3 I/O.
 */
#include "vws.h"
#include "vws_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#ifdef _WIN32
#include <direct.h>
#define VWS_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define VWS_MKDIR(p) mkdir(p, 0755)
#endif

static char *read_all(const char *path, long *len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    fclose(fp);
    buf[got] = '\0';
    if (len) *len = (long)got;
    return buf;
}

static int usage(void) {
    fprintf(stderr,
        "usage: vws_run --run  <file.vws>\n"
        "       vws_run --build <file.vws> --out <dir>\n");
    return 1;
}

static int run_file(const char *path) {
    char err[512] = {0};
    VwsForm *f = vws_form_load(path, err, sizeof err);
    if (!f) {
        fprintf(stderr, "vws_run: %s\n", err[0] ? err : vws_form_error());
        return 1;
    }
    printf("%s (%dx%d): %d control(s), %d handler(s)\n",
           f->title, f->width, f->height, f->count, f->nhandlers);
    for (VwsControl *c = f->controls; c; c = c->next)
        printf("  %-24s %-14s %4d %4d %4d %4d %s\n",
               c->id, c->cls, c->left, c->top, c->w, c->h,
               c->text);
    vws_form_free(f);
    return 0;
}

static int build_file(const char *path, const char *outdir) {
    char err[512] = {0};
    VwsForm *f = vws_form_load(path, err, sizeof err);
    if (!f) {
        fprintf(stderr, "vws_run: %s\n", err[0] ? err : vws_form_error());
        return 1;
    }

    long len = 0;
    char *text = read_all(path, &len);
    if (!text) {
        fprintf(stderr, "vws_run: cannot reread '%s'\n", path);
        vws_form_free(f);
        return 3;
    }

    VwsSource src;
    src.src = text;
    src.len = len;
    vws_scan_handlers(&src, f);

    char *out = NULL;
    vws_emit_applet(f, &src, &out);
    if (!out) {
        fprintf(stderr, "vws_run: emit failed\n");
        vws_source_free(&src);
        free(text);
        vws_form_free(f);
        return 3;
    }

    char base[256];
    snprintf(base, sizeof base, "%s", path);
    char *slash = strrchr(base, '/');
    if (!slash) slash = strrchr(base, '\\');
    const char *name = slash ? slash + 1 : base;
    char *dot = strrchr(name, '.');
    if (dot) *dot = '\0';

    /* The IDE creates projects, not directories-by-hand: make the target if
     * it is not there.  An existing directory is not an error. */
    if (VWS_MKDIR(outdir) != 0 && errno != EEXIST) {
        fprintf(stderr, "vws_run: cannot create '%s'\n", outdir);
        vws_source_free(&src);
        free(text);
        free(out);
        vws_form_free(f);
        return 3;
    }

    char outpath[600];
    snprintf(outpath, sizeof outpath, "%s/%s.vws", outdir, name);
    FILE *fp = fopen(outpath, "wb");
    if (!fp) {
        fprintf(stderr, "vws_run: cannot write '%s'\n", outpath);
        vws_source_free(&src);
        free(text);
        free(out);
        vws_form_free(f);
        return 3;
    }
    size_t len2 = strlen(out);
    size_t wrote = fwrite(out, 1, len2, fp);
    fclose(fp);

    printf("vws_run: built %s from %s -- %d control(s), %d handler(s), %zu bytes\n",
           outpath, path, f->count, f->nhandlers, wrote);

    vws_source_free(&src);
    free(text);
    free(out);
    vws_form_free(f);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) return usage();

    if (strcmp(argv[1], "--run") == 0) {
        if (argc < 3) return usage();
        return run_file(argv[2]);
    }

    if (strcmp(argv[1], "--build") == 0) {
        const char *out = NULL;
        for (int i = 3; i + 1 < argc; i++)
            if (strcmp(argv[i], "--out") == 0) out = argv[i + 1];
        if (argc < 3 || !out) return usage();
        return build_file(argv[2], out);
    }

    return usage();
}
