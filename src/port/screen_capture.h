/*
 * screen_capture.h - PNG captures of the NeXT's screen (screen_capture.c).
 *
 * The request functions for the web UI are from BMA800XL's
 * screen_capture_request.h.
 *
 * This file is part of BMNeXT, a bare metal NeXT emulator for the
 * Raspberry Pi. See LICENSE for licensing details.
 */

#ifndef BMNEXT_SCREEN_CAPTURE_H
#define BMNEXT_SCREEN_CAPTURE_H

/* "000001-nextstation.png", with the machine's name. */
#define BMNEXT_CAPTURE_NUMBER_WIDTH 6
#define BMNEXT_CAPTURE_NUMBER_MAX 999999U
#define BMNEXT_CAPTURE_LABEL_MAX 40
#define BMNEXT_CAPTURE_FILENAME_MAX \
	(BMNEXT_CAPTURE_NUMBER_WIDTH + 1 + BMNEXT_CAPTURE_LABEL_MAX + 4)

#ifdef __cplusplus
extern "C" {
#endif

/* The key (Shift+F12): a capture before the next frame. */
void bmnext_capture_key(void);
/* From bmnext_tick(), and while a menu waits: takes the captures asked
   for. */
void bmnext_do_captures(void);

/* For the web UI, which runs on another core. Only the caller whose request
   was accepted (not 0) may collect its result; with TIMEOUT it gives up. */
enum bmnext_capture_result {
	BMNEXT_CAPTURE_PENDING, BMNEXT_CAPTURE_SAVED,
	BMNEXT_CAPTURE_FAILED, BMNEXT_CAPTURE_TIMED_OUT
};
int bmnext_request_screen_capture(void);
enum bmnext_capture_result
bmnext_screen_capture_result(char name[BMNEXT_CAPTURE_FILENAME_MAX], int timeout);

#ifdef __cplusplus
}
#endif

#endif
