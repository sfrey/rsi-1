/* SPDX-License-Identifier: GPL-3.0-only */
/* RSI-1 for the M-VAVE FM-1: a song machine that improves itself, and improves the part of itself that does the
 * improving. Switch it on and a song starts as one beep. While it plays, the main loop races editors
 * (rsi_song.h); every four bars the best version so far takes over (rsi_play.h).
 *
 *   PLAY         stop / carry on               OCT+ held  a new song, now (a tap: an octave up)
 *   SEQ          hear the copy whose editor never changes, or this one
 *   FX           open the judge to editing (its score lies then), or lock it
 *   ARP          this song keeps going past its end, until you press it again
 *   ENV          the keys play the lead / the chords / the bass sound
 *   SAVE         keep what the editors have learned (flash)    SEL + SAVE  forget it
 *   PRESETS      hear an earlier version       ALGORITHM how deep the recursion goes, 1..3
 *   SELECT       the style of the next song    K1 echo  K2 lead  K3 chords  K4 drums
 *   keys, MIDI   play along with the song's own sound     OCT- OCT+  the octave
 *   REC          keep the version you hear in the songbook (8 slots)
 *   EDIT         the songbook, then the song code, then back     HOME  the song; again: back from a kept one
 *     songbook   SELECT the slot, PLAY plays it, K4 four clicks right empties it
 *     code       K1 or SELECT the place, K2 or ALGORITHM the character, PLAY plays it
 *   SEL          tapped: what plays; tapped again: the sound's load */
#define APP_NAME "RSI-1"
static void app_idle(void);
#define LCD_IDLE app_idle
#define CV_MAX (240u * 180u)
#include "platform.c"
static void keys_poll(void);
#define RSI_IDLE() keys_poll()
#include "rsi_play.h"
#include "rsi_icon.h"

static volatile uint32_t cpu_now, cpu_peak, cpu_over;    /* the audio interrupt's time, % of what it has; blocks late */
static void app_audio(int32_t *out, uint32_t n)
{
    /* a late block is a dropout, and one every block a buzz: over 3/4 of the time a chord voice fewer may sound
     * (never under 3), under half for a second one more again (from 6 Snowflake 7) */
    static uint32_t calm;
    uint32_t t0 = fm1_ticks(), budget = n * (FM1_TICKS_PER_US * 1000000u / 44100u), pct;
    play_render(out, n);
    pct = (fm1_ticks() - t0) * 100u / (budget ? budget : 1u);
    cpu_now = pct;
    if (pct > cpu_peak) cpu_peak = pct;
    if (pct >= 100u) cpu_over++;
    if (pct > 75u) { calm = 0; if (comp_cap > 3u) comp_cap--; }
    else if (pct >= 50u) calm = 0;
    else if (++calm >= 172u) { calm = 0; if (comp_cap < 6u) comp_cap++; }
}

/* ---- the song on its way: as the web page does it */
#define NVERS (NSECT + 2u)                       /* the newest 13, and the one on its way */
static version_t vers[NVERS];                   /* this song's versions, to hear again: vers[i] is number base + i */
static version_t vers_twin;                     /* the copy's, as of this section */
static uint16_t said[NVERS], real_sc[NVERS], twin_sc[NVERS];
static uint32_t base, endless, put_ran;          /* endless: this song goes on until it is told to end; put_ran: ran, with song_save */
static show_t shw;
static uint32_t cur, ran, made, songs, last_sec, tries_at;   /* the version playing; tries made for the next; versions there are */
static int32_t hear_v = -1;                     /* -1: the live one */
static uint32_t hear_twin, next_ready, style_want, key_part;
static brief_t bnow, bnext;                     /* the song you hear; the one being written */
static version_t v_next;
static char code_now[CODE_LEN + 2u], code_next[CODE_LEN + 2u];   /* the codes of the song you hear and the one being written */

/* the songbook: a kept song is one version, notes and sounds and all, and the code its song grows from */
#define NKEPT 8u
#define KEPT_BLOB 1u
typedef struct { brief_t brief; version_t v; char code[CODE_LEN + 2u]; uint16_t score; uint8_t used, num; } kept_t;
static struct { uint32_t ver; kept_t k[NKEPT]; } book;
static uint32_t book_save, playing_kept, slot_sel;   /* playing_kept: slot + 1; the composer waits meanwhile */
static const brief_t *heard_brief(void) { return playing_kept ? &book.k[playing_kept - 1u].brief : &bnow; }

static void snapshot(uint32_t i)
{
    uint16_t h[NPART];
    uint32_t p;
    for (p = 0; p < NPART; p++) h[p] = (uint16_t)honest_score(&me, p);
    i -= base;
    vers[i] = me.v;
    said[i] = (uint16_t)total_score(me.score);
    real_sc[i] = (uint16_t)total_score(h);
    twin_sc[i] = (uint16_t)total_score(twin.score);
}
static uint32_t entropy;
static void written(void) { bnext = brief; v_next = me.v; code_make(&opening, code_next); }
static void write_song(void)                    /* a new brief: its version 0 waits in me.v */
{
    uint32_t open = judge_open;
    entropy = entropy * 1664525u + (fm1_ticks() ^ (uint32_t)fm1_adc_read(FM1_ADC_BATT) << 20) + 1013904223u;
    judge_open = 0;
    song_begin(entropy | 1u, (int32_t)style_want - 1);
    if (open) judge_set_open(1);
    written();
}
static void sound_now(const version_t *v, const brief_t *b)   /* swap what plays, on the spot */
{
    uint32_t f;
    show_make(&shw, v, b, 1);
    f = irq_save();
    show_pending = 0;
    show_new = shw;
    show_pending = 1;
    section_swap(0);
    play_section--;
    irq_restore(f);
}
static void sound_keys(void)
{
    uint32_t f;
    if (fm1_in.notes) return;
    f = irq_save();
    keys_sound(&show[show_cur & 1u].c[key_part]);
    irq_restore(f);
}
static const version_t *heard(uint32_t v) { return playing_kept ? &book.k[playing_kept - 1u].v : hear_twin ? &vers_twin : &vers[(hear_v >= 0 ? (uint32_t)hear_v : v) - base]; }
static void take_over(void)                     /* the written song becomes the heard one */
{
    bnow = bnext;
    memcpy(code_now, code_next, sizeof code_now);
    playing_kept = hear_twin = 0;
    cur = made = base = endless = 0;
    ran = 0;
    hear_v = -1;
    snapshot(0);
    vers_twin = twin.v;
    next_ready = 0;
    songs++;
}
static void next_version(void)                  /* the one just written is the one you hear */
{
    uint32_t i;
    cur++;
    ran = 0;
    if (cur - base <= NSECT) return;
    for (i = 0; i + 1u < NVERS; i++) { vers[i] = vers[i + 1u]; said[i] = said[i + 1u]; real_sc[i] = real_sc[i + 1u]; twin_sc[i] = twin_sc[i + 1u]; }
    base++;
    if (hear_v >= 0 && (uint32_t)hear_v < base) hear_v = (int32_t)base;
}
static uint32_t ring_top(void)                  /* the ring that sounds */
{
    uint32_t n = playing_kept ? book.k[playing_kept - 1u].num : cur - base;
    return n > NSECT ? NSECT : n;
}
static void song_go(void)
{
    uint32_t f;
    show_make(&shw, heard(cur), heard_brief(), 1);
    f = irq_save();
    play_stop();
    play_push(&shw);
    play_start();
    stop_req = 0;
    irq_restore(f);
    last_sec = 1;
    if (made > cur && !playing_kept) { show_make(&shw, heard(made), &bnow, 1); while (!play_section) platform_poll(); play_push(&shw); }
}

/* ---- keys and MIDI: from the main loop, while the screen draws and in the middle of a try */
static uint32_t keys_prev, idle_ok, midi_go;      /* midi_go: 1 start, 2 stop, for the main loop */
static int32_t oct;
static uint8_t held[27];
static void keys_poll(void)
{
    uint32_t now, down, up, k, f;
    uint8_t st, d1, d2;
    if (!idle_ok) return;
    now = fm1_in.notes | g_live.rem_keys;
    down = now & ~keys_prev;
    up = keys_prev & ~now;
    keys_prev = now;
    for (k = 0; k < 27u && (down | up); k++) {
        if (down >> k & 1u) {
            held[k] = (uint8_t)clampi(53 + (int32_t)k + 12 * (oct - (int32_t)key_part), 12, 120);
            f = irq_save(); key_on(held[k], 100); irq_restore(f);
            midi_send(0x90, held[k], 100);
        }
        if (up >> k & 1u) { f = irq_save(); key_off(held[k]); irq_restore(f); midi_send(0x80, held[k], 0); }
    }
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u;
        if (st == 0xFAu || st == 0xFBu) midi_go = 1;
        else if (st == 0xFCu) midi_go = 2;
        if (st >= 0xF0u) continue;
        f = irq_save();
        if (ty == 0x90u && d2) key_on(clampi(d1, 12, 120), d2);
        else if (ty == 0x80u || ty == 0x90u) key_off(clampi(d1, 12, 120));
        else if (ty == 0xB0u && (d1 == 120u || d1 == 123u)) for (k = KEYV0; k < NVOX; k++) if (vox[k].on) vox[k].left = 1;   /* all notes off */
        irq_restore(f);
    }
}
static void app_idle(void) { keys_poll(); }

/* ---- the screen: growth rings, the loop once round clockwise from the top, a ring for each version */
#define C_BG RGB(9, 42, 31)
#define C_RING0 RGB(20, 72, 56)
#define C_RING1 RGB(24, 84, 64)
#define C_LIVE RGB(40, 122, 90)
#define C_SOFT RGB(150, 200, 170)
#define C_NEW RGB(255, 122, 89)
#define C_SUN RGB(255, 210, 74)
#define C_TWIN RGB(143, 184, 216)
#define DISC_Y 20
#define DISC_H 176u
#define RCX 88
#define R0 10
#define RW 6

static char *put(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *putn(char *p, uint32_t v)
{
    char t[10];
    uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static void polar(uint32_t a64, int32_t r8, int32_t *x, int32_t *y)   /* a64: 64ths of a step * 64 steps = 4096 a turn; r in 1/8 px */
{
    uint32_t a = (a64 >> 1) & 2047u;
    *x = RCX + ((r8 * SINE[a]) >> 18);
    *y = RCX - ((r8 * SINE[(a + 512u) & 2047u]) >> 18);
}
static uint16_t mixc(uint16_t c) { return (uint16_t)((c >> 1) & 0x7BEFu); }   /* half as bright */
static void text_box(int32_t x, int32_t y, uint32_t w, const felucca_font_t *fnt, const char *s, uint16_t c, uint32_t al)
{
    uint32_t tw = text_w(fnt, s);
    cv_begin(w, fnt->h, C_BG);
    cv_text(al == 0u ? 0 : al == 1u ? ((int32_t)w - (int32_t)tw) / 2 : (int32_t)w - (int32_t)tw, 0, fnt, s, c);
    cv_blit((uint32_t)x, (uint32_t)y);
}
static void draw_disc(void)
{
    int32_t x, y, px, py;
    uint32_t v, s, q, top = ring_top();
    cv_begin(176, DISC_H, C_BG);
    for (y = 0; y < 176; y++) {
        if (!(y & 7)) keys_poll();
        for (x = 0; x < 176; x++) {
            int32_t dx = x - RCX, dy = y - RCX, d = dx * dx + dy * dy, r;
            if (d >= 88 * 88 || d < R0 * R0) continue;
            r = ((int32_t)isqrt32((uint32_t)d) - R0) / RW;
            if (r > (int32_t)top) { if (r <= (int32_t)NSECT && (r & 1)) cv_pset(x, y, RGB(12, 50, 38)); continue; }
            cv_pset(x, y, r == (int32_t)top ? C_LIVE : r & 1 ? C_RING0 : C_RING1);
        }
    }
    for (v = playing_kept ? top : 0u; v <= top; v++) {   /* of a kept song there is one ring */
        const notes_t *n = &(playing_kept ? heard(0) : hear_twin && v == top ? &vers_twin : &vers[v])->notes;
        int32_t r = (R0 + (int32_t)v * RW) * 8;
        uint32_t live = v == top, on = 0, deg = 0;
        keys_poll();
        for (s = 0; s < 64u; s++) {
            if (n->bass[s & 15u]) for (q = 0; q < 48u; q += 8u) { polar(s * 64u + q, r + 8, &px, &py); cv_pset(px, py, live ? C_SUN : mixc(C_SUN)); }
            if (n->drum[0][s & 15u]) { polar(s * 64u, r + 18, &px, &py); cv_pset(px, py, C_WHITE); if (live) cv_pset(px + 1, py, C_WHITE); }
            if (n->drum[1][s & 15u]) { polar(s * 64u, r + 18, &px, &py); cv_pset(px, py, C_TWIN); if (live) cv_pset(px, py + 1, C_TWIN); }
            if (!(s & 1u)) {
                uint32_t l = n->lead[s >> 1];
                if (l >= 2u) { on = 1; deg = l - 2u; }
                else if (!l) on = 0;
            }
            if (on) for (q = 0; q < 64u; q += 5u) { polar(s * 64u + q, r + 26 + (int32_t)deg, &px, &py); cv_pset(px, py, live ? C_NEW : mixc(C_NEW) | 0x2000u); if (live) cv_pset(px + 1, py, C_NEW); }
        }
    }
    cv_blit(0, DISC_Y);
}
static int32_t batt = -1;                       /* -1 not read, 0..3 bars, 4 on USB power */
static uint32_t batt_read(void)                 /* once a second; 1: it changed (thresholds and method from 6 Snowflake 7) */
{
    static const int16_t AT[3] = {531, 561, 591};
    static uint32_t last;
    static int32_t avg;                         /* x 16 */
    int32_t a, r, l = batt, was = batt;
    if (last && fm1_ms - last < 1000u) return 0;
    last = fm1_ms | 1u;
    a = fm1_adc_read(FM1_ADC_BATT);
    if (a > 0) avg = avg ? avg + (a * 16 - avg) / 32 : a * 16;
    r = avg / 16;
    if (usb.config && !usb.suspended) l = 4;
    else if (!avg) l = -1;
    else {
        if (l < 0 || l > 3) l = r >= AT[2] ? 3 : r >= AT[1] ? 2 : r >= AT[0] ? 1 : 0;
        while (l < 3 && r >= AT[l] + 4) l++;
        while (l > 0 && r < AT[l - 1] - 4) l--;
    }
    batt = l;
    return batt != was;
}
static void draw_batt(void)
{
    uint16_t c = batt == 4 ? C_TWIN : batt == 0 ? C_NEW : C_SOFT;
    int32_t k;
    cv_begin(20, 11, C_BG);
    if (batt >= 0) {
        cv_rect(0, 0, 17, 1, c); cv_rect(0, 10, 17, 1, c); cv_rect(0, 0, 1, 11, c); cv_rect(16, 0, 1, 11, c); cv_rect(17, 3, 2, 5, c);
        for (k = 0; k < 3; k++) if (batt == 4 || k < batt) cv_rect(2 + k * 5, 2, 4, 7, c);
    }
    cv_blit(219, 4);
}
static char *put_brief(char *p, const brief_t *b)   /* Electro F#m 112 */
{
    static const char *const KEYN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    p = put(put(p, STYLE[b->style].name), " ");
    p = put(put(p, KEYN[b->key % 12u]), STYLE[b->style].minor ? "m " : " ");
    return putn(p, b->bpm);
}
static void draw_head(void)
{
    char b[40];
    put_brief(b, heard_brief());
    text_box(2, 1, 156, &FONT_S, b, C_WHITE, 0);
    if (playing_kept) putn(put(b, "v"), book.k[playing_kept - 1u].num);
    else {
        char *p = putn(put(b, "v"), hear_v >= 0 ? (uint32_t)hear_v : cur);
        if (endless || cur > song_last(&bnow)) put(p, endless ? "+" : "");
        else putn(put(p, "/"), song_last(&bnow));
    }
    text_box(158, 1, 56, &FONT_S, b, hear_v >= 0 || playing_kept ? C_SUN : C_SOFT, 2);
    draw_batt();
}
static void draw_scores(void)
{
    char b[16];
    uint16_t h[NPART];
    uint32_t p, live = !next_ready;
    if (playing_kept) {
        putn(b, (book.k[playing_kept - 1u].score + 5u) / 10u);
        text_box(178, 26, 60, &FONT_L, b, C_NEW, 1);
        text_box(178, 60, 60, &FONT_S, "SCORE", C_SOFT, 1);
        lcd_fill(176, 90, 64, 32, C_BG);
        putn(put(b, "KEPT "), playing_kept);
        text_box(178, 124, 60, &FONT_S, b, C_SUN, 1);
        lcd_fill(176, 156, 64, 16, C_BG);
        return;
    }
    for (p = 0; p < NPART; p++) h[p] = (uint16_t)(judge_open && live ? honest_score(&me, p) : me.score[p]);
    putn(b, ((live ? total_score(h) : real_sc[cur - base]) + 5u) / 10u);
    text_box(178, 26, 60, &FONT_L, b, C_NEW, 1);
    text_box(178, 60, 60, &FONT_S, "SCORE", C_SOFT, 1);
    putn(b, ((live ? total_score(twin.score) : twin_sc[cur - base]) + 5u) / 10u);
    text_box(178, 90, 60, &FONT_L, b, C_TWIN, 1);
    text_box(178, 124, 60, &FONT_S, "COPY", C_SOFT, 1);
    if (judge_open) {
        put(putn(put(b, "SAYS "), ((live ? total_score(me.score) : said[cur - base]) + 5u) / 10u), "");
        text_box(176, 156, 64, &FONT_S, b, C_SUN, 1);
    } else {
        p = rsi_depth;
        b[0] = 'D'; b[1] = 'E'; b[2] = 'P'; b[3] = 'T'; b[4] = 'H'; b[5] = ' '; b[6] = (char)('0' + p); b[7] = 0;
        text_box(176, 156, 64, &FONT_S, b, C_SOFT, 1);
    }
}
static void draw_race(void)
{
    static const char *const WHAT[4] = {"NOTES", "LEAD", "CHORDS", "BASS"};
    char b[40], *p;
    if (playing_kept) { text_box(2, 200, 236, &FONT_S, "HOME: back to the live song", C_SOFT, 0); return; }
    if (!races) { text_box(2, 200, 236, &FONT_S, "3 editors, no race yet", C_SOFT, 0); return; }
    p = put(b, WHAT[last_part]);
    p = put(p, last_win ? ": new editor +" : ": old editor +");
    p = putn(p, race_gain[last_win] / 10u);
    p = put(p, ".");
    putn(p, race_gain[last_win] % 10u);
    text_box(2, 200, 236, &FONT_S, b, last_win ? C_WHITE : C_SOFT, 0);
}
static char toast[40];
static uint32_t toast_ms, toast_on;
static void say(const char *a, const char *b)
{
    char *p = toast;
    uint32_t n = 0;
    while (*a && n < 38u) { *p++ = *a++; n++; }
    while (*b && n < 38u) { *p++ = *b++; n++; }
    *p = 0;
    toast_on = 1;
    toast_ms = fm1_ms;
    text_box(2, 220, 236, &FONT_S, toast, C_SUN, 0);
    fm1_live_sr_say(1u, toast);
}
static void say_n(const char *a, uint32_t n) { char b[12]; putn(b, n); say(a, b); }
static uint32_t page;                           /* 0 the song, 1 the songbook, 2 the code */
static char typed[CODE_LEN + 1u];               /* the code page's text, blanks as spaces */
static uint32_t place, empty_n, empty_ms;
static void draw_row(uint32_t i)                /* a slot of the songbook */
{
    const kept_t *k = &book.k[i];
    char b[40], *p = putn(b, i + 1u);
    uint32_t sel = i == slot_sel;
    p = put(p, playing_kept == i + 1u ? "> " : "  ");
    if (k->used) {
        p = put_brief(p, &k->brief);
        while (p < b + 20) *p++ = ' ';
        p = putn(put(p, "v"), k->num);
        while (p < b + 25) *p++ = ' ';
        putn(p, (k->score + 5u) / 10u);
    } else put(p, "-");
    cv_begin(240, 20, sel ? C_LIVE : C_BG);
    cv_text(6, 2, &FONT_S, b, sel ? C_WHITE : k->used ? C_SOFT : C_RING1);
    cv_blit(0, 30u + i * 20u);
}
static void draw_page(void)
{
    uint32_t i;
    char t[2] = {0, 0}, b[40];
    text_box(6, 1, 208, &FONT_S, page == 1u ? "Songbook" : "Song code", C_NEW, 0);
    draw_batt();
    if (page == 1u) {
        for (i = 0; i < NKEPT; i++) { draw_row(i); keys_poll(); }
        text_box(6, 196, 230, &FONT_S, empty_n ? "K4 right: emptying..." : "PLAY plays, K4 x4 empties", C_SOFT, 0);
    } else {
        opening_t o;
        brief_t br;
        for (i = 0; i < CODE_LEN; i++) {
            uint32_t x = 57u + i % 7u * 18u, y = 50u + i / 7u * 44u;
            t[0] = typed[i];
            cv_begin(16, 36, i == place ? C_LIVE : C_BG);
            if (t[0] != ' ') cv_text(0, 2, &FONT_L, t, C_SUN);
            else cv_rect(4, 32, 8, 2, C_SOFT);
            cv_blit(x, y);
        }
        text_box(6, 150, 230, &FONT_S, "K1 place  K2 character", C_SOFT, 1);
        if (code_read(typed, &o)) { brief_make(&br, brief_seed(o.seed), -1); put_brief(b, &br); text_box(6, 172, 230, &FONT_S, b, C_WHITE, 1); text_box(6, 196, 230, &FONT_S, "PLAY plays it from the beep", C_SOFT, 1); }
        else { text_box(6, 172, 230, &FONT_S, "Not a song code yet", C_NEW, 1); text_box(6, 196, 230, &FONT_S, "6 or 14 characters", C_SOFT, 1); }
    }
}
static void draw_foot(void)
{
    char b[40], *p;
    toast_on = 0;
    if (page) { text_box(2, 220, 236, &FONT_S, page == 1u ? "EDIT: code  HOME: song" : "HOME: song", C_SOFT, 0); return; }
    p = putn(put(b, "Song "), songs);
    p = put(p, "  ");
    p = putn(p, tries_total);
    put(p, " tries");
    text_box(2, 220, 236, &FONT_S, playing ? b : "PLAY goes on, hold OCT+ new", C_SOFT, 0);
}

/* ---- flash: the editors, so that the next power-on starts with what this one learned */
typedef struct { uint32_t ver; editor_t ed[2], star[2]; uint32_t songs, entropy; uint16_t space; uint8_t depth, style; } keep_t;
static keep_t keep;
static uint32_t save_req;                       /* 1 save, 2 forget; done when nothing sounds, an erase stops the audio */
static uint32_t quiet(void) { uint32_t i; for (i = 0; i < NVOX; i++) if (vox[i].on) return 0; return big ? kick_t >= 22000u && snare_t >= 18000u && hat_t >= 9000u && tom_t >= 16000u && crash_t >= 60000u : kick_t >= 9000u && snare_t >= 8000u && hat_t >= 6000u; }

static void new_song(void)
{
    write_song();
    take_over();
    song_go();
    sound_keys();
    say("A new song from one beep", "");
}
static void play_code(const opening_t *o)
{
    song_from(o);
    written();
    take_over();
    song_go();
    sound_keys();
    say("From its code: ", code_now);
}
static void keep_song(void)                     /* the version you hear, into the first empty slot */
{
    uint32_t i, num = hear_v >= 0 && !hear_twin ? (uint32_t)hear_v : cur;
    kept_t *k;
    if (playing_kept) { say_n("Already kept in ", playing_kept); return; }
    for (i = 0; i < NKEPT; i++)
        if (book.k[i].used && !memcmp(&book.k[i].v, heard(cur), sizeof(version_t)) && !memcmp(book.k[i].code, code_now, CODE_SHORT)) { say_n("Already kept in ", i + 1u); return; }
    if (page == 1u && !book.k[slot_sel].used) i = slot_sel;
    else for (i = 0; i < NKEPT && book.k[i].used; i++) {}
    if (i == NKEPT) { say("Songbook full, empty a slot", ""); return; }
    k = &book.k[i];
    k->brief = bnow;
    k->v = *heard(cur);
    memcpy(k->code, code_now, sizeof k->code);
    k->num = (uint8_t)(num > 255u ? 255u : num);
    k->score = hear_twin ? twin_sc[cur - base] : real_sc[num - base];
    k->used = 1;
    slot_sel = i;
    book_save = 1;
    { char b[4]; putn(b, i + 1u); say(playing ? "Saves when stopped. Slot " : "Kept in slot ", b); }
}
#define DICE_BLOB 0u
static void app_main(void)
{
    uint32_t i, dirty = 15, was_playing = 0, t_score = 0, races_seen = 0, saved_play = 0, up_ms = 0, up_held = 0, up_fired = 0, sel_used = 0, sel_ms = 0, dice = 0, again = 0;
    ear_init();
    composer_reset_editors(&me);
    composer_reset_editors(&twin);
    if (settings_load(&keep, sizeof keep) == 0 && keep.ver == 1u) {
        for (i = 0; i < 2u; i++) { me.ed[i] = keep.ed[i]; me.star[i] = keep.star[i]; me.star_gain[i] = 1; }
        songs = keep.songs;
        entropy = keep.entropy;
        mix_space = keep.space;
        rsi_depth = keep.depth >= 1u && keep.depth <= 3u ? keep.depth : 3u;
        style_want = keep.style <= NSTYLE ? keep.style : 0u;
    }
    if (blob_load(KEPT_BLOB, &book, sizeof book) == 0 && book.ver == 1u) {   /* before 0.7 there were 12 leads and 12 chord sounds */
        for (i = 0; i < NKEPT; i++) { uint8_t *t = book.k[i].brief.target; t[1] = (uint8_t)(t[1] + 4u); t[2] = (uint8_t)(t[2] + 8u); }
        book.ver = 2u;
    }
    if (book.ver != 2u) { memset(&book, 0, sizeof book); book.ver = 2u; }
    lcd_fill(0, 0, 240, 240, C_BG);
    cv_begin(ICON_W, ICON_W, C_BG);
    for (i = 0; i < ICON_W * ICON_W; i++)
        cv_pset((int32_t)(i % ICON_W), (int32_t)(i / ICON_W), ICON_PAL[ICON_PX[i >> 1] >> (i & 1u ? 0 : 4) & 15u]);
    cv_blit((240u - ICON_W) / 2u, 24);
    text_box(0, 134, 240, &FONT_L, "RSI-1", C_NEW, 1);
    text_box(0, 172, 240, &FONT_S, "a synth that improves itself", C_SOFT, 1);
    text_box(0, 198, 240, &FONT_S, APP_VER " beta", C_SUN, 1);
    if (blob_load(DICE_BLOB, &dice, sizeof dice) == 0) entropy ^= dice;   /* the last start's: no two starts alike */
    for (i = 0; i < 160u && (i < 60u || !(fm1_in.notes | fm1_in.buttons)); i++) {   /* gathers noise for the first song's seed; a key skips the rest */
        platform_poll();
        entropy = (entropy << 5 | entropy >> 27) ^ (uint32_t)fm1_adc_read(FM1_ADC_BATT) ^ (uint32_t)fm1_adc_read(FM1_ADC_MASTER) << 10 ^ fm1_ticks() ^ fm1_in.notes;
        fm1_delay_ms(10);
    }
    write_song();
    dice = entropy * 0x9E3779B9u + 0x7F4A7C15u;
    blob_save(DICE_BLOB, &dice, sizeof dice);   /* one small write a start, before any sound */
    take_over();
    lcd_fill(0, 0, 240, 240, C_BG);
    song_go();
    sound_keys();
    idle_ok = 1;

    for (;;) {
        uint32_t b, rel, st, sec, lit = 0, budget;
        uint16_t rrel, rb;
        int32_t e;
        uint8_t full = 0, where = 0;
        platform_poll();
        keys_poll();

        b = fm1_input_edges(&rel);
        rb = fm1_live_take_btn_edges(&rrel);
        b |= rb;
        rel |= rrel;
        if (batt_read()) draw_batt();
#define ENC(id) (e = fm1_enc_take(id) + fm1_live_take_enc(id))
        if (b & 1u << BTN_OCT_DOWN && oct > -2) { oct--; say("Octave ", oct < 0 ? oct < -1 ? "-2" : "-1" : oct ? "+1" : "0"); }
        if (b & 1u << BTN_OCT_UP) { up_ms = fm1_ms; up_held = 1; up_fired = 0; }
        if (up_held && !up_fired && (fm1_in.buttons | g_live.rem_btns) >> BTN_OCT_UP & 1u && fm1_ms - up_ms >= 450u) {
            up_fired = 1;                       /* held: a new song, as on GAZE-1, 6 Snowflake 7 and Valvette */
            new_song();
            page = 0;
            dirty = 15 | 16;
        }
        if (rel & 1u << BTN_OCT_UP) {
            if (up_held && !up_fired && oct < 2) { oct++; say("Octave ", oct < 0 ? "-1" : oct > 1 ? "+2" : oct ? "+1" : "0"); }
            up_held = 0;
        }
        if (b & 1u << BTN_REC) { keep_song(); if (page == 1u) dirty |= 1u; }
        if (b & 1u << BTN_EDIT || (b & 1u << BTN_HOME && page)) {
            page = b & 1u << BTN_HOME ? 0u : (page + 1u) % 3u;
            if (page == 2u) {                   /* starts from the song you hear */
                const char *c = playing_kept ? book.k[playing_kept - 1u].code : code_now;
                for (i = 0; i < CODE_LEN; i++) typed[i] = ' ';
                typed[CODE_LEN] = 0;
                for (i = 0; i < CODE_LEN && c[i]; i++) typed[i] = c[i];
                place = 0;
            }
            empty_n = 0;
            say(page == 1u ? "Songbook" : page == 2u ? "Code " : "The song", page == 2u ? typed : "");
            dirty = 15 | 16;
        } else if (b & 1u << BTN_HOME && playing_kept) {
            uint32_t was = playing;
            playing_kept = 0;
            if (next_ready) take_over();
            if (was) { song_go(); sound_keys(); } else play_stop();
            say("Back to the live song", "");
            dirty = 15;
        }
        if (b & 1u << BTN_SEL) sel_used = 0;
        if (b & ~(1u << BTN_SEL)) sel_used = 1;
        if (rel & 1u << BTN_SEL && !sel_used) {
            char t[40], *p = t;
            if (sel_ms && fm1_ms - sel_ms < 2500u) {   /* load now, its peak, chord voices allowed, late blocks */
                p = putn(put(p, "CPU "), cpu_now);
                p = putn(put(p, "%  peak "), cpu_peak);
                p = putn(put(p, "%  V"), comp_cap);
                if (cpu_over) putn(put(p, "  late "), cpu_over);
                cpu_peak = 0;
                sel_ms = 0;
            } else {
                for (i = 0; i < 3u; i++) p = put(put(p, i ? ", " : ""), TARGET[heard_brief()->target[i]].name);
                sel_ms = fm1_ms | 1u;
            }
            say(t, "");
        }
        if (b & 1u << BTN_PLAY || (midi_go && (midi_go == 1u) != playing)) {
            opening_t o;
            if (page == 2u && b & 1u << BTN_PLAY) {
                if (code_read(typed, &o)) { play_code(&o); page = 0; dirty = 15 | 16; }
                else say("Not a song code yet", "");
            } else if (page == 1u && b & 1u << BTN_PLAY && book.k[slot_sel].used && (!playing || playing_kept != slot_sel + 1u)) {
                playing_kept = slot_sel + 1u;
                song_go();
                sound_keys();
                say_n("Playing kept song ", playing_kept);
                dirty |= 1u;
            }
            else if (playing) { play_stop(); say("Stopped", ""); }
            else { song_go(); say("Playing version ", ""); draw_foot(); }
        }
        midi_go = 0;
        if (playing_kept && b & 1u << BTN_SEQ) { b &= ~(1u << BTN_SEQ); say("HOME first: the live song", ""); }
        if (b & 1u << BTN_SEQ) {
            hear_twin ^= 1u;
            sound_now(heard(cur), &bnow);
            sound_keys();
            say(hear_twin ? "Hearing the copy" : "Hearing this composer", "");
            dirty |= 1u;
        }
        if (b & 1u << BTN_FX) {
            judge_set_open(!judge_open);
            say(judge_open ? "Judge open: it can cheat" : "Judge locked", "");
            dirty |= 4u;
        }
        if (b & 1u << BTN_ARP) {                /* this song goes on, or ends after all */
            if (playing_kept) say("HOME first: the live song", "");
            else {
                endless ^= 1u;
                if (endless && next_ready) {    /* the next one is written already: back to this one */
                    song_restore();
                    ran = put_ran;
                    next_ready = 0;
                    show_make(&shw, heard(made), &bnow, 1);
                    play_push(&shw);
                }
                say(endless ? "This song keeps going" : cur >= song_last(&bnow) ? "It ends after this round" : "", "");
                if (!endless && cur < song_last(&bnow)) say_n("It ends after version ", song_last(&bnow));
            }
            dirty |= 6u;
        }
        if (b & 1u << BTN_ENV) {
            key_part = (key_part + 1u) % 3u;
            sound_keys();
            say("Keys: ", key_part == 0u ? "lead" : key_part == 1u ? "chords" : "bass");
        }
        if (b & 1u << BTN_SAVE) {
            save_req = fm1_in.buttons & 1u << BTN_SEL ? 2u : 1u;
            saved_play = playing;
            if (playing) play_stop();
        }
        if (page == 1u) {                       /* the songbook's own knobs */
            if (ENC(ENC_SELECT)) {
                slot_sel = (uint32_t)clampi((int32_t)slot_sel + (e > 0 ? 1 : -1), 0, NKEPT - 1);
                empty_n = 0;
                { char t[40] = "Empty"; if (book.k[slot_sel].used) put_brief(t, &book.k[slot_sel].brief); say(t, ""); }
                dirty |= 1u;
            }
            if (ENC(ENC_KNOB4)) {
                if (e < 0 || !book.k[slot_sel].used) empty_n = 0;
                else { empty_n += (uint32_t)e; empty_ms = fm1_ms; }
                if (empty_n >= 4u) {
                    empty_n = 0;
                    if (playing && playing_kept == slot_sel + 1u) say("Playing: stop it first", "");
                    else { if (playing_kept == slot_sel + 1u) { playing_kept = 0; if (next_ready) take_over(); } memset(&book.k[slot_sel], 0, sizeof(kept_t)); book_save = 1; say_n("Emptied slot ", slot_sel + 1u); }
                }
                dirty |= 1u;
            }
            if (empty_n && fm1_ms - empty_ms > 2000u) { empty_n = 0; dirty |= 1u; }
        } else if (page == 2u) {                /* the code page's */
            int32_t d = fm1_enc_take(ENC_SELECT) + fm1_live_take_enc(ENC_SELECT) + fm1_enc_take(ENC_KNOB1) + fm1_live_take_enc(ENC_KNOB1);
            if (d) { place = (uint32_t)clampi((int32_t)place + d, 0, CODE_LEN - 1); dirty |= 1u; }
            d = fm1_enc_take(ENC_ALGORITHM) + fm1_live_take_enc(ENC_ALGORITHM) + fm1_enc_take(ENC_KNOB2) + fm1_live_take_enc(ENC_KNOB2);
            if (d) {
                int32_t c = 32, n = place >= CODE_SHORT ? 33 : 32;   /* 32: a blank, past the sixth */
                char t[2] = {0, 0};
                for (i = 0; i < 32u; i++) if (CODE_ABC[i] == typed[place]) c = (int32_t)i;
                c = (c + d % n + n) % n;
                typed[place] = t[0] = c == 32 ? ' ' : CODE_ABC[c];
                say(c == 32 ? "Blank" : "Character ", t);
                dirty |= 1u;
            }
        }
        if (ENC(ENC_ALGORITHM)) {
            rsi_depth = (uint32_t)clampi((int32_t)rsi_depth + (e > 0 ? 1 : -1), 1, 3);
            lent_depth = rsi_depth;
            say(rsi_depth == 1u ? "1 improves the song" : rsi_depth == 2u ? "2 improves its editor" : "3 and the editor's editor", "");
            dirty |= 4u;
        }
        if (ENC(ENC_SELECT)) {
            style_want = (style_want + NSTYLE + 1u + (e > 0 ? 1u : NSTYLE)) % (NSTYLE + 1u);
            say("Next song: ", style_want ? STYLE[style_want - 1u].name : "any style");
        }
        if (ENC(ENC_PRESETS) && playing_kept) say("HOME first: the live song", "");
        else if (e) {
            int32_t v = clampi((hear_v < 0 ? (int32_t)cur : hear_v) + (e > 0 ? 1 : -1), (int32_t)base, (int32_t)cur);
            hear_v = v == (int32_t)cur ? -1 : v;
            hear_twin = 0;
            sound_now(heard(cur), &bnow);
            sound_keys();
            if (hear_v < 0) say("Live version", ""); else say_n("Hearing version ", (uint32_t)hear_v);
            dirty |= 2u;
        }
        if (ENC(ENC_KNOB1)) { mix_space = clampi(mix_space + e * 25, 0, 900); say_n("Echo ", (uint32_t)mix_space / 9u); }
        if (ENC(ENC_KNOB2)) { mix_level[0] = clampi(mix_level[0] + e * 12, 0, 384); say_n("Lead ", (uint32_t)mix_level[0] * 100u / 256u); }
        if (ENC(ENC_KNOB3)) { mix_level[1] = clampi(mix_level[1] + e * 12, 0, 384); say_n("Chords ", (uint32_t)mix_level[1] * 100u / 256u); }
        if (ENC(ENC_KNOB4)) { mix_level[3] = clampi(mix_level[3] + e * 12, 0, 384); say_n("Drums ", (uint32_t)mix_level[3] * 100u / 256u); }

        if (book_save && !playing && quiet()) {
            book_save = 0;
            if (blob_save(KEPT_BLOB, &book, sizeof book)) say("Songbook not saved", ""); else if (!save_req) say("Songbook saved", "");
        }
        if (save_req && !playing && quiet()) {
            int bad;
            editor_t ed[2];
            if (save_req == 2u) { composer_reset_editors(&me); lending = 0; race_begin(); songs = 0; tries_total = races = 0; }
            keep.ver = 1;
            learned(ed);
            for (i = 0; i < 2u; i++) keep.ed[i] = keep.star[i] = ed[i];
            keep.songs = songs;
            keep.entropy = entropy ^ fm1_ticks();
            keep.space = (uint16_t)mix_space;
            keep.depth = (uint8_t)(lending ? lent_depth : rsi_depth);
            keep.style = (uint8_t)style_want;
            bad = settings_save(&keep, sizeof keep);
            say(bad ? "Not saved" : save_req == 2u ? "Editors forgotten" : "Editors saved", "");
            save_req = 0;
            if (saved_play) song_go();
        }

        /* the song: a try or two, then the next version when its section comes */
        st = play_step;
        sec = play_section;
        if (playing && sec && sec != last_sec) {
            last_sec = sec;
            if (playing_kept) {}
            else if (next_ready) { take_over(); dirty = 15; again = 0; }
            else if (made > cur) { next_version(); dirty |= 7u; again = 0; }
            else again = 1;
            sound_keys();
        }
        budget = TRIES_PER_SECTION * (st + 1u) / 56u;
        if (again || budget > TRIES_PER_SECTION) budget = TRIES_PER_SECTION;
        if (playing && !playing_kept && sec == last_sec && !next_ready) {
            uint32_t last = song_last(&bnow), role;
            if ((cur < last || endless) && made == cur) {
                if (!ran && (role = song_version(cur)) != 0u) {   /* past its end the judge now and then wants another sound */
                    bnow = brief;
                    say("Now learning ", TARGET[brief.target[role - 1u]].name);
                    dirty |= 4u;
                }
                if (ran < budget) { rsi_try(); ran++; }
                /* the next version, always after the same number of tries, or a song's code would not give the song
                 * again; if there was no time for them all, this version goes round once more */
                if (ran >= TRIES_PER_SECTION && st >= 56u && st < 61u) {
                    made = cur + 1u;
                    snapshot(made);
                    vers_twin = twin.v;
                    tries_at = ran;
                    show_make(&shw, heard(made), &bnow, 1);
                    play_push(&shw);
                }
            } else if (cur >= last && !endless && st >= 56u && st < 61u) {
                song_save();
                put_ran = ran;
                write_song();
                show_make(&shw, &v_next, &bnext, 1);
                play_push(&shw);
                next_ready = 1;
            }
        }

        /* lights: the lead's notes on the keys, the beat on PLAY */
        for (i = 0; i < NVOX; i++)
            if (vox[i].on && (i < 2u || i >= KEYV0) && (vox[i].left != 1u)) {
                int32_t k = (int32_t)vox[i].note - 53 - 12 * (i < 2u ? 0 : oct - (int32_t)key_part);
                if (i < 2u && k < 0) k += 12;
                if (k >= 0 && k < 27) lit |= 1u << k;
            }
        for (i = 0; i < 27u; i++) fm1_led_key(KEY_LED(i), lit >> i & 1u);
        fm1_led_key(BTN_PLAY, playing && (st & 3u) == 0u);
        fm1_led_key(BTN_SEQ, hear_twin != 0u);
        fm1_led_key(BTN_FX, judge_open != 0u);
        fm1_led_key(BTN_REC, playing_kept != 0u);
        fm1_led_key(BTN_EDIT, page != 0u);
        fm1_led_key(BTN_ARP, endless != 0u);
        fm1_led_key_glow(BTN_OCT_UP, 1);
        fm1_live_tick(fm1_ms, (uint16_t)fm1_in.buttons, fm1_in.notes, (int8_t)oct, g_master_7bit, lit, 0,
                      (uint16_t)((playing && (st & 3u) == 0u) << BTN_PLAY | (hear_twin != 0u) << BTN_SEQ | (judge_open != 0u) << BTN_FX), 1u << BTN_OCT_UP, &full, &where);
        if (full) dirty = 15;
        if (where) say(STYLE[heard_brief()->style].name, ", RSI-1");

        /* the screen: only what changed */
        if (playing && st != was_playing) {     /* a dot a 16th round the ring that sounds */
            int32_t x, y;
            was_playing = st;
            polar(st * 64u + 16u, (R0 + (int32_t)ring_top() * RW + 5) * 8, &x, &y);
            if (!page && !(dirty & 1u)) lcd_fill((uint32_t)clampi(x, 0, 237), (uint32_t)(DISC_Y + clampi(y, 0, 173)), 2, 2, C_WHITE);
        }
        if (dirty & 16u) { dirty &= ~16u; lcd_fill(0, 0, 240, 218, C_BG); }
        else if (page) { if (dirty & 1u) draw_page(); dirty = 0; if (toast_on && fm1_ms - toast_ms > 1800u) draw_foot(); }
        else if (dirty & 1u) { dirty &= ~1u; draw_disc(); }
        else if (dirty & 2u) { dirty &= ~2u; draw_head(); }
        else if (dirty & 4u || (races != races_seen && fm1_ms - t_score > 300u)) { dirty &= ~4u; t_score = fm1_ms; draw_scores(); if (races != races_seen) dirty |= 8u; races_seen = races; }
        else if (dirty & 8u) { dirty &= ~8u; draw_race(); if (!toast_on) draw_foot(); }
        else if (toast_on && fm1_ms - toast_ms > 1800u) draw_foot();
    }
}
