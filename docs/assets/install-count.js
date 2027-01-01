// Counts finished web installs, with no cookies, IDs or analytics service.
//
// GitHub already shows how often each release file was downloaded. When an
// install finishes, this page downloads one tiny file from the "web-installs"
// release, so that file's download count is the number of installs.
// See the counts at https://github.com/herovello/VT-Imp-Dial/releases/tag/web-installs
(() => {
  if (location.hostname !== "herovello.github.io") return; // not local copies or forks
  const files = "https://github.com/herovello/VT-Imp-Dial/releases/download/web-installs/";
  const counted = new WeakSet();

  // ESP Web Tools has no "install finished" event, so this reads the state of its
  // dialog. The names are internal to it: check them when changing its version.
  setInterval(() => {
    const dialog = document.querySelector("ewt-install-dialog");
    const state = dialog?._installState;
    if (state?.state !== "finished" || counted.has(state)) return;
    counted.add(state);
    const file = String(dialog.manifestPath).includes("speaker") ? "speaker-install.txt"
      : dialog._installErase ? "dial-new-install.txt" // Erase device was ticked
      : "dial-update.txt";
    fetch(files + file, {
      mode: "no-cors", credentials: "omit", cache: "no-store",
      referrerPolicy: "no-referrer", keepalive: true,
    }).catch(() => {}); // never get in the way of the install
  }, 500);
})();
