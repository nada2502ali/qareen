/* The sheet's own record, extracted from its source rather than its pictures.
 *
 * docs/DESIGN/sheet/src/screens.ts is a typed module: every screen carries its number, name, crumb, title, scope,
 * clock, battery, its body (a union of compositions) and its footer. The comparator's first half is this file - a
 * flat list of the strings a screen intends to draw, with the path each one came from, so a difference can be
 * named by where it lives rather than by counting.
 *
 * Read from the ui/sheet-launcher branch, never from main: the sheet is the UI agent's work and this tree does not
 * carry it. Run it from a checkout that has that branch:
 *
 *   git show origin/ui/sheet-launcher:docs/DESIGN/sheet/src/screens.ts > /tmp/sheet/screens.ts
 *   node --experimental-strip-types host/tools/sheet/extract.mts /tmp/sheet/screens.ts > /tmp/sheet/spec.json
 *
 * The long `note` prose is dropped: it is a note to us about the screen, not something the screen draws.
 */
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';

const target = process.argv[2];
if (!target) {
    console.error('extract: give the path to screens.ts (from the ui/sheet-launcher branch)');
    process.exit(2);
}
const mod: any = await import(pathToFileURL(resolve(target)).href);
const screens = mod.screens;
if (!Array.isArray(screens) || screens.length === 0) {
    console.error('extract: that file exports no screens array');
    process.exit(2);
}

/* Every body kind the sheet's source can carry, with every field it can hold. A kind or a field that is not
 * here stops the extractor instead of being skipped: four fields were dropped by this file in one morning
 * (note, tries, wait and the keypad's error line), and each drop made the page look wrong for drawing
 * something right. A silent skip is the defect; this table is the fix, and it fails loudly when the sheet
 * grows a field. */
const BODY_FIELDS: Record<string, string[]> = {
    big: ['glyph', 'k', 'lines', 'rows', 'word'],
    boot: ['k', 'line', 'lineWarn', 'steps'],
    chain: ['broken', 'from', 'gap', 'head', 'k', 'records', 'state', 'total', 'why'],
    console: ['k', 'lines'],
    files: ['frac', 'k', 'rows', 'total', 'used'],
    gauge: ['bnd', 'frac', 'hi', 'k', 'label', 'lo', 'red', 'rows', 'unit', 'value'],
    grid: ['count', 'end', 'items', 'k', 'sect', 'sectAr'],
    hex: ['bnd', 'caption', 'hi', 'k', 'lines', 'rows'],
    journal: ['entries', 'k', 'note', 'rows', 'status'],
    keypad: ['err', 'filled', 'focus', 'k', 'keys', 'note', 'of', 'tries', 'wait'],
    list: ['k', 'note', 'rows'],
    permit: ['by', 'covers', 'exp', 'frac', 'k', 'line', 'rows', 'state'],
    scanrun: ['elapsed', 'found', 'k', 'rows', 'unit'],
    scope: ['allowed', 'blocked', 'exp', 'frac', 'inside', 'k', 'keyId', 'operator', 'outside', 'permitId'],
    spectrum: ['bnd', 'caption', 'freq', 'k', 'noTrace', 'peak', 'threshold'],
    stats: ['big', 'cap', 'desc', 'k', 'legend', 'name', 'rows', 'unit'],
    trace: ['k', 'rows', 'sub', 'word'],
    trust: ['digest', 'fp', 'from', 'k', 'keyId', 'rows'],
};

/* Some bodies draw their fields in an order the source does not list them in, and the sheet's own picture is the
 * authority for where a field sits. The keypad draws the tries count and the lockout rule above its keys and its
 * note below them; emitting source order reported the page's correct layout as a moved pair. A kind that needs an
 * order goes here with the reason, and a kind that draws nothing unusual does not. */
const DRAWN_ORDER: Record<string, string[]> = {
    keypad: ['tries', 'wait', 'keys', 'note', 'err'],
};

/* Which numbers in a body are values a person reads, and which are drawing parameters. A blanket "every integer in a
 * body is a count" put the hex dump's `hi: [2, 5]` into the count list - it is where the accent blocks sit on the
 * rows, which the sheet's own picture shows as three lit bytes and no digits at all - and the page was then scored
 * red for not recording a number that is not a value. A kind or a field that carries an integer and is in neither
 * table stops the extractor, so a number can never be skipped in silence. */
const COUNT_FIELDS: Record<string, string[]> = {
    // The lock's four dots: how many are filled, how many there are, and which key the cursor is on.
    keypad: ['filled', 'of', 'focus'],
    // The logbook's chain summary: how many records the chain holds, how many are broken, and the first one.
    chain: ['broken', 'from', 'total'],
};

const NONCOUNT_FIELDS: Record<string, string[]> = {
    // The hex dump's highlight: row and column of the accent blocks. Drawn, never printed.
    hex: ['hi'],
};

/* The body kind the walk is inside, so a number can be classified by the composition it belongs to rather than by
 * its path - the path names keys, and the kind is not one of them. */
let curKind = '';

const checkBody = (v: any, path: string) => {
    const kind = v.k;
    const known = BODY_FIELDS[kind];
    if (!known) {
        console.error(`extract: ${path} is body kind '${kind}', which this extractor does not know. ` +
            `Add its fields to BODY_FIELDS and say which of them are drawn.`);
        process.exit(1);
    }
    for (const k of Object.keys(v)) {
        if (!known.includes(k)) {
            console.error(`extract: ${path} (kind '${kind}') carries field '${k}', which this extractor does ` +
                `not know. Add it to BODY_FIELDS and to DRAWN if a person reads it.`);
            process.exit(1);
        }
    }
};

const out = screens.map((s: any) => {
    const strings: { path: string; text: string }[] = [];
    /* A number the sheet carries is a fact, not a decoration: four dots of which two are filled. It is not a string,
     * and matching it against a '2' drawn anywhere on the panel matched it against a different number - the lock's
     * keypad key '2' scored the sheet's filled=2 as present. Numbers are collected by path and compared against the
     * page's own named fields, never against glyphs. */
    const counts: Record<string, number> = {};
    /* The scope cell is drawn in the strip at the top of the panel, above the crumb, so it comes first in the
     * order a person reads - the sheet's own picture puts it there even though its source lists it after the
     * title. Emitting it in source order reported the page's correct layout as a moved pair. */
    if (s.scope) strings.push({ path: 'scope', text: s.scope });
    const walk = (v: any, p: string, depth: number) => {
        if (depth > 6 || v == null) return;
        /* Only the body's own numbers: the screen index, the clock and the battery are not the composition, and the
         * clock and battery are the status strip's, which is not scored at all. */
        if (typeof v === 'number') {
            const leaf0 = p.split('.').pop()!.replace(/\[\d+\]$/, '');
            if (p.startsWith('body.') && Number.isInteger(v)) {
                const kind = curKind;
                if ((COUNT_FIELDS[kind] || []).includes(leaf0)) counts[p] = v;
                else if ((NONCOUNT_FIELDS[kind] || []).includes(leaf0)) { /* a drawing parameter, named above */ }
                else {
                    console.error(`extract: ${p} is the integer ${v} in body kind '${kind}', and this extractor does not ` +
                        `know whether it is a value a person reads or a drawing parameter. Add it to COUNT_FIELDS or ` +
                        `NONCOUNT_FIELDS with the reason.`);
                    process.exit(1);
                }
            }
            return;
        }
        if (typeof v === 'string') {
            // `name` is the sheet's own label for the screen and `note` is prose to us: neither is drawn.
            // Only the screen's own `note` is prose to us. A body's `note` is drawn - the lock's
            // "TURN A DIGIT - PRESS TO SET" is on the panel in the sheet's own PNG - and dropping it by
            // suffix made the page's correct line read as a string the sheet does not have.
            if (p === 'note' || p === 'name' || p === 'scope') return;
            // Only the keys that carry text a person reads. The composition also names icons, a body kind and a
            // field, and those are structure: 'hold', 'caret', 'turn', 'big', 'nfc', 'ac' were being reported as
            // strings the page failed to draw, which inflated every screen's count and hid the real differences.
            const leaf = p.split('.').pop()!.replace(/\[\d+\]$/, '');
            const DRAWN = new Set(['t', 'd', 'v', 'l1', 'l2', 'title', 'crumb', 'scope', 'sect', 'sectAr',
                                   'caption', 'value', 'unit', 'label', 'sub', 'word', 'line', 'pos', 'legend',
                                   'note', 'state', 'keys', 'name', 'big', 'status', 'desc', 'cap', 'why', 'gap', 'lines',
                                   'allowed', 'permitId', 'keyId', 'operator', 'exp', 'head', 'fp', 'digest',
                                   'tries', 'wait', 'err', 'dropped', 'heard', 'zero', 'total', 'records', 'count']);
            if (!DRAWN.has(leaf)) return;
            // A footer's `state` is 'ac' or 'dim' - a colour, not a word anyone reads.
            if (leaf === 'state' && p.startsWith('foot[')) return;
            strings.push({ path: p, text: v });
            return;
        }
        if (Array.isArray(v)) { v.forEach((x, i) => walk(x, `${p}[${i}]`, depth + 1)); return; }
        if (typeof v === 'object') {
            // A row that carries a `ref` draws the fixed REFUSED chip to the left of its own text, so the chip is the
            // row's first string in the order a person reads. Emitting it here, rather than after the walk, is what
            // keeps the order reading about the panel instead of about how the extractor happened to traverse.
            if ('ref' in v) strings.push({ path: (p ? `${p}.` : '') + 'ref.chip', text: 'REFUSED' });
            if (typeof v.k === 'string') { checkBody(v, p || 'screen'); curKind = v.k; }
            /* A boot step's state is a colour in the source and a word on the panel: the sheet's own picture prints
             * NOT MEASURED against a warn row and MEASURED against an ok one, and the source carries only the colour.
             * The picture wins, so the word is emitted here the same way the REFUSED chip is. */
            if (curKind === 'boot' && typeof v.s === 'string' && typeof v.t === 'string') {
                strings.push({ path: (p ? `${p}.` : '') + 'verdict', text: v.s === 'ok' ? 'MEASURED' : 'NOT MEASURED' });
            }
            const order = typeof v.k === 'string' ? DRAWN_ORDER[v.k] : undefined;
            if (order) {
                for (const f of order) if (f in v) walk(v[f], p ? `${p}.${f}` : f, depth + 1);
                for (const k of Object.keys(v)) if (!order.includes(k)) walk(v[k], p ? `${p}.${k}` : k, depth + 1);
                return;
            }
            for (const k of Object.keys(v)) walk(v[k], p ? `${p}.${k}` : k, depth + 1);
        }
    };
    walk(s, '', 0);
    /* Two strings are drawn by the sheet's renderer rather than by the screen it renders, and the picture wins over the
     * source: App.tsx prints a fixed 'REFUSED' chip on every row that carries a `ref`, and the head pill prints PILL for
     * every screen with `back`. Without these the extractor reported the sheet as not drawing three strings that are on
     * the panel in the sheet's own PNG, and the page was scored for drawing them. */
    return { n: s.n, name: s.name, plan: !!s.plan, refused: !!s.refused, strings, counts };
});
console.log(JSON.stringify(out, null, 1));
