/* Qareen install page.
 *
 * One image per board. site/boards.json carries one row per board the release
 * publishes an image for, and the page names the chosen board in the picker and
 * again in the summary that sits directly above the write button, so the board
 * is on screen before anything is clicked. A board's own sentence about what it
 * cannot do is on the page too, because a person who finds that out after
 * flashing has been told the wrong thing by omission. The page reads
 * that entry rather than offering a choice it cannot honour.
 *
 * What it prints as the version, the size and the checksum comes from one
 * place: site/release.json, which the deploy writes from the release it is
 * publishing and from the image bytes it downloaded from that release. The
 * manifest beside it supplies only what the installer needs - the file path,
 * the flash offset and the chip family. If the manifest's version and the
 * release's version disagree, or the release publishes no size or no checksum
 * for this board, the page says it cannot verify what it would write and the
 * write button stays disabled. It never prints a number it cannot tie to the
 * file the browser would download.
 *
 * The size is the release's byte count, not a Content-Length header: GitHub
 * Pages serves this file gzip-encoded to a browser, so the header reports the
 * compressed transfer size (1.07 MB for a 1.87 MB image) and reading it would
 * print a number that is not the file's.
 *
 * Before offering the button it asks the server whether the file the manifest
 * names is really there, and if it is missing it says so above the button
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
    boardPick: $("board-pick"),
    boardPickWrap: $("board-pick-wrap"),
    boardLine: $("board-line"),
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
    summary: $("summary"),
    sumBoard: $("sum-board"),
    sumVersion: $("sum-version"),
    sumCommit: $("sum-commit"),
    sumSize: $("sum-size"),
    sumSha: $("sum-sha"),
    sumImageLine: $("sum-image-line"),
    sumDate: $("sum-date"),
    sumNotes: $("sum-notes"),
    flashLine: $("flash-line"),
    boardTell: $("board-tell"),
    afterWrite: $("after-write"),
    releaseLink: $("release-link")
  };

  var HAS_SERIAL = "serial" in navigator;
  var SECURE = window.location.protocol === "https:" ||
    /^(localhost|127\.0\.0\.1|\[::1\])$/.test(window.location.hostname);

  var BOARD = null;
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

  /* A HEAD request answers one question: is the file the manifest names on
   * this server at all. Its Content-Length is deliberately not read, because
   * the answer a browser gets is the gzip-compressed size. */
  function present(url) {
    return fetch(url, { method: "HEAD", cache: "no-store" })
      .then(function (r) { return r.ok; })
      .catch(function () { return false; });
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
   * site/release.json is written by the deploy from the release it publishes:
   * the tag's version, the release's published date, and the byte count and
   * SHA-256 of each image, taken from the file the deploy downloaded and put
   * on this server. That is why the page prints these numbers and no others.
   */
  function fileMeta(boardId) {
    if (!RELEASE || !RELEASE.files || !boardId) return null;
    return RELEASE.files[boardId] || null;
  }

  /* What can be tied to the file the browser would download. A version, a byte
   * count and a checksum, and a manifest that names the same version. Anything
   * less and the page says it cannot verify instead of printing a number. */
  function checkRelease(board, manifest) {
    var ver = (RELEASE && RELEASE.version) || null;
    var meta = fileMeta(board.id);
    var sha = (meta && meta.sha256) || null;
    var size = (meta && typeof meta.bytes === "number") ? meta.bytes : null;
    var manVer = (manifest && manifest.version) || null;
    var reason = null;
    if (!RELEASE) reason = "no release metadata is published beside this page";
    else if (!ver) reason = "the release metadata names no version";
    else if (!sha) reason = "the release publishes no checksum for this board";
    else if (size === null) reason = "the release publishes no size for this board";
    else if (manVer && manVer !== ver) {
      reason = "the manifest offers " + manVer + " and the release metadata describes " + ver;
    }
    return {
      version: ver, size: size, sha: sha, manifestVersion: manVer,
      verified: reason === null, reason: reason
    };
  }

  function renderNotes() {
    clear(els.sumNotes);
    var notes = (RELEASE && RELEASE.notes) || [];
    if (!notes.length) {
      /* This used to read "No release notes are published for this version" while the
       * release carried six. The metadata the page reads has an empty notes array, and
       * the page has no business turning that into a claim about the release: it says
       * what it knows, which is that it does not show them, and points at them. */
      var line = el("p", null, "summary-line");
      line.appendChild(document.createTextNode("This page does not show the release notes. "));
      var a = el("a", "They are on the release page.", "release-notes-link");
      a.href = (RELEASE && RELEASE.tag)
        ? "https://github.com/nada2502ali/qareen/releases/tag/" + RELEASE.tag
        : "https://github.com/nada2502ali/qareen/releases";
      line.appendChild(a);
      els.sumNotes.appendChild(line);
      return;
    }
    var ul = el("ul", null, "summary-notes");
    notes.forEach(function (n) { ul.appendChild(el("li", n)); });
    els.sumNotes.appendChild(ul);
  }

  /* --- the install control --------------------------------------------- */

  /* Nothing chosen yet.
   *
   * The page used to open on the first row of boards.json, so it pre-named a board the visitor may not be holding.
   * Flashing the wrong image is the one mistake this page exists to prevent, and a default is the page making that
   * mistake easy: with four boards it would be wrong for three of them. With more than one board nothing is chosen
   * until the person chooses - no board name, no note, no numbers, and a button that says what to do rather than
   * one that is merely disabled. With exactly one board it selects itself, because there is nothing to choose. */
  function renderUnchosen() {
    els.boardLine.innerHTML = "";
    els.boardNote.textContent = "";
    /* The confirm block is the last thing that showed a board's numbers, so it goes rather than staying with the
     * previous board's size and checksum under a page that names no board. */
    els.summary.hidden = true;
    clear(els.parts);
    clear(els.downloadModes);
    els.version.textContent = "not chosen";
    /* The release tab is about the release, not the board: it keeps the published version whether or not a board
     * is chosen, and it is filled from the metadata that is read in parallel with the board list. */
    els.relVersion.textContent = (RELEASE && RELEASE.version) || "not published";
    releaseReady.then(function () {
      els.relVersion.textContent = (RELEASE && RELEASE.version) || "not published";
    });
    els.chip.textContent = "ESP32-S3";
    els.imageState.textContent = "no board chosen";
    els.artefact.textContent = "No board is chosen, so there is no image to name. " +
      "Pick the board in your hand above; docs/FLASHING.md has the esptool line if you would rather write " +
      "the image by hand.";
    clear(els.slot);
    var b = el("button", "Choose your board first");
    b.type = "button";
    b.disabled = true;
    els.slot.appendChild(b);
    els.slot.appendChild(el("p", "The image has to be the one built for the board in your hand, so this " +
      "page will not offer one until it knows which board that is.", "beside"));
  }

  function renderBlocked(reason) {
    clear(els.slot);
    var b = el("button", "Write the image");
    b.type = "button";
    b.disabled = true;
    els.slot.appendChild(b);
    els.slot.appendChild(el("p", reason, "beside"));
  }

  function renderInstall(board, firstUrl, verified, reason) {
    clear(els.slot);

    if (!verified) {
      renderBlocked("This page cannot verify what it would write: " + reason +
        ". The button stays disabled until the release publishes a version, a size and a checksum " +
        "for this board.");
      return;
    }

    /* The installer decides whether this browser can flash. ESP Web Tools picks its own
     * path - WebSerial on desktop, WebUSB on Android - and this page used to gate on
     * "serial" in navigator, which Android does not expose, so a phone was told it could
     * not flash a board the embedded installer has a path for. */
    if (SECURE) {
      var button = el("esp-web-install-button");
      button.setAttribute("manifest", board.manifest);
      /* The board's name, from boards.json, as text: the label used to say T-Embed CC1101 whatever board the
       * page was writing to, which is the same defect as a manifest naming another board's image. */
      var activate = el("button");
      activate.setAttribute("slot", "activate");
      activate.textContent = "Write the image to " + board.name;
      var unsupported = el("span");
      unsupported.setAttribute("slot", "unsupported");
      unsupported.textContent = "This browser cannot flash a board. Use Chrome or Edge on a desktop.";
      var notAllowed = el("span");
      notAllowed.setAttribute("slot", "not-allowed");
      notAllowed.textContent = "This page has to be served over HTTPS to reach the serial port.";
      button.appendChild(activate);
      button.appendChild(unsupported);
      button.appendChild(notAllowed);
      els.slot.appendChild(button);
      if (els.afterWrite) els.afterWrite.hidden = false;
      if (firstUrl) {
        var beside = el("p", null, "beside");
        beside.appendChild(downloadLink(firstUrl, "or download the .bin"));
        els.slot.appendChild(beside);
      }
      /* One state, one message. The element's three slots all render when the custom
       * element never gets defined - a blocked unpkg, an offline network, a CDN outage -
       * so the page showed the button, "this browser cannot flash" and "this page has to
       * be served over HTTPS" at once, and the button did nothing. If the element is not
       * defined shortly after it was asked for, the page says that instead. */
      var wanted = button;
      window.setTimeout(function () {
        if (!window.customElements || window.customElements.get("esp-web-install-button")) return;
        if (!wanted.parentNode) return;
        clear(els.slot);
        els.slot.appendChild(el("p",
          "The installer did not load. It comes from unpkg.com, and it did not arrive - a blocked " +
          "CDN or an offline network does that. Reload the page, or write the image by hand with the " +
          "esptool line under the details below.",
          "browser-line"));
        if (firstUrl) els.slot.appendChild(downloadLink(firstUrl, "Download the image (.bin)"));
      }, 8000);
      return;
    }

    els.slot.appendChild(el("p", HAS_SERIAL
      ? "This page is not on HTTPS, so the browser will not hand over a serial port. " +
        "Download the image and write it with esptool."
      : "This browser cannot open a serial port. Chrome or Edge on a desktop can. " +
        "Download the image and write it with esptool.", "browser-line"));
    if (firstUrl) els.slot.appendChild(downloadLink(firstUrl, "Download the image (.bin)"));
  }

  /* --- the confirmation summary ----------------------------------------
   * One screen before the write: which board, which version, how big the
   * image is, what its checksum is, when it was released, and what it clears.
   * It is on screen from the moment the board list loads, so the board is
   * named before the button is offered, not after it is pressed.
   */
  function renderSummary(board, state) {
    els.summary.hidden = false;
    els.sumBoard.textContent = board.name;
    els.sumVersion.textContent = state.version || "not published";
    // The revision the image was built from. A version alone is a number two builds can share; the
    // commit is what a person checks against the repository, and the page prints it or says it is
    // not published rather than leaving a plausible version standing on its own.
    var commit = (RELEASE && RELEASE.commit) || null;
    els.sumCommit.textContent = commit ? commit.slice(0, 12) : "not published";
    els.sumCommit.className = commit ? "summary-value" : "summary-value missing";
    els.sumSize.textContent = state.size === null ? "not published" : bytes(state.size);
    els.sumSize.className = state.size === null
      ? "summary-value missing" : "summary-value";
    els.sumSha.textContent = state.sha || "not published";
    els.sumDate.textContent = (RELEASE && RELEASE.date) || "not published";
    if (els.sumImageLine) {
      els.sumImageLine.textContent = state.verified
        ? "These are the release's own numbers for the file this page fetches: " +
          state.size + " bytes, and the SHA-256 above. The checksum was taken from the same " +
          "asset the browser downloads." +
          (commit ? "" : " The release names no commit, so the image cannot be tied to a " +
            "revision of the source.")
        : "This page cannot verify what it would write: " + state.reason +
          ". Nothing here is a guess: a value it cannot tie to the published file reads as not " +
          "published.";
      els.sumImageLine.className = state.verified ? "summary-line" : "summary-line warn";
    }
    renderNotes();
  }

  /* --- the board the page writes to ------------------------------------- */

  function renderBoardFacts(board) {
    els.boardLine.innerHTML = "";
    els.boardLine.appendChild(el("b", board.name));
    els.boardLine.appendChild(el("span", board.profile, "profile"));
    if (els.boardTell) els.boardTell.textContent = board.tell || "";
    els.boardNote.textContent = board.note || "";

    clear(els.downloadModes);
    var li = el("li");
    li.appendChild(el("b", board.short || board.name));
    li.appendChild(document.createTextNode(": " + (board.download_mode ||
      "hold BOOT, tap RESET, release BOOT.")));
    els.downloadModes.appendChild(li);
  }

  function renderAvailable(board) {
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
        var state = checkRelease(board, manifest);

        els.version.textContent = state.version || state.manifestVersion || "not published";
        els.relVersion.textContent = state.version || state.manifestVersion || "not published";
        els.chip.textContent = build.chipFamily || "ESP32-S3";
        /* The flash class is the board's, never the page's: this sentence said 16 MB for
         * every board until the 8 MB one arrived, and the Cardputer's partition table ends
         * at exactly 0x800000. Derived from boards.json, which is derived from the manifest. */
        if (els.flashLine) {
          els.flashLine.textContent = (typeof board.flash_mb === "number")
            ? "a " + board.flash_mb + " MB flash layout"
            : "the flash layout of the board you choose";
        }

        renderSummary(board, state);

        // The manifest's own paths are relative to the manifest, which is the
        // rule ESP Web Tools applies; resolve them the same way so what this
        // page prints and links is the URL the installer will fetch.
        var base = new URL(board.manifest, window.location.href);
        var urls = parts.map(function (part) { return new URL(part.path, base).href; });

        var checks = parts.map(function (part, i) {
          var row = el("tr");
          row.appendChild(el("td", part.path));
          row.appendChild(el("td", "0x" + Number(part.offset).toString(16), "num"));
          var sizeCell = el("td");
          // One part per board today, so the release's byte count is this
          // file's size. With more than one part the page cannot split the
          // release's number, and it says so rather than dividing it.
          if (parts.length === 1 && state.size !== null) {
            sizeCell.textContent = bytes(state.size);
          } else {
            sizeCell.textContent = "not published";
          }
          row.appendChild(sizeCell);
          els.parts.appendChild(row);
          return present(urls[i]);
        });

        renderInstall(board, urls[0], state.verified, state.reason);

        return Promise.all(checks).then(function (found) {
          var missing = found.filter(function (ok) { return !ok; }).length;

          if (missing === found.length) {
            els.imageState.textContent = "missing";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent =
              "The manifest names an image that is not on this server. The site was published " +
              "without the release asset beside it, so the installer would fail at its last step.";
            preflight("The image the manifest names is not on this server yet, so the installer " +
              "would fail at its last step. It appears when a release is published; the download " +
              "link below points at the same path the installer fetches.");
            renderBlocked("The image this manifest names is not on this server, so there is " +
              "nothing to write.");
          } else if (missing > 0) {
            els.imageState.textContent = "incomplete";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent =
              missing + " of " + found.length + " files named by the manifest are not on this server.";
            preflight(missing + " of " + found.length + " files the manifest names are not on this " +
              "server, so the installer would fail at its last step.");
          } else {
            els.imageState.textContent = "present";
            els.imageState.className = "status-ok";
            els.artefact.className = "facts status-ok";
            els.artefact.textContent = state.verified
              ? "The file the manifest names is on this server, and the version, the size and the " +
                "checksum above come from the release that published it."
              : "The file the manifest names is on this server, but this page cannot tie it to a " +
                "release: " + state.reason + ".";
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
        renderBlocked("The manifest could not be read, so there is nothing to write.");
      });
  }

  function renderNoImage(board) {
    els.boardLine.textContent = "No image is published yet.";
    els.summary.hidden = true;
    els.imageState.textContent = "none";
    els.imageState.className = "status-missing";
    renderBlocked("No image is published, so there is nothing to write.");
    preflight(board
      ? "What has to exist first: " + (board.needs || "a merged factory image, and a manifest beside it.")
      : "What has to exist first: a merged factory image, and a manifest beside it.");
  }

  /* The release's own metadata is not optional for the numbers: without it the
   * page cannot say what it would write, and it says exactly that. */
  var releaseReady = fetch("release.json", { cache: "no-store" })
    .then(function (r) { return r.ok ? r.json() : null; })
    .catch(function () { return null; })
    .then(function (data) { RELEASE = data || null; });

  fetch("boards.json", { cache: "no-store" })
    .then(function (r) { return r.json(); })
    .then(function (data) {
      var boards = data.boards || [];
      var available = boards.filter(function (b) { return b.status === "available"; });

      if (!available.length) {
        els.boardNote.textContent = "";
        renderNoImage(boards[0]);
        return;
      }

      /* The picker. One available board is not a choice, so the control is hidden rather than shown with a
       * single option - and it is never shown offering a board whose image is missing, because boards.json only
       * carries status "available" for a board the release has an image for (deploy_map.py refuses the rest). */
      if (els.boardPick) {
        clear(els.boardPick);
        if (available.length > 1) {
          /* A placeholder, selected and not choosable, so the control opens on "Choose your board" rather than on
           * whichever row happens to be first. */
          var ph = document.createElement("option");
          ph.value = "";
          ph.textContent = "Choose your board";
          ph.disabled = true;
          ph.selected = true;
          els.boardPick.appendChild(ph);
        }
        available.forEach(function (b) {
          var o = document.createElement("option");
          o.value = b.id;
          o.textContent = b.name;
          els.boardPick.appendChild(o);
        });
        if (els.boardPickWrap) els.boardPickWrap.hidden = available.length < 2;
        els.boardPick.addEventListener("change", function () {
          var chosen = available.filter(function (b) { return b.id === els.boardPick.value; })[0];
          if (!chosen) { renderUnchosen(); return; }
          BOARD = chosen;
          renderBoardFacts(chosen);
          renderAvailable(chosen);
        });
      }

      if (available.length === 1) {
        BOARD = available[0];
        if (els.boardPick) els.boardPick.value = BOARD.id;
        renderBoardFacts(BOARD);
        renderAvailable(BOARD);
      } else {
        if (els.boardPick) els.boardPick.value = "";
        renderUnchosen();
      }
    })
    .catch(function (err) {
      els.boardLine.textContent = "site/boards.json could not be read (" + err.message + ").";
      els.version.textContent = "unavailable";
      els.imageState.textContent = "board list unreadable";
      els.artefact.textContent = "site/boards.json could not be read: " + err.message;
      els.boardNote.textContent = "The board list could not be read, so this page cannot say " +
        "which board it writes to. docs/FLASHING.md has the esptool line that writes the image by hand.";
      preflight("site/boards.json could not be read (" + err.message + "), so this page cannot say " +
        "what it would write.");
      renderBlocked("The board this page writes to could not be read.");
    });
})();
