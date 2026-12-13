#include <sane/sane.h>
#include <sane/saneopts.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PNM_PATH "/scan_docs/document.pnm"

static FILE *fp = NULL;
static SANE_Word res_list[] = {1, 150};
static SANE_Range range_x = {0, SANE_FIX(210.0), 0};
static SANE_Range range_y = {0, SANE_FIX(297.0), 0};
static SANE_Word cur_res = 150;
static SANE_Word cur_tlx = 0, cur_tly = 0;
static SANE_Word cur_brx = SANE_FIX(210.0), cur_bry = SANE_FIX(297.0);

static SANE_Option_Descriptor opts[] = {
    {SANE_NAME_NUM_OPTIONS, SANE_TITLE_NUM_OPTIONS, SANE_DESC_NUM_OPTIONS,
     SANE_TYPE_INT, SANE_UNIT_NONE, sizeof(SANE_Word), SANE_CAP_SOFT_DETECT,
     SANE_CONSTRAINT_NONE, {0}},
    {"resolution", "Resolution", "DPI", SANE_TYPE_INT, SANE_UNIT_DPI,
     sizeof(SANE_Word), SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT,
     SANE_CONSTRAINT_WORD_LIST, {.word_list = res_list}},
    {"tl-x", "Top-left X", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word),
     SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_x}},
    {"tl-y", "Top-left Y", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word),
     SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_y}},
    {"br-x", "Bottom-right X", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word),
     SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_x}},
    {"br-y", "Bottom-right Y", "", SANE_TYPE_FIXED, SANE_UNIT_MM, sizeof(SANE_Word),
     SANE_CAP_SOFT_SELECT | SANE_CAP_SOFT_DETECT, SANE_CONSTRAINT_RANGE, {.range = &range_y}}
};

static SANE_Device dev = {"0", "Lab-MFP", "Document-Scanner", "flatbed scanner"};
static const SANE_Device *dev_list[] = {&dev, NULL};

/* Читает заголовок бинарного PNM (P5/P6, 8 бит) с комментариями. 0 при успехе. */
static int read_header(FILE *f, char *magic, int *w, int *h) {
    int vals[3], i, c;
    if (fscanf(f, "%2s", magic) != 1) return -1;
    if (strcmp(magic, "P5") != 0 && strcmp(magic, "P6") != 0) return -1;
    for (i = 0; i < 3; i++) {
        while ((c = fgetc(f)) != EOF) {
            if (c == '#') { while ((c = fgetc(f)) != '\n' && c != EOF); }
            else if (c > ' ') { ungetc(c, f); break; }
        }
        if (fscanf(f, "%d", &vals[i]) != 1) return -1;
    }
    fgetc(f);
    if (vals[0] <= 0 || vals[1] <= 0 || vals[2] != 255) return -1;
    *w = vals[0];
    *h = vals[1];
    return 0;
}

SANE_Status sane_init(SANE_Int *v, SANE_Auth_Callback cb) {
    (void)cb;
    if (v) *v = SANE_VERSION_CODE(1, 0, 0);
    return SANE_STATUS_GOOD;
}

void sane_exit(void) {}

SANE_Status sane_get_devices(const SANE_Device ***dl, SANE_Bool l) {
    (void)l;
    *dl = dev_list;
    return SANE_STATUS_GOOD;
}

SANE_Status sane_open(SANE_String_Const n, SANE_Handle *h) {
    (void)n;
    *h = (SANE_Handle)1;
    return SANE_STATUS_GOOD;
}

void sane_close(SANE_Handle h) {
    (void)h;
    if (fp) { fclose(fp); fp = NULL; }
}

const SANE_Option_Descriptor *sane_get_option_descriptor(SANE_Handle h, SANE_Int o) {
    (void)h;
    return (o >= 0 && o < 6) ? &opts[o] : NULL;
}

SANE_Status sane_control_option(SANE_Handle h, SANE_Int o, SANE_Action a, void *v, SANE_Int *i) {
    SANE_Word *targets[] = {NULL, &cur_res, &cur_tlx, &cur_tly, &cur_brx, &cur_bry};
    (void)h;
    if (i) *i = 0;
    if (o < 0 || o >= 6) return SANE_STATUS_INVAL;
    if (o == 0) {
        if (a != SANE_ACTION_GET_VALUE) return SANE_STATUS_INVAL;
        *(SANE_Word *)v = 6;
        return SANE_STATUS_GOOD;
    }
    if (a == SANE_ACTION_GET_VALUE) { *(SANE_Word *)v = *targets[o]; return SANE_STATUS_GOOD; }
    if (a == SANE_ACTION_SET_VALUE) { *targets[o] = *(SANE_Word *)v; return SANE_STATUS_GOOD; }
    return SANE_STATUS_UNSUPPORTED;
}

SANE_Status sane_get_parameters(SANE_Handle h, SANE_Parameters *p) {
    FILE *f = fopen(PNM_PATH, "rb");
    char magic[3];
    int w, hp;
    (void)h;
    if (!f) return SANE_STATUS_IO_ERROR;
    if (read_header(f, magic, &w, &hp) != 0) { fclose(f); return SANE_STATUS_INVAL; }
    fclose(f);
    p->format = (strcmp(magic, "P6") == 0) ? SANE_FRAME_RGB : SANE_FRAME_GRAY;
    p->last_frame = SANE_TRUE;
    p->pixels_per_line = w;
    p->lines = hp;
    p->depth = 8;
    p->bytes_per_line = w * (p->format == SANE_FRAME_RGB ? 3 : 1);
    return SANE_STATUS_GOOD;
}

SANE_Status sane_start(SANE_Handle h) {
    char magic[3];
    int w, hp;
    (void)h;
    if (fp) { fclose(fp); fp = NULL; }
    fp = fopen(PNM_PATH, "rb");
    if (!fp) return SANE_STATUS_IO_ERROR;
    if (read_header(fp, magic, &w, &hp) != 0) { fclose(fp); fp = NULL; return SANE_STATUS_INVAL; }
    return SANE_STATUS_GOOD;
}

SANE_Status sane_read(SANE_Handle h, SANE_Byte *buf, SANE_Int max, SANE_Int *len) {
    size_t n;
    (void)h;
    *len = 0;
    if (!fp) return SANE_STATUS_CANCELLED;
    n = fread(buf, 1, max, fp);
    *len = (SANE_Int)n;
    if (n == 0) { fclose(fp); fp = NULL; return SANE_STATUS_EOF; }
    return SANE_STATUS_GOOD;
}

void sane_cancel(SANE_Handle h) {
    (void)h;
    if (fp) { fclose(fp); fp = NULL; }
}

SANE_Status sane_set_io_mode(SANE_Handle h, SANE_Bool m) {
    (void)h;
    return m ? SANE_STATUS_UNSUPPORTED : SANE_STATUS_GOOD;
}

SANE_Status sane_get_select_fd(SANE_Handle h, SANE_Int *fd) {
    (void)h;
    (void)fd;
    return SANE_STATUS_UNSUPPORTED;
}