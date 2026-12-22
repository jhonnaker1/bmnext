/*
 * profiles.c - profiles: more than one NeXT on the card.
 *
 * A profile is a NeXT with its own settings: the machine, ROMs, memory, what
 * it starts from and its disks, all of which Previous keeps in one file,
 * previous.cfg. Main is the one in the card's root, there without any
 * profiles; each of the others has a folder in profiles/:
 *
 *   profiles/<folder>/previous.cfg   its settings
 *   profiles/<folder>/profile.txt    its name (name=...)
 *   profiles/active.txt              the one to start (profile=<folder>)
 *
 * BMNeXT's own settings (bmnext.cfg: video, sound, network) are the same in
 * all of them, and the disk images aren't copied: a profile names them where
 * they are. As everything is Previous's, changing profile restarts the NeXT,
 * not the Pi.
 *
 * The files and what can be done with them are as in BMA800XL's profiles
 * (its src/profiles/, from BMC64's by aminch); the code is BMNeXT's.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#include "main.h"
#include "configuration.h"
#include "file.h"

#include <dirent.h>
#include <errno.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../host.h"
#include "bmnext.h"
#include "media.h"
#include "profiles.h"

#define FOLDER "profiles"
#define ACTIVE_FILE "active.txt"
#define NAME_FILE "profile.txt"
#define SETTINGS_FILE "previous.cfg"

static struct bmnext_profile running = {PROFILE_MAIN, "Main"};
static char message[120];

const struct bmnext_profile *bmnext_profile_running(void)
{
	return &running;
}

const char *bmnext_profiles_message(void)
{
	return message;
}

static int is_main(const char *id)
{
	return strcmp(id, PROFILE_MAIN) == 0;
}

/* A profile's folder: lower case letters, digits and "-". */
static int valid_id(const char *id)
{
	size_t n = strspn(id, "abcdefghijklmnopqrstuvwxyz0123456789-");
	return n > 0 && n <= PROFILE_ID_MAX && id[n] == '\0';
}

/* FILE of profile ID; Main's are in the card's root. */
static void profile_path(const char *id, const char *file, char *path, size_t size)
{
	char dir[sizeof FOLDER + 1 + PROFILE_ID_MAX + 1];
	if (is_main(id)) {
		bmnext_card_path(path, size, "", file);
		return;
	}
	snprintf(dir, sizeof dir, "%s/%s", FOLDER, id);
	bmnext_card_path(path, size, dir, file);
}

/* ---- Small files of name=value lines ----------------------------------------- */

/* The value of KEY (after SECTION's line, if not NULL) in the file. The
   last one counts, as when Previous reads it. */
static int read_value(FILE *f, const char *section, const char *key, char *value, size_t size)
{
	char line[FILENAME_MAX + 64];
	int in_section = section == NULL, found = FALSE;
	size_t key_length = strlen(key);
	rewind(f);
	while (fgets(line, sizeof line, f) != NULL) {
		char *p = line + strspn(line, " \t"), *end;
		if (*p == '[') {
			in_section = section == NULL
			             || strncmp(p, section, strlen(section)) == 0;
			continue;
		}
		if (!in_section || strncmp(p, key, key_length) != 0)
			continue;
		p += key_length;
		p += strspn(p, " \t");
		if (*p != '=')
			continue;
		p++;
		p += strspn(p, " \t");
		end = p + strlen(p);
		while (end > p && strchr(" \t\r\n", end[-1]) != NULL)
			end--;
		*end = '\0';
		snprintf(value, size, "%s", p);
		found = TRUE;
	}
	return found;
}

static int read_file_value(const char *path, const char *key, char *value, size_t size)
{
	FILE *f = fopen(path, "r");
	int found;
	if (f == NULL)
		return FALSE;
	found = read_value(f, NULL, key, value, size);
	fclose(f);
	return found;
}

/* A new file, put in place of the old one once it is whole. */
static int write_file_value(const char *path, const char *key, const char *value)
{
	char temp[FILENAME_MAX];
	FILE *f;
	int ok;
	snprintf(temp, sizeof temp, "%s.new", path);
	f = fopen(temp, "w");
	if (f == NULL)
		return FALSE;
	ok = fprintf(f, "%s=%s\n", key, value) > 0;
	ok = fclose(f) == 0 && ok;
	/* FatFs doesn't rename over a file. */
	if (ok) {
		unlink(path);
		ok = rename(temp, path) == 0;
	}
	if (!ok)
		unlink(temp);
	return ok;
}

static int write_active(const char *id)
{
	char path[FILENAME_MAX];
	bmnext_card_path(path, sizeof path, FOLDER, "");
	path[strlen(path) - 1] = '\0';
	mkdir(path, 0777);
	bmnext_card_path(path, sizeof path, FOLDER, ACTIVE_FILE);
	return write_file_value(path, "profile", id);
}

/* ---- The list ------------------------------------------------------------------ */

/* Printable ASCII, without spaces at the ends. */
static int valid_name(const char *name, char *why, size_t size)
{
	size_t n = strlen(name), i;
	for (i = 0; i < n; i++)
		if ((unsigned char) name[i] < ' ' || (unsigned char) name[i] > '~')
			break;
	if (n == 0 || n > PROFILE_NAME_MAX || i < n || name[0] == ' ' || name[n - 1] == ' ') {
		snprintf(why, size, "A profile's name is 1 to %d plain letters, digits and signs.",
		         PROFILE_NAME_MAX);
		return FALSE;
	}
	return TRUE;
}

static int read_profile(const char *id, struct bmnext_profile *p)
{
	char path[FILENAME_MAX], ignored[8];
	if (!valid_id(id))
		return FALSE;
	snprintf(p->id, sizeof p->id, "%s", id);
	if (is_main(id)) {
		strcpy(p->name, "Main");
		return TRUE;
	}
	profile_path(id, NAME_FILE, path, sizeof path);
	return read_file_value(path, "name", p->name, sizeof p->name)
	       && valid_name(p->name, ignored, sizeof ignored);
}

static int by_name(const void *a, const void *b)
{
	const struct bmnext_profile *x = a, *y = b;
	int order = strcasecmp(x->name, y->name);
	return order != 0 ? order : strcmp(x->id, y->id);
}

int bmnext_profiles_list(struct bmnext_profile list[PROFILES_MAX])
{
	char path[FILENAME_MAX];
	struct dirent *e;
	DIR *dir;
	int n = 1;
	read_profile(PROFILE_MAIN, &list[0]);
	bmnext_card_path(path, sizeof path, FOLDER, "");
	path[strlen(path) - 1] = '\0';
	dir = opendir(path);
	if (dir == NULL)
		return n;
	while (n < PROFILES_MAX && (e = readdir(dir)) != NULL)
		if (!is_main(e->d_name) && read_profile(e->d_name, &list[n]))
			n++;
	closedir(dir);
	qsort(list + 1, n - 1, sizeof list[0], by_name);
	return n;
}

static int setting_on(FILE *f, const char *section, const char *key)
{
	char value[16];
	return read_value(f, section, key, value, sizeof value)
	       && (strcasecmp(value, "TRUE") == 0 || strcmp(value, "1") == 0);
}

static int setting_int(FILE *f, const char *section, const char *key, int otherwise)
{
	char value[16];
	return read_value(f, section, key, value, sizeof value) ? atoi(value) : otherwise;
}

void bmnext_profile_summary(const char *id, struct bmnext_profile_summary *s)
{
	char path[FILENAME_MAX];
	FILE *f;
	int i;
	memset(s, 0, sizeof *s);
	s->machine = "";
	profile_path(id, SETTINGS_FILE, path, sizeof path);
	f = fopen(path, "r");
	if (f == NULL)
		return;
	s->machine = bmnext_machine_name(
		setting_int(f, "[System]", "nMachineType", NEXT_CUBE030),
		setting_on(f, "[System]", "bTurbo"), setting_on(f, "[System]", "bColor"));
	for (i = 0; i < 4; i++) {
		char key[24];
		snprintf(key, sizeof key, "nMemoryBankSize%d", i);
		s->memory_mb += setting_int(f, "[Memory]", key, 0);
	}
	s->dimension = BMNEXT_HAS_DIMENSION && setting_on(f, "[Dimension]", "bEnabled0");
	for (i = 0; i < MEDIA_DRIVES && s->disks < PROFILE_DISKS_MAX; i++) {
		const char *section = i < MEDIA_OPTICAL ? "[HardDisk]"
		                      : i < MEDIA_FLOPPY ? "[MagnetoOptical]" : "[Floppy]";
		int unit = i < MEDIA_OPTICAL ? i : i < MEDIA_FLOPPY ? i - MEDIA_OPTICAL : 0;
		char key[24], image[FILENAME_MAX];
		struct bmnext_drive d;
		const char *slash;
		if (i < MEDIA_OPTICAL) {
			snprintf(key, sizeof key, "nDeviceType%d", unit);
			if (setting_int(f, section, key, SD_NONE) == SD_NONE)
				continue;
		} else {
			snprintf(key, sizeof key, "bDriveConnected%d", unit);
			if (!setting_on(f, section, key))
				continue;
		}
		snprintf(key, sizeof key, "bDiskInserted%d", unit);
		if (!setting_on(f, section, key))
			continue;
		snprintf(key, sizeof key, "szImageName%d", unit);
		if (!read_value(f, section, key, image, sizeof image) || image[0] == '\0')
			continue;
		slash = strrchr(image, '/');
		bmnext_media_get(i, &d);
		snprintf(s->disk[s->disks].drive, sizeof s->disk[0].drive, "%s", d.name);
		snprintf(s->disk[s->disks].image, sizeof s->disk[0].image, "%.127s",
		         slash ? slash + 1 : image);
		s->disks++;
	}
	fclose(f);
}

/* ---- Starting and changing ------------------------------------------------------ */

void bmnext_profiles_start(char *config, size_t size)
{
	char path[FILENAME_MAX], id[PROFILE_ID_MAX + 2];
	struct bmnext_profile p;
	bmnext_card_path(path, sizeof path, FOLDER, ACTIVE_FILE);
	if (read_file_value(path, "profile", id, sizeof id) && !is_main(id)) {
		if (valid_id(id))
			profile_path(id, SETTINGS_FILE, path, sizeof path);
		if (valid_id(id) && File_Exists(path) && read_profile(id, &p)) {
			running = p;
		} else {
			snprintf(message, sizeof message, "Profile \"%s\" can't be read: started Main", id);
			printf("BMNeXT: %s\n", message);
		}
	}
	profile_path(running.id, SETTINGS_FILE, config, size);
	printf("BMNeXT: profile %s (%s)\n", running.name, config);
}

/* The one with ID, with settings to run. */
static int find_profile(const char *id, struct bmnext_profile *p, char *why, size_t size)
{
	char path[FILENAME_MAX];
	if (!read_profile(id, p)) {
		snprintf(why, size, "There is no such profile.");
		return FALSE;
	}
	profile_path(id, SETTINGS_FILE, path, sizeof path);
	if (!is_main(id) && !File_Exists(path)) {
		snprintf(why, size, "%s has no settings (previous.cfg).", p->name);
		return FALSE;
	}
	return TRUE;
}

static int cannot_write(char *why, size_t size)
{
	snprintf(why, size, "The SD card can't be written to.");
	return FALSE;
}

int bmnext_profile_choose(const char *id, char *why, size_t size)
{
	struct bmnext_profile p;
	if (!find_profile(id, &p, why, size))
		return FALSE;
	return write_active(id) || cannot_write(why, size);
}

int bmnext_profile_switch(const char *id, char *why, size_t size)
{
	static CNF_PARAMS before;
	char config[FILENAME_MAX], missing[80];
	struct bmnext_profile p;

	if (strcmp(id, running.id) == 0) {
		snprintf(why, size, "%s is already running.", running.name);
		return FALSE;
	}
	if (!find_profile(id, &p, why, size))
		return FALSE;
	profile_path(id, SETTINGS_FILE, config, sizeof config);

	/* The NeXT itself may have ejected a disk since they were saved. */
	Configuration_Save();
	bmnext_disk_flush();
	before = ConfigureParams;
	bmnext_settings_begin();
	bmnext_settings_load(config);
	/* Previous can't go on without the machine's ROM, so not without
	   finding out first. */
	if (!bmnext_rom_found(missing, sizeof missing))
		snprintf(why, size, "%s has no ROM for its %s.", p.name, missing);
	else if (!write_active(id))
		cannot_write(why, size);
	else {
		printf("BMNeXT: profile %s (%s)\n", p.name, config);
		running = p;
		message[0] = '\0';
		bmnext_settings_apply(TRUE);
		return TRUE;
	}
	ConfigureParams = before;
	profile_path(running.id, SETTINGS_FILE, sConfigFileName, sizeof sConfigFileName);
	return FALSE;
}

/* A folder for NAME that isn't there yet, as "nextstep-3-3" or
   "nextstep-3-3-2". */
static int new_id(const char *name, char id[PROFILE_ID_MAX + 1])
{
	char base[PROFILE_ID_MAX + 1], path[FILENAME_MAX];
	struct stat st;
	int n = 0, i;
	for (; *name != '\0' && n < PROFILE_ID_MAX - 3; name++) {
		if (*name >= 'A' && *name <= 'Z')
			base[n++] = *name - 'A' + 'a';
		else if ((*name >= 'a' && *name <= 'z') || (*name >= '0' && *name <= '9'))
			base[n++] = *name;
		else if (n > 0 && base[n - 1] != '-')
			base[n++] = '-';
	}
	while (n > 0 && base[n - 1] == '-')
		n--;
	base[n] = '\0';
	if (n == 0)
		strcpy(base, "profile");
	for (i = 1; i < 100; i++) {
		if (i == 1)
			snprintf(id, PROFILE_ID_MAX + 1, "%s", base);
		else
			snprintf(id, PROFILE_ID_MAX + 1, "%.*s-%d", PROFILE_ID_MAX - 3, base, i);
		bmnext_card_path(path, sizeof path, FOLDER, id);
		if (!is_main(id) && stat(path, &st) != 0)
			return TRUE;
	}
	return FALSE;
}

static void remove_files(const char *id)
{
	static const char *const files[] = {
		SETTINGS_FILE, SETTINGS_FILE ".bak", NAME_FILE, NAME_FILE ".bak"
	};
	char path[FILENAME_MAX];
	unsigned i;
	for (i = 0; i < sizeof files / sizeof files[0]; i++) {
		profile_path(id, files[i], path, sizeof path);
		unlink(path);
	}
	/* The folder stays if there is something else in it. */
	bmnext_card_path(path, sizeof path, FOLDER, id);
	rmdir(path);
}

int bmnext_profile_create(const char *name, char *why, size_t size)
{
	struct bmnext_profile p;
	char path[FILENAME_MAX];
	int ok;
	if (!valid_name(name, why, size))
		return FALSE;
	snprintf(p.name, sizeof p.name, "%s", name);
	bmnext_card_path(path, sizeof path, FOLDER, "");
	path[strlen(path) - 1] = '\0';
	mkdir(path, 0777);
	if (!new_id(name, p.id))
		return cannot_write(why, size);
	bmnext_card_path(path, sizeof path, FOLDER, p.id);
	if (mkdir(path, 0777) != 0)
		return cannot_write(why, size);
	profile_path(p.id, NAME_FILE, path, sizeof path);
	ok = write_file_value(path, "name", name);
	if (ok) {
		Configuration_Save();   /* the one left behind */
		profile_path(p.id, SETTINGS_FILE, sConfigFileName, sizeof sConfigFileName);
		Configuration_Save();
		ok = File_Exists(sConfigFileName) && write_active(p.id);
	}
	if (!ok) {
		profile_path(running.id, SETTINGS_FILE, sConfigFileName, sizeof sConfigFileName);
		remove_files(p.id);
		return cannot_write(why, size);
	}
	running = p;
	printf("BMNeXT: new profile %s (%s)\n", p.name, sConfigFileName);
	return TRUE;
}

int bmnext_profile_rename(const char *id, const char *name, char *why, size_t size)
{
	struct bmnext_profile p;
	char path[FILENAME_MAX];
	if (is_main(id)) {
		snprintf(why, size, "Main keeps its name.");
		return FALSE;
	}
	if (!read_profile(id, &p)) {
		snprintf(why, size, "There is no such profile.");
		return FALSE;
	}
	if (!valid_name(name, why, size))
		return FALSE;
	profile_path(id, NAME_FILE, path, sizeof path);
	if (!write_file_value(path, "name", name))
		return cannot_write(why, size);
	if (strcmp(id, running.id) == 0)
		snprintf(running.name, sizeof running.name, "%s", name);
	return TRUE;
}

int bmnext_profile_delete(const char *id, char *why, size_t size)
{
	struct bmnext_profile p;
	if (is_main(id) || strcmp(id, running.id) == 0) {
		snprintf(why, size, is_main(id) ? "Main can't be deleted."
		                                : "The running profile can't be deleted.");
		return FALSE;
	}
	if (!read_profile(id, &p)) {
		snprintf(why, size, "There is no such profile.");
		return FALSE;
	}
	remove_files(id);
	if (read_profile(id, &p))
		return cannot_write(why, size);
	printf("BMNeXT: deleted profile %s\n", id);
	return TRUE;
}
