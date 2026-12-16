// SPDX-License-Identifier: GPL-3.0-or-later
// Protocol & driver unit tests for Brother brlaser encoder and driver matching.
#include "brlaser.h"
#include "printer_driver.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent decoder for the brlaser 1030m line format to verify round-trips.
static size_t decode_overflow(const uint8_t *buf, size_t len, size_t *pos)
{
    size_t acc = 0;
    while (*pos < len) {
        uint8_t b = buf[(*pos)++];
        acc += b;
        if (b != 255)
            break;
    }
    return acc;
}

static void decode_line(const uint8_t *enc, size_t enc_len, const uint8_t *ref, uint8_t *out, size_t line_len)
{
    assert(enc_len >= 1);
    if (enc[0] == 0xFF) {
        assert(enc_len == 1);
        memset(out, 0, line_len);
        return;
    }
    memcpy(out, ref, line_len);
    int edits = enc[0];
    size_t pos = 1;
    size_t cursor = 0;
    for (int e = 0; e < edits; e++) {
        assert(pos < enc_len);
        uint8_t cmd = enc[pos++];
        if ((cmd & 0x80) == 0) {
            // Substitute
            size_t off = (cmd >> 3) & 0x0F;
            size_t cnt = cmd & 0x07;
            if (off == 15)
                off += decode_overflow(enc, enc_len, &pos);
            if (cnt == 7)
                cnt += decode_overflow(enc, enc_len, &pos);
            cnt += 1;
            cursor += off;
            assert(cursor + cnt <= line_len);
            assert(pos + cnt <= enc_len);
            memcpy(out + cursor, enc + pos, cnt);
            pos += cnt;
            cursor += cnt;
        } else {
            // Repeat
            size_t off = (cmd >> 5) & 0x03;
            size_t cnt = cmd & 0x1F;
            if (off == 3)
                off += decode_overflow(enc, enc_len, &pos);
            if (cnt == 31)
                cnt += decode_overflow(enc, enc_len, &pos);
            cnt += 2;
            assert(pos < enc_len);
            uint8_t val = enc[pos++];
            cursor += off;
            assert(cursor + cnt <= line_len);
            memset(out + cursor, val, cnt);
            cursor += cnt;
        }
    }
    assert(pos == enc_len);
}

static void test_line_codec(void)
{
    uint8_t ref[900], line[900], dec[900], enc[1864];

    // 1. Blank line -> 0xFF
    memset(ref, 0xAA, sizeof(ref));
    memset(line, 0x00, sizeof(line));
    size_t n = brlaser_encode_line_raw(line, sizeof(line), enc, sizeof(enc));
    assert(n == 1 && enc[0] == 0xFF);
    n = brlaser_encode_line_delta(line, ref, sizeof(line), enc, sizeof(enc));
    assert(n == 1 && enc[0] == 0xFF);

    // 2. Identical non-zero line -> 0 edits
    memset(ref, 0, sizeof(ref));
    ref[10] = 0x55;
    ref[500] = 0xFF;
    memcpy(line, ref, sizeof(line));
    n = brlaser_encode_line_delta(line, ref, sizeof(line), enc, sizeof(enc));
    assert(n == 1 && enc[0] == 0x00);
    decode_line(enc, n, ref, dec, sizeof(dec));
    assert(memcmp(dec, line, sizeof(line)) == 0);

    // 3. Raw full line with >255 length overflow
    for (size_t i = 0; i < sizeof(line); i++)
        line[i] = (uint8_t)((i * 37 + 13) & 0xFF);
    n = brlaser_encode_line_raw(line, sizeof(line), enc, sizeof(enc));
    assert(n > sizeof(line));
    memset(ref, 0, sizeof(ref));
    decode_line(enc, n, ref, dec, sizeof(dec));
    assert(memcmp(dec, line, sizeof(line)) == 0);

    // 4. Delta with large skip (>300), repeat run (>300), mixed literals
    memset(ref, 0, sizeof(ref));
    ref[0] = 0x01;
    memcpy(line, ref, sizeof(line));
    memset(line + 310, 0xFF, 280); // triggers repeat offset overflow + count overflow
    line[595] = 0x12;
    line[596] = 0x34;
    line[597] = 0x56;
    n = brlaser_encode_line_delta(line, ref, sizeof(line), enc, sizeof(enc));
    assert(n > 0 && n < 30); // compressed tightly
    decode_line(enc, n, ref, dec, sizeof(dec));
    assert(memcmp(dec, line, sizeof(line)) == 0);

    // 5. Two equal bytes between edits trigger separate records and the edit-count fallback.
    memset(ref, 0x55, sizeof(ref));
    memcpy(line, ref, sizeof(line));
    for (size_t i = 0; i < sizeof(line); i += 3)
        line[i] = 0xAA;
    n = brlaser_encode_line_delta(line, ref, sizeof(line), enc, sizeof(enc));
    assert(n > 0 && enc[0] == 254);
    decode_line(enc, n, ref, dec, sizeof(dec));
    assert(memcmp(dec, line, sizeof(line)) == 0);
}

typedef struct {
    uint8_t *data;
    size_t len, cap;
} mem_buf_t;

static int mem_write(void *ctx, const uint8_t *p, size_t n)
{
    mem_buf_t *b = ctx;
    if (b->len + n > b->cap) {
        size_t next = b->cap ? b->cap * 2 : 65536;
        while (next < b->len + n)
            next *= 2;
        uint8_t *m = realloc(b->data, next);
        if (!m)
            return -1;
        b->data = m;
        b->cap = next;
    }
    memcpy(b->data + b->len, p, n);
    b->len += n;
    return 0;
}

static void test_driver_stream_and_match(void)
{
    // Verify Brother laser matching and non-conflict with Brother QL thermal & PCL5
    const printer_driver_t *d;
    d = printer_driver_match(0x04f9, 0x0061, "MFG:Brother;CMD:PJL,HBP;MDL:HL-L2300D series;CLS:PRINTER;");
    assert(d && strcmp(d->id, "brother-hl-l2300d") == 0);

    d = printer_driver_match(0x04f9, 0x0324, "MFG:Brother;CMD:PJL,HBP;MDL:DCP-L2520D series;CLS:PRINTER;");
    assert(d && strcmp(d->id, "brother-dcp-l2520d") == 0);

    d = printer_driver_match(0x04f9, 0x0333, "MFG:Brother;CMD:PJL,HBP;MDL:MFC-L2700DW series;CLS:PRINTER;");
    assert(d && strcmp(d->id, "brother-mfc-l2700d") == 0);

    d = printer_driver_match(0x04f9, 0x0054, "MFG:Brother;CMD:PJL,HBP;MDL:HL-1110 series;CLS:PRINTER;");
    assert(d && strcmp(d->id, "brother-hl-1110") == 0);

    d = printer_driver_match(0x04f9, 0x209b, "MFG:Brother;CMD:PT-CBP;MDL:QL-800;CLS:PRINTER;");
    assert(d && strcmp(d->id, "thermal-brother-ql") == 0);

    d = printer_driver_match(0x04f9, 0x005f, "MFG:Brother;CMD:PJL,PCL,PCLXL;MDL:HL-L2360DN;CLS:PRINTER;");
    assert(d && strcmp(d->id, "generic-pcl5") == 0);

    // Render full 300 dpi and 600 dpi test pages and check PJL + 1030m/1030M framing
    d = printer_driver_find("brother-dcp-l2520d");
    assert(d != NULL);
    for (int i = 0; i < 2; i++) {
        int dpi = i == 0 ? 300 : 600;
        mem_buf_t out = {0};
        printer_io_t io = {.write = mem_write, .ctx = &out};
        assert(d->test_page(d, &io, dpi, "TEST") == 0);
        assert(out.len > 256);
        // 128 leading NULs
        for (int z = 0; z < 128; z++)
            assert(out.data[z] == 0);
        // Null-terminate copy for substring checks on ASCII headers/trailers
        char *text = malloc(out.len + 1);
        assert(text);
        for (size_t k = 0; k < out.len; k++)
            text[k] = out.data[k] ? (char)out.data[k] : ' ';
        text[out.len] = '\0';
        assert(strstr(text, "@PJL JOB NAME=\"AirPrint\"") != NULL);
        assert(strstr(text, "@PJL SET RESOLUTION = 600") != NULL);
        assert(strstr(text, "@PJL SET MEDIATYPE = PLAIN") != NULL);
        assert(strstr(text, "@PJL SET PAPER = A4") != NULL);
        assert(strstr(text, "@PJL ENTER LANGUAGE = PCL") != NULL);
        assert(strstr(text, "\033E\033&l1X\033&u600D\033*t600R\033&l0S\033*b1030m") != NULL);
        assert(strstr(text, "1030M\f") != NULL);
        assert(strstr(text, "@PJL EOJ NAME=\"AirPrint\"") != NULL);
        free(text);
        free(out.data);
    }

    // Regression test for Issue #2: URF/PWG passes px == NULL for blank white lines.
    for (int i = 0; i < 2; i++) {
        int dpi = i == 0 ? 300 : 600;
        int sw = 21000 * dpi / 2540;
        int sh = 29700 * dpi / 2540;
        mem_buf_t out = {0};
        printer_io_t io = {.write = mem_write, .ctx = &out};
        void *job = d->job_begin(d, &io, dpi, 0);
        assert(job != NULL);
        assert(d->page_begin(job, sw, sh, 1) == 0);
        uint8_t *ink = malloc((size_t)sw);
        assert(ink != NULL);
        memset(ink, 0x00, (size_t)sw);
        for (int y = 0; y < sh; y++) {
            const uint8_t *row = (y >= 400 && y < 410) ? ink : NULL;
            assert(d->page_line(job, y, row) == 0);
        }
        free(ink);
        assert(d->page_end(job) == 0);
        assert(d->job_end(job) == 0);
        assert(out.len > 256);
        free(out.data);
    }
}

int main(void)
{
    test_line_codec();
    test_driver_stream_and_match();
    printf("brlaser_host: ALL TESTS PASSED\n");
    return 0;
}
