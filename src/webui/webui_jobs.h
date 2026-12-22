//
// webui_jobs.h
//
// The web UI's requests that the emulator answers: the disks in the NeXT's
// drives, profiles and screen captures. The emulator does them on its own
// core (src/port/webjob.h, src/port/screen_capture.h).
//
// GET /api/media                          -> the drives and what is in them
// POST /api/media/insert?drive=sd3&vol=SD&path=/disks/x.iso[&as=cd|hd]
//                                          as: what an unused SCSI disk is to be
// POST /api/media/eject?drive=sd3
// GET /api/profiles                       -> the profiles and what they set up
// POST /api/profiles/switch?id=x          202 if the Pi has to reboot for it
// POST /api/profiles/create?name=X
// POST /api/profiles/rename?id=x&name=X
// POST /api/profiles/delete?id=x
// POST /api/screen-capture                -> the file's name
//
// This file is part of BMNeXT, a bare metal NeXT emulator for the
// Raspberry Pi. See LICENSE for licensing details.
//

#ifndef _webui_jobs_h
#define _webui_jobs_h

#include <circle/net/socket.h>
#include <circle/types.h>

// Answers the request if it is one of these; FALSE if it isn't. HAS_HEADER:
// it has the X-BMNeXT-Web header, which those that change something need.
boolean WebUiJobs(CSocket *socket, boolean is_post, const char *target,
                  const char *query, boolean has_header);

#endif
