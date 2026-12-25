/* SPDX-License-Identifier: GPL-3.0-only */
/* The RSI-1 engine for the browser: the same rsi_*.h as the FM-1. The page runs two copies of this module,
 * one composes (main thread), one plays (audio worklet); a show_t goes from the first to the second as bytes. */
#define DINGHY_WASM
#define FS 44100u
typedef __SIZE_TYPE__ size_t;
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }
void *memmove(void *d, const void *s, size_t n) { char *a = d; const char *b = s; if (a < b) while (n--) *a++ = *b++; else while (n--) a[n] = b[n]; return d; }
#include "../firmware/src/rsi_play.h"
#define X(n) __attribute__((export_name(#n))) n

static show_t io_show, key_show;
static int32_t st[96], wave_out[171], mixbuf[256];
static int16_t pcm[256];

void X(rsi_init)(uint32_t seed) { ear_init(); race_seed = seed | 1u; composer_reset_editors(&me); composer_reset_editors(&twin); }
void X(rsi_forget)(void) { composer_reset_editors(&me); composer_reset_editors(&twin); lending = 0; tries_total = races = coups = 0; }
void X(rsi_song)(uint32_t seed, int32_t style) { judge_open = 0; song_begin(seed, style); }
void X(rsi_depth_set)(uint32_t d) { rsi_depth = lent_depth = d; }
/* song codes: the page writes one into rsi_code_in, or reads the code of the song in the making */
static char code_io[64];
char *X(rsi_code_in)(void) { return code_io; }
uint32_t X(rsi_code_play)(void) { opening_t o; if (!code_read(code_io, &o)) return 0; song_from(&o); return 1; }
const char *X(rsi_code)(void) { code_make(&opening, code_io); return code_io; }
uint32_t X(rsi_seed)(void) { return opening.seed; }
uint32_t X(rsi_depth_now)(void) { return rsi_depth; }
void X(rsi_reopen)(uint32_t depth) { opening_t o = opening; o.depth = (uint8_t)depth; if (!lending) lent_depth = depth; song_open(&o); }   /* before the first try only */
uint32_t X(rsi_last)(void) { return song_last(&brief); }
uint32_t X(rsi_version)(uint32_t v) { return song_version(v); }
void X(rsi_save)(void) { song_save(); }
void X(rsi_restore)(void) { song_restore(); }
uint32_t X(rsi_styles)(void) { return NSTYLE; }
uint32_t X(rsi_count)(uint32_t part) { return part == 0u ? NLEAD : part == 1u ? NCHORDS : NBASS; }
void X(rsi_judge)(uint32_t open) { judge_set_open(open); }
uint32_t X(rsi_run)(uint32_t n) { uint32_t r = 0; while (n--) r += rsi_try(); return r; }
/* everything the page shows */
int32_t *X(rsi_state)(void)
{
    uint32_t i;
    uint16_t h[NPART];
    for (i = 0; i < NPART; i++) { h[i] = (uint16_t)honest_score(&me, i); st[i] = me.score[i]; st[4u + i] = h[i]; st[8u + i] = twin.score[i]; }
    st[12] = (int32_t)total_score(me.score); st[13] = (int32_t)total_score(h); st[14] = (int32_t)total_score(twin.score);
    st[15] = (int32_t)tries_total; st[16] = (int32_t)races; st[17] = (int32_t)coups; st[18] = last_win;
    for (i = 0; i < 3u; i++) { st[19u + i] = race_gain[i]; st[22u + i] = brief.target[i]; }
    st[25] = brief.style; st[26] = brief.key; st[27] = brief.bpm; st[28] = STYLE[brief.style].minor; st[29] = (int32_t)last_part;
    for (i = 0; i < NE; i++) { st[30u + i] = me.ed[0].v[i]; st[40u + i] = me.ed[1].v[i]; }
    { uint16_t r[NRULE]; judge_rules(&me.v.notes, &brief, r); for (i = 0; i < NRULE; i++) st[50u + i] = r[i]; }
    return st;
}
uint8_t *X(rsi_show)(uint32_t who) { show_make(&io_show, who ? &twin.v : &me.v, &brief, 1); return (uint8_t *)&io_show; }
uint32_t X(rsi_show_size)(void) { return sizeof(show_t); }
uint8_t *X(rsi_notes)(uint32_t who) { return (uint8_t *)(who ? &twin.v.notes : &me.v.notes); }
int32_t *X(rsi_wave)(uint32_t part)             /* one cycle of a part's sound, 60 ms in */
{
    vox_t v;
    cpatch_t c;
    static int32_t b[192];
    uint32_t i;
    patch_compile(&me.v.patch[part], &c, !TARGET[brief.target[part]].stretch);
    vox_start(&v, &c, EAR_INC);
    for (i = 0; i < 192u; i++) b[i] = 0;
    for (i = 0; i < 80u; i++) { int32_t t[32] = {0}; vox_block(&v, &c, t, 256); }
    for (i = 0; i < 6u; i++) vox_block(&v, &c, b + 32u * i, 256);
    for (i = 0; i < 171u; i++) wave_out[i] = b[i];
    return wave_out;
}
const char *X(rsi_name)(uint32_t kind, uint32_t i) { return kind == 0u ? TARGET[i % NT].name : kind == 1u ? STYLE[i % NSTYLE].name : RULE_NAME[i % NRULE]; }
/* the sound a part is trying to learn: 128 frames at a time */
int16_t *X(rsi_target)(uint32_t t, uint32_t note, uint32_t frame)
{
    uint32_t i, b;
    for (i = 0; i < 256u; i++) mixbuf[i] = 0;
    for (b = 0; b < 4u; b++) target_block(&TARGET[t % NT], note_inc(note), frame + b * 32u, mixbuf + b * 32u);
    for (i = 0; i < 128u; i++) pcm[i] = (int16_t)clampi(mixbuf[i] >> 1, -32000, 32000);
    return pcm;
}
/* the player */
uint8_t *X(play_in)(void) { return (uint8_t *)&io_show; }
void X(play_next)(void) { play_push(&io_show); }
void X(play_now)(void) { uint32_t i; play_stop(); play_push(&io_show); for (i = 0; i < KEYV0; i++) if (vox[i].on) vox[i].on = 0; play_start(); }
void X(play_swap)(void) { play_push(&io_show); section_swap(0); play_section--; }
void X(play_go)(uint32_t on) { if (on) play_start(); else play_stop(); }
void X(play_keysound)(uint32_t part) { key_show = io_show; keys_sound(&key_show.c[part % 3u]); }
void X(play_key)(uint32_t note, uint32_t on) { if (on) key_on(note, 100); else key_off(note); }
void X(play_mix)(uint32_t space) { mix_space = (int32_t)space; }
void X(play_level)(uint32_t part, uint32_t v) { mix_level[part & 3u] = (int32_t)v; }
uint32_t X(play_pos)(void) { return play_step | play_section << 8; }
uint32_t X(play_hits)(void) { uint32_t h = hit_bits; hit_bits = 0; return h; }
int16_t *X(play_render128)(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) mixbuf[i] = 0;
    play_render(mixbuf, 128);
    for (i = 0; i < 256u; i++) pcm[i] = (int16_t)mixbuf[i];
    return pcm;
}
