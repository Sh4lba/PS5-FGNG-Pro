/* dataonly.h - a game version NG knows by its data only: recognised, then left exactly as it is.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * NG's work in a game needs places in the game's code: the import stubs it checks, the padding its blobs go to, the
 * constants of the memory budget, the writes of the frame step. For a version whose code nobody could read (its pages
 * are execute-only on a retail console) none of them is known, and writing there would change the game's protections.
 * Such a profile has data_only.text_end set (common/ng_game.h) and nothing else but a few words of the game's relocated
 * data, enough to tell the version. The loader then reads those words, says what it found, and stops.
 *
 * The guard is asked by every call that touches the game's memory (loader/inject.c os_*): with it set for a process, no
 * write goes into it by any way, and a read goes only to the profile's own words, only by the system's debugger call.
 * So a mistake elsewhere in the loader can neither read the game's code nor write anything.
 */
#ifndef NG_LOADER_DATAONLY_H
#define NG_LOADER_DATAONLY_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

#include "../common/ng_game.h"

#define NG_DATA_WORD_BYTES 8u
#define NG_PROT_READ 1
#define NG_PROT_EXEC 4

/* the process nothing may be written into. base = 0: its place is not known yet, nothing may be read either */
struct ng_dataonly_guard {
    pid_t pid;
    uint64_t base;
    const struct ng_game *game;
};

enum ng_dataonly_answer {
    NG_DATA_SAME,   /* every word is as this version has it */
    NG_DATA_OTHER,  /* the words were read and at least one is not this version's */
    NG_DATA_UNREAD, /* a word could not be read, or is still 0 (not relocated yet) */
};

typedef int (*ng_dataonly_rd)(pid_t pid, uint64_t at, void *buf, size_t n);

static inline int ng_dataonly(const struct ng_game *game)
{
    return game && game->data_only.text_end != 0;
}

static inline int ng_dataonly_held(const struct ng_dataonly_guard *g, pid_t pid)
{
    return g->pid > 0 && pid == g->pid && ng_dataonly(g->game);
}

/* 1 = this read may go: another process, or bytes of one of the profile's words, none of them in the game's code */
static inline int ng_dataonly_may_read(const struct ng_dataonly_guard *g, pid_t pid, uint64_t at, size_t n)
{
    if (!ng_dataonly_held(g, pid))
        return 1;
    if (!g->base || !n || n > NG_DATA_WORD_BYTES || at < g->base)
        return 0;
    const uint64_t off = at - g->base;
    if (off < g->game->data_only.text_end)
        return 0;
    for (unsigned i = 0; i < NG_DATA_WORDS && g->game->data_only.word[i].at; i++) {
        const uint64_t word = g->game->data_only.word[i].at;
        if (off >= word && off + n <= word + NG_DATA_WORD_BYTES)
            return 1;
    }
    return 0;
}

static inline int ng_dataonly_may_write(const struct ng_dataonly_guard *g, pid_t pid)
{
    return !ng_dataonly_held(g, pid);
}

/* the version by its data: each word holds the address the profile says, from where the game is loaded */
static inline enum ng_dataonly_answer ng_dataonly_check(const struct ng_game *game, pid_t pid, uint64_t base, ng_dataonly_rd rd)
{
    int other = 0, words = 0;
    for (unsigned i = 0; i < NG_DATA_WORDS && game->data_only.word[i].at; i++, words++) {
        uint64_t now = 0;
        if (rd(pid, base + game->data_only.word[i].at, &now, sizeof now) != 0 || !now)
            return NG_DATA_UNREAD;
        other |= now != base + game->data_only.word[i].names;
    }
    return !words ? NG_DATA_UNREAD : other ? NG_DATA_OTHER : NG_DATA_SAME;
}

/* the sentence for the player, the status file and the black box (loader/inject.h: 160 bytes). prot: the protection the
 * system lists for the game's code, -1 = not known */
static inline void ng_dataonly_why(char *out, size_t cap, const struct ng_game *game, enum ng_dataonly_answer answer, int prot)
{
    if (answer == NG_DATA_OTHER)
        snprintf(out, cap, "%s is running, but its data is not version %s's: nothing was written", game->title_id, game->version);
    else if (answer == NG_DATA_UNREAD)
        snprintf(out, cap, "%s is running, its version could not be told from its data in time: nothing was written", game->title_id);
    else if (prot >= 0 && (prot & (NG_PROT_READ | NG_PROT_EXEC)) == NG_PROT_EXEC)
        snprintf(out, cap, "%s %s found, its code is execute-only (prot %#x) and stays as it is: no frame generation in it",
                 game->title_id, game->version, (unsigned)prot);
    else
        snprintf(out, cap, "%s %s found, NG does not know its code (prot %d): no frame generation in it, nothing written",
                 game->title_id, game->version, prot);
}

#endif
