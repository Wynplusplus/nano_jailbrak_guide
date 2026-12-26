/* WAD access. The OS can only read a file from its beginning, so tools/split_wad.py cuts a
 * WAD into 32 KB files; this maps byte offsets onto them through a small LRU cache. */
#include <string.h>
#include <stdio.h>
#include "hb_sdk.h"
#include "nano.h"
#include "doomtype.h"
#include "i_system.h"
#include "w_file.h"
#include "z_zone.h"

static uint8_t *s_buf; static int32_t s_tag[CHUNK_COUNT]; static uint32_t s_use[CHUNK_COUNT], s_clock, s_len[CHUNK_COUNT];
uint32_t nano_chunk_reads;
static char s_small[8192] __attribute__((aligned(64)));
void nano_cache_init(void *base) { s_buf = base; s_clock = 0; for (unsigned i = 0; i < CHUNK_COUNT; i++) { s_tag[i] = -1; s_use[i] = 0; } }
uint32_t nano_wad_size(const char *game)
{
    char p[64]; uint32_t v = 0;
    snprintf(p, sizeof p, DATA "/%s/size.txt", game);
    uint32_t n = hb_fs_read(p, s_small, sizeof s_small);
    for (uint32_t i = 0; i < n && s_small[i] >= '0' && s_small[i] <= '9'; i++) v = v * 10 + (uint32_t)(s_small[i] - '0');
    return v;
}
static unsigned chunk(int32_t c)
{
    unsigned best = 0;
    for (unsigned i = 0; i < CHUNK_COUNT; i++) { if (s_tag[i] == c) { s_use[i] = ++s_clock; return i; } if (s_use[i] < s_use[best]) best = i; }
    char p[64]; snprintf(p, sizeof p, DATA "/%s/%02x/%02x.bin", nano_game, (unsigned)c >> 6, (unsigned)c & 63u);
    s_tag[best] = -1;
    for (int t = 0; t < 3; t++) { s_len[best] = hb_fs_read(p, s_buf + best * CHUNK_BUF, CHUNK_BUF); if (s_len[best]) break; }
    if (!s_len[best]) I_Error("Cannot read %s", p);
    nano_chunk_reads++; s_tag[best] = c; s_use[best] = ++s_clock; return best;
}
extern wad_file_class_t nano_wad_file;
wad_file_t *W_OpenFile(char *path)
{
    (void)path; uint32_t n = nano_wad_size(nano_game); if (!n) return NULL;
    wad_file_t *w = Z_Malloc(sizeof *w, PU_STATIC, 0); w->file_class = &nano_wad_file; w->mapped = NULL; w->length = n; return w;
}
void W_CloseFile(wad_file_t *w) { Z_Free(w); }
size_t W_Read(wad_file_t *w, unsigned int off, void *dst, size_t len)
{
    uint8_t *d = dst; size_t got = 0;
    if (off >= w->length) return 0;
    if (len > w->length - off) len = w->length - off;
    while (got < len) {
        unsigned b = chunk((int32_t)(off / CHUNK)); uint32_t o = off % CHUNK, n = CHUNK - o;
        if (n > len - got) n = (uint32_t)(len - got);
        if (o + n > s_len[b]) I_Error("WAD piece %u is short", off / CHUNK);
        memcpy(d + got, s_buf + b * CHUNK_BUF + o, n); got += n; off += n;
    }
    return got;
}
static wad_file_t *op(char *p) { return W_OpenFile(p); }
wad_file_class_t nano_wad_file = { op, W_CloseFile, W_Read };
