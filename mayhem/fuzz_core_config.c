/* Feeds arbitrary bytes to the core's own config file loader: the input is written as
 * mupen64plus.cfg into a scratch config dir, then CoreStartup() runs ConfigInit(), which reads and
 * parses the file (ini_parse_line, typed value detection, section/parameter creation) and
 * main_set_core_defaults() reads the [Core] values back. The parsed tree is then walked, every
 * parameter is read with its own type, and ConfigSaveFile() writes it back out. CoreShutdown()
 * frees everything, so each input starts from the same empty core. */
#include <stdint.h>
#include <stddef.h>

#include "m64p_fuzz_init.h"
#include "api/m64p_config.h"

static char l_cfgdir[256];
static char l_datadir[256];
static char l_path[320];

struct walk_ctx {
    m64p_handle section;
    int params;
};

static void walk_param(void *opaque, const char *name, m64p_type type)
{
    struct walk_ctx *w = (struct walk_ctx *)opaque;
    char buf[256];
    if (w->params++ >= 256)
        return;
    switch (type) {
    case M64TYPE_INT:    (void)ConfigGetParamInt(w->section, name); break;
    case M64TYPE_FLOAT:  (void)ConfigGetParamFloat(w->section, name); break;
    case M64TYPE_BOOL:   (void)ConfigGetParamBool(w->section, name); break;
    case M64TYPE_STRING: (void)ConfigGetParamString(w->section, name); break;
    default: break;
    }
    (void)ConfigGetParameterHelp(w->section, name);
    (void)ConfigGetParameter(w->section, name, M64TYPE_STRING, buf, sizeof(buf));
}

static void walk_section(void *opaque, const char *name)
{
    struct walk_ctx w;
    int *sections = (int *)opaque;
    if ((*sections)++ >= 64)
        return;
    w.section = NULL;
    w.params = 0;
    if (ConfigOpenSection(name, &w.section) != M64ERR_SUCCESS || w.section == NULL)
        return;
    (void)ConfigHasUnsavedChanges(name);
    ConfigListParameters(w.section, &w, walk_param);
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    m64p_fuzz_mkdtemp("m64p-core-cfg", l_cfgdir, sizeof(l_cfgdir));
    /* Empty data dir: no mupen64plus.ini, so the per-input startup only parses the input. */
    m64p_fuzz_mkdtemp("m64p-core-data", l_datadir, sizeof(l_datadir));
    snprintf(l_path, sizeof(l_path), "%s/mupen64plus.cfg", l_cfgdir);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FILE *f;
    int sections = 0;

    if (size > 65536)
        return -1;
    f = fopen(l_path, "wb");
    if (f == NULL)
        abort();
    if (size > 0 && fwrite(data, 1, size, f) != size)
        abort();
    fclose(f);

    /* CoreStartup only fails on allocation or file I/O errors (ConfigOpenSection's only other error
     * is a NULL name, which the parser never produces); it then leaves the core half-initialised
     * with no way to reset it, so stop rather than fuzz a broken state. */
    if (CoreStartup(FRONTEND_API_VERSION, l_cfgdir, l_datadir, NULL, m64p_fuzz_quiet, NULL, NULL) != M64ERR_SUCCESS)
        abort();
    ConfigListSections(&sections, walk_section);
    ConfigSaveFile();
    CoreShutdown();
    return 0;
}
