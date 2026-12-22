/*
 * disk_test.c - src/port/diskcache.c against images read and written
 * directly: the same data read, and the same images at the end, whatever
 * the order of the reads and writes. No ROMs needed.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for
 * the Raspberry Pi. See LICENSE for licensing details.
 */

#include <stdlib.h>

#include "../../src/port/diskcache.c"

#undef tmpfile /* previous_prefix.h: the kernel's */

static double now;
double host_time(void) { return now; }
FILE *File_Close(FILE *fp) { fclose(fp); return NULL; }

static int failed;
static void check(bool ok, const char *what)
{
	printf("%s  disk: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failed++;
}

#define IMAGE (1024 * 1024)
static uint8_t model[2][IMAGE], disk[IMAGE], block[80 * 1024];

static bool same(FILE *fp, const uint8_t *with)
{
	return image_read(fp, 0, disk, IMAGE) == IMAGE && memcmp(disk, with, IMAGE) == 0;
}

static void fill(uint32_t size)
{
	uint32_t i;
	for (i = 0; i < size; i++)
		block[i] = rand();
}

int main(void)
{
	FILE *f[2];
	bool ok = true, ordered = true;
	int i, k;
	uint32_t at;

	srand(1);
	for (i = 0; i < 2; i++) {
		f[i] = tmpfile();
		for (at = 0; at < IMAGE; at++)
			model[i][at] = rand();
		image_write(f[i], 0, model[i], IMAGE);
	}

	/* 128 blocks in a row, as the NeXT writes a file. */
	fill(65536);
	for (at = 0; at < 65536; at += 512)
		bmnext_disk_write(block + at, 512, 4096 + at, f[0]);
	memcpy(model[0] + 4096, block, 65536);
	check(times[1].count == 128 && times[1].pieces == 1 && same(f[0], model[0]),
	      "128 writes in a row are one");

	/* A write waits, but no longer than it may, and is read back meanwhile. */
	fill(512);
	bmnext_disk_write(block, 512, 200 * 512, f[0]);
	bmnext_disk_tick();
	check(!same(f[0], (memcpy(model[0] + 200 * 512, block, 512), model[0])), "a write waits for more");
	check(bmnext_disk_read(disk, 512, 200 * 512, f[0]) && memcmp(disk, block, 512) == 0,
	      "and is read back");
	fill(512);
	bmnext_disk_write(block, 512, 300 * 512, f[0]);
	memcpy(model[0] + 300 * 512, block, 512);
	now += 0.11;
	bmnext_disk_tick();
	check(same(f[0], model[0]), "but not for longer than a tenth of a second");

	/* Elsewhere: the one before goes to the image first. */
	fill(1024);
	bmnext_disk_write(block, 512, 400 * 512, f[0]);
	bmnext_disk_write(block + 512, 512, 500 * 512, f[0]);
	memcpy(model[0] + 400 * 512, block, 512);
	check(same(f[0], model[0]), "writes reach the image in their order");
	memcpy(model[0] + 500 * 512, block + 512, 512);
	bmnext_disk_flush();

	/* Reading on fetches more at a time. */
	bmnext_disk_forget();
	times[0].pieces = 0;
	for (at = 0; at < IMAGE / 2; at += 512)
		ok = ok && bmnext_disk_read(disk, 512, at, f[1]) && memcmp(disk, model[1] + at, 512) == 0;
	check(ok && times[0].pieces <= 12, "1024 reads in a row are 12 or fewer");

	/* The image's end, and past it. */
	check(bmnext_disk_read(disk, 512, IMAGE - 512, f[1]) &&
	      memcmp(disk, model[1] + IMAGE - 512, 512) == 0, "the image's last block");
	check(!bmnext_disk_read(disk, 512, IMAGE, f[1]), "a read past the end fails");
	{
		FILE *ro = fopen("/dev/null", "rb");
		bmnext_disk_write(block, 512, 0, ro);
		check(!bmnext_disk_flush() && bmnext_disk_flush(), "a write that fails is told, once");
		bmnext_disk_close(ro);
	}

	/* Anything, anywhere, on two disks at once. */
	ok = true;
	for (k = 0; k < 200000 && ok; k++) {
		static uint32_t next[2];
		uint32_t size = rand() % 50 == 0 ? 1 + rand() % sizeof block :
		                rand() % 20 == 0 ? 1296 : 512 * (1 + rand() % 3);
		i = rand() % 8 == 0;
		/* Mostly on from the last one, or near it. */
		at = rand() % 4 ? next[i] : rand() % 2 ? next[i] - next[i] % 8192 : (rand() % 2048) * 512;
		if (at + size > IMAGE)
			at = IMAGE - size;
		next[i] = at + size;
		if (rand() % 2) {
			fill(size > 4096 ? 4096 : size);
			ok = bmnext_disk_write(block, size, at, f[i]);
			memcpy(model[i] + at, block, size);
		} else {
			static uint8_t got[sizeof block];
			ok = bmnext_disk_read(got, size, at, f[i]) && memcmp(got, model[i] + at, size) == 0;
		}
		now += (rand() % 100) / 10000.0;
		bmnext_disk_tick();
		if (k % 5000 == 0) {
			bmnext_disk_flush();
			ordered = ordered && same(f[0], model[0]) && same(f[1], model[1]);
		}
	}
	check(ok, "200000 reads and writes: all read as written");
	check(ordered, "and the images the same each time they are saved");

	/* Ejecting saves. */
	fill(512);
	bmnext_disk_write(block, 512, 512, f[0]);
	memcpy(model[0] + 512, block, 512);
	{
		FILE *other = fdopen(dup(fileno(f[0])), "rb+");
		bmnext_disk_close(f[0]);
		check(same(other, model[0]), "a disk is saved as it is ejected");
		fclose(other);
	}
	bmnext_disk_close(f[1]);
	return failed != 0;
}
