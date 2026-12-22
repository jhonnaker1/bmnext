/*
 * previous_prefix.h - included before every Previous source file BMNeXT
 * builds (-include, see the Makefile).
 *
 * Some of Previous's files count on <inttypes.h>, <stdbool.h> or <stdio.h>
 * having been included before them, which other builds happen to do; they
 * are included here first, so every file builds on its own. And on the
 * Pi, scandir() and alphasort(), which newlib's <dirent.h> doesn't declare,
 * and timegm(), which its <time.h> doesn't (they are posix_extra.c's).
 * sigsetjmp() (mmu_common.h's TRY) is setjmp() there: newlib only has it
 * for Cygwin and RTEMS, and there are no signals whose mask to leave alone.
 * And tmpfile() for all builds, which is posix_extra.c's too. They are C
 * functions for the C++ files too (the NeXTbus and NeXTdimension).
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_PREVIOUS_PREFIX_H_
#define BMNEXT_PREVIOUS_PREFIX_H_

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef BMNEXT_HOST_LIBC
struct dirent;
int scandir(const char *dirname, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
#include <time.h>
time_t timegm(struct tm *tm);
#include <setjmp.h>
#ifndef sigsetjmp
typedef jmp_buf sigjmp_buf;
#define sigsetjmp(env, savemask) setjmp(env)
#define siglongjmp(env, val) longjmp(env, val)
#endif
#endif

/* Temporary files are in memory (posix_extra.c). */
FILE *bmnext_tmpfile(void);
#define tmpfile() bmnext_tmpfile()

#ifdef __cplusplus
}

/* The C++ files (the NeXTbus and NeXTdimension) log through host_next.c,
   which holds back the lines of the i860 on the helper core for the CPU's
   core to print. */
#define Log_PrintfInt bmnext_log_from_cxx
#endif

#endif /* BMNEXT_PREVIOUS_PREFIX_H_ */
