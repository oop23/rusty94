/*
 * .svgz: an SVGM file compressed as a whole with zstd or gzip (spec §2, like .vgz). This is the
 * one part of libsvgm that allocates on its own: hosts call svgm_unpack() on the bytes they read,
 * then open the result as usual. The player core stays allocation-free.
 * Build with SVGM_NO_SVGZ to leave the decoders out (MCUs, flash carts: they get plain .svgm).
 */
#include <stdlib.h>
#include <string.h>
#include "../include/svgm.h"

#define SVGM_UNPACK_MAX ((size_t)1 << 30)   /* 1 GiB: refuse anything bigger (corrupt or hostile) */

#ifndef SVGM_NO_SVGZ
#include "../../third_party/zstd/zstd.h"
#include "../../third_party/zlib/zlib.h"

static int grow(uint8_t **buf, size_t *cap, size_t need)
{
    size_t n = *cap ? *cap : 1 << 20;
    uint8_t *b;
    while (n < need) n *= 2;
    if (n > SVGM_UNPACK_MAX) n = SVGM_UNPACK_MAX;
    if (n < need) return -1;
    b = (uint8_t *)realloc(*buf, n);
    if (!b) return -1;
    *buf = b;
    *cap = n;
    return 0;
}

static svgm_result unzstd(const uint8_t *d, size_t size, uint8_t **out, size_t *out_size)
{
    ZSTD_DStream *z = ZSTD_createDStream();
    ZSTD_inBuffer in = { d, size, 0 };
    uint8_t *buf = NULL;
    size_t cap = 0, len = 0, r = 1;
    unsigned long long hint = ZSTD_getFrameContentSize(d, size);
    if (!z) return SVGM_ERR_NOMEM;
    ZSTD_DCtx_setParameter(z, ZSTD_d_windowLogMax, 31);   /* files packed with --long */
    if (hint != ZSTD_CONTENTSIZE_UNKNOWN && hint != ZSTD_CONTENTSIZE_ERROR && hint <= SVGM_UNPACK_MAX)
        if (grow(&buf, &cap, (size_t)hint + 1)) { ZSTD_freeDStream(z); return SVGM_ERR_NOMEM; }
    while (in.pos < in.size || r) {
        ZSTD_outBuffer o;
        if (len == cap && grow(&buf, &cap, cap + 1)) { free(buf); ZSTD_freeDStream(z); return SVGM_ERR_NOMEM; }
        o.dst = buf; o.size = cap; o.pos = len;
        r = ZSTD_decompressStream(z, &o, &in);
        if (ZSTD_isError(r)) { free(buf); ZSTD_freeDStream(z); return SVGM_ERR_FORMAT; }
        if (o.pos == len && in.pos == in.size && r) { free(buf); ZSTD_freeDStream(z); return SVGM_ERR_FORMAT; }   /* truncated */
        len = o.pos;
    }
    ZSTD_freeDStream(z);
    *out = buf;
    *out_size = len;
    return SVGM_OK;
}

static svgm_result ungzip(const uint8_t *d, size_t size, uint8_t **out, size_t *out_size)
{
    z_stream z;
    uint8_t *buf = NULL;
    size_t cap = 0, in_pos = 0, len = 0;
    int r = Z_OK;
    memset(&z, 0, sizeof z);
    if (inflateInit2(&z, 15 + 32) != Z_OK) return SVGM_ERR_NOMEM;   /* gzip (or zlib) header */
    while (r != Z_STREAM_END) {
        size_t in_n, out_n;
        if (len == cap && grow(&buf, &cap, cap + 1)) { inflateEnd(&z); free(buf); return SVGM_ERR_NOMEM; }
        in_n = size - in_pos < 0x40000000u ? size - in_pos : 0x40000000u;   /* uInt-sized pieces */
        out_n = cap - len < 0x40000000u ? cap - len : 0x40000000u;
        z.next_in = (Bytef *)(d + in_pos); z.avail_in = (uInt)in_n;
        z.next_out = buf + len; z.avail_out = (uInt)out_n;
        r = inflate(&z, Z_NO_FLUSH);
        in_pos += in_n - z.avail_in;
        len += out_n - z.avail_out;
        if (r == Z_STREAM_END) break;
        if (r != Z_OK && r != Z_BUF_ERROR) { inflateEnd(&z); free(buf); return SVGM_ERR_FORMAT; }
        if (in_pos == size && z.avail_out) { inflateEnd(&z); free(buf); return SVGM_ERR_FORMAT; }   /* truncated */
    }
    inflateEnd(&z);
    *out = buf;
    *out_size = len;
    return SVGM_OK;
}
#endif

svgm_result svgm_unpack(const void *data, size_t size, void **out, size_t *out_size)
{
    const uint8_t *d = (const uint8_t *)data;
    svgm_result r = SVGM_ERR_FORMAT;
    uint8_t *buf = NULL;
    size_t n = 0;
    if (!out || !out_size) return SVGM_ERR_RANGE;
    *out = NULL;
    *out_size = 0;
    if (!d || size < 4) return SVGM_ERR_FORMAT;
    if (d[0] == 'S' && d[1] == 'V' && d[2] == 'G' && d[3] == 'M') return SVGM_OK;   /* plain: use as is */
#ifndef SVGM_NO_SVGZ
    if (d[0] == 0x28 && d[1] == 0xB5 && d[2] == 0x2F && d[3] == 0xFD) r = unzstd(d, size, &buf, &n);
    else if (d[0] == 0x1F && d[1] == 0x8B) r = ungzip(d, size, &buf, &n);
    else return SVGM_ERR_FORMAT;
    if (r != SVGM_OK) return r;
    if (n < 4 || memcmp(buf, "SVGM", 4)) { free(buf); return SVGM_ERR_FORMAT; }   /* not an SVGM inside */
    *out = buf;
    *out_size = n;
    return SVGM_OK;
#else
    (void)buf; (void)n;
    return r;
#endif
}

/* plain free(): hosts may also release the buffer with their own free() when they share the CRT */
void svgm_unpack_free(void *p) { free(p); }
