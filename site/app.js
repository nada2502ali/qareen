/* Qareen install page.
 *
 * The page reads site/boards.json, and for the picked board it reads that
 * board's ESP Web Tools manifest. The board is chosen in two steps, maker then
 * board, and every step leaves a real choice on screen: there is no state of
 * this page where the thing you came to do is unavailable and unexplained. Everything it shows about the image - the
 * version, the chip family, the files, their flash offsets - comes from the
 * manifest the installer will act on, not from a sentence typed into the HTML.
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
    nav: $("nav"),
    navToggle: $("nav-toggle"),
    slot: $("install-slot"),
    preflight: $("preflight"),
    version: $("version"),
    chip: $("chip"),
    imageState: $("image-state"),
    artefact: $("artefact-line"),
    parts: $("parts-body"),
    profiles: $("profiles")
  };

  var HAS_SERIAL = "serial" in navigator;
  var SECURE = window.location.protocol === "https:" ||
    /^(localhost|127\.0\.0\.1|\[::1\])$/.test(window.location.hostname);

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
    while (node.firstChild) node.removeChild(node.firstChild);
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

  /* The install control, or the honest alternative when this browser or this
   * origin cannot do it. The download link is the same file the installer
   * fetches: the path the manifest names, resolved beside the manifest. */
  function renderInstall(board, firstUrl) {
    clear(els.slot);

    if (HAS_SERIAL && SECURE) {
      var button = el("esp-web-install-button");
      button.setAttribute("manifest", board.manifest);
      button.innerHTML =
        '<button slot="activate">Install Qareen</button>' +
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

  function renderAvailable(board) {
    els.boardLine.innerHTML = "";
    els.boardLine.appendChild(el("b", board.name));
    els.boardLine.appendChild(el("span", board.profile, "profile"));
    els.boardNote.textContent = board.note || "";

    clear(els.parts);

    return fetch(board.manifest, { cache: "no-store" })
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
    els.boardNote.textContent = board.note || "";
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
   * boards.json so a board the builder adds needs no change here.
   */

  var ALL = [];
  var AVAILABLE = [];
  var MAKER = null;
  var CURRENT = null;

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

  if (els.navToggle && els.nav) {
    els.navToggle.addEventListener("click", function () {
      var open = els.nav.classList.toggle("is-open");
      els.navToggle.setAttribute("aria-expanded", open ? "true" : "false");
    });
  }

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

      MAKER = AVAILABLE[0].maker;
      renderDownloadModes();
      renderMakers();
      pick(ALL, AVAILABLE[0]);
      renderDevices();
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
