/* arranque.c - how the prototype starts as an application of its own (PROTOTIPO_APP), in place of the payload SDK's crt1.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * After tooling/native/app_crt.cpp of ps5-native-app-boilerplate, Copyright (C) 2026 BlackBearReloaded, GPL-3.0-or-later.
 * The system has loaded and linked the libraries already; the prototype is C and has no constructors to run.
 */
#include <stdint.h>
#include <stdlib.h>

void _init_env(void *parameters);
int main(void);

/* the linker and the converter name these two in the application's table (DT_INIT, DT_FINI) */
void _init(void);
void _fini(void);
void _init(void) {}
void _fini(void) {}

__attribute__((noreturn, visibility("default"))) void _start(void *parameters, void (*loader_teardown)(void))
{
    _init_env(parameters);
    if (loader_teardown)
        (void)atexit(loader_teardown);
    exit(main());
}
