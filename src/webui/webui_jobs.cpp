//
// webui_jobs.cpp
//
// See webui_jobs.h. The screen capture request is BMA800XL's (through
// BMAtariST and BMMacintosh).
//
// This file is part of BMNeXT, a bare metal NeXT emulator for the
// Raspberry Pi. See LICENSE for licensing details.
//

#include "webui.h"

#if BMC64_WEBUI

#include "webui_fs.h"
#include "webui_http.h"
#include "webui_jobs.h"

#include <circle/sched/scheduler.h>
#include <circle/timer.h>

#include <string.h>

#include "../port/screen_capture.h"
#include "../port/webjob.h"

using webhttp::QueryParam;
using webhttp::SendText;

namespace {

const unsigned kPollMs = 20;
// The emulator answers between frames; a menu writing a blank disk image, or
// a slow card, can take longer.
const u64 kTimeout = 10 * (u64) CLOCKHZ;

const char *StatusText(int status) {
  switch (status) {
  case 200: return "OK";
  case 202: return "Accepted";
  case 400: return "Bad Request";
  case 409: return "Conflict";
  case 504: return "Gateway Timeout";
  default: return "Internal Server Error";
  }
}

void Job(CSocket *socket, enum bmnext_job job, const char *a, const char *b) {
  // Another page's request (each connection has its task) is soon done.
  u64 start = CTimer::GetClockTicks64();
  while (!bmnext_job_request(job, a, b)) {
    if (CTimer::GetClockTicks64() - start >= kTimeout) {
      SendText(socket, 409, "Conflict", "the emulator is still busy\n");
      return;
    }
    CScheduler::Get()->MsSleep(kPollMs);
  }
  start = CTimer::GetClockTicks64();
  const char *text = "";
  int status;
  while ((status = bmnext_job_result(
              &text, CTimer::GetClockTicks64() - start >= kTimeout)) == 0) {
    CScheduler::Get()->MsSleep(kPollMs);
  }
  if (job == JOB_MEDIA_LIST || job == JOB_PROFILE_LIST) {
    if (status == 200) {
      WebUiFsSendOemJson(socket, text);
    } else {
      SendText(socket, status, StatusText(status), text);
    }
  } else {
    SendText(socket, status, StatusText(status), text);
  }
  if (status != 504) {
    bmnext_job_release();
  }
}

void ScreenCapture(CSocket *socket) {
  if (!bmnext_request_screen_capture()) {
    SendText(socket, 409, "Conflict", "a screen capture is already in progress\n");
    return;
  }
  char name[BMNEXT_CAPTURE_FILENAME_MAX];
  const u64 start = CTimer::GetClockTicks64();
  bmnext_capture_result result;
  while ((result = bmnext_screen_capture_result(
              name, CTimer::GetClockTicks64() - start >= kTimeout)) ==
         BMNEXT_CAPTURE_PENDING) {
    CScheduler::Get()->MsSleep(kPollMs);
  }
  if (result == BMNEXT_CAPTURE_SAVED) {
    SendText(socket, 200, "OK", name);
  } else if (result == BMNEXT_CAPTURE_TIMED_OUT) {
    SendText(socket, 504, "Gateway Timeout",
             "screen capture timed out; check the Screen Captures list\n");
  } else {
    SendText(socket, 500, "Internal Server Error",
             "could not save the screen capture; see the emulator log\n");
  }
}

// The query's KEY into OUT; FALSE if it isn't there, with the response sent.
boolean Param(CSocket *socket, const char *query, const char *key, char *out,
              unsigned size) {
  if (QueryParam(query, key, out, size) && out[0] != '\0') {
    return TRUE;
  }
  SendText(socket, 400, "Bad Request", "missing or invalid parameter\n");
  return FALSE;
}

void Insert(CSocket *socket, const char *query) {
  char drive[8];
  char as[8];
  char path[600];
  if (!Param(socket, query, "drive", drive, sizeof(drive)) ||
      !WebUiFsImagePath(socket, query, path, sizeof(path))) {
    return;
  }
  enum bmnext_job job = JOB_INSERT;
  if (QueryParam(query, "as", as, sizeof(as))) {
    if (strcmp(as, "cd") == 0) {
      job = JOB_INSERT_CD;
    } else if (strcmp(as, "hd") == 0) {
      job = JOB_INSERT_HARD_DISK;
    } else {
      SendText(socket, 400, "Bad Request", "as: cd or hd\n");
      return;
    }
  }
  Job(socket, job, drive, path);
}

}  // namespace

boolean WebUiJobs(CSocket *socket, boolean is_post, const char *target,
                  const char *query, boolean has_header) {
  if (!is_post) {
    if (strcmp(target, "/api/media") == 0) {
      Job(socket, JOB_MEDIA_LIST, "", "");
    } else if (strcmp(target, "/api/profiles") == 0) {
      Job(socket, JOB_PROFILE_LIST, "", "");
    } else {
      return FALSE;
    }
    return TRUE;
  }

  if (strcmp(target, "/api/screen-capture") != 0 &&
      strncmp(target, "/api/media/", 11) != 0 &&
      strncmp(target, "/api/profiles/", 14) != 0) {
    return FALSE;
  }
  // Another site's page must not be able to do these (see /api/fs/save).
  if (!has_header) {
    SendText(socket, 403, "Forbidden", "missing X-BMNeXT-Web header\n");
    return TRUE;
  }

  char id[40];
  char name[80];
  if (strcmp(target, "/api/screen-capture") == 0) {
    ScreenCapture(socket);
  } else if (strcmp(target, "/api/media/insert") == 0) {
    Insert(socket, query);
  } else if (strcmp(target, "/api/media/eject") == 0) {
    if (Param(socket, query, "drive", id, sizeof(id))) {
      Job(socket, JOB_EJECT, id, "");
    }
  } else if (strcmp(target, "/api/profiles/switch") == 0) {
    if (Param(socket, query, "id", id, sizeof(id))) {
      Job(socket, JOB_PROFILE_SWITCH, id, "");
    }
  } else if (strcmp(target, "/api/profiles/create") == 0) {
    if (Param(socket, query, "name", name, sizeof(name))) {
      Job(socket, JOB_PROFILE_CREATE, name, "");
    }
  } else if (strcmp(target, "/api/profiles/rename") == 0) {
    if (Param(socket, query, "id", id, sizeof(id)) &&
        Param(socket, query, "name", name, sizeof(name))) {
      Job(socket, JOB_PROFILE_RENAME, id, name);
    }
  } else if (strcmp(target, "/api/profiles/delete") == 0) {
    if (Param(socket, query, "id", id, sizeof(id))) {
      Job(socket, JOB_PROFILE_DELETE, id, "");
    }
  } else {
    return FALSE;
  }
  return TRUE;
}

#endif  // BMC64_WEBUI
