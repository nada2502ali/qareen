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

const out = screens.map((s: any) => {
    const strings: { path: string; text: string }[] = [];
    const walk = (v: any, p: string, depth: number) => {
        if (depth > 6 || v == null) return;
        if (typeof v === 'string') {
            // `name` is the sheet's own label for the screen and `note` is prose to us: neither is drawn.
            if (p === 'note' || p.endsWith('.note') || p === 'name') return;
            // Only the keys that carry text a person reads. The composition also names icons, a body kind and a
            // field, and those are structure: 'hold', 'caret', 'turn', 'big', 'nfc', 'ac' were being reported as
            // strings the page failed to draw, which inflated every screen's count and hid the real differences.
            const leaf = p.split('.').pop()!.replace(/\[\d+\]$/, '');
            const DRAWN = new Set(['t', 'd', 'v', 'l1', 'l2', 'title', 'crumb', 'scope', 'sect', 'sectAr',
                                   'caption', 'value', 'unit', 'label', 'sub', 'word', 'line', 'pos', 'legend',
                                   'note', 'state', 'keys', 'name', 'big', 'status', 'desc', 'cap', 'why', 'gap', 'lines',
                                   'allowed', 'permitId', 'keyId', 'operator', 'exp', 'head', 'fp', 'digest',
                                   'filled', 'of', 'dropped', 'heard', 'zero', 'total', 'records', 'count']);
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
            for (const k of Object.keys(v)) walk(v[k], p ? `${p}.${k}` : k, depth + 1);
        }
    };
    walk(s, '', 0);
    /* Two strings are drawn by the sheet's renderer rather than by the screen it renders, and the picture wins over the
     * source: App.tsx prints a fixed 'REFUSED' chip on every row that carries a `ref`, and the head pill prints PILL for
     * every screen with `back`. Without these the extractor reported the sheet as not drawing three strings that are on
     * the panel in the sheet's own PNG, and the page was scored for drawing them. */
    if (s.back) strings.push({ path: 'head.pill', text: mod.PILL });
    return { n: s.n, name: s.name, plan: !!s.plan, refused: !!s.refused, strings };
});
console.log(JSON.stringify(out, null, 1));
