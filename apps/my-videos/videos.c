/* Videos: films, and TV shows sorted into seasons. Reads /Data/Videos/library.txt (made by tools/make_catalog.py). */
#include "ui.h"
#include "videos.h"
#define MAXI 1000
enum { FILM, SHOW, SEASON, EP };
typedef struct { uint8_t kind, seen; int16_t num, parent, count; uint64_t pid; const char *name, *sub; } item_t;
static uint8_t s_txt[65536] __attribute__((aligned(64))), s_st[8192] __attribute__((aligned(64)));
static item_t s_it[MAXI]; static int s_n, s_films;
static uint64_t s_last;
enum { V_HOME, V_FILMS, V_SHOW, V_SEASON };
static struct { int view, arg, y; } s_nav[4]; static int s_depth;
static int16_t s_row[MAXI + 2]; static int s_rows, s_rh;   /* rows: item index, -1 = Films, -2 = Continue */
static int s_dirty, s_press = -1, s_vel, s_down, s_sx, s_sy, s_ly, s_moved, s_msg_t; static const char *s_msg; static char s_mb[40];

static int fit(const font_t *f, const char *s, int w) { int n = len(s); if (width(f, s, n) <= w) return n; int k = n, best = 0; while (k > 0 && width(f, s, k) > w) k--; for (int i = 0; i <= k; i++) if (s[i] == ' ') best = i; return best ? best : k; }

/* ---- catalogue + what was opened before ---- */
static uint64_t hex(const char *s) { uint64_t v = 0; for (; *s; s++) { int c = *s, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) break; v = v << 4 | (unsigned)d; } return v; }
static int atoi_(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
static void load(void)
{
    uint32_t n = hb_fs_read("/Data/Videos/library.txt", s_txt, sizeof s_txt - 1); if (n >= sizeof s_txt) n = 0;
    s_txt[n] = 0; int show = -1, season = -1;
    for (char *p = (char *)s_txt; *p && s_n < MAXI;) {
        char *f[4] = { 0, 0, 0, 0 }; int k = 0; f[k++] = p;
        while (*p && *p != '\n') { if (*p == '|' && k < 4) { *p = 0; f[k++] = p + 1; } p++; }
        if (*p) *p++ = 0;
        item_t *t = &s_it[s_n]; *t = (item_t){ 0 }; t->sub = ""; char c = f[0][0];
        if (c == 'F' && k == 4) { t->kind = FILM; t->pid = hex(f[1]); t->name = f[2]; t->sub = f[3]; t->parent = -1; s_films++; }
        else if (c == 'S' && k >= 2) { t->kind = SHOW; t->name = f[1]; t->parent = -1; show = s_n; season = -1; }
        else if (c == 'N' && k >= 3 && show >= 0) { t->kind = SEASON; t->num = (int16_t)atoi_(f[1]); t->name = f[2]; t->parent = (int16_t)show; s_it[show].count++; season = s_n; }
        else if (c == 'E' && k == 4 && season >= 0) { t->kind = EP; t->pid = hex(f[1]); t->num = (int16_t)atoi_(f[2]); t->name = f[3]; t->parent = (int16_t)season; s_it[season].count++; }
        else continue;
        s_n++;
    }
    n = hb_fs_exists("/Data/Videos/opened.txt") ? hb_fs_read("/Data/Videos/opened.txt", s_st, sizeof s_st - 1) : 0; if (n >= sizeof s_st) n = 0; s_st[n] = 0;
    for (uint32_t i = 0; i + 17 <= n; i += 17) { uint64_t v = hex((char *)s_st + i); for (int j = 0; j < s_n; j++) if (s_it[j].pid && s_it[j].pid == v) s_it[j].seen = 1; if (!i) s_last = v; }
    vlog("catalogue", (uint32_t)s_n, n);
}
static void remember(int i)   /* newest first, 17 bytes each */
{
    s_it[i].seen = 1; s_last = s_it[i].pid; uint32_t n = 0;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < s_n && n + 17 < sizeof s_st; j++) if (s_it[j].seen && (s_it[j].pid == s_last) == !pass) { for (int b = 60; b >= 0; b -= 4) s_st[n++] = (uint8_t)"0123456789abcdef"[s_it[j].pid >> b & 15]; s_st[n++] = '\n'; }
    hb_fs_write("/Data/Videos/opened.txt", s_st, n);
}

/* ---- views ---- */
static int find_last(void) { for (int i = 0; i < s_n; i++) if (s_it[i].pid && s_it[i].pid == s_last) return i; return -1; }
static void rows(void)
{
    int v = s_nav[s_depth].view, a = s_nav[s_depth].arg; s_rows = 0; s_rh = v == V_FILMS ? 56 : v == V_SEASON ? 60 : 62;
    if (v == V_HOME) { if (find_last() >= 0) s_row[s_rows++] = -2; if (s_films) s_row[s_rows++] = -1; }
    for (int i = 0; i < s_n; i++) { int k = s_it[i].kind; if ((v == V_HOME && k == SHOW) || (v == V_FILMS && k == FILM) || (v == V_SHOW && k == SEASON && s_it[i].parent == a) || (v == V_SEASON && k == EP && s_it[i].parent == a)) s_row[s_rows++] = (int16_t)i; }
}
static int maxy(void) { int m = s_rows * s_rh - (H - HEAD); return m > 0 ? m : 0; }
static const char *season_label(char *b, const item_t *t) { num(cat(b, "Season "), t->num); return b; }
static void draw_row(int r, int y)
{
    char b[96]; int i = s_row[r], x = 14; const item_t *t = i >= 0 ? &s_it[i] : 0; if (r == s_press) box(0, y, W, s_rh, PRESS);
    if (!t) {
        const char *a = "Films"; int l = find_last();
        if (i == -2) { const item_t *q = &s_it[l]; a = "Continue"; if (q->kind == EP) { char *p = num(cat(b, "S"), s_it[q->parent].num); p = num(cat(p, " E"), q->num); cat(cat(p, "  "), len(q->name) < 60 ? q->name : ""); } else cat(b, len(q->name) < 90 ? q->name : ""); }
        else cat(num(b, s_films), s_films == 1 ? " film" : " films");
        text(&BODY, x, y + 10, a, 99, i == -2 ? BLUE : INK); one(&SMALL, x, y + 33, b, W - 44, GREY); chevron(W - 14, y + s_rh / 2, 1, GREY);
    } else if (t->kind == EP) {
        num(b, t->num); text(&BODY, 34 - width(&BODY, b, 9), y + 19, b, 9, t->pid == s_last ? BLUE : GREY);
        int n = fit(&BODY, t->name, W - 62); const char *s2 = t->name + n; while (*s2 == ' ') s2++;
        uint32_t c = t->pid == s_last ? BLUE : INK;
        if (!*s2) text(&BODY, 46, y + 19, t->name, n, c); else { text(&BODY, 46, y + 9, t->name, n, c); one(&BODY, 46, y + 30, s2, W - 62, c); }
        if (t->seen) { box(W - 11, y + 27, 5, 5, BLUE); }
        x = 46;
    } else if (t->kind == FILM) {
        one(&BODY, x, y + 8, t->name, W - 28, t->pid == s_last ? BLUE : INK); text(&SMALL, x, y + 30, t->sub, 99, GREY);
    } else {
        if (t->kind == SEASON) { char *p = cat(b, len(t->name) < 60 ? t->name : ""); cat(num(cat(p, "  "), t->count), t->count == 1 ? " ep." : " ep."); char s[24]; text(&BODY, x, y + 10, season_label(s, t), 99, INK); }
        else { one(&BODY, x, y + 10, t->name, W - 44, INK); cat(num(b, t->count), t->count == 1 ? " season" : " seasons"); }
        one(&SMALL, x, y + 33, b, W - 44, GREY); chevron(W - 14, y + s_rh / 2, 1, GREY);
    }
    box(x, y + s_rh - 1, W - x, 1, LINE);
}
static void draw(void)
{
    char b[24]; int top = s_nav[s_depth].y, v = s_nav[s_depth].view; s_c0 = HEAD; s_c1 = H; box(0, HEAD, W, H - HEAD, BG);
    for (int r = 0; r < s_rows; r++) { int y = HEAD + r * s_rh - top; if (y > -s_rh && y < H) draw_row(r, y); }
    if (!s_rows) { text(&BODY, 14, 120, "No videos listed.", 99, INK); text(&SMALL, 14, 146, "/Data/Videos/library.txt", 99, GREY); }
    int m = maxy(); if (m) { int h = (H - HEAD) * (H - HEAD) / (s_rows * s_rh); box(W - 3, HEAD + top * (H - HEAD - h) / m, 2, h, GREY); }
    s_c0 = 0; box(0, 0, W, HEAD, BAR); box(0, HEAD - 1, W, 1, LINE);
    const char *t = v == V_HOME ? "Videos" : v == V_FILMS ? "Films" : v == V_SHOW ? s_it[s_nav[s_depth].arg].name : season_label(b, &s_it[s_nav[s_depth].arg]);
    const font_t *f = width(&TITLE, t, 99) > W - 76 ? &BODY : &TITLE; int w = width(f, t, 99); if (s_depth) { chevron(14, 23, -1, BLUE); chevron(15, 23, -1, BLUE); }
    if (w > W - 72) one(f, 36, 12, t, W - 46, INK); else text(f, (W - w) / 2, f == &TITLE ? 10 : 12, t, 99, INK);
    if (s_msg) { box(14, 176, W - 28, 76, 0x2a2a30); text(&BODY, (W - width(&BODY, s_msg, 99)) / 2, 192, s_msg, 99, 0xffffff); const char *q = s_msg_t < 0 ? "Please wait" : "Tap to close"; text(&SMALL, (W - width(&SMALL, q, 99)) / 2, 218, q, 99, 0xc0c0c8); }
}
static void go(int view, int arg) { if (s_depth < 3) { s_depth++; s_nav[s_depth].view = view; s_nav[s_depth].arg = arg; s_nav[s_depth].y = 0; rows(); s_vel = 0; } }
static void back(void) { if (s_depth) { s_depth--; rows(); s_vel = 0; s_dirty = 1; } }
static void fail(int r) { char *p = cat(s_mb, "Could not play ("); cat(num(p, r), ")"); s_msg = s_mb; s_msg_t = 0; s_dirty = 1; }
static void open_item(int i)
{
    int r; if (i < 0) return; vlog("tap", (uint32_t)i, 0); remember(i); rows();
    r = player_start(s_it[i].pid, s_it[i].kind == EP); if (r) fail(r); else { s_msg = "Opening..."; s_msg_t = -1; }
}
static void tap(int r)
{
    int i = s_row[r]; if (i == -1) go(V_FILMS, 0); else if (i == -2) open_item(find_last());
    else if (s_it[i].kind == SHOW) go(V_SHOW, i); else if (s_it[i].kind == SEASON) go(V_SEASON, i); else open_item(i);
}
void hb_raw_init(int w, int h)
{
    hb_fs_mkdir("/Data"); hb_fs_mkdir("/Data/Videos");
    if (hb_fs_exists("/Data/Videos/log.txt")) { uint32_t n = hb_fs_read("/Data/Videos/log.txt", s_st, sizeof s_st); if (n && n <= sizeof s_st) hb_fs_write("/Data/Videos/log-previous.txt", s_st, n); }
    ui_theme();
    vlog("app start", (uint32_t)w << 16 | (uint32_t)h, 1);
    player_init(); load(); rows(); if (w == W && h == H) draw(); else s_rows = 0;
}
void hb_raw_frame(const hb_spoint_t *t)
{
    static uint32_t last; uint32_t now = hb_time_uptime_ms(); int gap = now - last > 400; last = now; int *y = &s_nav[s_depth].y;
    if (gap) { s_down = 2; s_press = -1; s_vel = 0; s_dirty = 1; }      /* back from the player: ignore the finger until it lifts */
    if (s_msg && s_msg_t < 0 && !player_busy()) { int r = player_result(); if (r > 0) fail(r); else { s_msg = 0; s_dirty = 1; } }
    if (s_down == 2) { if (!t->down) s_down = 0; }
    else if (t->down && !s_down) { s_down = 1; s_sx = t->x; s_sy = s_ly = t->y; s_moved = s_vel != 0; s_vel = 0; if (!s_msg && t->y >= HEAD && !s_moved) { int r = (t->y - HEAD + *y) / s_rh; if (r < s_rows) { s_press = r; s_dirty = 1; } } }
    else if (t->down) {
        int dy = t->y - s_sy, dx = t->x - s_sx; if (!s_moved && (dy > 9 || dy < -9 || dx > 14 || dx < -14)) { s_moved = 1; s_press = -1; s_dirty = 1; s_ly = t->y; }
        if (s_moved && !s_msg && s_sy >= HEAD) { int d = s_ly - t->y; if (d) { *y += d; s_dirty = 1; } s_vel = (s_vel * 2 + d * 256) / 3; s_ly = t->y; }
    } else if (s_down) {
        s_down = 0; int r = s_press; s_press = -1; s_dirty = 1;
        if (s_msg) { if (s_msg_t >= 0) s_msg = 0; s_vel = 0; }
        else if (s_moved) { int dx = t->x - s_sx, dy = t->y - s_sy; if (dx > 70 && dy < 40 && dy > -40) back(); else if (s_vel < 200 && s_vel > -200) s_vel = 0; }
        else if (s_sy < HEAD) { if (s_sx < 90) back(); }
        else if (r >= 0) tap(r);
    } else if (s_vel) { *y += s_vel / 256; s_vel = s_vel * 243 / 256; if (s_vel < 200 && s_vel > -200) s_vel = 0; s_dirty = 1; }
    y = &s_nav[s_depth].y; if (*y > maxy()) { *y = maxy(); if (!s_down) s_vel = 0; } if (*y < 0) { *y = 0; if (!s_down) s_vel = 0; }
    if (s_dirty) { s_dirty = 0; draw(); }
}
