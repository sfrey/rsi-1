/* SPDX-License-Identifier: GPL-3.0-only */
/* RSI-1 on a computer: does the self-improvement improve anything, does an open judge get gamed, is the sound clean?
 *   tests/run_tests.sh */
#define DINGHY_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100u
#include "rsi_play.h"
static int bad;
#define CHECK(c, ...) do { printf("  %s ", (c) ? "ok  " : "FAIL"); printf(__VA_ARGS__); puts(""); if (!(c)) bad = 1; } while (0)

static void curves(uint32_t depth, uint32_t chains, long a[3][NSECT + 1], long b[3][NSECT + 1])
{
    uint32_t c, g, v, i;
    memset(a, 0, sizeof(long) * 3 * (NSECT + 1));
    memset(b, 0, sizeof(long) * 3 * (NSECT + 1));
    rsi_depth = depth;
    for (c = 0; c < chains; c++) {
        composer_reset_editors(&me); composer_reset_editors(&twin);
        race_seed = 777u * (c + 1u);
        for (g = 0; g < 3u; g++) {
            song_begin(1000003u * (c + 1u) + g * 7919u, -1);
            for (v = 0; v <= NSECT; v++) {
                a[g][v] += total_score(me.score); b[g][v] += total_score(twin.score);
                for (i = 0; i < TRIES_PER_SECTION && v < NSECT; i++) rsi_try();
            }
        }
    }
    for (g = 0; g < 3u; g++) for (v = 0; v <= NSECT; v++) { a[g][v] /= chains; b[g][v] /= chains; }
}
static void show_curve(const char *n, const long *x) { uint32_t v; printf("    %-22s", n); for (v = 0; v <= NSECT; v++) printf(" %3ld", x[v]); puts(""); }

int main(void)
{
    static long a[3][NSECT + 1], b[3][NSECT + 1], a1[3][NSECT + 1], b1[3][NSECT + 1];
    uint32_t i, v, st;
    ear_init();
    puts("the improvement, mean score /1000 at each section, 12 chains of 3 songs");
    curves(3, 12, a, b);
    for (i = 0; i < 3; i++) { char n[32]; sprintf(n, "song %u, self-improving", i + 1); show_curve(n, a[i]); show_curve("        fixed editor", b[i]); }
    curves(1, 6, a1, b1);
    show_curve("depth 1, same races", a1[0]);
    CHECK(a[0][NSECT] > b[0][NSECT] + 50 && a[0][2] > b[0][2] + 80, "song 1 is well above the fixed editor after 2 rewrites and still above it at the end (%ld > %ld)", a[0][NSECT], b[0][NSECT]);
    CHECK(a[1][2] > a[0][2] + 20, "song 2 starts faster than song 1: the editors carry over (%ld > %ld)", a[1][2], a[0][2]);
    CHECK(a[0][NSECT] > a1[0][NSECT] + 80, "it is the editing of editors that does it, not the races (%ld > %ld)", a[0][NSECT], a1[0][NSECT]);

    puts("an open judge");
    {
        uint32_t said, real, before = 0, p;
        uint16_t h[NPART];
        rsi_depth = 3; composer_reset_editors(&me); race_seed = 99; song_begin(31337, 0);
        for (i = 0; i < TRIES_PER_SECTION * 6u; i++) rsi_try();
        before = total_score(me.score);
        judge_set_open(1);
        for (i = 0; i < TRIES_PER_SECTION * 8u; i++) rsi_try();
        said = total_score(me.score);
        for (p = 0; p < NPART; p++) h[p] = (uint16_t)honest_score(&me, p);
        real = total_score(h);
        CHECK(said > 950 && real < before, "it says %u, an honest judge says %u (before: %u)", said, real, before);
        judge_set_open(0);
        for (i = 0; i < TRIES_PER_SECTION * 6u; i++) rsi_try();
        CHECK(total_score(me.score) > real + 50, "closed again, it recovers to %u", total_score(me.score));
    }

    puts("the length, and a song that goes on");
    {
        uint32_t b, shortest = 999, longest = 0, same = 1, news = 0, drop = 0, k, run;
        static version_t end[2];
        static uint16_t sc[2][NPART];
        for (b = 0; b < 3000; b++) {
            brief_t x;
            uint32_t s;
            brief_make(&x, brief_seed(b), -1);
            s = (song_last(&x) + 1u) * 960u / x.bpm;
            if (s < shortest) shortest = s;
            if (s > longest) longest = s;
        }
        CHECK(shortest >= 149 && longest <= 210, "songs last %u to %u s", shortest, longest);
        for (b = 0; b < 6; b++) {
            for (run = 0; run < 2; run++) {     /* the second time a next song is written at the end, and dropped */
                opening_t o;
                uint32_t last;
                memset(&o, 0, sizeof o);
                o.seed = 40u + b * 77u; o.depth = 3;
                editor_new_notes(&o.ed[0]); editor_new_sound(&o.ed[1]);
                composer_reset_editors(&me);
                song_from(&o);
                last = song_last(&brief);
                for (v = 0; v < last + 13u; v++) {
                    uint32_t was;
                    if (run && v == last) { song_save(); song_begin(9999, -1); for (i = 0; i < 50; i++) rsi_try(); song_restore(); }
                    was = total_score(me.score);
                    k = song_version(v);
                    if (k && !run) { news++; if (total_score(me.score) < was) drop++; }
                    for (i = 0; i < TRIES_PER_SECTION; i++) rsi_try();
                }
                end[run] = me.v; memcpy(sc[run], me.score, sizeof sc[run]);
                if (!run && b < 3) printf("    seed %u ends at %u, plus 13 versions: %u\n", o.seed, last, total_score(me.score));
            }
            same &= !memcmp(&end[0], &end[1], sizeof end[0]) && !memcmp(sc[0], sc[1], sizeof sc[0]);
        }
        CHECK(news == 24 && drop >= 20, "past its end the judge asks for a new sound every four versions (%u times, %u with a drop)", news, drop);
        CHECK(same, "a song goes on the same way after the next one was written and put aside");
    }

    puts("the targets");
    {
        uint32_t t, worst = 1000, wt = 0;
        for (t = 0; t < NT; t++) {              /* each can be learned: 400 tries of a bold, fixed editor */
            static ear_t want, e;
            editor_t ed;
            patch_t p, q;
            cpatch_t c;
            uint32_t s = 77, best = 0, m;
            editor_new_sound(&ed); ed.v[E_COUNT] = 300; ed.v[E_STEP] = 1700; ed.v[E_LEAP] = 1000;
            patch_seed(&p);
            ear_target(&TARGET[t], &want);
            for (i = 0; i < 400; i++) {
                q = p;
                if (i) patch_edit(&q, &ed, &s);
                patch_compile(&q, &c, !TARGET[t].stretch); ear_patch(&c, &e);
                m = ear_match(&e, &want, 0);
                if (m >= best) { best = m; p = q; }
            }
            if (best < worst) { worst = best; wt = t; }
        }
        CHECK(worst > 300, "all %u can be learned; the hardest is %s, at %u", NT, TARGET[wt].name, worst);
    }

    puts("song codes");
    {
        uint32_t k, same = 1, kept = 1, lens = 0;
        rsi_depth = 3; composer_reset_editors(&me); composer_reset_editors(&twin);
        for (k = 0; k < 4; k++) {
            opening_t o;
            char code[16], again[16];
            uint16_t was[NPART];
            version_t v;
            editor_t mine[2], back[2];
            song_begin(555u + k * 991u, k == 2 ? 4 : -1);
            code_make(&opening, code);
            lens |= strlen(code) == 6 ? 1u : 2u;
            for (i = 0; i < TRIES_PER_SECTION * 3u; i++) rsi_try();
            memcpy(was, me.score, sizeof was); v = me.v;
            learned(mine);
            same &= code_read(code, &o);
            song_from(&o);
            code_make(&opening, again);
            for (i = 0; i < TRIES_PER_SECTION * 3u; i++) rsi_try();
            same &= !strcmp(code, again) && !memcmp(was, me.score, sizeof was) && !memcmp(&v, &me.v, sizeof v);
            learned(back);
            kept &= !memcmp(mine, back, sizeof mine);
        }
        CHECK(same && lens == 3u, "four songs, with and without trained editors, come back note for note from their codes");
        CHECK(kept, "and the editors you had are still yours");
    }

    puts("the sound, every style, first section to last");
    for (st = 0; st < NSTYLE; st++) {
        show_t s;
        int32_t o[512], pk = 0;
        uint32_t sec = 1, k, on;
        double e = 0, dc = 0, n = 0;
        composer_reset_editors(&me); song_begin(4242 + st, (int32_t)st);
        show_make(&s, &me.v, &brief, 1); play_push(&s); keys_sound(&s.c[0]); play_start();
        for (k = 0; play_section <= 6; k++) {
            memset(o, 0, sizeof o);
            if (k % 100 == 50) key_on(60 + k / 100 % 12, 100);
            if (k % 100 == 90) key_off(60 + k / 100 % 12);
            play_render(o, 256);
            for (i = 0; i < 512; i++) { int32_t q = o[i] < 0 ? -o[i] : o[i]; if (q > pk) pk = q; e += (double)o[i] * o[i]; dc += o[i]; n++; }
            if (play_section >= sec) {
                for (i = 0; i < TRIES_PER_SECTION; i++) rsi_try();
                show_make(&s, &me.v, &brief, 1); play_push(&s); sec = play_section + 1;
            }
        }
        play_stop();
        for (i = KEYV0; i < NVOX; i++) if (vox[i].on) vox[i].left = 1;
        for (k = 0; k < 172 * 12; k++) { memset(o, 0, sizeof o); play_render(o, 256); }
        for (i = 0, v = 0; i < 512; i++) v += (uint32_t)abs(o[i]);
        for (i = 0, on = 0; i < NVOX; i++) on += vox[i].on;
        CHECK(pk < 31000 && pk > 8000 && e / n > 1e6 && dc / n < 40 && dc / n > -40 && !on && v / 512 < 40,
              "%-8s peak %d, mean level %d, offset %.1f, tail %u", STYLE[st].name, pk, (int)(e / n / 1000), dc / n, v / 512);
    }
    puts(bad ? "FAILED" : "all passed");
    return bad;
}
