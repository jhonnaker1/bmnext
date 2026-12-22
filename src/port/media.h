/*
 * media.h - the NeXT's drives and their disks (media.c).
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_MEDIA_H_
#define BMNEXT_MEDIA_H_

#include <stddef.h>

/* The drives, by number: SCSI disks 0 to 6, two optical drives and a
   floppy drive. */
enum { MEDIA_SCSI = 0, MEDIA_OPTICAL = 7, MEDIA_FLOPPY = 9, MEDIA_DRIVES = 10 };

/* What a drive is. A SCSI disk can be any of the first four. */
enum {
	MEDIA_KIND_NONE, MEDIA_KIND_HARD_DISK, MEDIA_KIND_CD, MEDIA_KIND_SCSI_FLOPPY,
	MEDIA_KIND_OPTICAL, MEDIA_KIND_FLOPPY
};

struct bmnext_drive {
	char name[24];       /* "SCSI Disk 0" */
	int kind;
	int connected, inserted, write_protected;
	const char *image;   /* the image's path; the setting itself */
};

void bmnext_media_get(int drive, struct bmnext_drive *d);

/* Puts the disk image PATH in DRIVE, in place of the one there. KIND is what
   a SCSI disk is to be (MEDIA_KIND_NONE: what it is, or a hard disk). The
   NeXT restarts if it's a hard disk, or the drive wasn't there. FALSE if it
   can't be done: WHY says why, and the drive may be left empty. */
int bmnext_media_insert(int drive, int kind, const char *path, char *why, size_t size);
/* Takes it out; a hard disk is taken away, and the NeXT restarts. */
int bmnext_media_eject(int drive, char *why, size_t size);
/* Starts the NeXT from the hard disk image PATH, as SCSI disk 0; it is taken
   out of any other drive. */
int bmnext_media_start(const char *path, char *why, size_t size);
int bmnext_media_protect(int drive, int on, char *why, size_t size);

#endif
