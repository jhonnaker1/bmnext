/*
 * webjob.c - what the web UI asks of the emulator, with an answer.
 *
 * The web UI runs on core 0 and the emulator on core 1. Changing disks and
 * profiles is the emulator's to do, between two of the NeXT's instructions
 * (bmnext_tick()), and the lists of them are of its settings: the web UI
 * leaves its request here and waits for the answer, one at a time, as the
 * screen captures' (screen_capture.c). The menu closes for one that changes
 * something.
 *
 * The answers are JSON or a line of text. File names in them are as FatFs
 * gives them (code page 850): the web UI makes them UTF-8.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#include "main.h"
#include "configuration.h"

#include <stdarg.h>

#include "../host.h"
#include "bmnext.h"
#include "media.h"
#include "osd.h"
#include "profiles.h"
#include "webjob.h"

enum { STATE_IDLE, STATE_QUEUED, STATE_WORKING, STATE_DONE, STATE_ABANDONED };
static int state;
static enum bmnext_job job;
static char arg_a[640], arg_b[640];
static int status;
static char answer[48 * 1024];
static size_t answer_length;

static int change_state(int from, int to)
{
	return __atomic_compare_exchange_n(&state, &from, to, 0,
	                                   __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

/* ---- The web UI's side --------------------------------------------------------- */

int bmnext_job_request(enum bmnext_job what, const char *a, const char *b)
{
	/* Only one core asks, so nothing changes an idle state meanwhile. */
	if (__atomic_load_n(&state, __ATOMIC_ACQUIRE) != STATE_IDLE)
		return FALSE;
	job = what;
	snprintf(arg_a, sizeof arg_a, "%s", a);
	snprintf(arg_b, sizeof arg_b, "%s", b);
	__atomic_store_n(&state, STATE_QUEUED, __ATOMIC_RELEASE);
	return TRUE;
}

int bmnext_job_result(const char **text, int give_up)
{
	for (;;) {
		int now = __atomic_load_n(&state, __ATOMIC_ACQUIRE);
		if (now == STATE_DONE) {
			*text = answer;
			return status;
		}
		if (!give_up)
			return 0;
		if ((now == STATE_QUEUED && change_state(now, STATE_IDLE))
		    || (now == STATE_WORKING && change_state(now, STATE_ABANDONED))) {
			*text = "The emulator didn't answer.\n";
			return 504;
		}
	}
}

void bmnext_job_release(void)
{
	change_state(STATE_DONE, STATE_IDLE);
}

/* ---- Answers -------------------------------------------------------------------- */

static void add(const char *format, ...)
{
	va_list args;
	int n;
	va_start(args, format);
	n = vsnprintf(answer + answer_length, sizeof answer - answer_length, format, args);
	va_end(args);
	if (n > 0)
		answer_length += n;
	if (answer_length >= sizeof answer)
		answer_length = sizeof answer - 1;
}

/* A JSON string. */
static void add_string(const char *s)
{
	add("\"");
	for (; *s != '\0'; s++) {
		unsigned char c = *s;
		if (c == '"' || c == '\\')
			add("\\%c", c);
		else if (c < ' ')
			add("\\u%04x", c);
		else
			add("%c", c);
	}
	add("\"");
}

static void drive_id(int drive, char id[8])
{
	snprintf(id, 8, "%s%d", drive < MEDIA_OPTICAL ? "sd" : drive < MEDIA_FLOPPY ? "mo" : "fd",
	         drive < MEDIA_OPTICAL ? drive : drive < MEDIA_FLOPPY ? drive - MEDIA_OPTICAL : 0);
}

static int find_drive(const char *id)
{
	int drive;
	for (drive = 0; drive < MEDIA_DRIVES; drive++) {
		char this_one[8];
		drive_id(drive, this_one);
		if (strcmp(id, this_one) == 0)
			return drive;
	}
	return -1;
}

static void list_media(void)
{
	static const char *const kinds[] = {
		"none", "hd", "cd", "scsi-floppy", "optical", "floppy"
	};
	int drive;
	add("{\"drives\":[");
	for (drive = 0; drive < MEDIA_DRIVES; drive++) {
		struct bmnext_drive d;
		char id[8];
		bmnext_media_get(drive, &d);
		drive_id(drive, id);
		add("%s{\"id\":\"%s\",\"name\":\"%s\",\"kind\":\"%s\",\"connected\":%s,"
		    "\"inserted\":%s,\"protected\":%s,\"image\":", drive ? "," : "", id, d.name,
		    kinds[d.kind], d.connected ? "true" : "false", d.inserted ? "true" : "false",
		    d.write_protected ? "true" : "false");
		add_string(d.inserted ? d.image : "");
		add("}");
	}
	add("]}");
}

static void list_profiles(void)
{
	static struct bmnext_profile list[PROFILES_MAX];
	int n = bmnext_profiles_list(list), i, k;
	add("{\"running\":\"%s\",\"message\":", bmnext_profile_running()->id);
	add_string(bmnext_profiles_message());
	add(",\"profiles\":[");
	for (i = 0; i < n; i++) {
		struct bmnext_profile_summary s;
		size_t start = answer_length;
		bmnext_profile_summary(list[i].id, &s);
		add("%s{\"id\":\"%s\",\"name\":", i ? "," : "", list[i].id);
		add_string(list[i].name);
		add(",\"machine\":");
		add_string(s.machine);
		add(",\"memory_mb\":%d,\"dimension\":%s,\"disks\":[", s.memory_mb,
		    s.dimension ? "true" : "false");
		for (k = 0; k < s.disks; k++) {
			add("%s{\"drive\":", k ? "," : "");
			add_string(s.disk[k].drive);
			add(",\"image\":");
			add_string(s.disk[k].image);
			add("}");
		}
		add("]}");
		/* The answer has to end properly. */
		if (answer_length > sizeof answer - 8) {
			answer_length = start;
			answer[start] = '\0';
			break;
		}
	}
	add("]}");
}

/* ---- The emulator's side ------------------------------------------------------- */

static int insert(char *why, size_t size)
{
	int drive = find_drive(arg_a);
	int kind = job == JOB_INSERT_CD ? MEDIA_KIND_CD
	           : job == JOB_INSERT_HARD_DISK ? MEDIA_KIND_HARD_DISK : MEDIA_KIND_NONE;
	struct bmnext_drive d;
	if (drive < 0 || (kind != MEDIA_KIND_NONE && drive >= MEDIA_OPTICAL)) {
		snprintf(why, size, "There is no such drive.");
		return 400;
	}
	bmnext_media_get(drive, &d);
	/* The page may not have seen what is there now. */
	if (drive < MEDIA_OPTICAL && kind == MEDIA_KIND_NONE)
		kind = d.kind;
	if (drive < MEDIA_OPTICAL && (kind == MEDIA_KIND_NONE
	                              || (d.connected && d.kind != kind))) {
		snprintf(why, size, "%s is something else now: reload the page.", d.name);
		return 409;
	}
	printf("Web UI: %s in %s\n", arg_b, d.name);
	return bmnext_media_insert(drive, kind, arg_b, why, size) ? 200 : 409;
}

static int do_job(int stopped, char *why, size_t size)
{
	int drive;
	switch (job) {
	case JOB_MEDIA_LIST:
		list_media();
		return 200;
	case JOB_PROFILE_LIST:
		list_profiles();
		return 200;
	case JOB_INSERT:
	case JOB_INSERT_HARD_DISK:
	case JOB_INSERT_CD:
	case JOB_EJECT:
		if (stopped) {
			snprintf(why, size, "The NeXT isn't running.");
			return 409;
		}
		if (job != JOB_EJECT)
			return insert(why, size);
		drive = find_drive(arg_a);
		if (drive < 0) {
			snprintf(why, size, "There is no such drive.");
			return 400;
		}
		printf("Web UI: eject %s\n", arg_a);
		return bmnext_media_eject(drive, why, size) ? 200 : 409;
	case JOB_PROFILE_SWITCH:
		if (!stopped)
			return bmnext_profile_switch(arg_a, why, size) ? 200 : 409;
		/* Previous can't start again: the Pi has to. */
		if (!bmnext_profile_choose(arg_a, why, size))
			return 409;
		bmnext_request_power(0);
		return 202;
	case JOB_PROFILE_CREATE:
		if (stopped) {
			snprintf(why, size, "The NeXT isn't running.");
			return 409;
		}
		return bmnext_profile_create(arg_a, why, size) ? 200 : 409;
	case JOB_PROFILE_RENAME:
		return bmnext_profile_rename(arg_a, arg_b, why, size) ? 200 : 409;
	case JOB_PROFILE_DELETE:
		return bmnext_profile_delete(arg_a, why, size) ? 200 : 409;
	}
	return 400;
}

int bmnext_job_pending(void)
{
	return __atomic_load_n(&state, __ATOMIC_ACQUIRE) == STATE_QUEUED && job > JOB_PROFILE_LIST;
}

void bmnext_do_jobs(enum bmnext_job_when when)
{
	char why[200] = "";
	/* The web UI sets the job before the state. */
	if (__atomic_load_n(&state, __ATOMIC_ACQUIRE) != STATE_QUEUED
	    || (when == JOBS_MENU && job > JOB_PROFILE_LIST)
	    || !change_state(STATE_QUEUED, STATE_WORKING))
		return;
	answer_length = 0;
	answer[0] = '\0';
	status = do_job(when == JOBS_STOPPED, why, sizeof why);
	if (answer_length == 0)
		add("%s\n", why[0] ? why : "OK");
	if (status >= 400)
		printf("Web UI: %s\n", why);
	/* Given up on meanwhile: nobody collects it. */
	if (!change_state(STATE_WORKING, STATE_DONE))
		__atomic_store_n(&state, STATE_IDLE, __ATOMIC_RELEASE);
}
