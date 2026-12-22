/*
 * media.c - putting disks in the NeXT's drives and taking them out, for the
 * menu (menu.c) and the web UI (webjob.c).
 *
 * Previous changes a CD-ROM, an optical disk or a floppy while the NeXT
 * runs, as its own settings dialog does (dlgScsi.c, dlgOptical.c,
 * dlgFloppy.c): the image is closed and the new one opened there and then
 * (SCSI_Eject() and SCSI_Insert(), and the others'). Only changing the
 * settings isn't enough: the NeXT wouldn't see the disk until it restarts.
 * A hard disk, what kind of device a SCSI disk is, and connecting an
 * optical or floppy drive do need the NeXT restarted.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#include "main.h"
#include "configuration.h"
#include "file.h"
#include "floppy.h"
#include "mo.h"
#include "scsi.h"

#include <strings.h>
#include <sys/stat.h>

#include "../host.h"
#include "bmnext.h"
#include "media.h"

void bmnext_media_get(int drive, struct bmnext_drive *d)
{
	memset(d, 0, sizeof *d);
	if (drive < MEDIA_OPTICAL) {
		const SCSIDISK *t = &ConfigureParams.SCSI.target[drive];
		snprintf(d->name, sizeof d->name, "SCSI Disk %d", drive);
		d->kind = t->nDeviceType == SD_HARDDISK ? MEDIA_KIND_HARD_DISK
		          : t->nDeviceType == SD_CD ? MEDIA_KIND_CD
		          : t->nDeviceType == SD_FLOPPY ? MEDIA_KIND_SCSI_FLOPPY : MEDIA_KIND_NONE;
		d->connected = d->kind != MEDIA_KIND_NONE;
		d->inserted = t->bDiskInserted;
		d->write_protected = t->bWriteProtected;
		d->image = t->szImageName;
	} else if (drive < MEDIA_FLOPPY) {
		const MODISK *m = &ConfigureParams.MO.drive[drive - MEDIA_OPTICAL];
		snprintf(d->name, sizeof d->name, "Optical Drive %d", drive - MEDIA_OPTICAL);
		d->kind = MEDIA_KIND_OPTICAL;
		d->connected = m->bDriveConnected;
		d->inserted = m->bDiskInserted;
		d->write_protected = m->bWriteProtected;
		d->image = m->szImageName;
	} else {
		const FLPDISK *f = &ConfigureParams.Floppy.drive[0];
		snprintf(d->name, sizeof d->name, "Floppy Drive");
		d->kind = MEDIA_KIND_FLOPPY;
		d->connected = f->bDriveConnected;
		d->inserted = f->bDiskInserted;
		d->write_protected = f->bWriteProtected;
		d->image = f->szImageName;
	}
	d->inserted = d->inserted && d->connected && d->image[0] != '\0';
}

/* Whether PATH can go in DRIVE; if not, WHY says so. */
static int usable_image(int drive, const char *path, char *why, size_t size)
{
	struct stat st;
	FILE *f;
	if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || (f = fopen(path, "rb")) == NULL) {
		snprintf(why, size, "The disk image can't be read.");
		return FALSE;
	}
	fclose(f);
	if (st.st_size == 0) {
		snprintf(why, size, "The disk image is empty.");
		return FALSE;
	}
	if (drive == MEDIA_FLOPPY && st.st_size != 737280 && st.st_size != 1474560
	    && st.st_size != 2949120) {
		snprintf(why, size, "Not a floppy disk image: one is 720 KB, 1.44 MB or 2.88 MB.");
		return FALSE;
	}
	return TRUE;
}

/* Two drives writing to one image would ruin it. */
static int in_another_drive(int drive, const char *path, char *why, size_t size)
{
	int other;
	for (other = 0; other < MEDIA_DRIVES; other++) {
		struct bmnext_drive d;
		bmnext_media_get(other, &d);
		if (other != drive && d.inserted && strcasecmp(d.image, path) == 0) {
			snprintf(why, size, "That disk image is already in %s.", d.name);
			return TRUE;
		}
	}
	return FALSE;
}

static void set_image(char *name, const char *path)
{
	snprintf(name, FILENAME_MAX, "%s", path);
	File_MakeAbsoluteName(name);
}

/* Opens the image the settings have for DRIVE, which is empty. */
static int insert_now(int drive, char *why, size_t size)
{
	int failed = FALSE;
	if (drive < MEDIA_OPTICAL)
		SCSI_Insert(drive);
	else if (drive < MEDIA_FLOPPY)
		MO_Insert(drive - MEDIA_OPTICAL);
	else
		failed = Floppy_Insert(0) != 0;
	if (failed) {
		Floppy_Eject(0);
		snprintf(why, size, "The disk image can't be used.");
	}
	return !failed;
}

/* Closes DRIVE's image, and empties its settings. */
static void eject_now(int drive)
{
	bmnext_disk_flush();
	if (drive < MEDIA_OPTICAL) {
		SCSIDISK *t = &ConfigureParams.SCSI.target[drive];
		SCSI_Eject(drive);
		t->bDiskInserted = false;
		t->szImageName[0] = '\0';
	} else if (drive < MEDIA_FLOPPY) {
		MO_Eject(drive - MEDIA_OPTICAL);
	} else {
		Floppy_Eject(0);
	}
}

int bmnext_media_insert(int drive, int kind, const char *path, char *why, size_t size)
{
	struct bmnext_drive old;
	char image[FILENAME_MAX];
	int restart, ok = TRUE;

	/* The path may be the drive's own setting. */
	set_image(image, path);
	if (!usable_image(drive, image, why, size) || in_another_drive(drive, image, why, size))
		return FALSE;
	bmnext_media_get(drive, &old);
	if (drive >= MEDIA_OPTICAL)
		kind = old.kind;
	else if (kind == MEDIA_KIND_NONE)
		kind = old.kind == MEDIA_KIND_NONE ? MEDIA_KIND_HARD_DISK : old.kind;
	restart = kind == MEDIA_KIND_HARD_DISK || kind != old.kind || !old.connected;

	bmnext_settings_begin();
	if (!restart)
		eject_now(drive);
	if (drive < MEDIA_OPTICAL) {
		SCSIDISK *t = &ConfigureParams.SCSI.target[drive];
		t->nDeviceType = kind == MEDIA_KIND_CD ? SD_CD
		                 : kind == MEDIA_KIND_SCSI_FLOPPY ? SD_FLOPPY : SD_HARDDISK;
		/* A drive that was a CD-ROM's was write protected for that. */
		if (kind != old.kind)
			t->bWriteProtected = kind == MEDIA_KIND_CD;
		set_image(t->szImageName, image);
		t->bDiskInserted = true;
		/* Previous starts a new NeXT in its ROM monitor (with no disk a
		   NeXT can wait minutes for one to spin up): a hard disk in SCSI
		   disk 0 is started from. Machine, Boot changes it. */
		if (drive == 0 && kind == MEDIA_KIND_HARD_DISK
		    && ConfigureParams.Boot.nBootDevice == BOOT_ROM)
			ConfigureParams.Boot.nBootDevice = BOOT_SCSI;
	} else if (drive < MEDIA_FLOPPY) {
		MODISK *m = &ConfigureParams.MO.drive[drive - MEDIA_OPTICAL];
		set_image(m->szImageName, image);
		m->bDiskInserted = m->bDriveConnected = true;
	} else {
		FLPDISK *f = &ConfigureParams.Floppy.drive[0];
		set_image(f->szImageName, image);
		f->bDiskInserted = f->bDriveConnected = true;
	}
	if (!restart)
		ok = insert_now(drive, why, size);
	bmnext_settings_apply(restart);
	return ok;
}

int bmnext_media_eject(int drive, char *why, size_t size)
{
	struct bmnext_drive d;
	bmnext_media_get(drive, &d);
	if (!d.inserted) {
		snprintf(why, size, "There is no disk in it.");
		return FALSE;
	}
	bmnext_settings_begin();
	if (d.kind == MEDIA_KIND_HARD_DISK) {
		/* Taken out: Previous has no hard disk drive without a disk. */
		SCSIDISK *t = &ConfigureParams.SCSI.target[drive];
		t->nDeviceType = SD_NONE;
		t->bDiskInserted = false;
		t->szImageName[0] = '\0';
		bmnext_settings_apply(TRUE);
	} else {
		eject_now(drive);
		bmnext_settings_apply(FALSE);
	}
	return TRUE;
}

int bmnext_media_protect(int drive, int on, char *why, size_t size)
{
	struct bmnext_drive d;
	bool *setting = drive < MEDIA_OPTICAL ? &ConfigureParams.SCSI.target[drive].bWriteProtected
	                : drive < MEDIA_FLOPPY
	                ? &ConfigureParams.MO.drive[drive - MEDIA_OPTICAL].bWriteProtected
	                : &ConfigureParams.Floppy.drive[0].bWriteProtected;
	bmnext_media_get(drive, &d);
	if (d.kind == MEDIA_KIND_CD) {
		snprintf(why, size, "A CD-ROM is always write protected.");
		return FALSE;
	}
	bmnext_settings_begin();
	*setting = on != 0;
	bmnext_settings_apply(d.kind == MEDIA_KIND_HARD_DISK);
	/* As taking the disk out, turning its tab and putting it back. */
	if (d.inserted && d.kind != MEDIA_KIND_HARD_DISK)
		return bmnext_media_insert(drive, MEDIA_KIND_NONE, d.image, why, size);
	return TRUE;
}

int bmnext_media_start(const char *path, char *why, size_t size)
{
	char image[FILENAME_MAX];
	int drive;
	set_image(image, path);
	if (!usable_image(0, image, why, size))
		return FALSE;
	for (drive = 1; drive < MEDIA_DRIVES; drive++) {
		struct bmnext_drive d;
		bmnext_media_get(drive, &d);
		if (d.inserted && strcasecmp(d.image, image) == 0)
			bmnext_media_eject(drive, why, size);
	}
	ConfigureParams.Boot.nBootDevice = BOOT_SCSI;
	return bmnext_media_insert(0, MEDIA_KIND_HARD_DISK, image, why, size);
}
