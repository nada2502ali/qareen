/* Qareen install page.
 *
 * The page reads site/boards.json, and for the selected board it reads that
 * board's ESP Web Tools manifest. Everything it shows about the image - the
 * version, the chip family, the files and their flash offsets - comes from the
 * manifest the installer will act on, not from a sentence typed into the HTML.
 * If the artefact named by the manifest is not on the server, the page says so
 * before anyone plugs a board in.
 */

(function () {
  "use strict";

  var $ = function (id) { return document.getElementById(id); };

  var els = {
    select: $("board"),
    boardLine: $("board-line"),
    version: $("version"),
    chip: $("chip"),
    imageState: $("image-state"),
    available: $("panel-available"),
    unavailable: $("panel-unavailable"),
    why: $("why"),
    needs: $("needs"),
    slot: $("install-slot"),
    parts: $("parts-body"),
    artefact: $("artefact-line"),
    downloadMode: $("download-mode")
  };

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

  function renderUnavailable(board) {
    els.available.hidden = true;
    els.unavailable.hidden = false;
    els.why.textContent = board.why || "No image exists for this board yet.";
    els.needs.textContent = board.needs || "A merged factory image for this profile and a manifest beside it.";
    els.version.textContent = "no build";
    els.chip.textContent = "ESP32-S3";
    els.imageState.textContent = "none";
    els.imageState.className = "status-missing";
  }

  function renderAvailable(board) {
    els.unavailable.hidden = true;
    els.available.hidden = false;
    clear(els.parts);
    els.slot.innerHTML = "";

    return fetch(board.manifest, { cache: "no-store" })
      .then(function (r) {
        if (!r.ok) throw new Error("manifest " + r.status);
        return r.json();
      })
      .then(function (manifest) {
        var build = (manifest.builds || [])[0] || {};
        var parts = build.parts || [];

        els.version.textContent = manifest.version || "unversioned";
        els.chip.textContent = build.chipFamily || "ESP32-S3";

        // The manifest's own paths are relative to the manifest, which is the
        // rule ESP Web Tools applies; resolve them the same way so what this
        // table prints is the URL the installer will fetch.
        var base = new URL(board.manifest, window.location.href);

        var checks = parts.map(function (part) {
          var url = new URL(part.path, base).href;
          var row = el("tr");
          row.appendChild(el("td", part.path));
          row.appendChild(el("td", "0x" + Number(part.offset).toString(16), "num"));
          var sizeCell = el("td", "checking\u2026");
          row.appendChild(sizeCell);
          els.parts.appendChild(row);
          return head(url).then(function (info) {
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

        var button = el("esp-web-install-button");
        button.setAttribute("manifest", board.manifest);
        button.innerHTML =
          '<button slot="activate">Install Qareen ' + (manifest.version || "") + "</button>" +
          '<span slot="unsupported">This browser cannot flash a board. Use Chrome or Edge on a desktop.</span>' +
          '<span slot="not-allowed">This page has to be served over HTTPS to reach the serial port.</span>';
        els.slot.appendChild(button);

        return Promise.all(checks).then(function (infos) {
          var missing = infos.filter(function (i) { return !i; }).length;
          if (missing === infos.length) {
            els.imageState.textContent = "missing";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent =
              "The manifest names an image that is not on this server. The site was published " +
              "without the release asset beside it, so the installer would fail at its last step.";
          } else if (missing > 0) {
            els.imageState.textContent = "incomplete";
            els.imageState.className = "status-missing";
            els.artefact.className = "facts status-missing";
            els.artefact.textContent = missing + " of " + infos.length + " files named by the manifest are not on this server.";
          } else {
            els.imageState.textContent = "present";
            els.imageState.className = "status-ok";
            els.artefact.className = "facts status-ok";
            els.artefact.textContent =
              "Every file the manifest names is on this server. The installer reads the version, " +
              "the chip family and the offsets from the same manifest this table was built from.";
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
      });
  }

  function render(board) {
    if (!board) return;
    els.boardLine.innerHTML = "";
    els.boardLine.appendChild(el("b", board.name));
    els.boardLine.appendChild(document.createTextNode(
      " \u00b7 " + board.panel + " \u00b7 " + board.claims + " \u00b7 " + board.profile
    ));
    els.downloadMode.textContent = board.download_mode ||
      "hold BOOT, tap RESET, release BOOT.";

    if (board.status === "available") {
      return renderAvailable(board);
    }
    renderUnavailable(board);
    return Promise.resolve();
  }

  fetch("boards.json", { cache: "no-store" })
    .then(function (r) { return r.json(); })
    .then(function (data) {
      var boards = data.boards || [];
      var first = boards.find(function (b) { return b.status === "available"; }) || boards[0];

      boards.forEach(function (board) {
        var opt = document.createElement("option");
        opt.value = board.id;
        opt.textContent = board.status === "available"
          ? board.name
          : board.name + " \u2014 not available";
        els.select.appendChild(opt);
      });

      if (first) els.select.value = first.id;

      els.select.addEventListener("change", function () {
        var picked = boards.find(function (b) { return b.id === els.select.value; });
        render(picked);
      });

      render(first);
    })
    .catch(function (err) {
      els.version.textContent = "unavailable";
      els.imageState.textContent = "board list unreadable";
      els.imageState.className = "status-missing";
      els.artefact.textContent = "site/boards.json could not be read: " + err.message;
    });
})();
