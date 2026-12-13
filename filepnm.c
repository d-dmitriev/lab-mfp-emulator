#include <sane/sane.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *fp = NULL;
static SANE_Parameters pars;
static SANE_Word res_list[] = {1, 150};
static SANE_Range range_x = {0, SANE_FIX(215.9), 0};
static SANE_Range range_y = {0, SANE_FIX(297.0), 0};
static SANE_Word cur_res = 150;
static SANE_Word cur_tlx = 0, cur_tly = 0;
static SANE_Word cur_brx = SANE_FIX(215.9), cur_bry = SANE_FIX(297.0);

static SANE_Option_Descriptor opts[] = {
    {"", "", "", SANE_TYPE_INT, SANE_UNIT_NONE, sizeof(SANE_Word), SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_NONE, {0}},
    {"resolution", "Resolution", "DPI", SANE_TYPE_INT, SANE_UNIT_DPI, sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_WORD_LIST, {.word_list = res_list}},
    {"tl-x", "Top-left X", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_x}},
    {"tl-y", "Top-left Y", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_y}},
    {"br-x", "Bottom-right X", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_x}},
    {"br-y", "Bottom-right Y", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_y}}
};

static SANE_Device dev = {"0", "Lab-MFP", "Document-Scanner", "flatbed scanner"};
static const SANE_Device *dev_list[] = {&dev, NULL};

SANE_Status sane_init(SANE_Int *v, SANE_Auth_Callback cb) { if (v) *v = SANE_VERSION_CODE(1,0,0); return SANE_STATUS_GOOD; }
void sane_exit(void) {}
SANE_Status sane_get_devices(const SANE_Device ***dl, SANE_Bool l) { *dl = dev_list; return SANE_STATUS_GOOD; }
SANE_Status sane_open(SANE_String_Const n, SANE_Handle *h) { *h = (SANE_Handle)1; return SANE_STATUS_GOOD; }
void sane_close(SANE_Handle h) { if (fp) { fclose(fp); fp = NULL; } }
const SANE_Option_Descriptor *sane_get_option_descriptor(SANE_Handle h, SANE_Int o) { return (o >= 0 && o < 6) ? &opts[o] : NULL; }

SANE_Status sane_control_option(SANE_Handle h, SANE_Int o, SANE_Action a, void *v, SANE_Int *i) {
    if (i) *i = 0;
    if (o == 0 && a == SANE_ACTION_GET_VALUE) { *(SANE_Int*)v = 6; return SANE_STATUS_GOOD; }
    SANE_Word *targets[] = {NULL, &cur_res, &cur_tlx, &cur_tly, &cur_brx, &cur_bry};
    if (o >= 1 && o < 6) {
        if (a == SANE_ACTION_GET_VALUE) { *(SANE_Word*)v = *targets[o]; return SANE_STATUS_GOOD; }
        if (a == SANE_ACTION_SET_VALUE) { *targets[o] = *(SANE_Word*)v; return SANE_STATUS_GOOD; }
    }
    return SANE_STATUS_UNSUPPORTED;
}

SANE_Status sane_get_parameters(SANE_Handle h, SANE_Parameters *p) {
    FILE *f = fopen("/scan_docs/document.pnm", "rb");
    if (!f) return SANE_STATUS_IO_ERROR;
    char magic[3]; int w, h_px, maxv;
    if (fscanf(f, "%2s", magic) != 1) { fclose(f); return SANE_STATUS_INVAL; }
    int c; while ((c = fgetc(f)) != EOF) { if (c == '#') while ((c = fgetc(f)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, f); break; } }
    fscanf(f, "%d", &w);
    while ((c = fgetc(f)) != EOF) { if (c == '#') while ((c = fgetc(f)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, f); break; } }
    fscanf(f, "%d", &h_px);
    while ((c = fgetc(f)) != EOF) { if (c == '#') while ((c = fgetc(f)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, f); break; } }
    fscanf(f, "%d", &maxv);
    fgetc(f);
    pars.format = (strcmp(magic, "P6") == 0) ? SANE_FRAME_RGB : SANE_FRAME_GRAY;
    pars.last_frame = SANE_TRUE;
    pars.pixels_per_line = w;
    pars.lines = h_px;
    pars.depth = 8;
    pars.bytes_per_line = w * (pars.format == SANE_FRAME_RGB ? 3 : 1);
    fclose(f);
    *p = pars;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_start(SANE_Handle h) {
    SANE_Parameters p;
    if (sane_get_parameters(h, &p) != SANE_STATUS_GOOD) return SANE_STATUS_IO_ERROR;
    fp = fopen("/scan_docs/document.pnm", "rb");
    char magic[3]; int w, h_px, maxv;
    fscanf(fp, "%2s", magic);
    int c; while ((c = fgetc(fp)) != EOF) { if (c == '#') while ((c = fgetc(fp)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, fp); break; } }
    fscanf(fp, "%d", &w);
    while ((c = fgetc(fp)) != EOF) { if (c == '#') while ((c = fgetc(fp)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, fp); break; } }
    fscanf(fp, "%d", &h_px);
    while ((c = fgetc(fp)) != EOF) { if (c == '#') while ((c = fgetc(fp)) != '\n' && c != EOF); else if (c > ' ') { ungetc(c, fp); break; } }
    fscanf(fp, "%d", &maxv);
    fgetc(fp);
    return SANE_STATUS_GOOD;
}

SANE_Status sane_read(SANE_Handle h, SANE_Byte *buf, SANE_Int max, SANE_Int *len) {
    if (!fp) return SANE_STATUS_CANCELLED;
    size_t n = fread(buf, 1, max, fp);
    *len = (SANE_Int)n;
    if (n == 0) { fclose(fp); fp = NULL; return SANE_STATUS_EOF; }
    return SANE_STATUS_GOOD;
}

void sane_cancel(SANE_Handle h) { if (fp) { fclose(fp); fp = NULL; } }
SANE_Status sane_set_io_mode(SANE_Handle h, SANE_Bool m) { return SANE_STATUS_UNSUPPORTED; }
SANE_Status sane_get_select_fd(SANE_Handle h, SANE_Int *fd) { return SANE_STATUS_UNSUPPORTED; }