#include <stdint.h>
void vlog(const char *tag, uint32_t a, uint32_t b);
void player_init(void); int player_start(uint64_t pid, int tv); int player_busy(void); int player_result(void);
