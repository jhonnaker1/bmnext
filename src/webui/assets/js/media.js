// The disks in the NeXT's drives (GET /api/media): the dashboard's Disks card,
// and putting a disk image from the Files page in a drive.

import { $ } from "./util.js";
import * as api from "./api.js";
import { isDiskImage } from "./machine.js";
import { popupConfirm } from "./popup-dialog.js";

const KINDS = {
  hd: "hard disk", cd: "CD-ROM", "scsi-floppy": "floppy", optical: "optical disk",
  floppy: "floppy",
};
const FLOPPY_SIZES = [737280, 1474560, 2949120];

let drives = [];

// Asks which drives there are. On failure the last answer stays.
export async function loadDrivesInUse() {
  drives = (await api.getMedia()).drives;
}

const fileName = (path) => path.slice(path.lastIndexOf("/") + 1);

// ---- the Disks card ----

function message(text, isErr = false) {
  $("action-msg").className = isErr ? "msg err" : "msg";
  $("action-msg").textContent = text;
}

async function eject(d, button) {
  if (d.kind === "hd" && !(await popupConfirm({
    title: "Take out " + d.name + "?",
    text: "The NeXT restarts without its hard disk " + fileName(d.image) +
          ". Shut NeXTSTEP down first, or what it hasn't saved is lost.",
    ok: "Take out and restart",
    danger: true,
  }))) return;
  button.disabled = true;
  try {
    await api.ejectDisk(d.id);
    message("Ejected " + fileName(d.image) + ".");
  } catch (e) {
    message("Could not eject " + fileName(d.image) + " — " + e.message, true);
  }
  refreshDisks();
}

// Drives there are: the unused SCSI disks aren't shown.
export async function refreshDisks() {
  try {
    await loadDrivesInUse();
  } catch (e) {
    return;   // the status shows that it's offline
  }
  const box = $("d-drives");
  // Not from under a finger or the keyboard when nothing has changed.
  const state = JSON.stringify(drives);
  if (box.dataset.state === state && !box.querySelector(":disabled")) return;
  box.dataset.state = state;
  box.replaceChildren();
  for (const d of drives) {
    if (!d.connected) continue;
    const unit = document.createElement("span");
    unit.className = "unit";
    unit.textContent = d.name;
    const img = document.createElement("span");
    img.className = d.inserted ? "img" : "img empty";
    img.textContent = d.inserted ? fileName(d.image) : "(empty)";
    img.title = d.image;
    const kind = document.createElement("span");
    kind.className = "kind";
    kind.textContent = KINDS[d.kind] +
      (d.inserted && d.protected && d.kind !== "cd" ? ", write protected" : "");
    const text = document.createElement("div");
    text.append(img, kind);
    const button = document.createElement("button");
    button.type = "button";
    button.className = "btn";
    button.textContent = d.kind === "hd" ? "Take out" : "Eject";
    button.setAttribute("aria-label", button.textContent + " " + d.name);
    button.style.visibility = d.inserted ? "" : "hidden";
    button.addEventListener("click", () => eject(d, button));
    box.append(unit, text, button);
  }
  $("d-no-drives").hidden = box.childElementCount > 0;
}

// ---- putting one in, from the Files page ----

const extOf = (name) => (name.split(".").pop() || "").toLowerCase();

async function insert(drive, as, e, vol, path, show) {
  const restarts = as === "hd" || !drive.connected;
  if (restarts && !(await popupConfirm({
    title: (as === "hd" ? "Add " + e.name + " as a hard disk?"
                        : "Put " + e.name + " in " + drive.name + "?"),
    text: "It becomes " + drive.name + ", which the NeXT has to restart for. " +
          "Shut NeXTSTEP down first, or what it hasn't saved is lost.",
    ok: "Restart the NeXT",
  }))) return;
  show("Putting " + e.name + " in " + drive.name + "…");
  try {
    await api.insertDisk(drive.id, vol, path, as);
    show(e.name + " is in " + drive.name + "." + (restarts ? " The NeXT restarted." : ""));
  } catch (err) {
    show("Could not put " + e.name + " in " + drive.name + " — " + err.message, true);
  }
  loadDrivesInUse().catch(() => {});
}

// The Actions of file `e` that put it in a drive. SHOW(text, isErr) tells how
// it went.
export function insertActions(e, vol, path, show) {
  const ext = extOf(e.name);
  if (!isDiskImage(ext)) return [];
  const items = [];
  const add = (label, drive, as) => {
    if (drive) items.push({ label, run: () => insert(drive, as, e, vol, path, show) });
  };
  const scsi = drives.filter((d) => d.id.startsWith("sd"));
  const free = scsi.find((d) => d.kind === "none");
  if (FLOPPY_SIZES.includes(e.size)) {
    add("Insert in the Floppy Drive", drives.find((d) => d.id === "fd0"));
    return items;
  }
  if (ext !== "od" && ext !== "hd" && ext !== "sd") {
    const cd = scsi.find((d) => d.kind === "cd");
    add("Insert as CD-ROM", cd || free, cd ? "" : "cd");
  }
  const optical = drives.filter((d) => d.kind === "optical");
  const connected = optical.find((d) => d.connected);
  if (ext === "od" || (connected && ext !== "iso" && ext !== "cdr")) {
    add("Insert in the Optical Drive", connected || optical[0]);
  }
  if (ext !== "iso" && ext !== "cdr" && ext !== "od") {
    add("Add as a Hard Disk", free, "hd");
  }
  return items;
}
