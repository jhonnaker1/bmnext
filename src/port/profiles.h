/*
 * profiles.h - profiles: more than one NeXT on the card (profiles.c).
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_PROFILES_H_
#define BMNEXT_PROFILES_H_

#include <stddef.h>

#define PROFILE_MAIN "main"
#define PROFILE_ID_MAX 32
#define PROFILE_NAME_MAX 32
#define PROFILES_MAX 64

struct bmnext_profile {
	char id[PROFILE_ID_MAX + 1];      /* its folder in profiles/, or "main" */
	char name[PROFILE_NAME_MAX + 1];
};

/* What a profile sets up, from its previous.cfg. */
#define PROFILE_DISKS_MAX 10
struct bmnext_profile_summary {
	const char *machine;
	int memory_mb;                    /* 0: not known */
	int dimension;
	int disks;
	struct {
		char drive[24];               /* "SCSI Disk 0" */
		char image[128];              /* its name, without the folder */
	} disk[PROFILE_DISKS_MAX];
};

/* At boot: the profile to start with, and its settings file in CONFIG. */
void bmnext_profiles_start(char *config, size_t size);
/* Something to tell about it ("" if not): the one chosen couldn't be used. */
const char *bmnext_profiles_message(void);

const struct bmnext_profile *bmnext_profile_running(void);
/* Main, then the others by name. Returns how many. */
int bmnext_profiles_list(struct bmnext_profile list[PROFILES_MAX]);
void bmnext_profile_summary(const char *id, struct bmnext_profile_summary *s);

/* Each FALSE if it can't be done, with the reason in WHY. */

/* Restarts the NeXT as ID's. */
int bmnext_profile_switch(const char *id, char *why, size_t size);
/* Before the next boot only: Previous has stopped, and can't change. */
int bmnext_profile_choose(const char *id, char *why, size_t size);
/* A new profile with the settings as they are, which the NeXT goes on
   running as. */
int bmnext_profile_create(const char *name, char *why, size_t size);
int bmnext_profile_rename(const char *id, const char *name, char *why, size_t size);
int bmnext_profile_delete(const char *id, char *why, size_t size);

#endif
