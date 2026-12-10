/* Drives the firmware that build.sh compiled to WebAssembly, one module per board.
 *
 * The page owns four things and nothing else: which board is up, the animation frame, the pixel
 * copy from that board's framebuffer to its canvas, and the input queue. It does not draw the
 * screen and it does not decide what a press means - it sends what the board would send and lets
 * the firmware's own reader and LVGL input device do the rest.
 */
(function () {
  'use strict';

  var BOARDS = {
    't-embed-cc1101': { label: 'T-Embed CC1101', w: 170, h: 320 },
    't-embed':        { label: 'T-Embed',        w: 170, h: 320 },
    't-display-s3':   { label: 'T-Display S3',   w: 170, h: 320 },
    't-deck':         { label: 'T-Deck',         w: 320, h: 240 },
    'cardputer':      { label: 'Cardputer',      w: 240, h: 135 }
  };

  var K = { left: 60, right: 62, back: 8 };   /* '<', '>' and '\b' in the host stub's alphabet */

  var canvas = document.getElementById('lcd');
  var ctx = canvas.getContext('2d', { alpha: false });
  var pageEl = document.getElementById('page');
  var deviceEl = document.getElementById('device');
  var screenEl = document.getElementById('screen');
  var current = null;         /* { id, m, img, u32, w, h } */
  var raf = 0;
  var last = 0;
  var nextKeyAt = 0;
  var bootUntil = 0;
  var cache = {};

  function loadScript(src) {
    return new Promise(function (res, rej) {
      var s = document.createElement('script');
      s.src = src;
      s.onload = res;
      s.onerror = function () { rej(new Error('could not load ' + src)); };
      document.head.appendChild(s);
    });
  }

  function factoryFor(id) {
    if (window.QAREEN_BOARDS && window.QAREEN_BOARDS[id]) return Promise.resolve(window.QAREEN_BOARDS[id]);
    return loadScript('sim/' + id + '.js').then(function () {
      window.QAREEN_BOARDS = window.QAREEN_BOARDS || {};
      window.QAREEN_BOARDS[id] = window.createQareen;
      return window.createQareen;
    });
  }

  function blit() {
    if (!current) return;
    var m = current.m, p = m._qareen_fb(), heap = m.HEAPU8;
    var n = current.w * current.h, u32 = current.u32;
    for (var i = 0, o = p; i < n; i++, o += 4) {
      u32[i] = 0xFF000000 | (heap[o + 2] << 16) | (heap[o + 1] << 8) | heap[o];
    }
    current.ctx.putImageData(current.img, 0, 0);
  }

  var lastTickAt = 0;

  function tick(dt) {
    if (!current) return;
    current.m._qareen_tick(dt);
    lastTickAt = performance.now();
    blit();
  }

  function frame(t) {
    raf = requestAnimationFrame(frame);
    if (!current) return;
    var dt = last ? Math.round(t - last) : 16;
    last = t;
    if (dt > 100) dt = 100;
    tick(dt);
  }

  /* A tab that is not compositing - headless, or a background tab - stops getting animation
     frames, and the firmware would freeze mid-boot while the page looked alive. The timer keeps
     the clock running; it stands aside whenever the animation frames are arriving. */
  setInterval(function () {
    if (!current) return;
    if (performance.now() - lastTickAt > 120) tick(40);
  }, 40);

  function readout() {
    if (current) {
      var p = current.m.UTF8ToString(current.m._qareen_page());
      pageEl.textContent = p ? p : (performance.now() < bootUntil ? 'the boot screen' : 'the launcher');
    }
    setTimeout(readout, 400);
  }

  /* The panel and the case are the board's, so both change with it. The canvas is never scaled:
     a 240x135 panel is 240x135 pixels on this page. */
  function dress(id) {
    var b = BOARDS[id];
    canvas.width = b.w;
    canvas.height = b.h;
    canvas.style.width = b.w + 'px';
    canvas.style.height = b.h + 'px';
    deviceEl.style.width = (b.w + 46) + 'px';
    deviceEl.className = 'device' + (b.w > b.h ? ' wide' : '');
    screenEl.style.width = b.w + 'px';
    document.getElementById('board-name').textContent = b.label;
    document.getElementById('board-size').innerHTML = b.w + ' &times; ' + b.h;
  }

  function select(id) {
    if (current && current.id === id) return Promise.resolve();
    var b = BOARDS[id];
    dress(id);
    pageEl.textContent = 'loading\u2026';
    return factoryFor(id).then(function (factory) {
      return factory().then(function (m) {
        var ctx2 = canvas.getContext('2d', { alpha: false });
        var img = ctx2.createImageData(b.w, b.h);
        current = { id: id, m: m, ctx: ctx2, img: img, u32: new Uint32Array(img.data.buffer), w: b.w, h: b.h };
        ctx = ctx2;
        if (!m._qareen_init(b.w, b.h)) {
          pageEl.textContent = 'the firmware did not start';
          return;
        }
        bootUntil = performance.now() + 4200;
        m._qareen_boot();
        last = 0;
        if (!raf) raf = requestAnimationFrame(frame);
      });
    }).catch(function (err) {
      pageEl.textContent = 'could not start: ' + (err && err.message ? err.message : err);
    });
  }

  /* ---- input ---------------------------------------------------------- */
  var queue = [];

  function push(code) {
    var now = performance.now();
    if (now < nextKeyAt) { setTimeout(function () { push(code); }, nextKeyAt - now + 5); return; }
    nextKeyAt = now + 90;
    queue.push(code);
  }

  function flash(el) {
    if (!el) return;
    el.classList.add('pressed');
    setTimeout(function () { el.classList.remove('pressed'); }, 110);
  }

  /* A press the firmware can see: the stub samples the key once per poll, so a click shorter
     than one poll would come and go between samples and read as nothing. A press is held for at
     least one poll, which is still far shorter than a person's click. */
  var pressAt = 0;
  var upTimer = 0;

  function pressDown(el) {
    if (!current) return;
    flash(el);
    if (upTimer) { clearTimeout(upTimer); upTimer = 0; }
    pressAt = performance.now();
    current.m._qareen_key_down();
  }
  function pressUp() {
    if (!current) return;
    var held = performance.now() - pressAt;
    if (held >= 45) { current.m._qareen_key_up(); return; }
    if (upTimer) clearTimeout(upTimer);
    upTimer = setTimeout(function () {
      upTimer = 0;
      if (current) current.m._qareen_key_up();
    }, 45 - held);
  }
  /* A hold is the stub's own sustained-press fixture, and a queued detent delivered while it runs
     would re-arm the reader and cut the press short, so the queue is cleared first. */
  var holding = false;

  function holdStart(el) {
    if (!current) return;
    flash(el);
    queue.length = 0;
    holding = true;
    current.m._qareen_hold(900);
    setTimeout(function () { holding = false; }, 950);
  }
  function pin6(down) {
    if (current) current.m._qareen_user_key(down ? 1 : 0);
  }

  function wire() {
    var knob = document.getElementById('knob');
    var bp = document.getElementById('b-press');
    var hold = document.getElementById('b-hold');

    ['pointerdown', 'keydown'].forEach(function (t) {
      knob.addEventListener(t, function (e) {
        if (t === 'keydown' && e.key !== 'Enter' && e.key !== ' ') return;
        e.preventDefault();
        pressDown(knob);
      });
    });
    ['pointerup', 'pointerleave', 'pointercancel', 'keyup'].forEach(function (t) {
      knob.addEventListener(t, pressUp);
    });
    bp.addEventListener('pointerdown', function () { pressDown(bp); });
    ['pointerup', 'pointerleave', 'pointercancel'].forEach(function (t) { bp.addEventListener(t, pressUp); });
    hold.addEventListener('pointerdown', function (e) { e.preventDefault(); holdStart(hold); });

    document.getElementById('key-left').addEventListener('click', function () { push(K.left); });
    document.getElementById('key-right').addEventListener('click', function () { push(K.right); });
    document.getElementById('b-left').addEventListener('click', function () { push(K.left); });
    document.getElementById('b-right').addEventListener('click', function () { push(K.right); });

    var uk = document.getElementById('user-key');
    uk.addEventListener('pointerdown', function () { pin6(true); });
    ['pointerup', 'pointerleave', 'pointercancel'].forEach(function (t) {
      uk.addEventListener(t, function () { pin6(false); });
    });
    document.getElementById('b-pin6').addEventListener('pointerdown', function () { pin6(true); });
    ['pointerup', 'pointerleave', 'pointercancel'].forEach(function (t) {
      document.getElementById('b-pin6').addEventListener(t, function () { pin6(false); });
    });

    document.getElementById('b-boot').addEventListener('click', function () {
      if (!current) return;
      bootUntil = performance.now() + 4200;
      current.m._qareen_boot();
    });

    document.addEventListener('keydown', function (e) {
      if (e.target && /^(INPUT|TEXTAREA)$/.test(e.target.tagName)) return;
      if (e.key === 'ArrowLeft') { e.preventDefault(); push(K.left); }
      else if (e.key === 'ArrowRight') { e.preventDefault(); push(K.right); }
      else if (e.key === 'Enter') { e.preventDefault(); pressDown(null); }
    });
    document.addEventListener('keyup', function (e) {
      if (e.key === 'Enter') pressUp();
    });

    var picks = document.getElementById('picks');
    picks.addEventListener('click', function (e) {
      var b = e.target.closest('.pick');
      if (!b) return;
      Array.prototype.forEach.call(picks.children, function (c) {
        c.classList.toggle('is-on', c === b);
        c.setAttribute('aria-selected', c === b ? 'true' : 'false');
      });
      pick(b.getAttribute('data-board'));
    });
  }

  /* The queue is drained one input at a time: the firmware's reader needs to see a key go down
     and come back up before the next one means anything. */
  (function drain() {
    if (current && queue.length && !holding) current.m._qareen_key(queue.shift());
    setTimeout(drain, 40);
  })();

  /* A board in the address carries, so a link can open on the panel someone means to show. */
  function pick(id) {
    if (!BOARDS[id]) id = 't-embed-cc1101';
    Array.prototype.forEach.call(document.getElementById('picks').children, function (c) {
      var on = c.getAttribute('data-board') === id;
      c.classList.toggle('is-on', on);
      c.setAttribute('aria-selected', on ? 'true' : 'false');
    });
    if (window.history && history.replaceState) history.replaceState(null, '', '#' + id);
    return select(id);
  }

  window.addEventListener('hashchange', function () {
    var id = location.hash.replace(/^#/, '');
    if (BOARDS[id] && (!current || current.id !== id)) pick(id);
  });

  wire();
  readout();
  pick(location.hash.replace(/^#/, '') || 't-embed-cc1101');
})();
