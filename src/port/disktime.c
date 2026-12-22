/*
 * disktime.c - how long the NeXT waits for its disks, for the log.
 *
 * Previous reads and writes the NeXT's disk images a block at a time, on
 * the emulator's core: the whole machine waits for the SD card (or USB
 * stick) each time. scsi.c, mo.c and floppy.c are compiled with
 * File_Read() and File_Write() named as the functions here (previous.mk,
 * PREVIOUS_DISK_CFLAGS), which time Previous's own.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/types.h>

#include "file.h"

#include "../host.h"
#include "bmnext.h"

/* A wait this long is counted, and one of DISK_REPORT logged by itself,
   next to what the NeXT was doing then. */
#define DISK_SLOW   0.050
#define DISK_REPORT 0.250

static struct disk_times {
	unsigned count, slow;
	unsigned long long bytes;
	double total, longest;
} times[2]; /* reads, writes */

static void add(int write, uint32_t size, off_t offset, double start)
{
	struct disk_times *t = &times[write];
	double took = host_time() - start;
	t->count++;
	t->bytes += size;
	t->total += took;
	if (took > t->longest)
		t->longest = took;
	if (took >= DISK_SLOW)
		t->slow++;
	if (took >= DISK_REPORT)
		printf("BMNeXT: disk: a %s of %u bytes at %lld took %d ms\n",
		       write ? "write" : "read", (unsigned) size, (long long) offset,
		       (int) (took * 1000.0 + 0.5));
}

bool bmnext_disk_read(uint8_t *data, uint32_t size, off_t offset, FILE *fp)
{
	double start = host_time();
	bool ok = File_Read(data, size, offset, fp);
	add(0, size, offset, start);
	return ok;
}

bool bmnext_disk_write(uint8_t *data, uint32_t size, off_t offset, FILE *fp)
{
	double start = host_time();
	bool ok = File_Write(data, size, offset, fp);
	add(1, size, offset, start);
	return ok;
}

/* The log's disk line, for what was read and written since the last one;
   none if nothing was. */
void bmnext_disk_report(void)
{
	static const char *const names[2] = { "reads", "writes" };
	char text[200];
	int i, n;
	if (times[0].count == 0 && times[1].count == 0)
		return;
	n = snprintf(text, sizeof text, "BMNeXT: disk:");
	for (i = 0; i < 2; i++) {
		struct disk_times *t = &times[i];
		n += snprintf(text + n, sizeof text - n,
		              "%s %u %s %llu KB %d ms (longest %.1f ms, %u over %d ms)",
		              i ? "," : "", t->count, names[i], t->bytes / 1024,
		              (int) (t->total * 1000.0 + 0.5), t->longest * 1000.0,
		              t->slow, (int) (DISK_SLOW * 1000.0 + 0.5));
		*t = (struct disk_times) { 0 };
		if (n >= (int) sizeof text)
			break;
	}
	printf("%s\n", text);
}
