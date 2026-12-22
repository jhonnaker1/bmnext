//
// profiles.js
//
// BMC64 - A bare metal Commodore emulator for Raspberry Pi
// Copyright (C) 2026 aminch <https://github.com/aminch>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// Modified for BMA800XL from BMC64's src/webui/assets/js/profiles.js, and for
// BMNeXT from BMA800XL's: a profile is a NeXT's settings (src/port/profiles.c),
// so switching restarts the NeXT, not the Pi; new ones are made here too; the
// NeXT's summary rows.
//
// The Profiles page: every profile, what each sets up, and switching to one.
//

import { $ } from "./util.js";
import * as api from "./api.js";
import { openEditor } from "./editor.js";
import { filesHash } from "./files.js";
import { toggleMenu } from "./menu.js";
import { popupAsk, popupConfirm } from "./popup-dialog.js";

const VOL = "SD";
const MAIN_ID = "main";
let loading = false;
let running = "";

function setMsg(text, isErr) {
  $("pf-status").className = "msg" + (isErr ? " err" : "");
  $("pf-status").textContent = text;
}

function el(tag, className, text) {
  const e = document.createElement(tag);
  if (className) e.className = className;
  if (text !== undefined) e.textContent = text;
  return e;
}

const baseName = (path) => path.slice(path.lastIndexOf("/") + 1);

async function editFile(path) {
  const result = await openEditor({ vol: VOL, path, name: baseName(path) });
  if (result.saved && !result.rebooting) loadProfiles();
}

// Text that is cut in the middle when it doesn't fit, so a file name's end
// (its extension) stays readable.
function midCut(text) {
  const v = el("span", "v mid");
  const at = text.length - 10;
  if (at > 0) v.appendChild(el("span", "head", text.slice(0, at)));
  v.appendChild(el("span", "tail", at > 0 ? text.slice(at) : text));
  v.title = text;
  return v;
}

// What it starts with, a row for each disk.
function summaryRows(p) {
  const rows = el("div", "pf-rows");
  for (const d of p.disks) {
    const row = el("span", "pf-row");
    row.append(el("span", "k", d.drive), midCut(d.image));
    rows.appendChild(row);
  }
  if (!p.disks.length) rows.appendChild(el("span", "pf-row", "No disks"));
  return rows;
}

function profileCard(p) {
  const isRunning = p.id === running;
  const folder = p.id === MAIN_ID ? "" : "/profiles/" + p.id;
  const card = el("article", "pf-card");
  if (p.id === MAIN_ID) card.classList.add("pf-main");
  if (isRunning) card.classList.add("running");

  const top = el("div", "pf-top");
  if (p.machine) top.appendChild(el("span", "pf-chip", p.machine));
  if (p.memory_mb) top.appendChild(el("span", "pf-chip video", p.memory_mb + " MB"));
  if (p.dimension) top.appendChild(el("span", "pf-chip video", "NeXTdimension"));
  if (isRunning) top.appendChild(el("span", "pf-badge", "Running"));
  card.append(top, el("div", "pf-name", p.name), summaryRows(p));

  const bar = el("div", "pf-actions");
  if (!isRunning) {
    const b = el("button", "btn btn-primary pf-switch", "▶ Switch to");
    b.type = "button";
    b.title = "Restart the NeXT as " + p.name;
    b.addEventListener("click", () => switchTo(p));
    bar.appendChild(b);
  }
  // Its settings as a quiet link; the rarer actions behind ⋯.
  const files = el("div", "pf-files");
  const edit = el("button", "btn pf-file", "✎ settings");
  edit.type = "button";
  edit.title = "Edit " + folder + "/previous.cfg";
  edit.addEventListener("click", () => editFile(folder + "/previous.cfg"));
  files.appendChild(edit);
  if (p.id !== MAIN_ID) {
    const items = [
      { label: "Open folder", run: () => { location.hash = filesHash(folder); } },
      { label: "Rename…", run: () => renameProfile(p) },
      // As in the menu, the running profile can't be deleted.
      ...(isRunning ? [] : [{ label: "Delete", danger: true, run: () => deleteProfile(p) }]),
    ];
    const b = el("button", "btn act-btn pf-more", "⋯");
    b.type = "button";
    b.title = "More for " + p.name;
    b.setAttribute("aria-label", b.title);
    b.setAttribute("aria-haspopup", "menu");
    b.setAttribute("aria-expanded", "false");
    b.addEventListener("click", () => toggleMenu(b, items));
    files.appendChild(b);
  }
  bar.appendChild(files);
  card.appendChild(bar);
  return card;
}

// ---- switching, new, rename, delete ----

async function switchTo(p) {
  if (!(await popupConfirm({
    title: "Switch to " + p.name + "?",
    text: "The NeXT restarts as it, and BMNeXT starts it at every power-on. " +
          "Shut NeXTSTEP down first, or what it hasn't saved is lost.",
    ok: "Switch and restart",
  }))) return;
  setMsg("Switching to " + p.name + "…");
  let reboots;
  try {
    reboots = await api.switchProfile(p.id);
  } catch (e) {
    setMsg("Could not switch to " + p.name + ": " + e.message, true);
    return;
  }
  if (reboots) {
    setMsg("BMNeXT is rebooting as " + p.name + ". Refresh once it is back.");
    return;
  }
  await loadProfiles();
  setMsg("The NeXT restarted as " + p.name + ".");
}

async function newProfile() {
  const name = await popupAsk({
    title: "New profile",
    text: "It starts with the settings the NeXT has now, and the NeXT goes on running as it.",
    label: "Name", ok: "Create",
  });
  if (!name) return;
  try {
    await api.createProfile(name);
  } catch (e) {
    setMsg("Could not make " + name + ": " + e.message, true);
    return;
  }
  await loadProfiles();
  setMsg("The NeXT now runs as " + name + ".");
}

// As the menu's Rename: only the name changes, not the folder.
async function renameProfile(p) {
  const name = await popupAsk({
    title: "Rename " + p.name, label: "Name", value: p.name, ok: "Rename",
  });
  if (!name || name === p.name) return;
  try {
    await api.renameProfile(p.id, name);
  } catch (e) {
    setMsg("Could not rename " + p.name + ": " + e.message, true);
    return;
  }
  await loadProfiles();
  setMsg("Renamed " + p.name + " to " + name + ".");
}

async function deleteProfile(p) {
  if (!(await popupConfirm({
    title: "Delete " + p.name + "?",
    text: "Its settings are deleted; its disk images are kept. This can't be undone.",
    ok: "Delete",
    danger: true,
  }))) return;
  try {
    await api.deleteProfile(p.id);
  } catch (e) {
    setMsg("Could not delete " + p.name + ": " + e.message, true);
    return;
  }
  await loadProfiles();
  setMsg("Deleted " + p.name + ".");
}

// ---- the page ----

export async function loadProfiles() {
  if (loading) return;
  loading = true;
  setMsg("Loading…");
  try {
    const data = await api.getProfiles();
    running = data.running;
    $("pf-warn").hidden = !data.message;
    $("pf-warn").textContent = data.message;
    const list = $("pf-list");
    list.replaceChildren(...data.profiles.map(profileCard));
    setMsg("");
  } catch (e) {
    setMsg("Could not read the profiles: " + e.message, true);
  } finally {
    loading = false;
  }
}

export function initProfiles() {
  $("pf-new").addEventListener("click", newProfile);
  $("pf-refresh").addEventListener("click", loadProfiles);
  $("pf-shared").addEventListener("click", () => editFile("/bmnext.cfg"));
}
