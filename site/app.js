/* Qareen install page.
 *
 * The page reads site/boards.json, and for the picked board it reads that
 * board's ESP Web Tools manifest. The board is chosen in two steps, maker then
 * board, and every step leaves a real choice on screen: there is no state of
 * this page where the thing you came to do is unavailable and unexplained.
 *
 * Nothing is selected for you. A board is picked by hand, changing the maker
 * clears the board that was picked, and the write button is disabled until a
 * board is chosen, so no one can write an image for a board they are not
 * looking at.
 *
 * The line under the board row is derived from boards.json: the flash class
 * decides which image a board takes, so the count of boards sharing that image
 * is counted from the list, and a board's own facts come from its own entry.
 *
 * Everything it shows about the image - the version, the chip family, the
 * files, their flash offsets, their size on the server - comes from the
 * manifest the installer will act on and from the server itself. The release
 * date, notes and checksum come from site/release.json, which is the release's
 * own metadata; where a value is not published the page says so rather than
 * leaving a blank that reads like a value.
 *
 * Before offering the button it asks the server whether every file the manifest
 * names is really there, and if one is missing it says so above the button
 * rather than letting the installer fail at its last step.
 *
 * The fallback is driven only by what a page can actually detect: whether this
 * browser exposes a serial port, and whether this page is on HTTPS (or
 * localhost, which browsers treat as secure). It never claims to have looked
 * for a device.
 */

(function () {
  "use strict";

  var $ = function (id) { return document.getElementById(id); };

  var els = {
    boardLine: $("board-line"),
    makers: $("makers"),
    devices: $("devices"),
    boardNote: $("board-note"),
    downloadModes: $("download-modes"),
    relVersion: $("rel-version"),
    slot: $("install-slot"),
    preflight: $("preflight"),
    version: $("version"),
    chip: $("chip"),
    imageState: $("image-state"),
    artefact: $("artefact-line"),
    parts: $("parts-body"),
    profiles: $("profiles"),
    summary: $("summary"),
    sumBoard: $("sum-board"),
    sumVersion: $("sum-version"),
    sumSize: $("sum-size"),
    sumSha: $("sum-sha"),
    sumImageLine: $("sum-image-line"),
    sumDate: $("sum-date"),
    sumNotes: $("sum-notes")
  };

  var HAS_SERIAL = "serial" in navigator;
  var SECURE = window.location.protocol === "https:" ||
    /^(localhost|127\.0\.0\.1|\[::1\])$/.test(window.location.hostname);

  var ALL = [];
  var AVAILABLE = [];
  var MAKER = null;
  var CURRENT = null;
  var RELEASE = null;

  function bytes(n) {
    if (n === null || n === undefined) return "unknown";
    if (n < 1024) return n + " B";
    if (n < 1024 * 1024) return (n / 1024).toFixed(1) + " KB";
    return (n / (1024 * 1024)).toFixed(2) + " MB";
  }

  function el(tag, text, cls) {
    var n = document.createElement(tag);
    if (text !== undefined && text !== null) n.textContent = text;
    if (cls) n.className = cls;
    return n;
  }

  function clear(node) {
    while (node && node.firstChild) node.removeChild(node.firstChild);
  }

  /* A HEAD request, because the interesting fact is whether the file the
   * manifest names is actually there, and how big it is. A GitHub Pages 404
   * returns an HTML body, so the content-length of a missing file is not zero
   * and cannot be trusted; the status is what is read here. */
  function head(url) {
    return fetch(url, { method: "HEAD", cache: "no-store" }).then(function (r) {
      if (!r.ok) return null;
      var len = r.headers.get("content-length");
      return { url: url, size: len ? parseInt(len, 10) : null };
    }).catch(function () { return null; });
  }

  function preflight(text) {
    if (!text) {
      els.preflight.hidden = true;
      els.preflight.textContent = "";
      return;
    }
    els.preflight.hidden = false;
    els.preflight.textContent = text;
  }

  function downloadLink(url, label) {
    var a = el("a", label, "download");
    a.href = url;
    a.setAttribute("download", "");
    return a;
  }

  /* --- the release's own metadata ---------------------------------------
   * site/release.json carries what a release has and the manifest cannot say:
   * the date it was cut, the notes for that version, and the SHA-256 of each
   * image. Keyed by the board it belongs to, because every board's image is a
   * different file and one board's checksum on another board's row would be a
   * claim about a file the person is not about to write. The file name and the
   * path are still accepted so a hand-written release.json keeps working.
   */
  function fileMeta(boardId, path) {
    if (!RELEASE || !RELEASE.files) return null;
    if (boardId && RELEASE.files[boardId]) return RELEASE.files[boardId];
    if (!path) return null;
    if (RELEASE.files[path]) return RELEASE.files[path];
    var base = String(path).split("/").pop();
    return RELEASE.files[base] || null;
  }

  function renderNotes(version) {
    clear(els.sumNotes);
    var notes = (RELEASE && RELEASE.notes) || [];
    if (!notes.length) {
      els.sumNotes.appendChild(el("p",
        "No release notes are published for this version.", "summary-line"));
    } else {
      var ul = el("ul", null, "summary-notes");
      notes.forEach(function (n) { ul.appendChild(el("li", n)); });
      els.sumNotes.appendChild(ul);
    }
    if (RELEASE && RELEASE.version && version && RELEASE.version !== version) {
      els.sumNotes.appendChild(el("p",
        "The release metadata published beside this page is for " + RELEASE.version +
        ", not for the " + version + " this manifest offers, so read the date and checksum " +
        "above as unconfirmed for this build.", "summary-line warn"));
    }
  }

  /* --- the line under the board row -------------------------------------
   * Derived from boards.json, not written for one board. The flash size
   * decides which image a board takes, so the class and the number of boards
   * in it are counted from the list itself.
   */
  function classNote(board) {
    if (!board || !board.flash_mb) return "";
    var mb = Number(board.flash_mb) + " MB";
    var peers = ALL.filter(function (b) {
      return b.id !== board.id && Number(b.flash_mb) === Number(board.flash_mb);
    });
    if (!peers.length) {
      return "This is the only " + mb + " board in this list, so it takes an image of its own.";
    }
    var names = peers.map(function (b) { return b.short || b.name; });
    return "One " + mb + " image serves this board and the other " + names.length +
      (names.length === 1 ? " board" : " boards") + " in the " + mb +
      " class (" + names.join(", ") + "); the board is recognised when it boots.";
  }

  function renderNote(board) {
    var text = [];
    var derived = classNote(board);
    // If the list carries no flash class for this board, fall back to the
    // board's own sentence rather than inventing a class for it.
    if (derived) text.push(derived);
    else if (board && board.note) text.push(board.note);
    if (board && board.note_fact) text.push(board.note_fact);
    els.boardNote.textContent = text.join(" ");
  }

  /* --- the install control --------------------------------------------- */

  function renderInstall(board, firstUrl) {
    clear(els.slot);

    if (HAS_SERIAL && SECURE) {
      var button = el("esp-web-install-button");
      button.setAttribute("manifest", board.manifest);
      button.innerHTML =
        '<button slot="activate">Write the image</button>' +
        '<span slot="unsupported">This browser cannot flash a board. Use Chrome or Edge on a desktop.</span>' +
        '<span slot="not-allowed">This page has to be served over HTTPS to reach the serial port.</span>';
      els.slot.appendChild(button);
      if (firstUrl) {
        var beside = el("p", null, "beside");
        beside.appendChild(downloadLink(firstUrl, "or download the .bin"));
        els.slot.appendChild(beside);
      }
      return;
    }

    els.slot.appendChild(el("p", HAS_SERIAL
      ? "This page is not on HTTPS, so the browser will not hand over a serial port. " +
        "Download the image and write it with esptool."
      : "This browser cannot open a serial port. Chrome or Edge on a desktop can. " +
        "Download the image and write it with esptool.", "browser-line"));
    if (firstUrl) els.slot.appendChild(downloadLink(firstUrl, "Download the image (.bin)"));
  }

  /* No board chosen: the control is there, visibly disabled, with the reason
   * beside it. The page never leaves a write button that acts on a board the
   * visitor is not looking at. */
  function renderNothingSelected() {
    clear(els.slot);
    var b = el("button", "Write the image");
    b.type = "button";
    b.disabled = true;
    els.slot.appendChild(b);
    els.slot.appendChild(el("p", "Pick a board above first.", "beside"));
  }

  function clearSelection() {
    CURRENT = null;
    els.boardLine.textContent = "";
    els.boardNote.textContent = "Pick a board above to see which image it takes.";
    els.summary.hidden = true;
    clear(els.sumNotes);
    clear(els.parts);
    els.version.textContent = "\u2014";
    els.chip.textContent = "\u2014";
    els.imageState.textContent = "\u2014";
    els.imageState.className = "";
    els.artefact.textContent = "";
    els.artefact.className = "facts";
    preflight(null);
    renderNothingSelected();
  }

  /* --- the confirmation summary ----------------------------------------
   * One screen before the write: which board, which version, how big the
   * image is, what its checksum is, when it was released, and what it clears.
   */
  function renderSummary(board, manifest, path) {
    var version = (manifest && manifest.version) || "unversioned";
    var meta = fileMeta(board.id, path);
    els.summary.hidden = false;
    els.sumBoard.textContent = board.name;
    els.sumVersion.textContent = version;
    els.sumSize.textContent = "checking the server\u2026";
    els.sumSize.className = "summary-value";
    // Absence is stated for the board it is true of. A checksum borrowed from another board
    // would be a claim about a file the person is not about to write.
    els.sumSha.textContent = (meta && meta.sha256) || "not published for this board";
    els.sumDate.textContent = (RELEASE && RELEASE.date) || "not published";
    if (els.sumImageLine) {
      els.sumImageLine.textContent = (meta && meta.sha256)
        ? "This board's image is the one the release published: the SHA-256 above is that file's, and the size on the right is measured from this server."
        : "No checksum is published for this board's image, so this page cannot show that the file you would write is the one that was built.";
    }
    renderNotes(version);
  }

  /* --- a board that has an image ---------------------------------------- */

  function renderAvailable(board) {
    els.boardLine.innerHTML = "";
    els.boardLine.appendChild(el("b", board.name));
    els.boardLine.appendChild(el("span", board.profile, "profile"));
    renderNote(board);

    clear(els.parts);

    // The release metadata is read once, in parallel with the board list; wait
    // for it so the summary never prints "not published" for a value that is
    // simply still loading.
    return releaseReady.then(function () {
      return fetch(board.manifest, { cache: "no-store" });
    })
      .then(function (r) {
        if (!r.ok) throw new Error("manifest " + r.status);
        return r.json();
      })
      .then(function (manifest) {
        var build = (manifest.builds || [])[0] || {};
        var parts = build.parts || [];

        els.version.textContent = manifest.version || "unversioned";
        els.relVersion.textContent = manifest.version || "unversioned";
        els.chip.textContent = build.chipFamily || "ESP32-S3";

        // The manifest's own paths are relative to the manifest, which is the
        // rule ESP Web Tools applies; resolve them the same way so what this
        // page prints and links is the URL the installer will fetch.
        var base = new URL(board.manifest, window.location.href);
        var urls = parts.map(function (part) { return new URL(part.path, base).href; });

        renderSummary(board, manifest, parts[0] ? parts[0].path : "");

        var checks = parts.map(function (part, i) {
          var row = el("tr");
          row.appendChild(el("td", part.path));
          row.appendChild(el("td", "0x" + Number(part.offset).toString(16), "num"));
          var sizeCell = el("td", "checking\u2026");
          row.appendChild(sizeCell);
          els.parts.appendChild(row);
          return head(urls[i]).then(function (info) {
            if (info) {
              sizeCell.textContent = bytes(info.size);
              sizeCell.className = "status-ok";
            } else {
              sizeCell.textContent = "not on this server";
              sizeCell.className = "status-missing";
            }
            return info;
          });
        });

        renderInstall(board, urls[0]);

        return Promise.all(checks).then(function (infos) {
          var missing = infos.filter(function (i) { return !i; }).length;

          // The summary's size is the size of the file the installer fetches,
          // measured on the server, not a number copied into the page.
          var first = infos[0];
          if (first) {
            els.sumSize.textContent = bytes(first.size);
          } else {
            els.sumSize.textContent = "not on this server";
            els.sumSize.className = "summary-value missing";
          }

          if (missing === infos.length) {
            els.imageState.textContent = "missing";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent =
              "The manifest names an image that is not on this server. The site was published " +
              "without the release asset beside it, so the installer would fail at its last step.";
            preflight("The image the manifest names is not on this server yet, so the installer " +
              "would fail at its last step. It appears when a release is published; the download " +
              "link below points at the same path the installer fetches.");
          } else if (missing > 0) {
            els.imageState.textContent = "incomplete";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent =
              missing + " of " + infos.length + " files named by the manifest are not on this server.";
            preflight(missing + " of " + infos.length + " files the manifest names are not on this " +
              "server, so the installer would fail at its last step.");
          } else {
            els.imageState.textContent = "present";
            els.imageState.className = "status-ok";
            els.artefact.className = "facts status-ok";
            els.artefact.textContent =
              "Every file the manifest names is on this server. The installer reads the version, " +
              "the chip family and the offsets from the same manifest this table was built from.";
            preflight(null);
          }
        });
      })
      .catch(function (err) {
        els.summary.hidden = true;
        els.imageState.textContent = "manifest unreadable";
        els.imageState.className = "status-missing";
        els.artefact.className = "facts status-missing";
        els.artefact.textContent =
          "The manifest for this board could not be read (" + err.message + "), so the installer " +
          "would have nothing to act on.";
        preflight("The manifest for this board could not be read (" + err.message + "), so the " +
          "installer would have nothing to act on.");
        clear(els.slot);
      });
  }

  function renderNoImage(board) {
    els.boardLine.textContent = "No image is published for any board profile yet.";
    els.summary.hidden = true;
    els.imageState.textContent = "none";
    els.imageState.className = "status-missing";
    clear(els.slot);
    preflight(board
      ? "What has to exist first: " + (board.needs || "a merged factory image for a profile, and a manifest beside it.")
      : "What has to exist first: a merged factory image for a profile, and a manifest beside it.");
  }

  function renderProfiles(boards) {
    clear(els.profiles);
    if (!boards.length) {
      els.profiles.appendChild(el("li", "None. Every profile in the tree has an image."));
      return;
    }
    boards.forEach(function (b) {
      var li = el("li");
      li.appendChild(el("b", b.name));
      li.appendChild(document.createTextNode(" \u00b7 " + b.profile + " \u2014 " + (b.needs || "no image yet.")));
      els.profiles.appendChild(li);
    });
  }

  function pick(boards, board) {
    CURRENT = board;
    if (board.status === "available") return renderAvailable(board);
    els.boardLine.innerHTML = "";
    els.boardLine.appendChild(el("b", board.name));
    els.boardLine.appendChild(el("span", board.profile, "profile"));
    renderNote(board);
    els.summary.hidden = true;
    clear(els.slot);
    clear(els.parts);
    els.version.textContent = "no build";
    els.chip.textContent = "ESP32-S3";
    els.imageState.textContent = "none";
    els.imageState.className = "status-missing";
    els.artefact.textContent = "";
    els.artefact.className = "facts";
    preflight("What has to exist first: " + (board.needs || "a merged factory image for this profile, and a manifest beside it."));
    return Promise.resolve();
  }

  /* --- the picker ------------------------------------------------------
   * Maker, then board, both as rows of real buttons. The rows are built from
   * boards.json so a board the builder adds needs no change here. A maker
   * change clears the board that was picked: the note, the summary and the
   * write button all describe the board that is actually selected, and with
   * nothing selected there is nothing to write.
   */

  function renderMakers() {
    clear(els.makers);
    var makers = [];
    AVAILABLE.forEach(function (b) {
      if (makers.indexOf(b.maker) < 0) makers.push(b.maker);
    });
    makers.forEach(function (m) {
      var b = el("button", m, "choice");
      b.type = "button";
      b.setAttribute("aria-pressed", m === MAKER ? "true" : "false");
      if (m === MAKER) b.classList.add("is-on");
      b.addEventListener("click", function () {
        MAKER = m;
        clearSelection();
        renderMakers();
        renderDevices();
      });
      els.makers.appendChild(b);
    });
  }

  function renderDevices() {
    clear(els.devices);
    AVAILABLE.filter(function (b) { return b.maker === MAKER; })
      .forEach(function (board) {
        var b = el("button", board.short || board.name, "choice");
        b.type = "button";
        if (CURRENT && board.id === CURRENT.id) {
          b.classList.add("is-on");
          b.setAttribute("aria-pressed", "true");
        } else {
          b.setAttribute("aria-pressed", "false");
        }
        b.addEventListener("click", function () {
          pick(ALL, board);
          renderDevices();
        });
        els.devices.appendChild(b);
      });
  }

  function renderDownloadModes() {
    clear(els.downloadModes);
    AVAILABLE.forEach(function (board) {
      var li = el("li");
      li.appendChild(el("b", board.short || board.name));
      li.appendChild(document.createTextNode(": " + (board.download_mode ||
        "hold BOOT, tap RESET, release BOOT.")));
      els.downloadModes.appendChild(li);
    });
  }

  /* The release's own metadata is optional: a page with no release.json still
   * works and says the date, the notes and the checksum are not published. */
  var releaseReady = fetch("release.json", { cache: "no-store" })
    .then(function (r) { return r.ok ? r.json() : null; })
    .catch(function () { return null; })
    .then(function (data) { RELEASE = data || null; });

  fetch("boards.json", { cache: "no-store" })
    .then(function (r) { return r.json(); })
    .then(function (data) {
      ALL = data.boards || [];
      AVAILABLE = ALL.filter(function (b) { return b.status === "available"; });

      renderProfiles(ALL.filter(function (b) { return b.status !== "available"; }));

      if (!AVAILABLE.length) {
        els.boardNote.textContent = "";
        renderNoImage(ALL[0]);
        return;
      }

      // A maker is shown, but no board is chosen for the visitor.
      MAKER = AVAILABLE[0].maker;
      renderDownloadModes();
      renderMakers();
      renderDevices();
      clearSelection();

      // The release chip can say which version is published before a board is
      // chosen; the manifest's own version replaces it as soon as one is.
      return releaseReady.then(function () {
        if (!CURRENT && RELEASE && RELEASE.version) {
          els.relVersion.textContent = RELEASE.version;
        }
      });
    })
    .catch(function (err) {
      els.boardLine.textContent = "site/boards.json could not be read (" + err.message + ").";
      els.version.textContent = "unavailable";
      els.imageState.textContent = "board list unreadable";
      els.artefact.textContent = "site/boards.json could not be read: " + err.message;
      els.boardNote.textContent = "The board list could not be read, so nothing can be picked here. " +
        "docs/FLASHING.md has the esptool line that writes the image by hand.";
      preflight("site/boards.json could not be read (" + err.message + "), so this page cannot say " +
        "what it would write.");
    });
})();
