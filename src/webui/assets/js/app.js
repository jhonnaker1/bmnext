// Entry point: wires the modules together and switches between views.
//
//   api.js        every /api/* call
//   util.js       DOM lookup, formatting, path helpers
//   machine.js    the running machine and what the web UI can do on it
//   dashboard.js  status polling, hardware / storage meters, reboot & reset
//   media.js      disks in the NeXT's drives
//   files.js      file browser (SD card and USB sticks)
//   screen-captures.js  screen capture list and preview
//   profiles.js   profiles: more than one NeXT on the card
//   popup-dialog.js  questions
//   menu.js       pop-up menu for a file row's Actions button
//   editor.js     overlay editor for config files

import { $ } from "./util.js";
import { initDashboard, refreshVolumes, startStatusPolling } from "./dashboard.js";
import { initFiles, loadDir, filesHash, pathFromHash } from "./files.js";
import { initEditor } from "./editor.js";
import { loadMachine } from "./machine.js";
import { refreshDisks } from "./media.js";
import { initProfiles, loadProfiles } from "./profiles.js";
import { initScreenCaptures, showScreenCaptures, hideScreenCaptures } from "./screen-captures.js";

function route() {
  const hash = location.hash || "#/dashboard";
  const view = hash.startsWith("#/files") ? "files"
             : hash === "#/screen-captures" ? "screen-captures"
             : hash === "#/profiles" ? "profiles" : "dashboard";
  $("view-dashboard").hidden = view !== "dashboard";
  $("view-files").hidden = view !== "files";
  $("view-profiles").hidden = view !== "profiles";
  $("view-screen-captures").hidden = view !== "screen-captures";
  if (view !== "screen-captures") hideScreenCaptures();
  $("fb-drop").hidden = view !== "files";

  document.querySelectorAll(".nav-item[data-view]").forEach((el) => {
    el.classList.toggle("active", el.dataset.view === view);
  });

  if (view === "files") {
    loadDir(pathFromHash());
  } else if (view === "screen-captures") {
    showScreenCaptures();
  } else if (view === "profiles") {
    loadProfiles();
  } else {
    refreshVolumes();
    refreshDisks();
  }
}

initDashboard();
initFiles();
initEditor();
initScreenCaptures();
initProfiles();

$("qa-files").addEventListener("click", () => { location.hash = filesHash("/"); });
window.addEventListener("hashchange", route);

// The file actions depend on the machine, so know it before the first view.
await loadMachine();
route();
startStatusPolling();
