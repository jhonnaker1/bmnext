/*
 * webjob.h - what the web UI asks of the emulator, with an answer
 * (webjob.c).
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_WEBJOB_H_
#define BMNEXT_WEBJOB_H_

#ifdef __cplusplus
extern "C" {
#endif

enum bmnext_job {
	/* Answered with JSON; also while a menu is open. */
	JOB_MEDIA_LIST,
	JOB_PROFILE_LIST,
	/* The drive ("sd0" to "sd6", "mo0", "mo1", "fd0") and, to insert, the
	   image's path; as a hard disk or CD-ROM in a SCSI disk not in use. */
	JOB_INSERT,
	JOB_INSERT_HARD_DISK,
	JOB_INSERT_CD,
	JOB_EJECT,
	/* The profile's id (its name, to make one), and the new name. */
	JOB_PROFILE_SWITCH,
	JOB_PROFILE_CREATE,
	JOB_PROFILE_RENAME,
	JOB_PROFILE_DELETE
};

/* For the web UI, on its core. Asks for JOB: FALSE if an earlier one isn't
   finished. */
int bmnext_job_request(enum bmnext_job job, const char *a, const char *b);
/* 0 until it is done, then the HTTP status, with the answer in *TEXT until
   bmnext_job_release(). GIVE_UP: 504 if it isn't done (nothing to release). */
int bmnext_job_result(const char **text, int give_up);
void bmnext_job_release(void);

/* For the emulator. Does the job waiting, if it is one for now. */
enum bmnext_job_when {
	JOBS_RUNNING,    /* between two of the NeXT's instructions */
	JOBS_MENU,       /* a menu is open: only the lists */
	JOBS_STOPPED     /* Previous has stopped for good */
};
void bmnext_do_jobs(enum bmnext_job_when when);
/* One is waiting that the menu has to close for. */
int bmnext_job_pending(void);

#ifdef __cplusplus
}
#endif

#endif
