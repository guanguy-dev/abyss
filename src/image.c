/* image.c — ABYSS object/image file */
#include "abyss.h"
#include <stdlib.h>
#include <string.h>

static uint32_t align8(uint32_t x) { return (x + 7u) & ~7u; }

int abyss_image_write(const char *path, const AbyssImage *img, char *err, size_t errsz) {
    FILE *f = fopen(path, "wb");
    if (!f) { snprintf(err, errsz, "cannot open %s for writing", path); return -1; }

    AbyssImageHdr h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, ABYSS_MAGIC, 4);
    h.version  = ABYSS_VERSION;
    h.code_off = ABYSS_CODE_BASE;
    h.code_len = img->code_len;
    h.data_off = ABYSS_DATA_BASE;
    h.data_len = img->data_len;
    h.entry    = img->entry;
    h.nsyms    = img->nsyms;
    h.names_len = img->names_len;

    if (fwrite(&h, sizeof h, 1, f) != 1) goto io;
    if (img->nsyms && fwrite(img->syms, sizeof(AbyssSymRec), img->nsyms, f) != img->nsyms) goto io;
    if (img->names_len && fwrite(img->names, 1, img->names_len, f) != img->names_len) goto io;
    if (img->code_len && fwrite(img->code, 1, img->code_len, f) != img->code_len) goto io;
    if (img->data_len && fwrite(img->data, 1, img->data_len, f) != img->data_len) goto io;
    fclose(f);
    return 0;
io:
    snprintf(err, errsz, "write error on %s", path);
    fclose(f);
    return -1;
}

int abyss_image_read(const char *path, AbyssImage *img, char *err, size_t errsz) {
    memset(img, 0, sizeof *img);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, errsz, "cannot open %s", path); return -1; }

    AbyssImageHdr h;
    if (fread(&h, sizeof h, 1, f) != 1) { snprintf(err, errsz, "%s: truncated", path); fclose(f); return -1; }
    if (memcmp(h.magic, ABYSS_MAGIC, 4) || h.version != ABYSS_VERSION) {
        snprintf(err, errsz, "%s: not an abyss image", path);
        fclose(f); return -1;
    }
    img->nsyms = h.nsyms;
    img->names_len = h.names_len;
    if (h.nsyms) {
        img->syms = (AbyssSymRec *)malloc(h.nsyms * sizeof(AbyssSymRec));
        if (fread(img->syms, sizeof(AbyssSymRec), h.nsyms, f) != h.nsyms) goto trunc;
    }
    if (h.names_len) {
        img->names = (char *)malloc(h.names_len + 1);
        if (fread(img->names, 1, h.names_len, f) != h.names_len) goto trunc;
        img->names[h.names_len] = 0;
    }
    img->code = (uint8_t *)malloc(h.code_len ? h.code_len : 1);
    if (h.code_len && fread(img->code, 1, h.code_len, f) != h.code_len) goto trunc;
    img->code_len = h.code_len;
    img->data = (uint8_t *)malloc(h.data_len ? h.data_len : 1);
    if (h.data_len && fread(img->data, 1, h.data_len, f) != h.data_len) goto trunc;
    img->data_len = h.data_len;
    img->entry = h.entry;
    fclose(f);
    return 0;
trunc:
    snprintf(err, errsz, "%s: truncated body", path);
    fclose(f);
    abyss_image_free(img);
    return -1;
}

void abyss_image_free(AbyssImage *img) {
    if (!img) return;
    free(img->code); free(img->data); free(img->syms); free(img->names);
    memset(img, 0, sizeof *img);
}

int abyss_image_find(const AbyssImage *img, const char *name) {
    for (uint32_t i = 0; i < img->nsyms; i++) {
        const char *n = img->names + img->syms[i].name_off;
        if (!strcmp(n, name)) return (int)i;
    }
    return -1;
}

/* lib code/data stay at their absolute addresses; prog was assembled with
 * its base already offset past the library, so the two images just splice. */
int abyss_image_merge(AbyssImage *out, const AbyssImage *lib, const AbyssImage *prog) {
    memset(out, 0, sizeof *out);
    uint32_t lc = align8(lib->code_len);
    uint32_t ld = (uint32_t)((lib->data_len + 7u) & ~7u);

    out->code_len = lc + prog->code_len;
    out->code = (uint8_t *)calloc(1, out->code_len ? out->code_len : 1);
    if (lib->code_len) memcpy(out->code, lib->code, lib->code_len);
    if (prog->code_len) memcpy(out->code + lc, prog->code, prog->code_len);

    out->data_len = ld + prog->data_len;
    out->data = (uint8_t *)calloc(1, out->data_len ? out->data_len : 1);
    if (lib->data_len) memcpy(out->data, lib->data, lib->data_len);
    if (prog->data_len) memcpy(out->data + ld, prog->data, prog->data_len);

    out->nsyms = lib->nsyms + prog->nsyms;
    uint32_t names = lib->names_len + prog->names_len;
    out->syms = (AbyssSymRec *)calloc(out->nsyms ? out->nsyms : 1, sizeof(AbyssSymRec));
    out->names = (char *)calloc(names + 1, 1);
    out->names_len = names;

    uint32_t ni = 0;
    for (uint32_t i = 0; i < lib->nsyms; i++) {
        out->syms[i].addr = lib->syms[i].addr;
        out->syms[i].name_off = ni;
        const char *n = lib->names + lib->syms[i].name_off;
        memcpy(out->names + ni, n, strlen(n) + 1);
        ni += (uint32_t)strlen(n) + 1;
    }
    for (uint32_t i = 0; i < prog->nsyms; i++) {
        uint32_t k = lib->nsyms + i;
        out->syms[k].addr = prog->syms[i].addr;
        out->syms[k].name_off = ni;
        const char *n = prog->names + prog->syms[i].name_off;
        memcpy(out->names + ni, n, strlen(n) + 1);
        ni += (uint32_t)strlen(n) + 1;
    }
    out->entry = prog->entry;
    return 0;
}
