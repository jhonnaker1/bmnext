// Small helpers shared by the other modules: DOM lookup, number
// formatting and file-path manipulation.

export const $ = (id) => document.getElementById(id);

// Keep table headers and the mobile sort picker in sync, per view.
export function tableSort({ view, picker, storageKey, firstDir, initial, onChange }) {
  const state = { ...initial };
  const valid = (key, dir) => Object.prototype.hasOwnProperty.call(firstDir, key)
    && (dir === 1 || dir === -1);
  try {
    const stored = JSON.parse(localStorage.getItem(storageKey));
    if (stored && valid(stored.key, stored.dir)) {
      state.key = stored.key;
      state.dir = stored.dir;
    }
  } catch (e) {
    /* no storage */
  }

  function init() {
    const buttons = $(view).querySelectorAll(".fb-sort-h");
    const select = $(picker);
    function showSort() {
      for (const button of buttons) {
        const active = button.dataset.sort === state.key;
        button.parentElement.setAttribute("aria-sort",
          active ? (state.dir === 1 ? "ascending" : "descending") : "none");
        button.dataset.arrow = active ? (state.dir === 1 ? "▲" : "▼") : "";
      }
      select.value = state.key + ":" + state.dir;
    }
    function setSort(key, dir) {
      if (!valid(key, dir)) return;
      Object.assign(state, { key, dir });
      try {
        localStorage.setItem(storageKey, JSON.stringify(state));
      } catch (e) {
        /* no storage */
      }
      showSort();
      onChange();
    }
    for (const button of buttons) {
      button.type = "button";
      button.addEventListener("click", () => {
        const key = button.dataset.sort;
        setSort(key, state.key === key ? -state.dir : firstDir[key]);
      });
    }
    select.addEventListener("change", () => {
      const [key, dir] = select.value.split(":");
      setSort(key, Number(dir));
    });
    showSort();
  }
  return { state, init };
}

export function fmtUptime(secs) {
  secs = Math.floor(secs || 0);
  const d = Math.floor(secs / 86400);
  const h = Math.floor((secs % 86400) / 3600);
  const m = Math.floor((secs % 3600) / 60);
  const s = secs % 60;
  const parts = [];
  if (d) parts.push(d + "d");
  if (d || h) parts.push(h + "h");
  parts.push(m + "m");
  if (!d) parts.push(s + "s");
  return parts.join(" ");
}

export function fmtKB(kb) {
  kb = Number(kb) || 0;
  if (kb < 1024) return kb + " KB";
  const mb = kb / 1024;
  if (mb < 1024) return mb.toFixed(mb < 10 ? 1 : 0) + " MB";
  const gb = mb / 1024;
  return gb.toFixed(gb < 10 ? 2 : 1) + " GB";
}

export function fmtBytes(n) {
  return fmtKB(Math.ceil((Number(n) || 0) / 1024));
}

export function normPath(p) {
  if (!p || p[0] !== "/") p = "/" + (p || "");
  const parts = p.split("/").filter((s) => s && s !== ".");
  return "/" + parts.join("/");
}

export function parentPath(p) {
  p = normPath(p);
  if (p === "/") return "/";
  return normPath(p.slice(0, p.lastIndexOf("/")) || "/");
}
