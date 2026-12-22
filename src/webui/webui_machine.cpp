//
// webui_machine.cpp
//
// Modified for BMA800XL: the Atari 800XL's name, settings file and the
// file types atari800 can start, in place of BMC64's machines.
// Changed for BMCoco, BMApple2 and BMAtariST, and for BMNeXT: the NeXT.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     https://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "webui.h"

#if BMC64_WEBUI

#include "webui_machine.h"

#include <stdio.h>

// The machine running (src/port/platform.c).
extern "C" const char *bmnext_machine_text(void);

namespace {

// The disk images the NeXT can start from (emu_autostart_interrupt() in
// src/port/platform.c makes them its first SCSI disk and restarts it).
const char *const kRunTypes[] = {
    "dsk", "img", "dd", "hd", "sd", "raw", 0,
};

// And those that can go in one of its drives (as the menu's disk_exts).
const char *const kDiskTypes[] = {
    "dsk", "img", "iso", "cdr", "raw", "hd", "sd", "dd", "od", "fd", "bin", 0,
};

const WebUiMachine kMachine = {
    "/previous.cfg", kRunTypes, kDiskTypes,
};

// The types as the inside of a JSON list. FALSE if they don't fit.
boolean TypesJson(const char *const *types, char *out, unsigned size) {
  unsigned used = 0;
  for (const char *const *type = types; *type != 0; type++) {
    int n = snprintf(out + used, size - used, "%s\"%s\"", used == 0 ? "" : ",",
                     *type);
    if (n < 0 || (unsigned) n >= size - used) return FALSE;
    used += (unsigned) n;
  }
  out[used] = '\0';
  return TRUE;
}

char Lower(char c) {
  return (c >= 'A' && c <= 'Z') ? (char) (c - 'A' + 'a') : c;
}

}  // namespace

const WebUiMachine *WebUiMachineGet(void) {
  return &kMachine;
}

const char *WebUiMachineName(void) {
  return bmnext_machine_text();
}

boolean WebUiMachineCanRun(const char *ext) {
  for (const char *const *type = kMachine.run_types; *type != 0; type++) {
    const char *a = ext;
    const char *b = *type;
    while (*a != '\0' && Lower(*a) == *b) {
      a++;
      b++;
    }
    if (*a == '\0' && *b == '\0') return TRUE;
  }
  return FALSE;
}

int WebUiMachineCapsJson(char *out, unsigned size) {
  char run[128];
  char disk[128];
  if (!TypesJson(kMachine.run_types, run, sizeof(run)) ||
      !TypesJson(kMachine.disk_types, disk, sizeof(disk))) {
    return -1;
  }

  int length = snprintf(out, size,
                        "{\"settings\":\"%s\",\"run\":[%s],\"disk\":[%s]}",
                        kMachine.settings, run, disk);
  if (length < 0 || (unsigned) length >= size) return -1;
  return length;
}

#endif  // BMC64_WEBUI
