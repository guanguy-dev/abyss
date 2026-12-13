/* main.c — abyss driver: build / run / dis / lib / info / sym */
#include "abyss.h"
#include <stdlib.h>
#include <string.h>
#include <signal.h>

static void usage(void) {
    fprintf(stderr,
    "abyss %s — abyssal bytecode & yield system\n"
    "\n"
    "  abyss run   <src.ab> [-l lib.abi] [-o obj.abi] [--steps N] [-m MB] [-v] [-- args]\n"
    "  abyss build <src.ab> [-l lib.abi] -o <out.abi> [-v]\n"
    "  abyss lib   <out.abi> <src.ab> [-v]        build a library image\n"
    "  abyss dis   <file.abi> [from] [len]\n"
    "  abyss info  <file.abi>\n"
    "  abyss sym   <file.abi> [substring]\n"
    "  abyss ops                                 list the instruction set\n",
    "1.0");
}

static int read_lib(const char *path, AbyssImage *lib, char *err, size_t errsz) {
    if (!path) return 0;
    if (abyss_image_read(path, lib, err, errsz) < 0) return -1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { usage(); return ABYSS_EUSAGE; }
    const char *cmd = argv[1];

    if (!strcmp(cmd, "ops")) {
        fprintf(stderr, "abyss: %d instructions\n", OP_COUNT);
        for (int i = 0; i < OP_COUNT; i++) printf("%3d  %s\n", i, abyss_opname[i]);
        return 0;
    }

    const char *src = NULL, *libpath = NULL, *outpath = NULL;
    long steps = 0; int memmb = 64, verbose = 0;
    int argstart = 0;

    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--")) { argstart = i + 1; break; }
        else if (!strcmp(argv[i], "-l")) { libpath = argv[++i]; }
        else if (!strcmp(argv[i], "-o")) { outpath = argv[++i]; }
        else if (!strcmp(argv[i], "-v")) { verbose = 1; }
        else if (!strcmp(argv[i], "-m")) { memmb = atoi(argv[++i]); }
        else if (!strcmp(argv[i], "--steps")) { steps = atol(argv[++i]); }
        else if (!src) src = argv[i];
        else if (!outpath && (!strcmp(cmd, "build") || !strcmp(cmd, "lib"))) outpath = argv[i];
        else if (!argstart) argstart = i;
    }

    char err[512];

    if (!strcmp(cmd, "build") || !strcmp(cmd, "lib")) {
        if (!src) { usage(); return ABYSS_EUSAGE; }
        if (!outpath) outpath = "a.abi";
        AbyssImage lib; memset(&lib, 0, sizeof lib);
        if (read_lib(libpath, &lib, err, sizeof err) < 0) { fprintf(stderr, "abyss: %s\n", err); return ABYSS_EIMG; }

        AbyssImage out; memset(&out, 0, sizeof out);
        if (abyss_assemble(src, libpath ? &lib : NULL, &out, err, sizeof err, verbose) < 0) {
            fprintf(stderr, "abyss: %s\n", err);
            if (lib.code) abyss_image_free(&lib);
            return ABYSS_EIMG;
        }
        if (lib.code) {
            AbyssImage merged;
            abyss_image_merge(&merged, &lib, &out);
            abyss_image_free(&out);
            out = merged;
            abyss_image_free(&lib);
        }
        if (abyss_image_write(outpath, &out, err, sizeof err) < 0) {
            fprintf(stderr, "abyss: %s\n", err);
            return ABYSS_EIO;
        }
        if (verbose)
            fprintf(stderr, "abyss: wrote %s (%u code, %u data, %u symbols)\n",
                    outpath, out.code_len, out.data_len, out.nsyms);
        abyss_image_free(&out);
        return 0;
    }

    if (!strcmp(cmd, "dis")) {
        AbyssImage img;
        if (!src) { usage(); return ABYSS_EUSAGE; }
        if (abyss_image_read(src, &img, err, sizeof err) < 0) { fprintf(stderr, "abyss: %s\n", err); return ABYSS_EIMG; }
        uint32_t from = argstart ? (uint32_t)strtoul(argv[argstart], NULL, 0) : 0;
        uint32_t len = (argstart && argstart + 1 < argc) ? (uint32_t)strtoul(argv[argstart + 1], NULL, 0) : 0;
        abyss_disasm(&img, stdout, from, len ? from + len : img.code_len);
        abyss_image_free(&img);
        return 0;
    }

    if (!strcmp(cmd, "info")) {
        AbyssImage img;
        if (!src) { usage(); return ABYSS_EUSAGE; }
        if (abyss_image_read(src, &img, err, sizeof err) < 0) { fprintf(stderr, "abyss: %s\n", err); return ABYSS_EIMG; }
        printf("image    %s\n", src);
        printf("code     %u bytes at 0x%08x\n", img.code_len, ABYSS_CODE_BASE);
        printf("data     %u bytes at 0x%08x\n", img.data_len, ABYSS_DATA_BASE);
        printf("entry    0x%08x\n", img.entry);
        printf("symbols  %u\n", img.nsyms);
        abyss_image_free(&img);
        return 0;
    }

    if (!strcmp(cmd, "sym")) {
        AbyssImage img;
        if (!src) { usage(); return ABYSS_EUSAGE; }
        if (abyss_image_read(src, &img, err, sizeof err) < 0) { fprintf(stderr, "abyss: %s\n", err); return ABYSS_EIMG; }
        const char *pat = argstart ? argv[argstart] : NULL;
        int shown = 0;
        for (uint32_t i = 0; i < img.nsyms; i++) {
            const char *n = img.names + img.syms[i].name_off;
            if (pat && !strstr(n, pat)) continue;
            printf("%08x  %s\n", img.syms[i].addr, n);
            shown++;
        }
        fprintf(stderr, "abyss: %d/%u symbols\n", shown, img.nsyms);
        abyss_image_free(&img);
        return 0;
    }

    if (!strcmp(cmd, "run")) {
        if (!src) { usage(); return ABYSS_EUSAGE; }
        AbyssImage lib, prog, img;
        memset(&lib, 0, sizeof lib); memset(&img, 0, sizeof img);
        if (read_lib(libpath, &lib, err, sizeof err) < 0) { fprintf(stderr, "abyss: %s\n", err); return ABYSS_EIMG; }
        if (abyss_assemble(src, libpath ? &lib : NULL, &prog, err, sizeof err, verbose) < 0) {
            fprintf(stderr, "abyss: %s\n", err);
            abyss_image_free(&lib);
            return ABYSS_EIMG;
        }
        if (lib.code) {
            abyss_image_merge(&img, &lib, &prog);
            abyss_image_free(&lib);
        } else img = prog;
        if (outpath) {
            if (abyss_image_write(outpath, &img, err, sizeof err) == 0 && verbose)
                fprintf(stderr, "abyss: image saved to %s\n", outpath);
        }

        AbyssVM vm;
        if (abyss_vm_init(&vm, (uint32_t)memmb * 1024u * 1024u) < 0) {
            fprintf(stderr, "abyss: out of memory\n"); return ABYSS_EIO;
        }
        vm.verbose = verbose;
        vm.max_steps = (uint64_t)steps;
        vm.argc = argstart ? argc - argstart : 0;
        vm.argv = argstart ? argv + argstart : NULL;
        int rc = abyss_vm_load(&vm, &img);
        if (rc) { fprintf(stderr, "abyss: %s\n", abyss_errstr(rc)); return rc; }
        rc = abyss_vm_run(&vm);
        if (rc) fprintf(stderr, "abyss: exit %d (%s) after %llu steps\n",
                        rc, abyss_errstr(rc), (unsigned long long)vm.steps);
        else if (verbose) fprintf(stderr, "abyss: %llu steps\n", (unsigned long long)vm.steps);
        abyss_vm_free(&vm);
        abyss_image_free(&img);
        if (libpath) abyss_image_free(&prog);
        return rc;
    }

    usage();
    return ABYSS_EUSAGE;
}
