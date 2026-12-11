/* The screen set. Each screen carries its own composition: a card grid, a
   spectrum, a gauge, a keypad, a console, a big state. One skeleton for sixteen
   screens is what made the first draft look like a spec, so the body is a union
   and every screen picks the one its job needs.

   The chrome comes from the reference he sent: a status row with the scope, a
   SIM badge, a clock and a battery; a head with the ghost, a breadcrumb and the
   title; a body; a footer of gesture hints. Ours keeps the honest counts and the
   three-gesture model, which the reference does not have to worry about. */

export type Foot = { icon: string; label: string; state?: 'ac' | 'dim' };

export type Item = { ic: string; t: string; d: string; on?: boolean; pending?: boolean };

export type Row = {
  t: string;
  d?: string;
  loc?: string;
  v?: string;
  icon?: string;
  on?: boolean;
  off?: boolean;
  pin?: boolean;
  rssi?: number;
  check?: boolean;
  chev?: boolean;
  // A row whose value is not a reading: warn for a chip this build cannot read,
  // bad for a read that failed. The colour follows the fact, not the row type.
  state?: 'warn' | 'bad';
  // A refusal is its own shape, not a description: the description slot is one
  // nowrap line at 4.1 px, which truncates any sentence long enough to say what
  // was refused, why, and what would change it. A refusal row carries a fixed
  // label on the left and two lines beside it, and never goes in .qr-ds.
  ref?: { l1: string; l2: string };
};

export type Body =
  | { k: 'boot'; steps: { t: string; s: 'ok' | 'warn' }[]; line: string; lineWarn?: boolean }
  | { k: 'grid'; sect: string; sectAr: string; items: Item[]; count: string; end?: boolean; plan?: boolean; bnd?: string }
  | { k: 'bars'; items: { t: string; dbm: string; h: number }[]; caption: string; value: string; note: string }
  | { k: 'list'; rows: Row[]; note?: string }
  | { k: 'spectrum'; peak: string; freq: string; threshold: number; caption: string; bnd: string }
  | { k: 'gauge'; value: string; unit: string; label: string; frac: number; lo: string; hi: string; rows: { t: string; v: string; m?: number }[]; bnd: string; red?: boolean }
  | { k: 'trace'; word: string; sub: string; rows: { t: string; v: string; m?: number }[] }
  | { k: 'waterfall'; count: string; sub: string; channels: { t: string; v: string; hot?: boolean }[]; caption: string }
  | { k: 'hex'; lines: string[]; hi: [number, number]; caption: string; bnd: string; rows: { t: string; v: string; m?: number }[] }
  | { k: 'scanrun'; elapsed: string; found: string; unit?: string; rows: Row[] }
  | { k: 'console'; lines: { t: string; ac?: boolean }[] }
  | { k: 'journal'; status: { t: string; warn?: boolean }[]; entries: { t: string; lvl?: 'warn' | 'bad' }[]; note: string; rows: Row[] }
  | { k: 'box'; state: string; stateWarn?: boolean; opts: { k: string; v: string; kind: 'choice' | 'action' | 'readout' | 'locked' }[]; said: string }
  | { k: 'stats'; name: string; desc: string; big: string; unit: string; cap: string; rows: { t: string; v: string; src: 'm' | 'p' | 'n' }[]; legend: string }
  | { k: 'files'; used: string; total: string; frac: number; rows: Row[] }
  | { k: 'keypad'; filled: number; of: number; keys: string[]; focus: number; note: string; err?: string; tries?: string; wait?: string }
  | { k: 'trust'; keyId: string; from: string; fp: string[]; digest: string; rows: Row[] }
  | { k: 'scope'; permitId: string; keyId: string; operator: string; exp: string; frac: number; inside: { t: string; d: string }[]; blocked?: string[]; outside: string[]; allowed: string }
  | { k: 'chain'; records: string; head: string; state: string; broken: number; total: number; gap: string; why: string; from: number }
  | { k: 'modules'; cells: { t: string; n: string }[]; focus: number; ring: number; dropped: string; heard: string; legend: string; zero?: string }
  | { k: 'permit'; state: string; covers: string[]; by: string; line: string; exp: string; frac: number; rows: Row[] }
  | { k: 'big'; glyph: string; word: string; lines: string[]; rows: Row[] };

export type Screen = {
  n: number;
  name: string;
  note: string;
  crumb: string;
  title: string;
  pos?: string;
  back: boolean;
  plan?: boolean;
  /* Refused, not planned: a screen the set has decided not to build. Kept in the
   * set so the decision is visible instead of the screen quietly disappearing. */
  refused?: boolean;
  scope: string;
  scopeOn: boolean;
  clock: string;
  batt: number;
  field: 'radar' | 'grid' | 'raster' | 'none';
  body: Body;
  foot: Foot[];
};

// One page of a list, worked out from the list itself. The rows on screen and the
// position in the title band come from the same call, so they cannot disagree the
// way a typed "2/2" over eight rows did.
export function paged<T>(items: T[], per: number, page: number) {
  const total = Math.max(1, Math.ceil(items.length / per));
  const p = Math.min(Math.max(1, page), total);
  const rows = items.slice((p - 1) * per, p * per);
  const first = (p - 1) * per + 1;
  const last = first + rows.length - 1;
  // The count line names the range on screen, not a running total, so "4 OF 16" and
  // "13-16 OF 16" cannot be read as two different things.
  const span = first === last ? `${first}` : `${first}-${last}`;
  return { rows, total, page: p, pos: `${p}/${total}`, shown: rows.length, of: items.length, first, last, span };
}

const NETWORKS = [
  { t: 'HOMENET_5G', d: 'CH 11 - WPA3', v: '-58 dBm', rssi: 0.86 },
  { t: 'HOMENET', d: 'CH 1 - WPA2', v: '-61 dBm', rssi: 0.78 },
  { t: 'GUEST', d: 'CH 6 - WPA2', v: '-71 dBm', rssi: 0.58 },
  { t: 'VODAFONE_HG', d: 'CH 13 - WPA2', v: '-73 dBm', rssi: 0.52 },
  { t: 'NEIGHBOUR_2G', d: 'CH 9 - WPA2', v: '-76 dBm', rssi: 0.44 },
  { t: 'IOT_AP', d: 'CH 1 - WPA2', v: '-84 dBm', rssi: 0.3 },
  { t: 'TP-LINK_2G', d: 'CH 5 - WPA2', v: '-87 dBm', rssi: 0.22, off: true },
  { t: 'XFINITY', d: 'CH 3 - WPA2', v: '-88 dBm', rssi: 0.2, off: true },
  { t: 'DIRECT-4A-HP', d: 'CH 11 - WPA2', v: '-89 dBm', rssi: 0.18, off: true },
  { t: 'PRINTER', d: 'CH 6 - OPEN', v: '-90 dBm', rssi: 0.16, off: true },
  { t: 'ANDROIDAP', d: 'CH 8 - WPA2', v: '-92 dBm', rssi: 0.12, off: true },
];
// Six rows fit the panel, so six to a page and the second page carries the five
// that are left. The back row is gone from every page: the footer already names HOLD
// as the way back, and a row that repeats a gesture the footer names is a row spent
// on nothing on a panel where the row budget is what binds. The list is sorted by signal, strongest first, and
// says so on the panel: an order the screen does not name is an order the reader
// has to guess, and a row order that means nothing is the same as no order at all.
const AP_PER_PAGE = 6;
const AP = paged(NETWORKS, AP_PER_PAGE, 2);

// The sixteen apps the registry lists, in registry order, which is the order the
// firmware's own launcher uses. Sub-GHz sits third with the radios, because it is a
// radio: hb_caps.c gated it on HB_DEV_SX1262 while this board declares the CC1101 and
// the code it calls is the CC1101 status path, which was a one-line fault in the gate
// and not a missing feature. Every app on the board is now a tile, so there is no
// absence line and no appendix: nothing is left out of this launcher.
//
// Each line under a tile is the app's behaviour as the audit read it in the source,
// not copy written for this sheet, and where an app cannot do what its name suggests
// the line says so in the same breath.
const PAGES = [
  {
    sect: '', sectAr: '', items: [
      { ic: 'wifi', t: 'Wi-Fi', d: 'Discovery, channel and signal analysis' },
      { ic: 'bt', t: 'BLE', d: 'Nearby BLE advertisers and their signal strength' },
      { ic: 'subghz', t: 'Sub-GHz', d: 'CC1101 detected; no receive path in this build' },
      { ic: 'nfc', t: 'NFC', d: 'PN532 reader status; tag polling is not implemented in this build' },
    ],
  },
  {
    sect: '', sectAr: '', items: [
      { ic: 'ir', t: 'IR', d: 'Infrared front end status; capture and transmit not implemented' },
      { ic: 'chip', t: 'Pins', d: 'Pin control and readback' },
      { ic: 'gauge', t: 'Sensors', d: 'I2C sensor inventory and readings' },
      { ic: 'shield', t: 'Defence', d: 'Rogue-AP and deauth watch on what this radio hears' },
    ],
  },
  {
    sect: '', sectAr: '', items: [
      { ic: 'motion', t: 'Movement', d: 'Motion from channel state, receive only' },
      { ic: 'eye', t: 'Monitor', d: 'Thermals, memory, storage, radio' },
      { ic: 'scan', t: 'Missions', d: 'Assessment scope, confirmation, evidence' },
      { ic: 'check', t: 'Asset Recon', d: 'Checks a target against the confirmed scope' },
    ],
  },
  {
    sect: '', sectAr: '', items: [
      { ic: 'folder', t: 'Files', d: 'Case and export storage browser' },
      { ic: 'logs', t: 'Logs', d: 'Bounded system log with persistence' },
      { ic: 'term', t: 'Console', d: 'HB shell with permission-checked commands' },
      { ic: 'settings', t: 'Settings', d: 'Preferences, permissions, storage' },
    ],
  },
];

// The security and defence surfaces this proposal adds. The tree registers none of
// them as an app except defence, which is one of the sixteen above, so these are
// pages the firmware would have to grow. They are marked planned on the screen and
// they are not counted in the app total.
const PLANNED = [
  {
    sect: 'TRUST AND PERMITS', sectAr: 'الثقة والأذون', items: [
      { ic: 'finger', t: 'Trust a key', d: 'its fingerprint - accept' },
      { ic: 'token', t: 'The permit', d: 'who - what - until when' },
      { ic: 'chain', t: 'The logbook', d: 'sealed pages - check' },
      { ic: 'key', t: 'Write access', d: 'grant - take back' },
    ],
  },
  {
    sect: 'THE LOCK', sectAr: 'القفل', items: [
      { ic: 'lock', t: 'Lock', d: 'unlock - power off' },
      { ic: 'keypad', t: 'Console PIN', d: '5 tries - 30 s lockout' },
      { ic: 'cardout', t: 'Software check', d: 'image - unmeasured' },
    ],
  },
];

// The range in the band is cut from the list, not typed beside it: an insertion moves the
// number and the page together, so a page cannot be labelled with a range it does not hold.
PAGES.forEach((p, i) => {
  const before = PAGES.slice(0, i).reduce((n, q) => n + q.items.length, 0);
  p.sect = `APPS ${before + 1}-${before + p.items.length}`;
});

const APPS = PAGES.flatMap((p) => p.items);
const APP_COUNT = APPS.length;
const PLAN_ITEMS = PLANNED.flatMap((p) => p.items);
const PLAN_COUNT = PLAN_ITEMS.length;
// The launcher's pager counts the apps and nothing else: four pages of sixteen.
const PAGE_COUNT = PAGES.length;
// The proposed surfaces are their own pager with their own count, so no screen can
// say both "app 6 of 6" and "not a launcher app".
const PLAN_PAGE_COUNT = PLANNED.length;
// Both the cards and the count come from the same list, so page four cannot
// claim to be page one: the range is cut from the whole list, not from the slice.

// The one event list. Every screen that prints a log line reads this array, so two
// screens cannot disagree about when the same thing happened: the console prints it
// oldest first, the log page newest first, and the times are the same six times.
// hb_log.c:163-164 stamped each line from the entry the previous push filled, which
// is how a log ends up out of order; this list is the corrected chronology.
const EVENTS: { t: string; lvl?: 'warn' | 'bad' }[] = [
    { t: '09:12 BOOT OK - IMAGE NOT MEASURED' },
    { t: '09:12 PERSISTENCE OFF', lvl: 'warn' },
    { t: '09:13 RADIO IDLE' },
    { t: '09:14 CONSOLE PIN SET' },
    { t: '09:15 SCAN REFUSED - NO RADIO', lvl: 'bad' },
    { t: '09:32 PERSISTENCE ON - 1 LINE WRITTEN' },
];

// The arbiter's refusal count is the log's count, not a second number typed somewhere:
// one bad line in the event ring is one refusal, and the console prints what the ring carries.
const REFUSALS = EVENTS.filter((e) => e.lvl === 'bad').length;

// The claims register, as one list. Every claim the set makes anywhere lives here,
// and every count printed anywhere is cut from this array: the screen pages through
// it and the sheet prints all of it, so a capability cannot be claimed on one page
// and left out of the register that is supposed to be the machine behind the rule.
export const CLAIMS: Row[] = [
  { t: 'WI-FI SCAN', d: 'hb_hal.h - hb_hal_wifi_scan', v: 'PRESENT/UNTESTED' },
  { t: 'WI-FI JOIN', d: 'hb_netmgr.h - hb_netmgr_join', v: 'PRESENT/UNTESTED' },
  { t: 'BLE SCAN', d: 'hb_hal.h - hb_hal_ble_scan', v: 'PRESENT/UNTESTED' },
  { t: 'SUB-GHZ RECEIVE', d: 'hb_hal.h — no receive call', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'SUB-GHZ SEND', d: 'hb_hal.h — no transmit call', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'NFC READ', d: 'hb_hal.h - hb_hal_nfc_poll', v: 'PARTLY/UNTESTED', state: 'warn' },
  { t: 'NFC EMULATE', d: 'hb_hal.h — no emulate call', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'IR CAPTURE', d: 'hb_hal.h — no capture call', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'IR SEND', d: 'hb_hal.h - hb_hal_ir_send_nec', v: 'PARTLY/UNTESTED', state: 'warn' },
  { t: 'GPIO DRIVE', d: 'hb_hal.h - hb_hal_gpio_write', v: 'PRESENT/UNTESTED' },
  { t: 'SENSOR READ', d: 'app_sensors.c', v: 'PARTLY/UNTESTED', state: 'warn' },
  { t: 'SD CARD', d: 'hb_hal.h - hb_hal_storage_mount', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'BATTERY READING', d: 'hb_hal.h - hb_hal_power_battery', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'IMAGE HASH', d: 'hb_hal.h — no hash call', v: 'ABSENT/UNTESTED', state: 'bad' },
  { t: 'PIN LOCK', d: 'hb_lock.c', v: 'PRESENT/UNTESTED' },
  { t: 'TRUST A KEY', d: 'hb_trust.c', v: 'PRESENT/UNTESTED' },
  { t: 'EVIDENCE CHAIN', d: 'hb_evidence.c', v: 'PRESENT/UNTESTED' },
  { t: 'PERMIT SCOPE', d: 'hb_scope.c', v: 'PRESENT/UNTESTED' },
  { t: 'RADIO ARBITRATION', d: 'hb_hal.h - hb_hal_capture_owner', v: 'PRESENT/UNTESTED' },
  { t: 'DEFENCE WATCH', d: 'hb_hal.h - hb_hal_wifi_promiscuous', v: 'PRESENT/UNTESTED' },
  { t: 'LOG PERSISTENCE', d: 'hb_log.h', v: 'PRESENT/UNTESTED' },
  { t: 'KNOB PRESS', d: 'hb_input_indev.c', v: 'PRESENT/UNTESTED' },
  { t: 'HOLD GESTURE', d: 'hb_input_indev.c', v: 'PARTLY/UNTESTED', state: 'warn' },
  { t: 'PIN-6 BUTTON', d: 'hb_hal.h — no second-button read', v: 'ABSENT/UNTESTED', state: 'bad' },
];
const claimCount = (w: string) => CLAIMS.filter((c) => (c.v || '').startsWith(w)).length;
// Eight rows are what the panel holds without shrinking the line under the name, and
// the position in the head is worked out from the same slice.
const CLAIMS_PAGE = paged(CLAIMS, 8, 1);

// The board profile's own list of what the board carries. The count on the page
// is cut from this array, so a part cannot be added without the count moving.
const PARTS: Row[] = [
  { t: 'ENCODER', d: 'The one control - turn and press', v: 'PRESENT' },
  { t: 'DISPLAY', d: 'ST7789 - 170 x 320', v: 'PRESENT' },
  { t: 'RADIO', d: 'CC1101 - 300 to 928 MHz', v: 'PRESENT' },
  { t: 'NFC', d: 'PN532 - the poll errors', v: 'PRESENT' },
  { t: 'IR', d: 'No driver in this build', v: 'UNREAD', state: 'warn' },
  { t: 'SENSOR BUS', d: 'Two of six chips answer', v: 'PARTLY', state: 'warn' },
  { t: 'MICROSD SLOT', d: 'Declared - no driver in the tree', v: 'ABSENT', state: 'bad' },
  { t: 'BATTERY', d: 'Declared - no charge reading', v: 'UNREAD', state: 'warn' },
];

// The watch's own numbers. The rule names are not in hand, so the page counts the
// rules and never names them; the findings are the list the page draws, and the
// count beside them is cut from that list. Nothing here prints a number the page
// cannot produce, and the sheet's own note about five listeners is gone with it.
const DEFENCE_RULES = 7;
const DEFENCE_FOUND: { t: string; lvl?: 'warn' | 'bad' }[] = [
  { t: 'DEAUTH BURST - 41 FRAMES - 09:24', lvl: 'warn' },
  { t: 'ROGUE AP - CARRIES THE HOUSE AP NAME - 09:21', lvl: 'warn' },
  { t: `WATCH STARTED - ${DEFENCE_RULES} RULES ARMED - 09:12` },
];

/* The board this sheet is drawn for, and the one table that says how you get back on it.
   The pill in the head and the left cell of every footer read from here, so a page cannot
   print a gesture the board it is drawn for cannot make. The sheet draws the encoder family,
   because that is the board it was drawn for: lilygo-t-embed-cc1101, 5 of the 74 board and
   revision rows Bruce builds. The other five rows of the table are stated in the input model. */
export const FAMILY = 'encoder';
export const BACK_WORDS: Record<string, { pill: string; icon: string; label: string }> = {
    encoder: { pill: 'HOLD = BACK', icon: 'hold', label: 'HOLD BACK' },
    buttons: { pill: 'HOLD SEL = BACK', icon: 'hold', label: 'HOLD SEL' },
    touch: { pill: 'TAP = BACK', icon: 'caret', label: 'TAP BACK' },
    'touch+buttons': { pill: 'TAP = BACK', icon: 'caret', label: 'TAP BACK' },
    keyboard: { pill: 'ESC = BACK', icon: 'caret', label: 'ESC BACK' },
    none: { pill: 'NO WAY BACK', icon: 'none', label: 'NO BACK' },
};
export const BACK_SPEC = BACK_WORDS[FAMILY];
export const PILL = BACK_SPEC.pill;
const EXIT: Foot = { icon: BACK_SPEC.icon, label: BACK_SPEC.label };
const TURN: Foot = { icon: 'turn', label: 'TURN' };
const NO_HOLD: Foot = { icon: 'hold', label: 'HOLD NONE', state: 'dim' };

export const screens: Screen[] = [
  {
    n: 1, name: 'Start-up check', crumb: 'QAREEN > BOOT', title: 'STARTING UP', back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:12', batt: 82, field: 'radar',
    note: 'This screen is not a door. A boot that measured everything goes straight to the launcher, and this page appears only when a check could not run, which is why it is in the set at all: the state it draws is the failing one. One big state, not five rows: the ghost is the mark, the word under it is the product, and the five checks are a tick rail, white for what was measured, accent for what could not be, with the word beside each step saying which it is, because a colour alone is not a sentence. Two are not measured: the clock, which could not be set, and the software itself, because nothing on this board hashes its own image, so there is no check to pass. No screen is allowed to say READY over a line nobody measured: the line under the rail is the state, not a verdict, so it reads STARTED and carries the count of what was not measured. The footer carries the one action a failing check leaves: continue into the launcher. The two failures are a clock nobody set and an image nobody hashed, and neither of them stops the device working, so a screen that offers no way forward is a wall where a note would do.',
    body: {
      k: 'boot',
      steps: [
        { t: 'SOFTWARE', s: 'warn' }, { t: 'FILE LIST', s: 'ok' }, { t: 'SETTINGS', s: 'ok' },
        { t: 'PIN SET', s: 'ok' }, { t: 'CLOCK', s: 'warn' },
      ],
      line: 'STARTED - 2 OF 5 NOT MEASURED', lineWarn: true,
    },
    foot: [{ icon: 'none', label: 'HOLD NONE', state: 'dim' }, { icon: 'caret', label: 'PRESS CONTINUE', state: 'ac' }, { icon: 'turn', label: 'NONE', state: 'dim' }],
  },
  {
    n: 2, name: 'Launcher, page 1 of 4', crumb: 'QAREEN > HOME > LAUNCHER', title: 'APPS', pos: `1/${PAGE_COUNT}`, back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:13', batt: 82, field: 'none',
    note: `Four to a page, in the order the registry lists them, which is the order the firmware's own launcher uses: a tile a person learns here is in the same place on the device, and the radios sit together because the registry puts them together. The line under each name is the app's behaviour as the audit read it in the source, not copy written for this sheet, so where an app cannot do what its name suggests its line says so in the same breath: the sub-GHz tile says the module is detected and the receive path is not written, in the same sentence. Nothing is left out of this launcher, so there is no absence line above the cards; the only line there is the one naming the page.`,
    body: {
      k: 'grid', sect: PAGES[0].sect, sectAr: PAGES[0].sectAr,
      items: PAGES[0].items.map((a, i) => ({ ...a, on: i === 0 })),
      count: `PAGE 1 OF ${PAGE_COUNT} - ${APP_COUNT} APPS`,
    },
    foot: [NO_HOLD, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, { icon: 'turn', label: 'TURN PAGE 2' }],
  },
  {
    n: 3, name: 'Launcher, page 2 of 4', crumb: 'QAREEN > HOME > LAUNCHER', title: 'APPS', pos: `2/${PAGE_COUNT}`, back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:13', batt: 82, field: 'none',
    note: `The second page continues the registry order and does not regroup it. This is where the fix for the device's own launcher sits: on this board the launcher draws four tiles and a footer reading 17 MORE, cannot scroll, and the pillar rail's clickable flag is cleared in the toolkit, so eleven admitted apps including Settings and Console cannot be opened at all. Four tiles a page with a turn between them is the answer to that, not a styling choice, and it is why the page number is in the head where the firmware puts nothing.`,
    body: {
      k: 'grid', sect: PAGES[1].sect, sectAr: PAGES[1].sectAr,
      items: PAGES[1].items.map((a, i) => ({ ...a, on: i === 0 })),
      count: `PAGE 2 OF ${PAGE_COUNT} - ${APP_COUNT} APPS`,
    },
    foot: [NO_HOLD, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, { icon: 'turn', label: 'TURN PAGE 3' }],
  },
  {
    n: 4, name: 'Launcher, page 3 of 4', crumb: 'QAREEN > HOME > LAUNCHER', title: 'APPS', pos: `3/${PAGE_COUNT}`, back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:13', batt: 82, field: 'none',
    note: `The third page. Monitor and Files answer what is on this device; Missions and Asset Recon answer what may be done to something else. They sit together because the registry lists them together and the launcher does not regroup: a tile that moves between revisions is a tile a person has to hunt for. Each tile still says what its page does, because a tile with no line under it is a button with no promise.`,
    body: {
      k: 'grid', sect: PAGES[2].sect, sectAr: PAGES[2].sectAr,
      items: PAGES[2].items.map((a, i) => ({ ...a, on: i === 0 })),
      count: `PAGE 3 OF ${PAGE_COUNT} - ${APP_COUNT} APPS`,
    },
    foot: [NO_HOLD, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, { icon: 'turn', label: 'TURN PAGE 4' }],
  },
  {
    n: 5, name: 'Launcher, page 4 of 4', crumb: 'QAREEN > HOME > LAUNCHER', title: 'APPS', pos: `4/${PAGE_COUNT}`, back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:13', batt: 82, field: 'none',
    note: `The last page is the system group and it carries four, so every page in this launcher is a full grid and none of them has a hole in it. The count under the grid says the page and the total, and the end of the grid is named rather than left to be discovered by turning past it. The turn here goes back to page one: four pages on a rotary is a ring, and a pager that stopped at the last page would need a second gesture to leave it. That wrap is a proposal, not a measurement; if the firmware stops at the last page instead, this footer is the line to change.`,
    body: {
      k: 'grid', sect: PAGES[3].sect, sectAr: PAGES[3].sectAr,
      items: PAGES[3].items.map((a, i) => ({ ...a, on: i === 0 })),
      count: `PAGE 4 OF ${PAGE_COUNT} - ${APP_COUNT} APPS`,
      end: true,
    },
    foot: [NO_HOLD, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, { icon: 'turn', label: 'TURN PAGE 1' }],
  },
  {
    n: 6, name: 'Wi-Fi: networks found', crumb: 'QAREEN > RADIO > WI-FI', title: 'NETWORKS FOUND', pos: AP.pos, back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:14', batt: 81, field: 'none',
    note: `${NETWORKS.length} networks found and ${AP_PER_PAGE} rows to a page, so ${AP.total} pages. Each row carries a name, the channel and security under it, a four-bar strength meter and a chevron. The rows and the page in the title band come from the same slice of the same list. BACK is the last row of the body, flush against the footer.`,
    body: {
      k: 'list',
      note: `STRONGEST FIRST - ${AP.span} OF ${AP.of}`,
      rows: [
        ...AP.rows.map((n, i) => ({ t: n.t, d: n.d, v: n.v, rssi: n.rssi, on: i === 0, off: (n as { off?: boolean }).off, chev: true })),
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS JOIN', state: 'ac' }, TURN],
  },
  {
    n: 7, name: 'BLE: advertisers nearby', crumb: 'QAREEN > RADIO > BLE', title: 'ADVERTISERS NEARBY', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:17', batt: 78, field: 'radar',
    note: 'A scan that is running says so with a sweeping arc, counts what it found, and lists every device it found with the signal strength beside it: three devices, three found, one number that agrees with the rows. The footer names the press for the row that is lit, which opens what the advertisement says and nothing more: this app scans and lists, it has no connect path and no pairing path, so the page offers neither. What it does have is the signal strength beside every row, which is the whole of what a passive scan can tell you. The stop sits at the foot of the list, one turn above the BACK row that ends it: a scan whose stop can scroll away is a scan nobody can stop. The figure at the top is the count, because the count is what a person wants from a scan; the time is written under it as words, SCANNING 12 S, so the only colon clock on the panel is the one in the status row.',
    body: {
      k: 'scanrun', found: '3', elapsed: '12 S',
      rows: [
        { t: 'GHOSTBEACON', d: 'ADVERTISING - 02:11', v: '-63 dBm', rssi: 0.7 },
        { t: 'SENSORTAG', d: 'ADVERTISING - 0A:7F', v: '-78 dBm', rssi: 0.42 },
        { t: 'AIRTAG', d: 'ADVERTISING - 44:C1', v: '-82 dBm', rssi: 0.3 },
        { t: 'STOP THE SCAN', d: 'One press. The list stays.', v: 'STOP', icon: 'caret', pin: true, on: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS STOP', state: 'ac' }, TURN],
  },
  {
    n: 8, name: 'Sub-GHz: the band and the rule', crumb: 'QAREEN > RADIO > SUB-GHZ', title: 'THE 433 BAND', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:15', batt: 80, field: 'raster',
    note: 'The app is in the build and the module is in the board; the receive path is not written, and that is the first line on the page, above the axis. So the page draws what exists and nothing else: the frequency axis of the part, which runs 300 to 928 MHz, and the threshold rule the operator sets. There is no trace, because a trace is a measurement and nothing here measured anything, and a curve drawn where nothing was read is the same fault as a counter for listeners that do not exist. The head carries the tuned frequency and no level: the peak is -- and stays -- until there is a path to fill it. When that path is written the trace appears in this same frame and nothing else about the page changes. Nothing on the page is pressed: with no trace there is no peak to hold, so the footer offers the tune and nothing else.',
    /* Q713: every difference between this drawing and the page, with the ruling that allows it. */
    diffs: [
      { band: 'header', what: 'the strip words are wider and heavier than in this drawing',
        ruling: 'the page draws the real type and the drawing is a mock of it' },
      { band: 'title', what: 'the title is larger on the page than in this drawing',
        ruling: 'the same: the real type is larger than the mock type' },
      { band: 'body', what: 'the module line wraps to two rows here and fits one in the drawing, the text rows sit a row or two lower, and the dashed threshold sits on the page measured percentage of the plot',
        ruling: 'the first two are the same type ruling; the threshold is drawn from the plot height the page measures, not from the drawing pixels' },
      { band: 'footer', what: 'each cell has a leading glyph in this drawing and none on the page, and the row sits 5 px higher on the page',
        ruling: 'the words already name the gesture, and a leading icon per cell costs a 170 px panel the width the label needs; the row is placed from the panel foot' },
    ],
    body: { k: 'spectrum', peak: '--', freq: '433.920', threshold: 0.34, caption: '300 - 433 - 868 - 928 MHz', noTrace: true, bnd: 'MODULE DETECTED - NO RECEIVE PATH IN THIS BUILD' },
    foot: [EXIT, { icon: 'none', label: 'NO RECEIVE', state: 'dim' }, { icon: 'turn', label: 'TURN TUNE' }],
  },
  {
    n: 9, name: 'Sub-GHz: tuned to 433', crumb: 'QAREEN > RADIO > 433 MHz', title: 'TUNED TO 433', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:15', batt: 80, field: 'radar',
    note: 'The gauge is the tune and not a reading: 433.92 MHz is where the operator put it, inside the 300 to 928 the CC1101 covers, and the two rows under it are settings as well, the country the band is legal in and the step time. Nothing on this page is a measurement, which is why the boundary line above the gauge is the first thing read rather than a footnote under a number. There is no send press: this app receives or it does nothing, the receive path is not written, and a press for something that cannot happen is the fault this whole set exists to remove. The red band that used to mark a transmit row is gone with the row.',
    body: {
      k: 'gauge', value: '433.92', unit: 'MHz', label: 'TUNED HERE', frac: 0.42, lo: '300', hi: '928',
      rows: [{ t: 'COUNTRY', v: 'EGYPT - 433 MHz', m: 0.42 }, { t: 'STAY ON EACH STEP', v: '40 MS', m: 0.4 }],
      bnd: 'MODULE DETECTED - NO RECEIVE PATH IN THIS BUILD', red: false,
    },
    foot: [EXIT, { icon: 'none', label: 'NO SEND', state: 'dim' }, { icon: 'turn', label: 'TURN TUNE' }],
  },
  {
    n: 10, name: 'NFC: the reader and what it cannot do', crumb: 'QAREEN > RADIO > NFC', title: 'NFC READER', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:21', batt: 74, field: 'none',
    note: 'The app reports whether the reader answered, and says what it cannot do in the same breath. The part is on the board and answers a probe; the poll itself is written - it sends the command and reads the answer, and the code separates an empty field, a reader that did not answer and a frame that was not the answer - but no card has ever answered one on a board, so the page says written and not measured rather than drawing a tag it has never seen. Emulation is not implemented, and the page states that rather than leaving it to be found by pressing. The one press is the poll, because it is the one thing on this page a person can honestly make the device do, and the row the press runs is named for the action - TAG POLL - with the reader state under it, so the footer cell PRESS POLL names a row that exists.',
    /* Q711: every difference between this drawing and the page, with the ruling that allows it. */
    diffs: [
      { band: 'header', what: 'the strip words are wider and heavier than in this drawing',
        ruling: 'the page draws the real type and the drawing is a mock of it' },
      { band: 'title', what: 'the title is larger on the page than in this drawing',
        ruling: 'the same: the real type is larger than the mock type' },
      { band: 'body', what: 'the help line and the refusal sentences wrap onto more rows here than in the drawing',
        ruling: 'the same type ruling: the real face is wider, so the same words take more rows' },
      { band: 'body', what: 'the reader row is filled with the accent because it holds the ring; the drawing draws it as a plain row with a caret',
        ruling: 'a state difference: the drawing is the row at rest, the page is the row with the cursor on it' },
      { band: 'footer', what: 'each cell has a leading glyph in this drawing and none on the page, and the row sits 4 px higher on the page',
        ruling: 'the words already name the gesture, and a leading icon per cell costs a 170 px panel the width the label needs; the row is placed from the panel foot' },
    ],
    body: { k: 'big', glyph: 'nfc', word: 'READER ANSWERED', lines: ['THE PN532 ANSWERED THE PROBE.', 'NOTHING IS READ FROM IT IN THIS BUILD.'], rows: [
      { ref: { l1: 'THE POLL IS WRITTEN, NOT RUN ON A READER', l2: 'IT SENDS AND READS - NO CARD HAS ANSWERED' } },
      { ref: { l1: 'EMULATION IS NOT IMPLEMENTED', l2: 'NOTHING IS WRITTEN FOR IT YET' } },
      { t: 'TAG POLL', v: 'PN532 - PRESENT' },
    ] },
    foot: [EXIT, { icon: 'caret', label: 'PRESS POLL', state: 'ac' }, TURN],
  },
  {
    n: 11, name: 'Infrared: a code to send', crumb: 'QAREEN > RADIO > INFRARED', title: 'REMOTE CODES', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:17', batt: 78, field: 'none',
    note: 'A hex dump, because that is what the data is. Six rows of bytes with the decoded field marked, and the protocol, address and button under it. The reference would have drawn this as a list of four rows with a value on the right. What changed: this frame was not captured here. app_ir\'s driver is pending for both capture and transmit, so a captured frame is a state this build cannot reach at all, and the screen now says where the frame came from instead of implying the board heard it. The footer carries no press for a send, because there is nothing to press: the coverage rule is that where an action cannot succeed today the screen says so in a sentence and the footer offers no press for it. That sentence is the line at the top, and the line says where the frame came from instead of implying the board heard it.',
    body: {
      k: 'hex',
      bnd: 'NOT CAPTURED HERE - THE IR DRIVER IS NOT IN THIS BUILD',
      lines: ['00 20 00 20 00 20 00 20', '00 20 00 20 00 20 00 20', '00 20 00 20 00 20 00 20', '00 20 00 20 00 20 00 20', '00 20 00 20 00 20 00 20', '00 20 00 20 00 20 00 20'],
      hi: [2, 5],
      caption: '40 BITS - 9 ms LEAD-IN',
      rows: [{ t: 'REMOTE FAMILY', v: 'NEC' }, { t: 'DEVICE ADDRESS', v: '0x04' }, { t: 'BUTTON', v: '0x08' }],
    },
    foot: [EXIT, { icon: 'none', label: 'NO SEND', state: 'dim' }, { icon: 'turn', label: 'TURN CODE' }],
  },
  {
    n: 12, name: 'Pins: what is claimed', crumb: 'QAREEN > BOARD > PINS', title: 'PIN CONTROL', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:20', batt: 75, field: 'none',
    note: 'The pin app offers the pins the board has not claimed and refuses the ones it has, because the board claims every pin its profile uses at bring-up and the HAL will not configure a claimed pin. So the page is an inventory before it is a control: what is free, what is taken and by whom, and the one row the press acts on. Two of the claimed rows are the control the whole input model rests on: the encoder reads on GPIO 4 and 5, and the button on pin 6 is the board\'s own SW3. The earlier draft listed 4 and 6 as free, which printed the panel\'s own knob and its own button as available pins; a page that offers to drive the encoder is the clearest possible version of an inventory that never looked at the board. Driving a pin is the only thing here that changes the world, so it is the lit row, and the level it writes is read back and shown beside it: a write that is not read back is a call that returned, not a level that changed. The count of free pins comes from the same call the rows come from, so the two cannot disagree.',
    body: { k: 'list', note: 'FREE FIRST - 2 FREE OF 7', rows: [
      { t: 'GPIO 7', d: 'FREE - DRIVEN HIGH', v: '1', on: true, chev: true },
      { t: 'GPIO 10', d: 'FREE - INPUT', v: '0' },
      { t: 'GPIO 4', d: 'CLAIMED - THE ENCODER, ONE OF TWO', v: '--' },
      { t: 'GPIO 5', d: 'CLAIMED - THE ENCODER, THE OTHER', v: '--' },
      { t: 'GPIO 6', d: 'CLAIMED - THE BUTTON ON SW3', v: '--' },
      { t: 'GPIO 8', d: 'CLAIMED - SCREEN', v: '--' },
      { t: 'GPIO 9', d: 'CLAIMED - RADIO', v: '--' },
    ] },
    foot: [EXIT, { icon: 'caret', label: 'PRESS DRIVE', state: 'ac' }, TURN],
  },
  {
    n: 13, name: 'Sensors: what answers on the bus', crumb: 'QAREEN > BOARD > SENSORS', title: 'SENSORS', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:20', batt: 75, field: 'none',
    note: 'Every chip the board profile lists, in bus order, and beside each one either a reading or the reason there is none. The reason names the chip, because "no driver: MPU6050" says the part is on the board and this build cannot read it, which is a different fact from a bus that answered nothing. A failed read is red and says so. The page never draws a zero for a chip it could not read: a zero is a reading, and this is the absence of one.',
    body: { k: 'list', note: 'IN BUS ORDER - 6 CHIPS - 2 READ', rows: [
      { t: 'BME280', v: '24.6 C', on: true },
      { t: 'SHT31', v: '41 %' },
      { t: 'MPU6050', v: 'no driver: MPU6050', state: 'warn' },
      { t: 'INA219', v: 'no driver: INA219', state: 'warn' },
      { t: 'ADS1115', v: 'no driver: ADS1115', state: 'warn' },
      { t: 'BH1750', v: 'no driver: BH1750', state: 'warn' },
    ] },
    foot: [EXIT, { icon: 'caret', label: 'PRESS READ NOW', state: 'ac' }, TURN],
  },
  {
    n: 14, name: 'Defence: what the watch runs', crumb: 'QAREEN > SECURITY > DEFENCE', title: 'DEFENCE WATCH', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:26', batt: 71, field: 'none',
    note: 'One app, one page, and the page says what the watch is: rogue access points and deauthentication frames, on the radio this board already holds. It draws no count of listeners, because the app has no such count, and the coverage table used to say it drew five of them: that number was wrong and it is gone. The number here is the number of rules the watch runs, and it comes from one constant, so the status line, the readout row and the start-up entry cannot disagree about it. The radio row is the lease, because a watch that is not holding the radio is not watching, and a page showing a green tick while the lease sat somewhere else would be the same lie as a counter nothing can produce. The rule names go in when they are in hand; until then the page states the count and the two things it watches rather than inventing seven rows. The footer carries no press for it: this page has no row to act on.',
    body: { k: 'journal', status: [{ t: 'WATCHING' }, { t: `${DEFENCE_RULES} RULES` }, { t: 'RECEIVE ONLY' }],
      entries: DEFENCE_FOUND,
      note: `WHAT THE WATCH HAS FOUND - ${DEFENCE_FOUND.length} LINES`,
      rows: [
        { t: 'RADIO', v: 'RECEIVE ONLY' },
        { t: 'LEASE', v: 'DEFENCE' },
        { t: 'RULES', v: `${DEFENCE_RULES}` },
      ] },
    foot: [EXIT, { icon: 'none', label: 'NO PRESS', state: 'dim' }, TURN],
  },
  {
    n: 15, name: 'Movement from Wi-Fi echoes', crumb: 'QAREEN > RADIO > MOVEMENT', title: 'IS ANYONE MOVING', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:16', batt: 79, field: 'raster',
    note: 'A running trace with a state word over it. The panel is mostly the line, because the line is the reading: variance over the last thirty seconds, the current figure in the accent, and the threshold it crossed marked on the trace. Both figures are a percentage of the quiet baseline measured in the same minute, and the panel says the percent so the number has a unit the reader can hold; a bare 0.34 beside a bare 0.20 is two numbers arguing with no scale between them. The footer carries no press for it: this page has no row to act on.',
    body: {
      k: 'trace', word: 'MOVEMENT', sub: 'ECHO CHANGE 34% - TRIGGERS AT 20%',
      rows: [{ t: 'LAST MOVEMENT', v: '4 SECONDS AGO', m: 0.2 }, { t: 'ECHOES IN 60 S', v: '312', m: 0.65 }, { t: 'WI-FI CHANNEL', v: 'CHANNEL 6', m: 0.5 }],
    },
    foot: [EXIT, { icon: 'none', label: 'NO PRESS', state: 'dim' }, TURN],
  },
  {
    n: 16, name: 'What the board reports', crumb: 'QAREEN > SYSTEM > MONITOR', title: 'WHAT THE BOARD REPORTS', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:34', batt: 65, field: 'none',
    note: 'The temperature is the head, because it is the one figure on the page that changes on its own, and the table under it is the other seven. Each figure is drawn with where it came from: a measured number in white, a number the board profile supplied in grey and named as the board profile’s in the key, and a number nobody read as --. That is the page\'s own rule and the only thing on it worth keeping, and the register names the three rows that break it. The radio row is the lease, mode and holder, and this page is the only place in the set where the lease is visible at all. Storage is the measured volume and not the profile\'s figure: the profile said 62 per cent against a partition Files measures at 1,214 of 3,904 KB, which is 31, and two pages of one volume disagreeing by half is the fault this set exists to remove, so the measured number is the one printed and the profile\'s is not on the page at all. The page redraws itself; there is no row to press, so the footer carries none.',
    body: {
      k: 'stats', name: 'TEMPERATURE', desc: 'SOC SENSOR - THE ONE FIGURE THAT MOVES ON ITS OWN', big: '41.2', unit: 'C', cap: 'MEASURED',
      rows: [
        { t: 'INTERNAL RAM', v: '34 %', src: 'm' },
        { t: 'RAM FREE', v: '214 KB', src: 'm' },
        { t: 'PSRAM FREE', v: '7 812 KB', src: 'p' },
        { t: 'STORAGE USED', v: '31 %', src: 'm' },
        { t: 'UPTIME', v: '4 812 S', src: 'm' },
        { t: 'RADIO', v: 'SUB-GHZ / MISSION', src: 'm' },
        { t: 'EVENTS DROPPED', v: '0', src: 'm' },
      ],
      legend: 'GREY = THE BOARD PROFILE SAID IT, NOT THE BOARD',
    },
    foot: [EXIT, { icon: 'none', label: 'NO PRESS', state: 'dim' }, TURN],
  },
  {
    n: 17, plan: true, name: 'Confirm', crumb: 'QAREEN > MISSIONS > START', title: 'START THE SWEEP?', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:20', batt: 75, field: 'radar',
    note: 'One action, one word: the title asks START THE SWEEP, the word under the glyph is START, and the row is START THE SWEEP. The rule for which row the hand lands on is stated once, in the input model, and this screen follows it rather than arguing with it: the lit row is the one that changes nothing, so CANCEL is lit and START THE SWEEP is one turn away. An earlier revision lit the start row and argued that listening is harmless, which put the sheet on both sides of the same rule: the coverage table said the safe row is the one the hand lands on while this page said the opposite. A stray press now cancels. The three lines above the rows carry the consequence before the hand moves: it listens, it lasts ten minutes, it sends nothing. The footer names the lit row, so the press cannot be read as the other one.',
    body: {
      k: 'big', glyph: 'power', word: 'START?',
      lines: ['THE 192.168.10.x NETWORK - 4 DEVICES', 'LISTEN ONLY - 10 MINUTES', 'NOTHING IS SENT WHEN YOU START. IT ONLY LISTENS.'],
      rows: [
        { t: 'CANCEL', d: 'Nothing starts. This is where the hand lands.', v: 'BACK', icon: 'back', on: true },
        { t: 'START THE SWEEP', d: 'Listens for 10 minutes. Sends nothing.', v: 'START', icon: 'caret', chev: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS CANCEL', state: 'ac' }, { icon: 'turn', label: 'TURN TO START' }],
  },
  {
    n: 18, plan: true, name: 'Stopped', crumb: 'QAREEN > STOPPED', title: 'IT STOPPED', back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:21', batt: 74, field: 'raster',
    note: 'A fault is a big state with the code kept, because the code is the only evidence the operator can carry back, and the code is a row rather than a sentence in the middle of the state: an owner holding this board is not being asked to read a hex address, and the person who is will look for a row. It does not invent a build date beside it, and it does not offer a row that does nothing.',
    body: {
      k: 'big', glyph: 'alert', word: 'STOPPED',
      lines: ['THE SCREEN TASK CRASHED.', 'IT STOPPED AT 09:14 AND KEPT THE CODE.', 'NOTHING WAS WRITTEN - PERSISTENCE IS OFF'],
      rows: [
        { t: 'REBOOT', d: 'Restart now', v: 'NOW', icon: 'power', on: true },
        { t: 'RECOVERY', d: 'Safe image', v: 'SAFE', icon: 'shield' },
        { t: 'THE CODE', d: 'For whoever reads it, not for you', v: '0x400D1F3A', icon: 'info' },
      ],
    },
    foot: [NO_HOLD, { icon: 'caret', label: 'PRESS REBOOT', state: 'ac' }, TURN],
  },
  {
    n: 19, name: 'Asset recon: a target against the scope', crumb: 'QAREEN > RADIO > ASSETS', title: 'CHECK THE SCOPE', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:22', batt: 73, field: 'none',
    note: 'Recon does not sweep for its own sake. It takes a target, asks the permit whether that target is inside the confirmed scope, and only then reports anything about it, so the page is built in that order because the order is the rule. The permit is named with the same identifier the permit page prints: PMT-7D2B is the permit and 4C1A-9F02 is the key that signs it, two things, and the set prints both wherever either appears. A target outside the scope gets no result at all, only the refusal and the reason, because a result from outside the scope is a result nobody authorised.',
    body: { k: 'scanrun', elapsed: '00:38', found: '4 OF 6', unit: 'IN SCOPE', rows: [
      { t: '10.0.0.5', d: 'IN SCOPE - PMT-7D2B', v: 'ANSWERED', on: true },
      { t: '10.0.0.9', d: 'IN SCOPE - PMT-7D2B', v: 'ANSWERED' },
      { t: '10.0.0.12', d: 'IN SCOPE - PMT-7D2B', v: 'ANSWERED' },
      { t: '10.0.0.21', d: 'IN SCOPE - PMT-7D2B', v: 'ANSWERED' },
      { ref: { l1: '10.0.1.4 IS OUTSIDE THE SCOPE', l2: 'NO RESULT UNTIL IT IS IN THE PERMIT' } },
      { ref: { l1: '10.0.1.9 IS OUTSIDE THE SCOPE', l2: 'NO RESULT UNTIL IT IS IN THE PERMIT' } },
    ] },
    foot: [EXIT, { icon: 'caret', label: 'PRESS CHECK', state: 'ac' }, TURN],
  },
  {
    n: 20, name: 'Files: the volume it is on', crumb: 'QAREEN > SYSTEM > FILES', title: 'FILES', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:18', batt: 77, field: 'none',
    note: 'The app browses one volume, and which volume it is, is the first thing the page says. /storage is the storage partition in partitions.csv: a FAT volume on the device\'s own SPI flash, 3,904 KB, mounted once during boot before the display exists. The tree has no SD driver, no sdmmc, no sdspi and no diskio, so the slot the board declares has nothing behind it, and the gate that admits this app reads that declaration instead of the volume it opens: that is the defect this page is standing on, and it is in the register. Six entries that fit one page, sizes that were measured, and a capacity bar that cannot exceed the volume because both of its numbers come from hb_hal_storage_usage.',
    body: {
      k: 'files', used: '1,214 KB', total: '3,904 KB', frac: 0.31,
      rows: [
        { t: 'logs/', d: 'DIR - 3 files', v: 'DIR', icon: 'folder', on: true, chev: true },
        { t: 'config.json', d: 'JSON - 09:02', v: '1.2 K', icon: 'card', chev: true },
        { t: 'fw.bin', d: 'BIN - 08:44', v: '812 K', icon: 'chip', chev: true },
        { t: 'manifest.txt', d: 'TXT - 08:44', v: '412 B', icon: 'card', chev: true },
        { t: 'dump-1209.bin', d: 'BIN - 09:11', v: '318 K', icon: 'chip', chev: true },
        { t: "THE DEVICE'S STORAGE", d: '3,904 KB - MOUNTED AT BOOT', v: 'FAT', icon: 'chip' },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, TURN],
  },
  {
    n: 21, name: 'What got written', crumb: 'QAREEN > SYSTEM > LOG', title: 'WHAT GOT WRITTEN', pos: '1/2', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:32', batt: 67, field: 'none',
    note: 'The log is a ring in memory and a file on the device\'s storage, and until the switch is on those are two different places, so the page says both. The log keeps the last lines in memory, and writes them to the volume only while persistence is on. Persistence starts off at every boot because the setting is not saved, and the file is opened on the first write after the switch goes on, not at boot, so the lines already in the ring never reach it: twenty minutes of log can live in RAM and die with the power, which is the one thing a log is for. The status lines come first, because a status line under a fold is not a status line: what the switch is, what that means for the twenty minutes behind it, and how much of the ring is on the volume. There is no flush in this firmware and the page does not pretend there was one: the file is opened on the first write after the switch goes on, so the eight lines before 09:32 are still only in memory and only the line written since is on the volume. There is one row for that setting, because there is one switch: the lit row is named for the setting and not for a verb, it shows what the setting is now, and the lines after 09:32 are on the volume because it is on. The clear row is one turn further down, drawn as the destructive row it is, asking for a second press. The newest line is at the top and the page says so, and the count names how much of the ring is on this page.',
    body: {
      k: 'journal',
      status: [
        { t: 'SAVING: 1 LINE - 0 DROPPED', warn: true },
        { t: 'PERSISTENCE OFF UNTIL 09:32', warn: true },
        { t: '09:12 TO 09:31 STAYED IN MEMORY - NOT WRITTEN', warn: true },
        { t: 'RING: 9 LINES - 8 OF THEM NOT ON THE VOLUME' },
      ],
      note: `NEWEST FIRST - ${EVENTS.length} OF 9 ON THIS PAGE`,
      entries: [...EVENTS].reverse(),
      rows: [
        { t: 'PERSISTENCE', d: 'lines from here land on the volume', v: 'ON', icon: 'folder', state: 'warn', on: true },
        { t: 'CLEAR THE LOG', d: 'Two presses: the second empties it', v: '2 PRESSES', icon: 'alert', state: 'warn' },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS OPEN', state: 'ac' }, { icon: 'turn', label: 'TURN PAGE 2' }],
  },
  {
    n: 22, name: 'Console', crumb: 'QAREEN > SYSTEM > TERMINAL', title: 'TYPE A COMMAND', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:18', batt: 77, field: 'none',
    note: 'The transcript on this page is the shell own output, not a session written for the drawing: help prints the seven commands the dispatcher carries - help, status, apps, hw, radio, scope, logs - and the page prints the help text at open rather than running the command, because a run writes an evidence record and a log line, and a frame that logs is a frame hiding something - the run happens when the operator presses, and that one is recorded. The sheet used to draw RUN radio and RUN verify with a case id under them; verify, claims, lock and time are commands nobody has written, so they came off the page and into the terminal system row where a first command set is designed and permissioned before it is drawn. The row at the bottom is the one control and it says what it does: a turn moves the selection and names it, a press runs it. No identifier from a command is printed here - the scope and logs commands print token ids and tags, and those need the copy rule applied before they are drawn on a page. The sheet names this page SYSTEM and TERMINAL; the tree files the app as SHELL, which is a change of name and of route that this line records. The footer cells on this drawing carry a leading glyph each; the tree draws none, and that is the ruling rather than a gap - HOLD, PRESS and TURN already name the gesture in words, and on a 170 px panel a leading icon per cell spends width the label needs. The status bar here shows 04:18; the tree draws the clock in that slot and prints --:-- when the frame has no time source, so this drawing is a device with a clock and the tree is a frame without one. The type in this drawing is smaller than the type the page draws: the face the tree draws is the real one, so where this drawing is smaller the drawing is what is wrong, and it is corrected here rather than the page being shrunk to match it.',
    /* Q710: every difference between this drawing and the page, one line each, with the ruling that allows it.
     * A band whose difference is not named here is a defect, and check_sheet.py fails it whatever its percentage. */
    diffs: [
      { band: 'title', what: 'the title and the breadcrumb are larger on the page than in this drawing',
        ruling: 'the page draws the real type; the drawing is smaller than the real type, so the drawing is what is wrong' },
      { band: 'footer', what: 'each cell has a leading glyph in this drawing and none on the page, and without it the labels sit 1 px lower',
        ruling: 'the words already name the gesture, and a leading icon per cell costs a 170 px panel the width the label needs; the row is centred in its cell, so dropping the glyph moves the label, not the row' },
      { band: 'body', what: 'the help line wraps to two rows here and fits one in this drawing',
        ruling: 'the same cause as the title: the real type is larger, so the line is longer than the drawing has room for' },
      { band: 'header', what: 'this drawing prints 04:18 and a frame with no time source prints --:--',
        ruling: 'a state difference, not a design one: the same page draws the time when it has a clock' },
      { band: 'header', what: 'the strip words are wider and heavier than in this drawing',
        ruling: 'the same ruling as the title: the page draws the real type and the drawing is a mock of it' },
    ],
    body: {
      k: 'console',
      lines: [
        { t: 'commands: help status apps hw radio scope logs' },
        { t: 'TURN TO PICK A COMMAND - PRESS RUN', ac: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS RUN', state: 'ac' }, { icon: 'turn', label: 'TURN CMD' }],
  },
  {
    n: 23, name: 'Settings', crumb: 'QAREEN > SYSTEM > SETTINGS', title: 'SETTINGS', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:19', batt: 76, field: 'grid',
    note: 'A switch looks like a switch, and a value the tree cannot read is not drawn as a switch at all. Four of these six settings have nothing behind them in the firmware: there is no country source and no band table, no buzzer, no brightness level, no idle timer and no console PIN distinct from the lock, so those five print the device own words for missing data and carry the warn state the rest of the set uses for the same fact. Brightness draws on or off because that is what the backlight path does - one gpio_set_level - and a level is a register row rather than a drawn value: no PWM exists anywhere in the tree, so a level needs ledc on the device, a host stub so the sim runs the same path, and a config key. The last row has something behind it too. Country gets the most care of the five: no band table means no legal claim, and printing a country here would be a statement about radio legality that nothing in the tree can support. There is no COPY row, because this board has no clipboard. Corrected on the rebuild: the page draws the two rows this drawing lists that the firmware can back (the console PIN and the log ring) and then what the device actually holds - the permission mask, the management surface and the system facts. The other four rows are drawn nowhere, because a row for a control the tree does not have is a page claiming a capability it cannot honour; they are filed in the register instead.',
    body: {
      k: 'list',
      rows: [
        { t: 'CONSOLE PIN', d: '4 digits, on device', v: 'NOT SET', state: 'warn', chev: true },
        { t: 'HOW MUCH IS KEPT', d: 'The log ring, 160 entries' },
        { t: 'CAPABILITIES', d: 'What this device claims, row by row', v: 'OPEN', chev: true },
        { t: 'Network read', d: 'One mask for the whole device: a grant here applies to every application', v: '', check: true, on: true },
        { t: 'Storage write', v: '', check: true, on: true },
        { t: 'GPIO', v: '', check: true, on: false },
        { t: 'NFC reader', v: '', check: true, on: false },
        { t: 'Radio transmit', v: '', check: true, on: false },
        { t: 'System admin', v: '', check: true, on: true },
        { t: 'Access point', d: 'Off by default', v: '', check: true, on: false },
        { t: 'File transfer', d: 'Off by default', v: '', check: true, on: false },
      ],
    },
    diffs: [
      { band: 'header', what: 'the strip words are wider and heavier than in this drawing',
        ruling: 'the page draws the real type and the drawing is a mock of it' },
      { band: 'title', what: 'the title is larger on the page than in this drawing',
        ruling: 'the same: the real type is larger than the mock type' },
      { band: 'body', what: 'the page holds more rows than this drawing, and they are the device\'s own: the permission mask, the management surface and the system facts under them',
        ruling: 'the page draws what the tree has: the drawing\'s four preference rows have nothing behind them in this firmware and are filed in the register, and what the device does hold does not fit one screen' },
      { band: 'body', what: 'the drawing marks a row that is on with an accent fill and a check box, and the page draws a pill switch and leaves the row unlit',
        ruling: 'the sheet\'s own rule is that a switch looks like a switch: the pill is the switch, and six lit rows on one page is a page that shouts where the drawing is a mock of the states' },
      { band: 'body', what: 'the page scrolls and the drawing is one screen',
        ruling: 'the same: the rows are the device\'s and there are more of them than the panel holds' },
      { band: 'footer', what: 'each cell has a leading glyph in this drawing and none on the page, and the row sits a pixel lower on the page',
        ruling: 'the words already name the gesture, and a leading icon per cell costs a 170 px panel the width the label needs; the row is placed from the panel foot' },
    ],
    foot: [EXIT, { icon: 'caret', label: 'PRESS SET', state: 'ac' }, TURN],
  },
  {
    n: 24, plan: true, name: 'Lock', crumb: 'QAREEN > LOCK', title: 'ENTER PIN', back: false,
    scope: 'LOCKED', scopeOn: false, clock: '09:19', batt: 76, field: 'radar',
    note: 'A keypad, not a row that says PIN. Four drawn dots, a grid of keys with the focused one in the accent, and the one screen in the set where HOLD does nothing, which its footer cell says out loud. The tries line is here as well as on the wrong-PIN page: the count and the lockout rule are properties of the lock, not of the mistake, and a rule a user only meets after failing is a rule they meet too late.',
    /* Q712: every difference between this drawing and the page, with the ruling that allows it. */
    diffs: [
      { band: 'header', what: 'the strip words are wider and heavier than in this drawing',
        ruling: 'the page draws the real type and the drawing is a mock of it' },
      { band: 'title', what: 'the title is larger on the page than in this drawing',
        ruling: 'the same: the real type is larger than the mock type' },
      { band: 'body', what: 'this drawing shows two dots filled and the key 5 lit; the page shows the cursor on the first dot and lights the 0 key',
        ruling: 'a state difference: the drawing is a mock of a PIN half entered, the page is the pad at rest' },
      { band: 'footer', what: 'each cell has a leading glyph in this drawing and none on the page, and the row sits 4 px higher on the page',
        ruling: 'the words already name the gesture, and a leading icon per cell costs a 170 px panel the width the label needs; the row is placed from the panel foot' },
    ],
    body: {
      k: 'keypad', filled: 2, of: 4, keys: ['1', '2', '3', '4', '5', '6', '7', '8', '9', 'CLR', '0', 'OK'], focus: 4,
      note: 'TURN A DIGIT - PRESS TO SET',
      tries: '5 OF 5 TRIES LEFT', wait: 'AT 0 THE CONSOLE LOCKS 30 S',
    },
    foot: [{ icon: 'hold', label: 'HOLD OFF', state: 'dim' }, { icon: 'caret', label: 'PRESS SET' }, { icon: 'turn', label: 'TURN DIGIT' }],
  },
  {
    n: 25, plan: true, name: 'Trust a key', crumb: 'QAREEN > SECURITY > TRUST', title: 'TRUST THIS KEY?', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:22', batt: 73, field: 'radar',
    note: 'The signing key arrives as inbox/trust.pem beside inbox/token.qrt, and the token\'s key id has to match the id inside that PEM. So the PEM\'s fingerprint is drawn as an object you compare against, four lines of it, labelled as the fingerprint, not a hex line you skim. Accepting writes the fingerprint to the evidence chain before the token is trusted, so when the chain cannot be written the answer is refuse, and the screen says that above the row. Trusting is the irreversible act on this page, so it is not where the hand lands: the lit row is REJECT, the row you turn to is TRUST THIS KEY, and the footer names the lit one. A green accept beside an unmeasured software line and a key that came off the volume is the only path in the set to trusting something nobody checked, and that path now takes a deliberate turn and a press on a row that says what it does. The row is called TRUST THIS KEY rather than ACCEPT FINGERPRINT because the key is what gets trusted and the fingerprint is the evidence for it.',
    body: {
      k: 'trust', keyId: '4C1A-9F02', from: 'inbox/trust.pem',
      fp: ['9F2C 41A0 7B6E 03D5', '88C1 2A7F 4E90 B316', '5D08 E1C4 77A2 6B9F', '3C41 8E02 9B57 1AD6'],
      digest: 'UNMEASURED',
      rows: [
        { t: 'REJECT', d: 'The token stays untrusted', v: 'DROP', icon: 'back', on: true },
        { t: 'TRUST THIS KEY', d: 'Writes the chain first. Nothing checks the software.', v: 'TRUST', icon: 'finger', chev: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS REJECT', state: 'ac' }, { icon: 'turn', label: 'TURN TO TRUST' }],
  },
  {
    n: 26, plan: true, name: 'A different key', crumb: 'QAREEN > SECURITY > TRUST', title: 'A DIFFERENT KEY', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:23', batt: 72, field: 'radar',
    note: 'A later token carrying a different key is refused and named, not silently re-learned. Both key ids are on the screen, the trusted one is the one that stays, and the row that starts a replacement is a row you have to turn to. The row used to read REPLACE TRUSTED KEY while doing nothing of the sort: it opens the trust offer, and the replacement happens on that page, after a fingerprint comparison. A label and a footer that promise a replacement the screen does not perform teach the operator that the words on the panel are approximate, which is the habit this whole set is trying to break. So the row is OPEN THE TRUST OFFER, the value is OPEN, and the footer says PRESS DISMISS because DISMISS is the lit row.',
    body: {
      k: 'big', glyph: 'alert', word: 'KEY CHANGED',
      lines: ['THIS TOKEN IS SIGNED WITH 8E31-2C4D', 'THE KEY YOU TRUSTED IS 4C1A-9F02', 'A NEW KEY IS NEVER LEARNED QUIETLY. THE OLD ONE STAYS UNTIL YOU REPLACE IT HERE.'],
      rows: [
        { t: 'DISMISS', d: 'Keeps the old key', v: 'BACK', icon: 'back', on: true },
        { t: 'OPEN THE TRUST OFFER', d: 'Shows the new key to compare. Nothing changes here.', v: 'OPEN', icon: 'finger', chev: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS DISMISS', state: 'ac' }, { icon: 'turn', label: 'TURN TO OPEN' }],
  },
  {
    n: 27, plan: true, name: 'The permit', crumb: 'QAREEN > SECURITY > SCOPE', title: 'THIS PERMIT', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:24', batt: 72, field: 'grid',
    note: 'A token carries a key, an operator, a scope and an expiry, and every effect runs through a gate that asks the token for that effect. Two identifiers, because they are two things: the permit is PMT-7D2B and the key that signs it is 4C1A-9F02. The set used to print 4C1A for both, so a reader who met the key on the trust page and the permit on this one had no way to tell whether the thing they trusted was the thing that authorises writing. The plate names both and says which is which. The scope is drawn as one box with the boundary as a line across it: the permitted effects are plates above the line, and the refused ones are dashed chips under it. The edge is a thing you can see, and the number that matters is the count inside it. The permitted effects are written so that the two writes are visibly the writes: scanning acts on the air, writing the log and writing settings act on the device, and the write screen draws those two and nothing else. Sending is not in the permitted list, because a permit that grants an effect the software cannot perform is permission and capability mixed into one column, and the reader cannot tell which one the row is about: the effect is refused by this build, so it sits with the refused effects, and the boundary now means one thing only, what the token allows. The expiry is a bar, because an expiry is a quantity that runs out. SEND ON 433 is not refused by the token: the token allows it and this build has no transmit path, so it sits in its own strip between the two lists instead of inside the refused one. The footer carries no press for it: this page has no row to act on.',
    body: {
      k: 'scope', permitId: 'PMT-7D2B', keyId: '4C1A-9F02', operator: 'MK - OPS', exp: '06:12', frac: 0.72,
      inside: [
        { t: 'SCAN THE RADIO', d: 'RECEIVE ONLY' },
        { t: 'WRITE THE LOG', d: 'TO THE VOLUME' },
        { t: 'WRITE SETTINGS', d: 'COUNTRY - PIN - SLEEP' },
      ],
      blocked: ['SEND ON 433'],
      outside: ['SEND INFRARED', 'PRETEND TO BE A TAG', 'PLACE ALERTS'],
      allowed: '3 OF 7',
    },
    foot: [EXIT, { icon: 'none', label: 'NO PRESS', state: 'dim' }, TURN],
  },
  {
    n: 28, plan: true, name: 'The logbook', crumb: 'QAREEN > SECURITY > EVIDENCE', title: 'THE LOGBOOK', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:25', batt: 71, field: 'none',
    note: 'Each record carries what the device observed, chained to the one before it, and the verification can say three things: verified, broken at a record, or no volume to read. The count is the one the index holds and the sealed count stops where the chain stops: the page used to print 412 records and a missing 411 in the same breath, which counted a page that cannot be sealed as sealed. The break is drawn as a gap in the chain, which is what a break is, and the record number is named. The break is drawn as a gap in the chain with the record number named beside it, in the same grey as the rest of the page rather than in the accent. The footer carries no press for it: this page has no row to act on.',
    body: { k: 'chain', records: '410 SEALED OF 412', head: '7C4E-91A2', state: 'PAGE 411 IS MISSING', broken: 5, total: 8, gap: '411', from: 407,
      why: 'EACH PAGE IS SEALED BY THE ONE BEFORE IT. 410 PAGES PROVE. NOTHING AFTER 411 CAN.' },
    foot: [EXIT, { icon: 'none', label: 'NO PRESS', state: 'dim' }, TURN],
  },
  {
    n: 29, plan: true, name: 'Who may write', crumb: 'QAREEN > SECURITY > WRITE', title: 'WHO MAY WRITE', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:27', batt: 70, field: 'none',
    note: 'Write permission is a thing the permit grants and a thing you can take back, and taking it back is the one destructive act on the page, so it is not where the hand lands: the lit row keeps the permit and the revoke row is the one you turn to, where it asks for a second press. A revoke that fires on the default press is a trap, not a safeguard. This page is the write half of the permit and it says so in the permit\'s own terms: three effects are permitted on the permit page, two of them write, and the two that write are the two named here. It used to say four, counting a send the build cannot perform, which is not what the permit page now prints, and two screens disagreeing about the same permit is the defect this set exists to replace. The permit is named once, by its own id, and the expiry is drawn once as a bar, because a second copy of the same plate is how two screens start to drift.',
    body: {
      k: 'permit', state: 'WRITE ALLOWED', covers: ['THE LOG', 'SETTINGS'], by: 'PERMIT PMT-7D2B',
      line: 'THREE THINGS ARE PERMITTED. TWO WRITE: THE LOG AND SETTINGS. ONE ONLY LISTENS. THE TOKEN ALSO ALLOWS SEND ON 433; THIS BUILD HAS NO TRANSMIT PATH.', exp: '06:12', frac: 0.72,
      rows: [
        { t: 'KEEP IT', d: 'The token still works until it expires', v: 'KEEP', icon: 'row', on: true },
        { t: 'REVOKE NOW', d: 'Two presses: the first arms it, the second revokes', v: '2 PRESSES', icon: 'lock' },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS KEEP', state: 'ac' }, { icon: 'turn', label: 'TURN TO REVOKE' }],
  },
  {
    n: 30, plan: true, name: 'Wrong PIN', crumb: 'QAREEN > LOCK > PIN', title: 'WRONG PIN', back: false,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:29', batt: 69, field: 'none',
    note: 'A wrong entry says so, says how many tries are left, and clears the four boxes so the next attempt starts from nothing rather than from a number with one digit changed; the tries count is what persists, and it is drawn on both PIN pages because it belongs to the lock and not to the mistake. HOLD does nothing here, for the same reason it does nothing on the lock: back from the lock has nowhere to go, and this page is the lock. The footer says HOLD OFF, and the way on is the right PIN or the power switch.',
    body: {
      k: 'keypad', filled: 0, of: 4, keys: ['1', '2', '3', '4', '5', '6', '7', '8', '9', 'CLR', '0', 'OK'], focus: 0,
      note: 'WRONG PIN. THE FIELD IS CLEAR.', err: 'WRONG PIN', tries: '3 OF 5 TRIES LEFT', wait: 'AT 0 THE CONSOLE LOCKS 30 S',
    },
    foot: [{ icon: 'hold', label: 'HOLD OFF', state: 'dim' }, { icon: 'caret', label: 'PRESS ENTER', state: 'ac' }, { icon: 'turn', label: 'TURN DIGIT' }],
  },
  {
    n: 31, plan: true, name: 'Is the software untouched', crumb: 'QAREEN > SECURITY > IMAGE', title: 'IS IT UNTOUCHED?', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:30', batt: 68, field: 'none',
    note: 'The board does not hash its own running image, and the check it asks for at start is called with nothing to compare against, so it comes back unverifiable: the device path verifies nothing. What the page offers instead is the check start-up can run, the file list on the volume, and it says on the row that this is not an image check. The console line that used to report a pass now reports that it cannot compare. The footer carries no press: the check runs at start-up, not here.',
    body: {
      k: 'big', glyph: 'chip', word: 'UNMEASURED',
      lines: ['THE BOARD NEVER CHECKS ITS OWN SOFTWARE.', 'THE ONLY CHECK AT START LOOKS AT THE FILE LIST, NOT AT THE RUNNING IMAGE.', 'SO THIS SAYS UNMEASURED, NOT VERIFIED.'],
      rows: [
        { t: 'CHECK THE FILE LIST', d: 'What start-up can do', v: 'RUN', icon: 'chip', on: true },
      ],
    },
    foot: [EXIT, { icon: 'caret', label: 'PRESS CHECK', state: 'ac' }, TURN],
  },
  {
    n: 32, plan: true, name: 'The claims register', crumb: 'QAREEN > SYSTEM > CLAIMS', title: 'CLAIMS REGISTER', pos: `1/${CLAIMS_PAGE.total}`, back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:31', batt: 67, field: 'none',
    note: 'The honesty rule this set is built on needs a machine behind it, and this is the page: one row per capability, and two fields beside it, what the code has and what a test has named. No row prints a single word that can be read as proof. The first field names the file the call lives in, or says the file has no such call, and a claim that could not name its file would not be in this register. The second field is UNTESTED on every row, because no test names any of them, and the page prints that instead of leaving it out.',
    body: { k: 'list', note: `${CLAIMS.length} CLAIMS - ${claimCount('PRESENT')} PRESENT - ${claimCount('PARTLY')} PARTLY - ${claimCount('ABSENT')} ABSENT - 0 TESTED`, rows: [...CLAIMS_PAGE.rows] },
    foot: [EXIT, { icon: 'none', label: 'PRESS NONE', state: 'dim' }, TURN],
  },
  {
    n: 33, plan: true, name: 'About', crumb: 'QAREEN > ABOUT', title: 'ABOUT QAREEN', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:32', batt: 67, field: 'none',
    note: 'The dump the set did not have. The firmware row prints the macro the image was compiled with, HB_FW_VERSION at hb_versions.h:9, which is the same string the boot band prints at screen_boot.c:257, the console prints at hb_console_readonly.c:17 and :80, the web page prints at hb_web.c:100 and every evidence record writes at hb_evidence.c:584: a page that called that UNMEASURED would be contradicting the boot band on the same device, and an evidence bundle with no version in it is unreadable a year later. What the image genuinely cannot answer about itself is the other two rows, and those keep the device\'s own words for missing data: there is no build date in the image, and the board never hashes its own software, so they read NOT SET and UNMEASURED instead of a date copied off a build machine. Everything else here is a fact the device can answer: the board it runs on, the partition Files browses with its measured size, and the number of apps the tree registers.',
    body: { k: 'list', rows: [
      { t: 'BOARD', d: 'What this set is drawn for', v: 'T-EMBED CC1101' },
      { t: 'FIRMWARE', d: 'HB_FW_VERSION, compiled in', v: '0.4.0-DEV' },
      { t: 'BUILD DATE', d: 'The image records none', v: 'NOT SET', state: 'warn' },
      { t: 'IMAGE', d: 'Never hashed on the device', v: 'UNMEASURED', state: 'warn' },
      { t: 'STORAGE', d: 'The partition Files browses', v: '1,214 / 3,904 KB' },
      { t: 'APPS', d: 'Registered at HEAD', v: '16' },
    ] },
    foot: [EXIT, { icon: 'none', label: 'PRESS NONE', state: 'dim' }, TURN],
  },
  {
    n: 34, plan: true, name: 'Radio busy', crumb: 'QAREEN > SYSTEM > RADIO', title: 'THE RADIO IS BUSY', back: true,
    scope: 'LAB SCOPE', scopeOn: true, clock: '09:33', batt: 66, field: 'radar',
    note: 'One radio, one tenant. Every radio app wants the same part, so arbitration is a page and not a wait: it names the task holding the radio, the tasks queued behind it, and the one action that takes it away. Taking it stops a running mission, which is why that row is not where the hand lands and why it asks for a second press. A page that only said BUSY would leave the operator holding a dead panel with no way to see who had it, which is the shape of the fault this set exists to remove.',
    body: { k: 'list', note: 'ONE RADIO - ONE TENANT AT A TIME', rows: [
      { t: 'SUB-GHZ', d: 'Mission running - holds the radio', v: 'IN USE' },
      { t: 'WI-FI', d: 'Asked for the radio', v: 'QUEUED', state: 'warn' },
      { t: 'BLE', d: 'Asked for the radio', v: 'QUEUED', state: 'warn' },
      { t: 'KEEP WAITING', d: 'The queue drains when the mission stops', v: 'KEEP', on: true },
      { t: 'TAKE IT NOW', d: 'Two presses: the mission stops first', v: '2 PRESSES' },
    ] },
    foot: [EXIT, { icon: 'caret', label: 'PRESS KEEP', state: 'ac' }, TURN],
  },
  {
    n: 35, plan: true, name: 'Board and modules', crumb: 'QAREEN > BOARD', title: 'BOARD & MODULES', back: true,
    scope: 'NO SCOPE', scopeOn: false, clock: '09:33', batt: 66, field: 'none',
    note: 'The board\'s own list of what it carries, and beside each part what this build can do with it. The parts are the profile\'s, not a wish: the encoder is the one control the whole input model rests on, the radio is the CC1101 the sub-GHz pages tune, the NFC part is the one whose poll errors, the IR part has no driver, the sensor bus answers on two of its six chips, the storage slot is declared with nothing behind it, and the battery is declared with nothing reading its charge. This is the page the NFC refusal rests on: a screen that says the part is there and the poll errors is only honest if the board\'s list agrees with it, and a declared part with no driver says so by name, which is the difference between hardware that is absent and hardware this build cannot reach.',
    body: { k: 'list', note: `DECLARED BY THE BOARD PROFILE - ${PARTS.length} PARTS`, rows: [...PARTS] },
    foot: [EXIT, { icon: 'none', label: 'PRESS NONE', state: 'dim' }, TURN],
  },
];

/* ------------------------------------------------------- per-board expectations
   The sheet is drawn once, for one family: FAMILY above. A board that is not that
   family differs on purpose, and the comparator has to mark those differences as
   expected rather than count them as mismatches, or every keypad board reads red
   forever and the table stops meaning anything.

   Three differences are expected, and only these three:
   1. the footer's back cell - the pill and its label come from BACK_WORDS[family],
      so a keypad board says ESC BACK where this sheet says HOLD BACK;
   2. the footer's input cell - TURN on a rotary board, ARROWS on a keypad one,
      NONE where there is no reader (hb_sheet_turn_word() is the firmware's copy of
      this rule, and the two must agree);
   3. the BACK row - a page whose footer names a hold already has its way back, so
      the row is gone from this sheet; on a board whose family has no hold gesture
      the row is the only way back and its presence there is expected, with the
      footer naming the row instead of a gesture.
   Anything else that differs is a mismatch, including a different word inside a row,
   a missing row, a moved element, and a page that draws where the sheet says nothing. */
/* Which family each board is, as the manifests declare it: t-embed and t-embed-cc1101 carry the encoder, t-deck and
 * Cardputer a keyboard, and t-display-s3 declares HB_INPUT_SERIAL - no knob and no key - so it is the 'none' family and
 * its NO BACK and NONE cells are the truth rather than a mismatch. */
export const BOARD_FAMILY: Record<string, keyof typeof BACK_WORDS> = {
    't-embed': 'encoder',
    't-embed-cc1101': 'encoder',
    't-deck': 'keyboard',
    'cardputer': 'keyboard',
    't-display-s3': 'none',
    'safe-s3': 'none',
};

export const PER_BOARD_EXPECTED = {
    backCell: (family: string) => BACK_WORDS[family] ?? BACK_WORDS.none,
    turnCell: (input: 'encoder' | 'trackball' | 'keyboard' | 'none') =>
        input === 'encoder' || input === 'trackball' ? 'TURN' : input === 'keyboard' ? 'ARROWS' : 'NONE',
    backRowOnlyWhenNoHold: (family: string) => family === 'none',
} as const;
