#ifndef NANO_H
#define NANO_H
#include <stdint.h>
#include <stddef.h>
#define DATA "/Data/Doom"
extern char nano_game[16];                 /* "doom", "doom2", "tnt", "plutonia" */
void  nano_log(const char *fmt, ...);
void  nano_log_flush(void);
void  nano_fail(void) __attribute__((noreturn));
extern char nano_error[256];
int   nano_vsnprintf(char *out, size_t n, const char *fmt, __builtin_va_list ap);
void  nano_pool_init(void *base, uint32_t size);
void  nano_cache_init(void *base);         /* NANO_CACHE_BYTES, 64-byte aligned */
#define CHUNK        32768u
#define CHUNK_BUF    (CHUNK + 4096u)       /* oversized reads, as the tested ports do */
#define CHUNK_COUNT  12u
#define NANO_CACHE_BYTES (CHUNK_BUF * CHUNK_COUNT)
uint32_t nano_wad_size(const char *game);  /* 0 if not installed */
extern uint8_t *nano_zone; extern int nano_zone_size;
void  nano_video_palette(const uint8_t *rgb);
void  nano_events(void);
#endif
