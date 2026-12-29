/* dataonly_test.c - loader/dataonly.h with the profile of PPSA01547 01.003.000: the version is told from two words of
 * data, no read reaches the game's code or anything else, no write goes in by any way, and the texts fit.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <errno.h>
#include <stdlib.h>

#include "../../loader/access.h"
#include "../../loader/dataonly.h"

static int fails;
#define EXPECT(c) \
    do { \
        if (!(c)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
            fails++; \
        } \
    } while (0)

#define WHY_BYTES 160 /* loader/inject.h ng_launch_result.why */
#define GAME_PID 77
#define OTHER_PID 78
static const uint64_t BASE = 0x400000ull;

static const struct ng_game *game;
static uint64_t words[NG_DATA_WORDS];
static struct ng_dataonly_guard guard;
static unsigned sys_reads, sys_writes, raw_reads, raw_writes, reads_elsewhere;

/* --- the system's calls against a game whose two words are the only readable bytes, each behind the guard the way
 * loader/inject.c has them --- */
static int sys_out(pid_t pid, intptr_t at, void *buf, size_t n)
{
    if (!ng_dataonly_may_read(&guard, pid, (uint64_t)at, n)) {
        errno = EPERM;
        return -1;
    }
    sys_reads++;
    for (unsigned i = 0; i < NG_DATA_WORDS && game->data_only.word[i].at; i++) {
        const uint64_t word = BASE + game->data_only.word[i].at;
        if ((uint64_t)at >= word && (uint64_t)at + n <= word + sizeof words[i]) {
            memcpy(buf, (const uint8_t *)&words[i] + ((uint64_t)at - word), n);
            return 0;
        }
    }
    reads_elsewhere++;
    memset(buf, 0x5a, n);
    return 0;
}

static int sys_in(pid_t pid, const void *buf, intptr_t at, size_t n)
{
    (void)buf, (void)at, (void)n;
    if (!ng_dataonly_may_write(&guard, pid))
        return -1;
    sys_writes++;
    return -1;
}

static int raw_out(pid_t pid, intptr_t at, void *buf, size_t n)
{
    (void)at, (void)buf, (void)n;
    if (ng_dataonly_held(&guard, pid))
        return -1;
    raw_reads++;
    return -1;
}

static int raw_in(pid_t pid, const void *buf, intptr_t at, size_t n)
{
    (void)buf, (void)at, (void)n;
    if (!ng_dataonly_may_write(&guard, pid))
        return -1;
    raw_writes++;
    return -1;
}

static int yes(pid_t pid)
{
    (void)pid;
    return 1;
}

static int no(pid_t pid)
{
    (void)pid;
    return 0;
}

/* stopped, alive, its proc good: the state in which loader/access.h would take the raw way */
static const struct ng_access_os access_os = { sys_out, sys_in, raw_out, raw_in, yes, no, yes };
static struct ng_access acc = { .os = &access_os, .raw_running = 1 };

static int rd(pid_t pid, uint64_t at, void *buf, size_t n)
{
    return ng_access_rd(&acc, pid, at, buf, n);
}

static void game_reset(void)
{
    for (unsigned i = 0; i < NG_DATA_WORDS; i++)
        words[i] = game->data_only.word[i].at ? BASE + game->data_only.word[i].names : 0;
    guard = (struct ng_dataonly_guard){ GAME_PID, BASE, game };
    sys_reads = sys_writes = raw_reads = raw_writes = reads_elsewhere = 0;
}

static const struct ng_game *profile(const char *title, const char *version)
{
    for (unsigned g = 0; g < ng_game_count; g++)
        if (!strcmp(ng_games[g]->title_id, title) && !strcmp(ng_games[g]->version, version))
            return ng_games[g];
    return NULL;
}

static void test_profile(void)
{
    EXPECT(ng_dataonly(game));
    /* nothing of another version is taken over: every place NG would write or patch is 0 */
    EXPECT(!game->register_stub && !game->register_slot && !game->flip_stub && !game->flip_slot && !game->display_bytes);
    EXPECT(!game->pad_lo && !game->pad_hi && !game->shared_at && !game->budget_at[0] && !game->unlock[0].at);
    EXPECT(!game->upscaler_active && !game->live.size_slot && !game->ui_bytes);
    for (unsigned i = 0; i < NG_DATA_WORDS && game->data_only.word[i].at; i++) {
        EXPECT(game->data_only.word[i].at >= game->data_only.text_end);
        EXPECT(game->data_only.word[i].names < game->data_only.text_end);
    }
    /* the version FGNG ships with is not touched by this */
    const struct ng_game *ours = profile("PPSA38500", "01.002.001");
    EXPECT(ours && !ng_dataonly(ours) && ours->register_stub);
    EXPECT(!ng_dataonly(NULL));
    /* one profile a title: the loader picks it by the title alone */
    for (unsigned a = 0; a < ng_game_count; a++)
        for (unsigned b = a + 1; b < ng_game_count; b++)
            EXPECT(strcmp(ng_games[a]->title_id, ng_games[b]->title_id));
}

static void test_version(void)
{
    game_reset();
    EXPECT(ng_dataonly_check(game, GAME_PID, BASE, rd) == NG_DATA_SAME);
    EXPECT(sys_reads && !reads_elsewhere && !raw_reads);
    for (unsigned i = 0; i < NG_DATA_WORDS && game->data_only.word[i].at; i++) {
        game_reset();
        words[i] += 0xa40; /* the other version's functions sit that far away */
        EXPECT(ng_dataonly_check(game, GAME_PID, BASE, rd) == NG_DATA_OTHER);
        words[i] = 0; /* not relocated yet */
        EXPECT(ng_dataonly_check(game, GAME_PID, BASE, rd) == NG_DATA_UNREAD);
    }
    game_reset();
    guard.base = 0; /* where the game is loaded is not known: no read */
    EXPECT(ng_dataonly_check(game, GAME_PID, BASE, rd) == NG_DATA_UNREAD && !sys_reads);
}

static void test_guard(void)
{
    uint8_t buf[0x40] = { 0 };
    static const uint64_t closed[] = { 0, 0x1000, 0x061f8f40, 0x08ec7ff8, 0x08ec8000, 0x0a2a45f0, 0x0a2a4600, 0x0e2d6620, 0x0e6d3fa8 };
    game_reset();
    for (unsigned i = 0; i < sizeof closed / sizeof closed[0]; i++)
        EXPECT(rd(GAME_PID, BASE + closed[i], buf, 8) == -1);
    EXPECT(rd(GAME_PID, BASE - 8, buf, 8) == -1 && rd(GAME_PID, 0, buf, 8) == -1);
    EXPECT(rd(GAME_PID, BASE + 0x0a2a45f8, buf, 16) == -1); /* past the word's end */
    EXPECT(rd(GAME_PID, BASE + 0x0a2a45f4, buf, 8) == -1);  /* before its start */
    EXPECT(!sys_reads && !raw_reads);
    EXPECT(rd(GAME_PID, BASE + 0x0a2a45fc, buf, 4) == 0); /* a part of it */

    /* no write by any way, not even into the two words, with the game held stopped or running */
    static const uint64_t anywhere[] = { 0x1000, 0x08ec8000, 0x0a2a45f8, 0x0e2d6620 };
    for (unsigned i = 0; i < sizeof anywhere / sizeof anywhere[0]; i++)
        EXPECT(ng_access_wr(&acc, rd, GAME_PID, BASE + anywhere[i], buf, 8) == -1);
    EXPECT(!sys_writes && !raw_writes);

    /* another process: as without the guard */
    EXPECT(rd(OTHER_PID, BASE + 0x1000, buf, 8) == 0 && reads_elsewhere);
    EXPECT(ng_access_wr(&acc, rd, OTHER_PID, BASE + 0x1000, buf, 8) == -1 && sys_writes && raw_writes);
    /* a guard for a full profile, or none, holds nothing */
    guard.game = profile("PPSA38500", "01.002.001");
    EXPECT(ng_dataonly_may_write(&guard, GAME_PID) && ng_dataonly_may_read(&guard, GAME_PID, BASE + 0x1000, 64));
    guard = (struct ng_dataonly_guard){ 0 };
    EXPECT(ng_dataonly_may_write(&guard, GAME_PID) && ng_dataonly_may_write(&guard, 0));
}

static void test_texts(void)
{
    static const enum ng_dataonly_answer answers[] = { NG_DATA_SAME, NG_DATA_OTHER, NG_DATA_UNREAD };
    static const int prots[] = { -1, 0, 1, 4, 5, 7 };
    for (unsigned a = 0; a < 3; a++)
        for (unsigned p = 0; p < sizeof prots / sizeof prots[0]; p++) {
            char whole[1024], cut[WHY_BYTES];
            ng_dataonly_why(whole, sizeof whole, game, answers[a], prots[p]);
            ng_dataonly_why(cut, sizeof cut, game, answers[a], prots[p]);
            EXPECT(!strcmp(whole, cut) && strstr(whole, "PPSA01547"));
            EXPECT(!!strstr(whole, "execute-only") == (answers[a] == NG_DATA_SAME && prots[p] == 4));
            EXPECT(strstr(whole, "nothing w") || strstr(whole, "stays as it is"));
        }
}

int main(void)
{
    game = profile("PPSA01547", "01.003.000");
    if (!game) {
        printf("FAIL: no profile for PPSA01547 01.003.000\n");
        return EXIT_FAILURE;
    }
    test_profile();
    test_version();
    test_guard();
    test_texts();
    if (fails)
        printf("dataonly_test: %d failures\n", fails);
    else
        printf("dataonly_test: ok\n");
    return fails ? EXIT_FAILURE : EXIT_SUCCESS;
}
