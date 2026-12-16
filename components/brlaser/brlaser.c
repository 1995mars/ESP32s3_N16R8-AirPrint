// SPDX-License-Identifier: GPL-3.0-or-later
// Portable C implementation of the Brother monochrome laser raster protocol
// (derived from brlaser, Copyright 2013 Peter De Wachter, GPL-2.0-or-later).
#include "brlaser.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

static void *brlaser_alloc_bulk(size_t size)
{
#ifdef ESP_PLATFORM
    void *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p)
        return p;
#endif
    return malloc(size);
}

static bool push_byte(uint8_t *out, size_t cap, size_t *pos, uint8_t b)
{
    if (*pos >= cap)
        return false;
    out[(*pos)++] = b;
    return true;
}

static bool write_overflow(int value, uint8_t *out, size_t cap, size_t *pos)
{
    if (value < 0)
        return true;
    while (value >= 255) {
        if (!push_byte(out, cap, pos, 255))
            return false;
        value -= 255;
    }
    return push_byte(out, cap, pos, (uint8_t)value);
}

static bool write_substitute(int offset, const uint8_t *src, size_t count_bytes,
                             uint8_t *out, size_t cap, size_t *pos)
{
    if (count_bytes == 0)
        return true;
    const int offset_max = 15;
    const int count_max = 7;
    int count = (int)count_bytes - 1;
    int offset_low = offset < offset_max ? offset : offset_max;
    int count_low = count < count_max ? count : count_max;

    if (!push_byte(out, cap, pos, (uint8_t)((offset_low << 3) | count_low)))
        return false;
    if (!write_overflow(offset - offset_max, out, cap, pos))
        return false;
    if (!write_overflow(count - count_max, out, cap, pos))
        return false;
    if (*pos + count_bytes > cap)
        return false;
    memcpy(out + *pos, src, count_bytes);
    *pos += count_bytes;
    return true;
}

static bool write_repeat(int offset, int count, uint8_t value,
                         uint8_t *out, size_t cap, size_t *pos)
{
    const int offset_max = 3;
    const int count_max = 31;
    count -= 2;
    int offset_low = offset < offset_max ? offset : offset_max;
    int count_low = count < count_max ? count : count_max;

    if (!push_byte(out, cap, pos, (uint8_t)(128 | (offset_low << 5) | count_low)))
        return false;
    if (!write_overflow(offset - offset_max, out, cap, pos))
        return false;
    if (!write_overflow(count - count_max, out, cap, pos))
        return false;
    return push_byte(out, cap, pos, value);
}

static bool all_zeros(const uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        if (buf[i] != 0)
            return false;
    }
    return true;
}

static size_t repeat_length(const uint8_t *line, size_t pos, size_t end)
{
    if (pos >= end)
        return 0;
    uint8_t v = line[pos];
    size_t i = pos + 1;
    while (i < end && line[i] == v)
        i++;
    return i - pos;
}

static size_t substitute_length(const uint8_t *line, const uint8_t *ref, size_t start, size_t end)
{
    if (start >= end)
        return 0;
    size_t prev = start;
    size_t it = start;
    size_t next = start + 1;
    while (next < end) {
        if (line[it] == ref[it] && line[next] == ref[next])
            return it - start;
        if (line[it] == line[next] && line[it] == line[prev])
            return prev - start;
        prev = it;
        it = next;
        next++;
    }
    return end - start;
}

size_t brlaser_encode_line_raw(const uint8_t *line, size_t len, uint8_t *out, size_t out_cap)
{
    if (!line || !out || out_cap == 0)
        return 0;
    if (all_zeros(line, len)) {
        out[0] = 0xFF;
        return 1;
    }
    size_t pos = 0;
    if (!push_byte(out, out_cap, &pos, 1))
        return 0;
    if (!write_substitute(0, line, len, out, out_cap, &pos))
        return 0;
    return pos;
}

size_t brlaser_encode_line_delta(const uint8_t *line, const uint8_t *ref, size_t len, uint8_t *out, size_t out_cap)
{
    if (!line || !ref || !out || out_cap == 0)
        return 0;
    if (all_zeros(line, len)) {
        out[0] = 0xFF;
        return 1;
    }

    size_t pos = 0;
    if (!push_byte(out, out_cap, &pos, 0)) // placeholder for edit count
        return 0;

    // Trim trailing bytes equal to reference.
    size_t line_end = len;
    while (line_end > 0 && line[line_end - 1] == ref[line_end - 1])
        line_end--;

    const int max_edits = 254;
    int num_edits = 0;
    size_t cur = 0;

    while (cur < line_end) {
        size_t skip_start = cur;
        while (cur < line_end && line[cur] == ref[cur])
            cur++;
        if (cur >= line_end)
            break;

        int offset = (int)(cur - skip_start);
        if (++num_edits == max_edits) {
            if (!write_substitute(offset, line + cur, line_end - cur, out, out_cap, &pos))
                return 0;
            break;
        }

        size_t s = substitute_length(line, ref, cur, line_end);
        if (s > 0) {
            if (!write_substitute(offset, line + cur, s, out, out_cap, &pos))
                return 0;
            cur += s;
        } else {
            size_t r = repeat_length(line, cur, line_end);
            if (r < 2) {
                if (!write_substitute(offset, line + cur, 1, out, out_cap, &pos))
                    return 0;
                cur += 1;
            } else {
                if (!write_repeat(offset, (int)r, line[cur], out, out_cap, &pos))
                    return 0;
                cur += r;
            }
        }
    }

    out[0] = (uint8_t)num_edits;
    return pos;
}

static int job_put(brlaser_job_t *job, const void *data, size_t len)
{
    if (job->failed)
        return -1;
    if (len == 0)
        return 0;
    if (job->write(job->ctx, (const uint8_t *)data, len) < 0) {
        job->failed = true;
        return -1;
    }
    return 0;
}

static int job_emit(brlaser_job_t *job, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0 || n >= (int)sizeof(buf)) {
        job->failed = true;
        return -1;
    }
    return job_put(job, buf, (size_t)n);
}

static int flush_band(brlaser_job_t *job)
{
    if (job->band_bytes == 0)
        return 0;
    char hdr[32];
    int hlen = snprintf(hdr, sizeof(hdr), "%uw", (unsigned)(job->band_bytes + 2));
    if (hlen <= 0 || hlen >= (int)sizeof(hdr)) {
        job->failed = true;
        return -1;
    }
    uint8_t meta[2] = {0, (uint8_t)job->band_lines};
    if (job_put(job, hdr, (size_t)hlen) < 0 ||
        job_put(job, meta, sizeof(meta)) < 0 ||
        job_put(job, job->band_buf, job->band_bytes) < 0)
        return -1;
    job->band_bytes = 0;
    job->band_lines = 0;
    return 0;
}

static int write_job_begin(brlaser_job_t *job)
{
    uint8_t zeros[128];
    memset(zeros, 0, sizeof(zeros));
    if (job_put(job, zeros, sizeof(zeros)) < 0)
        return -1;
    const char *name = (job->params.job_name && job->params.job_name[0]) ? job->params.job_name : "AirPrint";
    if (job_emit(job, "\033%%-12345X@PJL\n@PJL JOB NAME=\"%s\"\n", name) < 0)
        return -1;

    int res = job->params.resolution == 300 ? 300 : 600;
    const char *paper = (job->params.paper_name && job->params.paper_name[0]) ? job->params.paper_name : "A4";
    if (job_emit(job,
                 "\033%%-12345X@PJL\n"
                 "@PJL SET RAS1200MODE = FALSE\n"
                 "@PJL SET RESOLUTION = %d\n"
                 "@PJL SET ECONOMODE = %s\n"
                 "@PJL SET SOURCETRAY = AUTO\n"
                 "@PJL SET MEDIATYPE = PLAIN\n",
                 res, job->params.economode ? "ON" : "OFF") < 0)
        return -1;
    if (job_emit(job,
                 "@PJL SET PAPER = %s\n"
                 "@PJL SET PAGEPROTECT = AUTO\n"
                 "@PJL SET ORIENTATION = PORTRAIT\n"
                 "@PJL ENTER LANGUAGE = PCL\n"
                 "\033E\033&l1X\033&u%dD\033*t%dR\033&l0S",
                 paper, res, res) < 0)
        return -1;
    return 0;
}

int brlaser_job_init(brlaser_job_t *job, brlaser_write_fn write_fn, void *ctx, const brlaser_params_t *params)
{
    if (!job || !write_fn || !params)
        return -1;
    memset(job, 0, sizeof(*job));
    job->write = write_fn;
    job->ctx = ctx;
    job->params = *params;
    job->band_buf = brlaser_alloc_bulk(BRLASER_MAX_BLOCK_BYTES);
    if (!job->band_buf)
        return -1;
    return 0;
}

int brlaser_page_begin(brlaser_job_t *job, size_t line_bytes)
{
    if (!job || job->failed || job->page_open || line_bytes == 0 || line_bytes > 10000)
        return -1;

    if (job->line_size != line_bytes) {
        free(job->ref_line);
        free(job->enc_buf);
        job->ref_line = calloc(1, line_bytes);
        // Worst-case encoded line: 1 byte edit count + up to line_bytes/2 edits overhead + data.
        job->enc_cap = line_bytes * 2 + 64;
        job->enc_buf = malloc(job->enc_cap);
        if (!job->ref_line || !job->enc_buf) {
            job->failed = true;
            return -1;
        }
        job->line_size = line_bytes;
    } else {
        memset(job->ref_line, 0, line_bytes);
    }

    if (job->pages == 0) {
        if (write_job_begin(job) < 0)
            return -1;
    }
    job->pages++;
    job->page_open = true;
    job->lines_in_page = 0;
    job->band_lines = 0;
    job->band_bytes = 0;

    return job_put(job, "\033*b1030m", 8);
}

int brlaser_page_line(brlaser_job_t *job, const uint8_t *packed_1bit)
{
    if (!job || job->failed || !job->page_open || !packed_1bit)
        return -1;

    size_t enc_len;
    if (job->lines_in_page == 0 || job->band_lines >= BRLASER_LINES_PER_BAND) {
        if (flush_band(job) < 0)
            return -1;
        enc_len = brlaser_encode_line_raw(packed_1bit, job->line_size, job->enc_buf, job->enc_cap);
    } else {
        enc_len = brlaser_encode_line_delta(packed_1bit, job->ref_line, job->line_size, job->enc_buf, job->enc_cap);
        if (enc_len > 0 && job->band_bytes + enc_len >= BRLASER_MAX_BLOCK_BYTES) {
            if (flush_band(job) < 0)
                return -1;
            enc_len = brlaser_encode_line_raw(packed_1bit, job->line_size, job->enc_buf, job->enc_cap);
        }
    }

    if (enc_len == 0 || enc_len >= BRLASER_MAX_BLOCK_BYTES) {
        job->failed = true;
        return -1;
    }

    memcpy(job->band_buf + job->band_bytes, job->enc_buf, enc_len);
    job->band_bytes += enc_len;
    job->band_lines++;
    memcpy(job->ref_line, packed_1bit, job->line_size);
    job->lines_in_page++;
    return 0;
}

int brlaser_page_end(brlaser_job_t *job)
{
    if (!job || !job->page_open)
        return -1;
    if (!job->failed) {
        if (flush_band(job) == 0)
            job_put(job, "1030M\f", 6);
    }
    job->page_open = false;
    return job->failed ? -1 : 0;
}

int brlaser_job_end(brlaser_job_t *job)
{
    if (!job)
        return -1;
    if (job->page_open)
        job->failed = true;
    if (!job->failed && job->pages > 0) {
        const char *name = (job->params.job_name && job->params.job_name[0]) ? job->params.job_name : "AirPrint";
        job_emit(job, "\033%%-12345X@PJL\n@PJL EOJ NAME=\"%s\"\n\033%%-12345X\n", name);
    }
    int r = job->failed ? -1 : 0;
    free(job->ref_line);
    free(job->enc_buf);
    free(job->band_buf);
    job->ref_line = NULL;
    job->enc_buf = NULL;
    job->band_buf = NULL;
    return r;
}
