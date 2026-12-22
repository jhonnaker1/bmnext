/*
 * diskcache.c - the NeXT's disk images, read and written in big pieces.
 *
 * Previous reads and writes the NeXT's disk images a block of 512 bytes at
 * a time, on the emulator's core: the whole machine waits for the SD card
 * (or USB stick) each time. A card takes 2 to 3 ms to write one block and
 * not much more for many in a row, so OPENSTEP saving a megabyte stopped
 * the NeXT for seconds.
 *
 * scsi.c, mo.c and floppy.c are compiled with File_Read(), File_Write()
 * and File_Close() named as the functions here (previous.mk,
 * PREVIOUS_DISK_CFLAGS):
 *
 * - Writes that follow one another are gathered, up to WRITE_SIZE, and
 *   written together: when the next one is elsewhere, when the buffer is
 *   full, when what is in it is to be read, when it is WRITE_DELAY old
 *   (bmnext_disk_tick()), and before the files are synced (once a second,
 *   and before the Pi is switched off or restarted), the menu opens or the
 *   disk is ejected (bmnext_disk_flush()). There is one buffer, so the
 *   writes reach the card in the order the NeXT made them.
 * - A read fetches FETCH_MIN at first, and twice as much each time the
 *   NeXT reads on past what was fetched, up to READ_SIZE.
 *
 * The images are read and written with read() and write(): newlib's
 * fread() goes through the FILE's buffer of 512 bytes. So nothing else may
 * use the FILE between its File_Open() and File_Close().
 *
 * How long the NeXT waited for its disks is noted for the log.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "file.h"

#include "../host.h"
#include "bmnext.h"

#define SECTOR      512
#define WRITE_SIZE  (64 * 1024)
#define WRITE_DELAY 0.100
#define READ_SIZE   (64 * 1024)
#define FETCH_MIN   (8 * 1024)
#define READERS     4

/* A wait this long is counted, and one of DISK_REPORT logged by itself,
   next to what the NeXT was doing then. */
#define DISK_SLOW   0.050
#define DISK_REPORT 0.250

/* What was written and isn't on the card yet: LENGTH bytes at START. */
static struct {
	FILE *fp;
	off_t start;
	uint32_t length;
	double since;
	uint8_t data[WRITE_SIZE] __attribute__((aligned(64)));
} pending;

/* What was read ahead: LENGTH bytes at START; the last fetch was of FETCH. */
static struct reader {
	FILE *fp;
	off_t start;
	uint32_t length, fetch;
	unsigned used;
	uint8_t data[READ_SIZE] __attribute__((aligned(64)));
} readers[READERS];
static unsigned use_count;

/* ---- For the log ------------------------------------------------------------ */

static struct disk_times {
	unsigned count, pieces, slow;
	unsigned long long bytes;
	double total, longest;
} times[2]; /* reads, writes */

/* The NeXT waited since START, for PIECES reads or writes on the card. */
static void waited(int write, unsigned pieces, off_t offset, double start)
{
	struct disk_times *t = &times[write];
	double took = host_time() - start;
	t->pieces += pieces;
	t->total += took;
	if (took > t->longest)
		t->longest = took;
	if (took >= DISK_SLOW)
		t->slow++;
	if (took >= DISK_REPORT)
		printf("BMNeXT: disk: a %s at %lld took %d ms\n", write ? "write" : "read",
		       (long long) offset, (int) (took * 1000.0 + 0.5));
}

/* The log's disk line, for what was read and written since the last one;
   none if nothing was. */
void bmnext_disk_report(void)
{
	static const char *const names[2] = { "reads", "writes" };
	char text[260];
	int i, n;
	if (times[0].count == 0 && times[1].count == 0 && times[1].pieces == 0)
		return;
	n = snprintf(text, sizeof text, "BMNeXT: disk:");
	for (i = 0; i < 2; i++) {
		struct disk_times *t = &times[i];
		if (n < (int) sizeof text)
			n += snprintf(text + n, sizeof text - n,
			              "%s %u %s %llu KB in %u pieces %d ms (longest %.1f ms, %u over %d ms)",
			              i ? "," : "", t->count, names[i], t->bytes / 1024, t->pieces,
			              (int) (t->total * 1000.0 + 0.5), t->longest * 1000.0,
			              t->slow, (int) (DISK_SLOW * 1000.0 + 0.5));
		*t = (struct disk_times) { 0 };
	}
	printf("%s\n", text);
}

/* ---- The images ------------------------------------------------------------- */

/* Reads up to SIZE bytes (fewer at the image's end). Returns how many, or
   -1 on an error. */
static int image_read(FILE *fp, off_t offset, uint8_t *data, uint32_t size)
{
	int fd = fileno(fp);
	uint32_t done = 0;
	if (lseek(fd, offset, SEEK_SET) != offset)
		return -1;
	while (done < size) {
		ssize_t n = read(fd, data + done, size - done);
		if (n < 0)
			return -1;
		if (n == 0)
			break;
		done += n;
	}
	return (int) done;
}

static bool image_write(FILE *fp, off_t offset, const uint8_t *data, uint32_t size)
{
	int fd = fileno(fp);
	uint32_t done = 0;
	if (lseek(fd, offset, SEEK_SET) != offset)
		return false;
	while (done < size) {
		ssize_t n = write(fd, data + done, size - done);
		if (n <= 0)
			return false;
		done += n;
	}
	return true;
}

static bool overlap(off_t a, uint32_t a_length, off_t b, uint32_t b_length)
{
	return a < b + (off_t) b_length && b < a + (off_t) a_length;
}

/* ---- Writing ---------------------------------------------------------------- */

/* Puts what was written on the card (in the file: sync_files() in
   platform.c then syncs that). */
bool bmnext_disk_flush(void)
{
	double start;
	bool ok;
	if (pending.length == 0)
		return true;
	start = host_time();
	ok = image_write(pending.fp, pending.start, pending.data, pending.length);
	if (!ok)
		printf("BMNeXT: disk: writing %u bytes at %lld failed: %s\n",
		       (unsigned) pending.length, (long long) pending.start, strerror(errno));
	waited(1, 1, pending.start, start);
	pending.length = 0;
	pending.fp = NULL;
	return ok;
}

/* 200 times a second (bmnext_tick()). */
void bmnext_disk_tick(void)
{
	if (pending.length > 0 && host_time() - pending.since >= WRITE_DELAY)
		bmnext_disk_flush();
}

bool bmnext_disk_write(uint8_t *data, uint32_t size, off_t offset, FILE *fp)
{
	bool ok = true;
	int i;
	if (!fp || !data)
		return false;
	times[1].count++;
	times[1].bytes += size;

	/* What was read ahead has to stay what the image holds. */
	for (i = 0; i < READERS; i++) {
		struct reader *r = &readers[i];
		off_t from, to;
		if (r->length == 0 || r->fp != fp || !overlap(r->start, r->length, offset, size))
			continue;
		from = offset > r->start ? offset : r->start;
		to = offset + size < r->start + r->length ? offset + size : r->start + r->length;
		memcpy(r->data + (from - r->start), data + (from - offset), to - from);
	}

	/* Anything but the next bytes after those waiting, or some of them again. */
	if (pending.length > 0 &&
	    (pending.fp != fp || offset < pending.start ||
	     offset > pending.start + (off_t) pending.length ||
	     offset + size > pending.start + WRITE_SIZE))
		ok = bmnext_disk_flush();
	if (size > WRITE_SIZE) {
		double start = host_time();
		ok = image_write(fp, offset, data, size) && ok;
		waited(1, 1, offset, start);
		return ok;
	}
	if (pending.length == 0) {
		pending.fp = fp;
		pending.start = offset;
		pending.since = host_time();
	}
	memcpy(pending.data + (offset - pending.start), data, size);
	if (offset + size > pending.start + pending.length)
		pending.length = offset + size - pending.start;
	if (pending.length == WRITE_SIZE)
		ok = bmnext_disk_flush() && ok;
	return ok;
}

/* ---- Reading ---------------------------------------------------------------- */

bool bmnext_disk_read(uint8_t *data, uint32_t size, off_t offset, FILE *fp)
{
	struct reader *r = NULL;
	uint32_t fetch = FETCH_MIN, want;
	off_t start;
	double begin;
	int i, n;
	if (!fp || !data)
		return false;
	times[0].count++;
	times[0].bytes += size;

	for (i = 0; i < READERS; i++) {
		struct reader *c = &readers[i];
		if (c->fp != fp || c->length == 0)
			continue;
		if (offset >= c->start && offset + size <= c->start + c->length) {
			memcpy(data, c->data + (offset - c->start), size);
			c->used = ++use_count;
			return true;
		}
		/* Reading on past its end: more this time, in its place. */
		if (offset > c->start && offset <= c->start + (off_t) c->length) {
			r = c;
			fetch = c->fetch * 2 <= READ_SIZE ? c->fetch * 2 : READ_SIZE;
		}
	}
	if (r == NULL) {
		r = &readers[0];
		for (i = 1; i < READERS; i++)
			if (readers[i].used < r->used)
				r = &readers[i];
	}

	begin = host_time();
	start = offset - offset % SECTOR;
	want = (uint32_t) (offset - start) + size;
	if (want > fetch)
		fetch = (want + SECTOR - 1) / SECTOR * SECTOR;
	if (pending.length > 0 &&
	    (pending.fp != fp || overlap(pending.start, pending.length, start, fetch)))
		bmnext_disk_flush();
	if (fetch > READ_SIZE) {
		n = image_read(fp, offset, data, size);
		waited(0, 1, offset, begin);
		return n == (int) size;
	}
	r->length = 0;
	n = image_read(fp, start, r->data, fetch);
	waited(0, 1, offset, begin);
	if (n < (int) want) {
		printf("BMNeXT: disk: reading %u bytes at %lld failed\n", (unsigned) size,
		       (long long) offset);
		return false;
	}
	r->fp = fp;
	r->start = start;
	r->length = n;
	r->fetch = fetch;
	r->used = ++use_count;
	memcpy(data, r->data + (offset - start), size);
	return true;
}

/* ---- Both -------------------------------------------------------------------- */

/* Forgets what was read ahead: the image may have been changed by others
   (the web UI, the NeXT's NFS). */
void bmnext_disk_forget(void)
{
	int i;
	for (i = 0; i < READERS; i++) {
		readers[i].length = 0;
		readers[i].used = 0;
	}
}

FILE *bmnext_disk_close(FILE *fp)
{
	if (pending.length > 0 && pending.fp == fp)
		bmnext_disk_flush();
	bmnext_disk_forget();
	return File_Close(fp);
}
