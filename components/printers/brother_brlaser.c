// SPDX-License-Identifier: GPL-3.0-or-later
// Brother monochrome laser GDI printer drivers (brlaser protocol).
// Always emits 600 dpi 1-bit raster in 64-line delta-compressed bands (1030m),
// accepting 300 dpi (upscaled 2x) or 600 dpi input from AirPrint / Web UI.
#include "brlaser.h"
#include "mono_raster.h"
#include "printer_driver.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const printer_paper_t br_papers[] = {
    {"A4", "iso_a4_210x297mm", 21000, 29700},
    {"Letter", "na_letter_8.5x11in", 21590, 27940},
    {"Legal", "na_legal_8.5x14in", 21590, 35560},
    {"B5", "jis_b5_182x257mm", 18200, 25700},
    {"Executive", "na_executive_7.25x10.5in", 18415, 26670},
    {"A5", "iso_a5_148x210mm", 14800, 21000},
    {"A6", "iso_a6_105x148mm", 10500, 14800},
};

static const char *const br_pjl_papers[] = {
    "A4", "LETTER", "LEGAL", "B5", "EXECUTIVE", "A5", "A6",
};

#define BR_NPAPERS ((int)(sizeof(br_papers) / sizeof(br_papers[0])))

// Matches brlaser.drv.in HWMargins 8 8 8 16 (points -> 1/100 mm: 282, 282, 282, 564).
#define BR_MARGIN_LR_MM100 282
#define BR_MARGIN_TOP_MM100 564
#define BR_MARGIN_BOT_MM100 282

typedef struct {
    printer_io_t io;
    brlaser_job_t enc;
    int in_dpi, paper;
    int scale_shift; // 0 for 600 dpi input, 1 for 300 -> 600 dpi
    int w, h, stride, left, top;
    int sw, sh, bpp;
    int y, rows_out;
    bool open, failed;
    uint8_t *row;
} br_job_t;

static int br_io_write(void *ctx, const uint8_t *data, size_t len)
{
    br_job_t *j = ctx;
    if (j->failed)
        return -1;
    if (j->io.write(j->io.ctx, data, len) < 0) {
        j->failed = true;
        return -1;
    }
    return 0;
}

static void *br_begin(const printer_driver_t *d, const printer_io_t *io, int dpi, int paper)
{
    if (!d || !io || !io->write || (dpi != 300 && dpi != 600) || paper < 0 || paper >= BR_NPAPERS)
        return NULL;

    br_job_t *j = calloc(1, sizeof(*j));
    if (!j)
        return NULL;

    j->io = *io;
    j->in_dpi = dpi;
    j->paper = paper;
    j->scale_shift = (dpi == 300) ? 1 : 0;

    // Always output 600 dpi for maximum Brother HL/DCP/MFC compatibility.
    const int out_dpi = 600;
    j->left = BR_MARGIN_LR_MM100 * out_dpi / 2540;
    j->top = BR_MARGIN_TOP_MM100 * out_dpi / 2540;
    j->w = (br_papers[paper].width - 2 * BR_MARGIN_LR_MM100) * out_dpi / 2540;
    j->h = (br_papers[paper].height - BR_MARGIN_TOP_MM100 - BR_MARGIN_BOT_MM100) * out_dpi / 2540;
    j->stride = (j->w + 7) / 8;

    j->row = malloc((size_t)j->stride);
    if (!j->row) {
        free(j);
        return NULL;
    }

    brlaser_params_t params = {
        .resolution = out_dpi,
        .paper_name = br_pjl_papers[paper],
        .job_name = "AirPrint",
        .economode = false,
    };
    if (brlaser_job_init(&j->enc, br_io_write, j, &params) < 0) {
        free(j->row);
        free(j);
        return NULL;
    }
    return j;
}

static int br_page_begin(void *ctx, int sw, int sh, int bpp)
{
    br_job_t *j = ctx;
    if (j->failed || j->open || sw <= 0 || sh <= 0 || (bpp != 1 && bpp != 3))
        return -1;
    j->sw = sw;
    j->sh = sh;
    j->bpp = bpp;
    j->y = 0;
    j->rows_out = 0;
    if (brlaser_page_begin(&j->enc, (size_t)j->stride) < 0) {
        j->failed = true;
        return -1;
    }
    j->open = true;
    return 0;
}

static int br_emit_row(br_job_t *j)
{
    if (j->rows_out >= j->h)
        return 0;
    if (brlaser_page_line(&j->enc, j->row) < 0) {
        j->failed = true;
        return -1;
    }
    j->rows_out++;
    return 0;
}

static int br_line(void *ctx, int y, const uint8_t *px)
{
    br_job_t *j = ctx;
    if (!j->open || j->failed || y != j->y || y >= j->sh)
        return -1;
    j->y++;

    int repeat = 1 << j->scale_shift;
    for (int r = 0; r < repeat; r++) {
        int out_y = (y << j->scale_shift) + r;
        if (out_y < j->top || j->rows_out >= j->h)
            continue;
        memset(j->row, 0, (size_t)j->stride);
        if (px)
            mono_pack(j->row, j->w, px, j->sw, j->bpp, j->left, j->scale_shift, out_y);
        if (br_emit_row(j) < 0)
            return -1;
    }
    return 0;
}

static int br_page_end(void *ctx)
{
    br_job_t *j = ctx;
    if (!j->open || j->failed || j->y != j->sh)
        return -1;

    memset(j->row, 0, (size_t)j->stride);
    while (j->rows_out < j->h && !j->failed) {
        if (br_emit_row(j) < 0)
            return -1;
    }

    if (brlaser_page_end(&j->enc) < 0)
        j->failed = true;
    j->open = false;
    return j->failed ? -1 : 0;
}

static int br_end(void *ctx)
{
    br_job_t *j = ctx;
    if (j->open)
        j->failed = true;
    if (brlaser_job_end(&j->enc) < 0)
        j->failed = true;
    int r = j->failed ? -1 : 0;
    if (!r && j->io.flush && j->io.flush(j->io.ctx) < 0)
        r = -1;
    free(j->row);
    free(j);
    return r;
}

static int br_test_page(const printer_driver_t *d, const printer_io_t *io, int dpi, const char *label)
{
    (void)label;
    br_job_t *j = br_begin(d, io, dpi, 0);
    if (!j)
        return -1;
    int w = br_papers[0].width * dpi / 2540;
    int h = br_papers[0].height * dpi / 2540;
    uint8_t *p = malloc((size_t)w);
    if (!p) {
        j->failed = true;
        return br_end(j);
    }
    int margin = 423 * dpi / 2540;
    br_page_begin(j, w, h, 1);
    for (int y = 0; y < h; y++) {
        memset(p, 255, (size_t)w);
        if (y >= margin + 8 && y < h - margin - 8) {
            for (int x = margin + 8; x < w - margin - 8; x++) {
                if (y < margin + 14 || y >= h - margin - 14 || x < margin + 14 || x >= w - margin - 14)
                    p[x] = 0;
            }
        }
        if (br_line(j, y, p) < 0)
            break;
        if (io->progress && !(y % 64))
            io->progress(io->ctx, y, h);
    }
    free(p);
    int r = br_page_end(j);
    if (br_end(j) < 0)
        r = -1;
    return r;
}

#define BROTHER_DRIVER(ID, NAME, MDL)                                                                                  \
    {                                                                                                                  \
        .id = ID, .make_model = NAME, .usb_mfg = "Brother", .usb_mdl = MDL, .color = false, .scanner = false,          \
        .resolutions = {300, 600}, .nresolutions = 2, .papers = br_papers, .npapers = BR_NPAPERS,                      \
        .margin_left = 423, .margin_right = 423, .margin_top = 564, .margin_bottom = 423,                              \
        .job_begin = br_begin, .page_begin = br_page_begin, .page_line = br_line, .page_end = br_page_end,             \
        .job_end = br_end, .test_page = br_test_page                                                                   \
    }

const printer_driver_t brother_hl_1110_driver =
    BROTHER_DRIVER("brother-hl-1110", "Brother HL-1110 / HL-1111 / HL-1112", "HL-1110 series");
const printer_driver_t brother_hl_1200_driver =
    BROTHER_DRIVER("brother-hl-1200", "Brother HL-1200 / HL-1201 / HL-1210W / HL-1211W", "HL-1200 series");
const printer_driver_t brother_hl_2130_driver =
    BROTHER_DRIVER("brother-hl-2130", "Brother HL-2030 / HL-2130 / HL-2140 / HL-2240 / HL-2270DW", "HL-2130 series");
const printer_driver_t brother_hl_l2300d_driver =
    BROTHER_DRIVER("brother-hl-l2300d", "Brother HL-L2300D / HL-L2320D / HL-L2321D / HL-L2340DW", "HL-L2300D series");
const printer_driver_t brother_dcp_1510_driver =
    BROTHER_DRIVER("brother-dcp-1510", "Brother DCP-1510 / DCP-1600 / DCP-1610W / DCP-7055 / DCP-7065DN", "DCP-1510 series");
const printer_driver_t brother_dcp_l2520d_driver =
    BROTHER_DRIVER("brother-dcp-l2520d", "Brother DCP-L2500D / DCP-L2520D / DCP-L2520DW / DCP-L2540DW", "DCP-L2520D series");
const printer_driver_t brother_mfc_l2700d_driver =
    BROTHER_DRIVER("brother-mfc-l2700d", "Brother MFC-7360N / MFC-7860DW / MFC-L2700D / MFC-L2700DN / MFC-L2700DW", "MFC-L2700D series");
const printer_driver_t brother_brlaser_driver =
    BROTHER_DRIVER("brother-brlaser", "Brother Laser GDI (brlaser)", "Brother Laser");
