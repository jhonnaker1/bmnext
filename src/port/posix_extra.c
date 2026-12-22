/*
 * posix_extra.c - POSIX functions Previous uses that circle-newlib lacks.
 *
 * timegm(): the NeXT's real time clock is set from the Pi's time, and read
 * back, in UTC (timing.c).
 *
 * scandir(), alphasort(): listing folders. Previous's own versions
 * (scandir.c) need dirent's d_reclen, which newlib's doesn't have.
 *
 * utime(), lutimes(), access(), chmod(): file dates, checks and
 * permissions. The dates are set by circle-newlib's utimes()
 * (src/patches/newlib_file_times_patch.diff); everything on the SD card can
 * be read and written (from BMCoco); a file can't be made read only.
 *
 * Only the Pi needs these: the PC test harness (tools/hostsim) has its C
 * library's. On a Mac, the harness needs Paths_GetMacScreenShotDir()
 * instead, which Previous's Mac front end has (gui-osx/paths.m).
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_HOST_LIBC

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <utime.h>

/* circle-newlib's MAX_OPEN_FILES */
#define OPEN_FILES 20

int alphasort(const struct dirent **a, const struct dirent **b)
{
	return strcmp((*a)->d_name, (*b)->d_name);
}

/* Days since 1970-01-01 of a date in the proleptic Gregorian calendar
   (Howard Hinnant's days_from_civil). */
static long days_from_civil(long y, unsigned m, unsigned d)
{
	long era;
	unsigned yoe, doy, doe;
	y -= m <= 2;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = (unsigned) (y - era * 400);
	doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (long) doe - 719468;
}

time_t timegm(struct tm *tm)
{
	long year = tm->tm_year + 1900L + tm->tm_mon / 12;
	int mon = tm->tm_mon % 12;
	if (mon < 0) {
		mon += 12;
		year--;
	}
	return (time_t) days_from_civil(year, (unsigned) mon + 1, 1) * 86400
	       + (time_t) (tm->tm_mday - 1) * 86400 + tm->tm_hour * 3600L
	       + tm->tm_min * 60L + tm->tm_sec;
}

int scandir(const char *dirname, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **))
{
	DIR *dir;
	struct dirent *entry, **list = NULL;
	size_t count = 0, allocated = 0;

	*namelist = NULL;
	dir = opendir(dirname);
	if (dir == NULL)
		return -1;
	while ((entry = readdir(dir)) != NULL) {
		struct dirent *copy;
		if (filter != NULL && !filter(entry))
			continue;
		if (count == allocated) {
			size_t n = allocated ? allocated * 2 : 32;
			struct dirent **bigger = realloc(list, n * sizeof(*list));
			if (bigger == NULL)
				goto fail;
			list = bigger;
			allocated = n;
		}
		copy = malloc(sizeof(*copy));
		if (copy == NULL)
			goto fail;
		memcpy(copy, entry, sizeof(*copy));
		list[count++] = copy;
	}
	closedir(dir);
	if (compare != NULL && count > 1)
		qsort(list, count, sizeof(*list),
		      (int (*)(const void *, const void *)) compare);
	*namelist = list;
	return (int) count;

fail:
	closedir(dir);
	while (count > 0)
		free(list[--count]);
	free(list);
	errno = ENOMEM;
	return -1;
}

/* An NFS client may set the date of a file still open here. FatFs dates a
   file that was written to when it is closed, which would undo it, unless
   it is synced first. */
static void sync_open_files(void)
{
	int fd;
	for (fd = 3; fd < 3 + OPEN_FILES; fd++)
		fsync(fd);
}

int utime(const char *path, const struct utimbuf *times)
{
	struct timeval tv[2];
	sync_open_files();
	if (times == NULL)
		return utimes(path, NULL);
	tv[0].tv_sec = times->actime;
	tv[1].tv_sec = times->modtime;
	tv[0].tv_usec = tv[1].tv_usec = 0;
	return utimes(path, tv);
}

int access(const char *path, int mode)
{
	struct stat st;
	(void) mode;
	return stat(path, &st);
}

int chmod(const char *path, mode_t mode)
{
	(void) path;
	(void) mode;
	errno = ENOSYS;
	return -1;
}

/* The NeXT's network (SLiRP, Previous's NFS server). An NFS client sets a
   file's times with lutimes(): FAT has no links, so it is utimes(). SLiRP's
   terminal redirections (chown(), getuid(), execvp()), which BMNeXT doesn't
   use, fail. */
int lutimes(const char *path, const struct timeval times[2])
{
	sync_open_files();
	return utimes(path, times);
}

int chown(const char *path, uid_t owner, gid_t group)
{
	(void) path;
	(void) owner;
	(void) group;
	errno = ENOSYS;
	return -1;
}

uid_t getuid(void)
{
	return 0;
}

int execvp(const char *file, char *const argv[])
{
	(void) file;
	(void) argv;
	errno = ENOSYS;
	return -1;
}

/* newlib for Circle declares inet_ntoa() (<arpa/inet.h>) but hasn't one. */
char *inet_ntoa(struct in_addr in)
{
	static char text[16];
	const unsigned char *b = (const unsigned char *) &in.s_addr;
	snprintf(text, sizeof text, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
	return text;
}

#elif defined(__APPLE__)

/* Screenshots go to the folder Previous runs in (paths.c, when this is NULL). */
char *Paths_GetMacScreenShotDir(void);
char *Paths_GetMacScreenShotDir(void)
{
	return NULL;
}

#endif /* BMNEXT_HOST_LIBC */

/* tmpfile(), for Previous (previous_prefix.h): its settings are saved by
   copying previous.cfg through a temporary file (cfgopts.c). newlib's
   tmpfile() makes one in /tmp, which the SD card hasn't ("Not a
   directory": nothing after the first section was saved), and deletes
   it while it is open, which FatFs, without file locking, doesn't stand.
   The file is in memory instead, on the PC too, so the test harness saves
   the same way: settings files are a few kilobytes. */
#include <stdio.h>

FILE *bmnext_tmpfile(void)
{
	return fmemopen(NULL, 256 * 1024, "w+");
}
