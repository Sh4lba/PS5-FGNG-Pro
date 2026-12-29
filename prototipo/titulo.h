/* titulo.h - the title of a game in the record the system gives of a process.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The record's layout differs between firmwares (loader/inject.c find_game), so the title is looked for at every place.
 */
#ifndef PROTOTIPO_TITULO_H
#define PROTOTIPO_TITULO_H

#include <stddef.h>
#include <string.h>

#define TITULO_LETRAS 9u /* PPSA01547 */
#define TITULO_BYTES  (TITULO_LETRAS + 1u)

/* 1 = a PS5 or PS4 game's title is in the record: it is put into title. 0 = none, and title is empty */
static inline int titulo_de(const void *record, size_t bytes, char title[TITULO_BYTES])
{
    const char *const text = record;
    title[0] = 0;
    for (size_t at = 0; at + TITULO_LETRAS <= bytes; at++) {
        if (memcmp(text + at, "PPSA", 4) != 0 && memcmp(text + at, "CUSA", 4) != 0)
            continue;
        size_t digits = 4;
        while (digits < TITULO_LETRAS && text[at + digits] >= '0' && text[at + digits] <= '9')
            digits++;
        if (digits < TITULO_LETRAS)
            continue;
        memcpy(title, text + at, TITULO_LETRAS);
        title[TITULO_LETRAS] = 0;
        return 1;
    }
    return 0;
}

#endif
