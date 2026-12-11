import React from 'react';
import { Bullets, Callout, Closing, FileCard, Group, Header, Heading, Paragraph, Row, Rows, Text } from '@instinct/files';
import { defects } from './register';
import { BACK_WORDS, CLAIMS, FAMILY, PILL, screens, type Body, type Foot, type Row as SRow, type Screen } from './screens';
import { Icon, StitchedGhost } from './icons';

/* ---------------------------------------------------------------- the field
   Gone. The reference fills its panel with a radar field, a raster or a dot grid
   under the content, and a scanline over it, so the black is never empty. On a
   240 x 320 panel that reads as a surface; on this one, at 170 px with 4.6 px
   text, it reads as dirt: the field competes with the letters, drops the contrast
   of every row, and contradicts the rule this set is built on, that every pixel
   has a job. A screen that has nothing to say now says nothing and leaves the
   black alone. */

function Field(_: { kind: Screen['field'] }) {
    return null;
}

/* ------------------------------------------------------------------ chrome */

function StatusBar({ s }: { s: Screen }) {
    return <div className="qr-sb">
        <span className="qr-scope"><i className={s.scopeOn ? 'on' : ''} />{s.scope}</span>
        <span className="qr-sbr">
            <b className="qr-sim">SIMULATED</b>
            <span>{s.clock}</span>
            <span className="qr-batt"><span className="qr-shell"><i style={{ width: `${s.batt}%` }} /></span>{s.batt}%</span>
        </span>
    </div>;
}

function Head({ s }: { s: Screen }) {
    return <div className="qr-head">
        <div className="qr-mg"><StitchedGhost size={17} /></div>
        <div className="qr-titles">
            <div className="qr-crumb">{s.crumb}</div>
            <div className="qr-title">{s.title}</div>
        </div>
        {s.pos && <div className="qr-pos">{s.pos}</div>}
        {/* The way back is the footer's first cell, once, everywhere: a pill in the head repeated the same gesture on
            a panel too narrow to hold both it and the crumb. */}
    </div>;
}

function Footer({ foot }: { foot: Foot[] }) {
    return <div className="qr-ft">{foot.map((f, i) => <div key={i} className={f.state === 'ac' ? 'ac' : f.state === 'dim' ? 'dim' : ''}>
        <Icon name={f.icon} /><span>{f.label}</span>
    </div>)}</div>;
}

function Meter({ v }: { v: number }) {
    const lit = Math.max(1, Math.round(v * 4));
    return <span className="qr-rm">{[0, 1, 2, 3].map((i) => <i key={i} className={i < lit ? 'on' : ''} />)}</span>;
}

function Bar({ v }: { v: number }) {
    return <span className="qr-mb"><i style={{ width: `${Math.round(v * 100)}%` }} /></span>;
}

function ListRow({ r }: { r: SRow }) {
    if (r.ref) return <div className={`qr-r ref${r.state ? ' ' + r.state : ''}`}>
        <span className="qr-rlab">REFUSED</span>
        <span className="qr-rtx">
            <span className="qr-rl1">{r.ref.l1}</span>
            <span className="qr-rl2">{r.ref.l2}</span>
        </span>
    </div>;
    return <div className={`qr-r${r.on ? ' on' : ''}${r.off ? ' off' : ''}${r.pin ? ' pin' : ''}${r.d ? ' two' : ''}${r.state ? ' ' + r.state : ''}`}>
        {r.check !== undefined
            ? <span className={`qr-ck${r.check ? ' on' : ''}`} />
            : <Icon name={r.icon ?? 'dots'} className="qr-ic" />}
        <span className="qr-tx">
            <span className="qr-lb">{r.t}</span>
            {r.d && <span className="qr-ds">{r.d}</span>}
        </span>
        {r.rssi !== undefined && <Meter v={r.rssi} />}
        {r.v && <span className="qr-vl">{r.v}</span>}
        {r.chev && <span className="qr-ch">›</span>}
    </div>;
}

/* ------------------------------------------------------------------ bodies */

function BootBody({ b }: { b: Extract<Body, { k: 'boot' }> }) {
    return <div className="qr-b qr-bboot">
        <div className="qr-bghost"><StitchedGhost size={54} /></div>
        <div className="qr-word">QAREEN</div>
        <div className="qr-rail">{b.steps.map((s) => <div key={s.t} className={`qr-step ${s.s}`}>
            <span className="qr-box" /><span className="qr-stl">{s.t}</span>
            <span className="qr-stw">{s.s === 'ok' ? 'MEASURED' : 'NOT MEASURED'}</span>
        </div>)}</div>
        <div className={`qr-bline${b.lineWarn ? ' warn' : ''}`}>{b.line}</div>
    </div>;
}

function GridBody({ b }: { b: Extract<Body, { k: 'grid' }> }) {
    return <div className="qr-b qr-bgrid">
        {b.bnd && <div className="qr-bnd">{b.bnd}</div>}
        <div className="qr-sect">{b.sect}</div>
        {b.plan && <div className="qr-planb"><b>PLANNED</b><span>NOT A LAUNCHER APP</span></div>}
        <div className={`qr-cards${b.items.length === 3 ? ' three' : b.items.length === 2 ? ' two' : ''}`}>{b.items.map((it) => <div key={it.t} className={`qr-card2${it.on ? ' sel' : ''}${it.pending ? ' pend' : ''}`}>
            <Icon name={it.ic} className="qr-cic" />
            <span className="qr-cb"><span className="qr-ct">{it.t}</span><span className="qr-cd">{it.d}</span>
                {it.pending && <span className="qr-cp">NO SCREEN YET</span>}</span>
        </div>)}</div>
        <div className={`qr-note${b.end ? ' warn' : ''}`}>{b.count}{b.end ? ' · END OF GRID' : ''}</div>
    </div>;
}

function BarsBody({ b }: { b: Extract<Body, { k: 'bars' }> }) {
    return <div className="qr-b qr-bbars">
        <div className="qr-bhead"><span className="qr-big">{b.value}</span><span className="qr-unit">dBm</span>
            <span className="qr-bcap">{b.caption}</span></div>
        <div className="qr-chart">
            {b.items.map((it) => <div key={it.t} className={`qr-col${it.dbm === b.value ? ' on' : ''}`}>
                <span className="qr-dbm">{it.dbm}</span>
                <span className="qr-bar" style={{ height: `${Math.round(it.h * 100)}%` }} />
                <span className="qr-nm2">{it.t}</span>
            </div>)}
        </div>
        <div className="qr-ax">{b.note}</div>
    </div>;
}

function ListBody({ b }: { b: Extract<Body, { k: 'list' }> }) {
    return <div className="qr-b">
        {b.note && <div className="qr-note">{b.note}</div>}
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

// The trace is fixed geometry, not random: a ridge with a shoulder, so the
// picture is the same every time the page renders.
const TRACE = [0.08, 0.14, 0.1, 0.22, 0.16, 0.3, 0.24, 0.46, 0.38, 0.62, 0.5, 0.78, 0.96, 0.72, 0.54, 0.66, 0.44, 0.52, 0.34, 0.4, 0.26, 0.3, 0.2, 0.16, 0.22, 0.14, 0.18, 0.1, 0.14, 0.08];

function SpectrumBody({ b }: { b: Extract<Body, { k: 'spectrum' }> }) {
    const w = 170, h = 176;
    const pts = TRACE.map((v, i) => `${(i / (TRACE.length - 1)) * w},${h - v * h}`).join(' ');
    return <div className="qr-b qr-bspec">
        <div className="qr-bnd">{b.bnd}</div>
        <div className="qr-shead"><span className="qr-pk">{b.peak}</span><span className="qr-fq">{b.freq} MHz</span></div>
        <div className="qr-plot">
            <svg viewBox={`0 0 ${w} ${h}`} preserveAspectRatio="none">
                <defs><linearGradient id="qw" x1="0" y1="0" x2="0" y2="1">
                    <stop offset="0%" stopColor="#b6ff2e" stopOpacity="0.28" /><stop offset="100%" stopColor="#b6ff2e" stopOpacity="0.02" />
                </linearGradient></defs>
                {[0.25, 0.5, 0.75].map((g) => <line key={g} x1="0" y1={h * g} x2={w} y2={h * g} stroke="#1b2618" strokeWidth="0.7" />)}
                {!b.noTrace && <><polygon points={`0,${h} ${pts} ${w},${h}`} fill="url(#qw)" />
                <polyline points={pts} fill="none" stroke="#dff3cf" strokeWidth="1" /></>}
                {b.noTrace && <text x={w / 2} y={h / 2} textAnchor="middle" fill="#6f7a68" fontSize="7"
                    style={{ letterSpacing: '.18em' }}>NO TRACE</text>}
                {b.noTrace && <text x={w / 2} y={h / 2 + 10} textAnchor="middle" fill="#4b5447" fontSize="5.4"
                    style={{ letterSpacing: '.14em' }}>NOTHING WAS MEASURED</text>}
                <line x1="0" y1={h - b.threshold * h} x2={w} y2={h - b.threshold * h} stroke="#b6ff2e" strokeWidth="1" strokeDasharray="3 2" />
            </svg>
        </div>
        <div className="qr-ax">{b.caption}</div>
    </div>;
}

function GaugeBody({ b }: { b: Extract<Body, { k: 'gauge' }> }) {
    const cx = 85, cy = 88, r = 60;
    const a0 = Math.PI * 0.86, a1 = Math.PI * 0.14;
    const ang = a0 - (a0 - a1) * b.frac;
    const pt = (a: number, rad: number) => `${cx + Math.cos(a) * rad},${cy - Math.sin(a) * rad}`;
    const arc = (from: number, to: number) => `M${pt(from, r)} A${r},${r} 0 ${Math.abs(from - to) > Math.PI ? 1 : 0} 1 ${pt(to, r)}`;
    return <div className="qr-b qr-bgauge">
        <div className="qr-bnd">{b.bnd}</div>
        <svg viewBox="0 0 170 112" className="qr-gsvg">
            <path d={arc(a0, a1)} fill="none" stroke="#2b3327" strokeWidth="6" strokeLinecap="round" />
            {b.red !== false && <path d={arc(a0, a0 - (a0 - a1) * 0.55)} fill="none" stroke="#8a2f22" strokeWidth="6" strokeLinecap="round" opacity="0.75" />}
            <path d={arc(ang, a1)} fill="none" stroke="#b6ff2e" strokeWidth="6" strokeLinecap="round" />
            {[0, 0.25, 0.5, 0.75, 1].map((t) => {
                const p1 = pt(a0 - (a0 - a1) * t, r - 11).split(',');
                const p2 = pt(a0 - (a0 - a1) * t, r - 18).split(',');
                return <line key={t} x1={p1[0]} y1={p1[1]} x2={p2[0]} y2={p2[1]} stroke="#5f6a58" strokeWidth="1" />;
            })}
            {(() => { const n = pt(ang, r - 20).split(','); return <line x1={cx} y1={cy} x2={n[0]} y2={n[1]} stroke="#eef3e8" strokeWidth="1.6" />; })()}
            <circle cx={cx} cy={cy} r="3" fill="#eef3e8" />
            <text x="14" y={cy + 20} className="qr-gt">{b.lo}</text>
            <text x="146" y={cy + 20} className="qr-gt">{b.hi}</text>
        </svg>
        <div className="qr-gval"><span className="qr-big">{b.value}</span><span className="qr-unit">{b.unit}</span></div>
        <div className="qr-glab">{b.label}</div>
        <div className="qr-kv">{b.rows.map((r) => <div key={r.t}>
            <span className="qr-kvr"><span>{r.t}</span><b>{r.v}</b></span>
            {r.m !== undefined && <Bar v={r.m} />}
        </div>)}</div>
    </div>;
}

function TraceBody({ b }: { b: Extract<Body, { k: 'trace' }> }) {
    const w = 170, h = 90;
    const pts = TRACE.map((v, i) => `${(i / (TRACE.length - 1)) * w},${h - v * h}`).join(' ');
    return <div className="qr-b qr-btrace">
        <div className="qr-tword">{b.word}</div>
        <div className="qr-tsub">{b.sub}</div>
        <div className="qr-plot">
            <svg viewBox={`0 0 ${w} ${h}`} preserveAspectRatio="none">
                {[0.25, 0.5, 0.75].map((g) => <line key={g} x1="0" y1={h * g} x2={w} y2={h * g} stroke="#1b2618" strokeWidth="0.7" />)}
                <polyline points={pts} fill="none" stroke="#dff3cf" strokeWidth="1" />
                <line x1="0" y1={h * 0.62} x2={w} y2={h * 0.62} stroke="#b6ff2e" strokeWidth="0.8" strokeDasharray="2 2" />
            </svg>
        </div>
        <div className="qr-kv">{b.rows.map((r) => <div key={r.t}>
            <span className="qr-kvr"><span>{r.t}</span><b>{r.v}</b></span>
            {r.m !== undefined && <Bar v={r.m} />}
        </div>)}</div>
    </div>;
}

function WaterfallBody({ b }: { b: Extract<Body, { k: 'waterfall' }> }) {
    return <div className="qr-b qr-bwf">
        <div className="qr-wfhead"><span className="qr-wfcount">{b.count}</span><span className="qr-fq">{b.sub}</span></div>
        <div className="qr-wf">
            <div className="qr-wfplot">
                {Array.from({ length: 11 }, (_, i) => <div key={i} className="qr-wfline">
                    {Array.from({ length: 34 }, (_, j) => {
                        const d = Math.abs(j - 16) + Math.abs(i - 3) * 0.7;
                        const v = Math.max(0, 1 - d / 12);
                        return <i key={j} style={{ opacity: 0.06 + v * 0.94, background: v > 0.62 ? '#b6ff2e' : '#7fb35a' }} />;
                    })}
                </div>)}
            </div>
            <div className="qr-wfruler">{b.channels.map((c) => <div key={c.t} className={c.hot ? 'hot' : ''}>
                <b>{c.t}</b><span>{c.v}</span>
            </div>)}</div>
        </div>
        <div className="qr-ax">{b.caption}</div>
    </div>;
}

function HexBody({ b }: { b: Extract<Body, { k: 'hex' }> }) {
    return <div className="qr-b qr-bhex">
        <div className="qr-bnd">{b.bnd}</div>
        <div className="qr-hex">{b.lines.map((l, i) => <div key={i} className="qr-hxline">
            <span className="qr-hxo">{(i * 8).toString(16).padStart(4, '0').toUpperCase()}</span>
            {l.split(' ').map((by, j) => <span key={j} className={i === b.hi[0] && j >= b.hi[1] && j < b.hi[1] + 3 ? 'hit' : ''}>{by}</span>)}
        </div>)}</div>
        <div className="qr-ax">{b.caption}</div>
        <div className="qr-kv">{b.rows.map((r) => <div key={r.t}><span className="qr-kvr"><span>{r.t}</span><b>{r.v}</b></span></div>)}</div>
    </div>;
}

function ScanRunBody({ b }: { b: Extract<Body, { k: 'scanrun' }> }) {
    return <div className={`qr-b qr-bscan${b.rows.length > 5 ? ' dense' : ''}`}>
        <div className="qr-sweep">
            <svg viewBox="0 0 170 56">
                <circle cx="85" cy="28" r="24" fill="none" stroke="#2b3327" strokeWidth="0.8" />
                <circle cx="85" cy="28" r="14" fill="none" stroke="#2b3327" strokeWidth="0.8" />
                <path d="M85 28V4" stroke="#b6ff2e" strokeWidth="1.4" />
                <path d="M85 28a24 24 0 0 1 17 7" fill="none" stroke="#b6ff2e" strokeWidth="0.9" opacity="0.5" />
                <circle cx="85" cy="28" r="1.8" fill="#b6ff2e" />
            </svg>
        </div>
        <div className="qr-srun"><span className="qr-big">{b.found}</span><span className="qr-unit">{b.unit ?? 'FOUND'}</span>
            <span className="qr-bcap">SCANNING {b.elapsed}</span></div>
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

function ConsoleBody({ b }: { b: Extract<Body, { k: 'console' }> }) {
    return <div className="qr-b qr-bcon">{b.lines.map((l, i) => <div key={i} className={l.ac ? 'ac' : ''}>{l.t}</div>)}</div>;
}

/* The log: status first, newest at the top, then the two things you can do to it.
   The status lines are above the fold because a status line below it is not one. */
function JournalBody({ b }: { b: Extract<Body, { k: 'journal' }> }) {
    return <div className="qr-b qr-bjrn">
        <div className="qr-jstatus">{b.status.map((s, i) => <div key={i} className={s.warn ? 'warn' : ''}>{s.t}</div>)}</div>
        <div className="qr-jnote">{b.note}</div>
        <div className="qr-jentries">{b.entries.map((e, i) => <div key={i} className={e.lvl ?? ''}>{e.t}</div>)}</div>
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

/* The application box: a state chip, one row anatomy, and the app's own last word.
   The kind is drawn, so a locked row looks locked and an action row looks like a verb. */
function BoxBody({ b }: { b: Extract<Body, { k: 'box' }> }) {
    return <div className="qr-b qr-bbox">
        <div className="qr-boxid"><span className={`qr-boxst${b.stateWarn ? ' warn' : ''}`}>{b.state}</span></div>
        <div className="qr-boxopts">{b.opts.map((o) => <div key={o.k} className={`qr-opt ${o.kind}`}>
            <span className="qr-optk">{o.k}</span>
            <span className="qr-optv">{o.v}</span>
            {o.kind === 'choice' && <span className="qr-ch">›</span>}
        </div>)}</div>
        <div className="qr-said">{b.said}</div>
    </div>;
}

/* The stat table: the source of every figure is drawn with it, so a number the
   board profile supplied is never in the same type as one it measured. */
function StatsBody({ b }: { b: Extract<Body, { k: 'stats' }> }) {
    return <div className="qr-b qr-bstats">
        <div className="qr-stname">{b.name}<span>{b.desc}</span></div>
        <div className="qr-sthead"><span className="qr-big">{b.big}</span><span className="qr-unit">{b.unit}</span>
            <span className="qr-bcap">{b.cap}</span></div>
        <div className="qr-strows">{b.rows.map((r) => <div key={r.t} className={`qr-st ${r.src}`}>
            <span>{r.t}</span><b>{r.v}</b>
        </div>)}</div>
        <div className="qr-ax">{b.legend}</div>
    </div>;
}

function FilesBody({ b }: { b: Extract<Body, { k: 'files' }> }) {
    return <div className="qr-b">
        <div className="qr-cap2"><span>{b.used} USED OF {b.total}</span><span className="qr-cbar"><i style={{ width: `${Math.max(3, b.frac * 100)}%` }} /></span></div>
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

function KeypadBody({ b }: { b: Extract<Body, { k: 'keypad' }> }) {
    return <div className="qr-b qr-bkey">
        <div className="qr-dots">{Array.from({ length: b.of }, (_, i) => <span key={i} className={i < b.filled ? 'on' : ''} />)}</div>
        {b.err ? <div className="qr-kerr"><b>{b.err}</b><span>{b.tries}</span><span>{b.wait}</span></div>
            : b.tries ? <div className="qr-ktr"><span>{b.tries}</span><span>{b.wait}</span></div> : null}
        <div className="qr-keys">{b.keys.map((k, i) => <div key={k} className={`qr-key${i === b.focus ? ' on' : ''}${k.length > 1 ? ' fn' : ''}`}>{k}</div>)}</div>
        <div className="qr-note">{b.note}</div>
    </div>;
}

function BigBody({ b }: { b: Extract<Body, { k: 'big' }> }) {
    return <div className="qr-b qr-bbig">
        <div className="qr-glyph">
            {b.glyph === 'ghost' ? <StitchedGhost size={50} glow /> : <Icon name={b.glyph} className="qr-bglyph" />}
        </div>
        <div className={`qr-word${b.glyph === 'ghost' ? ' ref' : ''}`}>{b.word}</div>
        <div className="qr-bl">{b.lines.map((l, i) => <p key={i}>{l}</p>)}</div>
        <div className="qr-brows">{b.rows.map((r, i) => <ListRow key={i} r={r} />)}</div>
    </div>;
}


function TrustBody({ b }: { b: Extract<Body, { k: 'trust' }> }) {
    return <div className="qr-b qr-btrust">
        <div className="qr-plate qr-trustp">
            <div className="qr-trusttop">
                <Icon name="finger" className="qr-fpm" strokeWidth={1.4} />
                <div className="qr-trustid">
                    <span className="qr-kk">THE KEY</span><b>{b.keyId}</b>
                    <span className="qr-kk">FOUND IN</span><b>{b.from} ON THE VOLUME</b>
                    <span className="qr-kk">SOFTWARE</span><b className="unm">{b.digest}</b>
                </div>
            </div>
            <div className="qr-fphex">{b.fp.map((l, i) => <div key={i}>{l}</div>)}</div>
            <div className="qr-hintx">ITS FINGERPRINT. COMPARE IT WITH THE SENDER'S SCREEN.</div>
        </div>
        <div className="qr-rule">IF THE LOGBOOK CANNOT BE WRITTEN, IT REFUSES</div>
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

function ScopeBody({ b }: { b: Extract<Body, { k: 'scope' }> }) {
    return <div className="qr-b qr-bscope">
        <div className="qr-plate qr-scopeid">
            <span className="qr-kk">PERMIT</span><b>{b.permitId}</b>
            <span className="qr-kk">SIGNED BY KEY</span><b>{b.keyId}</b>
            <span className="qr-kk">WHO</span><b>{b.operator}</b>
        </div>
        <div className="qr-bound">
            <div className="qr-bin">
                <div className="qr-bhdr"><span>PERMITTED INSIDE</span><b>{b.allowed}</b></div>
                <div className="qr-effs">{b.inside.map((e) => <div key={e.t} className="qr-eff"><i /><span className="qr-efft">{e.t}</span><em>{e.d}</em></div>)}</div>
                <div className="qr-bline"><span>BOUNDARY</span></div>
                {b.blocked && b.blocked.length > 0 && <>
                    <div className="qr-bmid">ALLOWED BY THE TOKEN · NO PATH IN THIS BUILD</div>
                    <div className="qr-bout mid">{b.blocked.map((t) => <span key={t}>{t}</span>)}</div>
                </>}
                <div className="qr-boutl">REFUSED BY THIS TOKEN</div>
                <div className="qr-bout">{b.outside.map((t) => <span key={t}>{t}</span>)}</div>
            </div>
        </div>
        <div className="qr-exp"><span>EXPIRES</span><b>{b.exp}</b><div className="qr-expbar"><i style={{ width: `${b.frac * 100}%` }} /></div></div>
    </div>;
}

function ChainBody({ b }: { b: Extract<Body, { k: 'chain' }> }) {
    return <div className="qr-b qr-bchain">
        <div className="qr-chain">
            {Array.from({ length: b.total }, (_, i) => {
                const brk = i + 1 === b.broken;
                return <div key={i} className={`qr-lnk${brk ? ' brk' : ''}${i + 1 > b.broken ? ' after' : ''}`}>
                    <span className="qr-lno">{brk ? '' : b.from + i}</span>
                    {brk ? <><i className="qr-stub" /><span className="qr-gap">{b.gap}</span><i className="qr-stub" /></> : <span className="qr-lbar" />}
                </div>;
            })}
        </div>
        <div className="qr-cstate">{b.state}</div>
        <div className="qr-why">{b.why}</div>
        <div className="qr-kv">
            <div><span className="qr-kvr"><span>PAGES SEALED</span><b>{b.records}</b></span></div>
            <div><span className="qr-kvr"><span>LAST SEAL</span><b>{b.head}</b></span></div>
        </div>
    </div>;
}

function ModulesBody({ b }: { b: Extract<Body, { k: 'modules' }> }) {
    return <div className="qr-b qr-bmod">
        <div className="qr-heard">{b.heard}</div>
        <div className="qr-mods">{b.cells.map((c, i) => <div key={c.t} className={`qr-mod${i === b.focus ? ' on' : ''}${c.n === '0' ? ' z' : ''}`}>
            <span className="qr-modt">{c.t}</span><b>{c.n}</b>
        </div>)}</div>
        <div className="qr-legend">{b.legend}</div>
        {b.zero && <div className="qr-ax">{b.zero}</div>}
        <div className="qr-ringwrap">
            <span className="qr-kk">LAST 12 KEPT</span>
            <div className="qr-ring">{Array.from({ length: 12 }, (_, i) => <i key={i} className={i < b.ring ? 'f' : ''} />)}</div>
        </div>
        <div className="qr-ax">{b.dropped}</div>
    </div>;
}

function PermitBody({ b }: { b: Extract<Body, { k: 'permit' }> }) {
    return <div className="qr-b qr-bpermit">
        <div className="qr-plate qr-permp">
            <Icon name="key" className="qr-permk" strokeWidth={1.4} />
            <div className="qr-permst">{b.state}</div>
            <div className="qr-permm">GIVEN BY {b.by}</div>
            <div className="qr-permcov"><span className="qr-kk">IT COVERS</span>{b.covers.map((t) => <span key={t} className="qr-cv">{t}</span>)}</div>
            <div className="qr-permsent">{b.line}</div>
            <div className="qr-exp qr-expin"><span>EXPIRES</span><b>{b.exp}</b><div className="qr-expbar"><i style={{ width: `${b.frac * 100}%` }} /></div></div>
        </div>
        {b.rows.map((r, i) => <ListRow key={i} r={r} />)}
    </div>;
}

function BodyView({ b }: { b: Body }) {
    switch (b.k) {
        case 'boot': return <BootBody b={b} />;
        case 'grid': return <GridBody b={b} />;
        case 'bars': return <BarsBody b={b} />;
        case 'list': return <ListBody b={b} />;
        case 'spectrum': return <SpectrumBody b={b} />;
        case 'gauge': return <GaugeBody b={b} />;
        case 'trace': return <TraceBody b={b} />;
        case 'waterfall': return <WaterfallBody b={b} />;
        case 'hex': return <HexBody b={b} />;
        case 'scanrun': return <ScanRunBody b={b} />;
        case 'console': return <ConsoleBody b={b} />;
        case 'journal': return <JournalBody b={b} />;
        case 'box': return <BoxBody b={b} />;
        case 'stats': return <StatsBody b={b} />;
        case 'files': return <FilesBody b={b} />;
        case 'keypad': return <KeypadBody b={b} />;
        case 'trust': return <TrustBody b={b} />;
        case 'scope': return <ScopeBody b={b} />;
        case 'chain': return <ChainBody b={b} />;
        case 'modules': return <ModulesBody b={b} />;
        case 'permit': return <PermitBody b={b} />;
        case 'big': return <BigBody b={b} />;
    }
}

function Device({ s }: { s: Screen }) {
    // A plot screen carries no field texture: the plot is the picture, and a decorative
    // zigzag behind it reads as a second trace, which on the no-receive-path page would be
    // a measurement that was never made.
    const plot = s.body.k === 'spectrum' || s.body.k === 'trace' || s.body.k === 'waterfall';
    return <div className={`qr-dev qr-f-${s.field}`} role="img" aria-label={`Screen ${s.n}: ${s.name}. ${s.note}`}>
        <Field kind={plot ? 'none' : s.field} />
        
        <StatusBar s={s} />
        <Head s={s} />
        {s.plan && <div className="qr-planl"><b>PLANNED</b><span>NOT IN THIS BUILD</span></div>}
        {s.refused && <div className="qr-planl qr-refused"><b>REFUSED</b><span>NOT BUILT, AND NOT INTENDED</span></div>}
        <BodyView b={s.body} />
        <Footer foot={s.foot} />
    </div>;
}

/* ------------------------------------------------------------------- copy */

function InputModel() {
    return <>
        <Paragraph>The T-Embed CC1101 has one control: a knob that turns and presses. Everything else on the board is a reset hole, a USB socket and a battery. So the interface has exactly three gestures, and every screen is built from them.</Paragraph>
        <div className="qr-g">
            <div className="qr-card"><h4>Turn</h4><p>One detent, one step through the list on screen. Turn moves focus and never activates anything. At the last item of a page it turns the page; on the last page it returns to the first item, and the user has just passed a labelled stop to get there.</p></div>
            <div className="qr-card"><h4>Press</h4><p>Activates the focused row. That is its only meaning, on every screen. A screen with nothing to activate says so in the footer rather than offering a press that does nothing.</p></div>
            <div className="qr-card"><h4>Hold</h4><p>Press and keep it down for 800 ms. One meaning, everywhere: back. It is the only gesture that leaves a page, and it is the only gesture that dismisses a modal. 800 and not the 600 the input driver reports its own long press at, because a widget using that event would otherwise fire on the same tick as the back, and which of the two won would depend on delivery order rather than on a decision.</p></div>
        </div>

        <Paragraph>The three gestures above are the encoder's, and this sheet is drawn for the {FAMILY} family: lilygo-t-embed-cc1101, which is 5 of the 74 board and revision rows Bruce builds. The pill in the head and the left cell of every footer print the way back for that board, and both read one table in the source, so a page cannot print a gesture its board cannot make. A press that is held is the way back on 30 of the 74 rows, the encoder and button boards together; on the other 44 it is not, so the sheet states the {Object.keys(BACK_WORDS).length} families here rather than printing HOLD on 35 screens that would be wrong on 69 boards.</Paragraph>
        <Rows>
            <Row name="encoder, 5 boards" detail="one detent, one press, and a press held 800 ms" value={BACK_WORDS.encoder.pill} valueKnown />
            <Row name="buttons, 25 boards" detail="an up and down pair, SEL, and SEL held 800 ms" value={BACK_WORDS.buttons.pill} valueKnown />
            <Row name="touch only, 31 boards" detail="a drag of 24 px per row, a tap on the lit row, and a tap on the pill" value={BACK_WORDS.touch.pill} valueKnown />
            <Row name="touch plus buttons, 5 boards" detail="both paths write the same focus, so the tap and SEL are the same event" value={BACK_WORDS['touch+buttons'].pill} valueKnown />
            <Row name="keyboard, 4 boards" detail="arrows turn, Enter presses, and Esc leaves in one press" value={BACK_WORDS.keyboard.pill} valueKnown />
            <Row name="no input, 4 boards" detail="no panel to draw: the console is the interface" value={BACK_WORDS.none.pill} valueKnown />
        </Rows>
        <Paragraph>This is the sheet's one gesture claim, and it is a claim about one board. On the other 69 rows the pill prints the word in the table above: 31 touch panels where the pill itself is the target, 4 keyboards where Esc is the back, 5 boards that have both, 25 button boards where SEL held is the back, and 4 builds with no panel at all. The string is chosen per board at build time, from the same table, so the head and the footer cannot drift apart and no page carries a gesture its board cannot make.</Paragraph>

        <Paragraph>The rule for which row the hand lands on is stated here once, and every screen that has a hazard follows it instead of arguing with it: the lit row is the row that changes nothing. Turning moves the focus to the row that does, and the press is the only thing that acts. On a screen with nothing to lose, a list or a page of readings, the lit row is simply the first row, because the first row is not a hazard. On the screens where one row starts something or takes something away, the lit row is the refusal or the keep, and the footer names the lit row so the press cannot be read as the other one. There is no screen in this set where a stray press starts an operation, and no screen that states the rule differently from this paragraph.</Paragraph>

        <Paragraph>One thing the references changed, and it is a claim with three sources and no press. The vendor README declares BOARD_USER_KEY 6; the schematic puts IO6 on SW3, switched to ground; and Bruce, in a sibling project, maps that same pin to a separate button read as Esc. Nobody here has pressed it, because there is no board in the room, so this page does not treat it as measured. What is measured is the other half: the firmware has no read for a second button at all, which is register item 5. When that read exists, back is a one-press key on this board and HOLD stays the route back on the boards with no second button, so the model above does not depend on it today.</Paragraph>
        <Paragraph>Three of the four keyboard boards can lose their keyboard while they are running. The Cardputer reads it through a library and the ADV through a TCA8418 at 0x34, and the T-Deck waits for an ESP32-C3 to boot on the I2C bus before its keys answer. If that init fails the board has no input at all, so the interface has a state for it instead of a dead panel: the panel prints NO INPUT where the title goes, the line THE KEYBOARD DID NOT ANSWER under it, and one row, PLUG IT IN AND PRESS A KEY on the Tab5 whose keyboard is hot pluggable, or REBOOT TO TRY AGAIN on the Cardputer and the T-Deck whose keyboard is inside the case. It is drawn with the fault composition the set already has, screen 18: a glyph, a word, one line, one row. It is not a thirty-sixth screen and it is not a new widget; it is the state the input layer needs at runtime, said in the device's own words.</Paragraph>
        <Callout title="One board cannot reach this interface" tone="warning">m5stack-atoms3 has one button on pin 41 and a 128×128 panel. One button cannot step back a row, and 128 wide is the class where four screens are refused for want of width and height. The sheet does not claim that board: it is register item 34, with the reason and the two honest options, a headless build or a forward only carousel with the four screens refused by name. It is named here because it is the one row in the 74 that the model above cannot be stretched to cover.</Callout>
    </>;
}

function BackEverywhere() {
    return <>
        <Heading sub="One way back, and one stop that says the list ended">Back, from every screen</Heading>
        <Bullets items={[
            'On this sheet the way back is HOLD, and it is the primary one: it works from the row the operator is on, so nobody has to turn to the end of a list to leave it. It is one gesture with one meaning, from anywhere. It is also the encoder gesture and nothing more: on the 31 touch boards the same pill reads TAP = BACK, on the 4 keyboard boards ESC = BACK, on the 25 button boards HOLD SEL = BACK, and on the 4 builds with no panel it reads NO WAY BACK because the console is the interface. The pill and the footer cell take their words from the board, so the same page never prints two gestures at once.',
            'The BACK row is the last stop of every list drawn as rows, and it is not a second route: it is the stop that says the list has ended. It exists because a list which wraps without a labelled stop is defect 7, and it exits as well because a stop that does nothing when pressed is the dead press defect 6 forbids. The two differ in cost, not in destination: HOLD is one gesture from any row, the BACK row is one turn from the last item.',
            'Every list of rows in the set ends that way, and it is checked by walking the set rather than by saying so: the networks, the advertisers, the pins, the sensors, the targets, the files, the log, the settings, the claims register, About, the radio lease, the board, the trust offer, the changed-key page, the write page, the image check and the permit\'s own two rows. Where a list is short enough that its last row is an action, the BACK row is added under it rather than left out, which is why the trust page, the changed-key page, the write page and the image check now end in one. A page that is one instrument (the band, the gauge, the waterfall, the trace, the keypad, the console) carries no BACK row, because there is no list to end, and its footer says HOLD BACK on this board and the same cell in the same family on any other board. The confirm page is the one screen whose last row is its exit, and that row is called CANCEL: it is the same stop under the name the question asks for.',
            'A modal overlay swaps the focus group to itself, so turn and press act on the overlay only. HOLD dismisses it exactly as its dismiss action does, and focus returns to the row that had it.',
            'The lock overlay is the one exception: HOLD does nothing while locked, because a lock you can dismiss with the gesture you use for everything else is not a lock. The screen says so.',
            'The reset hole is not a control. It is never the documented way out of a screen, and no hint line mentions it.',
        ]} />

        <Heading sub="Reason, condition, action">A refusal</Heading>
        <Paragraph>A refusal is not a screen. It is the place the operator was already standing, saying in its own words what is refused and why: the console answers a scan with NO RADIO HELD. WI-FI CAN TAKE IT., and the NFC page's tag row answers NOT IMPLEMENTED with the reader row above it saying the part is there. Taking the whole panel away to explain one refused action makes the operator leave the thing they were doing, and it makes every refusal the same size as a fault. The stitched-mouth ghost is the mark of the refusal, and the mark sits where the refusal happened, not on a page. Nothing points at a document.</Paragraph>

        <Heading sub="Position, then a stop">The end of a list</Heading>
        <Paragraph>Every paged list carries its position in the header, 2/2, worked out from the list it is showing, so the user always knows where they are and the header cannot invent a page. A screen that is not a paged list leaves that slot empty rather than counting steps in it. On a list drawn as rows the last row is BACK, and only after BACK does the cycle return to the top. On an instrument or a readout the last cell is the end. Either way a wrap is through something labelled, which is the difference between a loop and a lie.</Paragraph>
        <Paragraph>One rule covers the turn and the drag, and it is the same on every screen: a list wraps, and it wraps through a labelled stop, never silently. Turning past the last row lands on BACK, and turning past BACK returns to the first row. A touch panel has no detent, so the step is 24 px of vertical travel, and the rule does not change: past the last row the list stops moving and the footer's left cell reads END OF LIST, and only the next 24 px lands on BACK. END OF LIST is the overscroll's word everywhere, so a panel that cannot move says why in the same vocabulary as the turn, and there is no second word for the same stop. The launcher is the one ring in the set: its last page turns to page 1 and its footer says TURN PAGE 1 rather than END OF LIST, because a ring of apps has no end to announce.</Paragraph>

        <Heading sub="Only gestures the board has">The footer</Heading>
        <Paragraph>The footer is three cells, one per gesture, in the order the hardware reads them: HOLD on the left, PRESS in the middle, then the turn. Each cell is a gesture word and what it does on this screen, drawn from the same table the input code reads, so it cannot advertise a control the board does not have. BACK is never a cell. It is a row you turn to, and the cell that leaves a page says HOLD BACK.</Paragraph>
        <div className="qr-hints">
            <p><span className="qr-hint">HOLD NONE · PRESS OPEN · TURN PAGE 2</span><br />The launcher, where there is nothing to go back to.</p>
            <p><span className="qr-hint">HOLD BACK · PRESS JOIN · TURN MOVE</span><br />A list page with an exit and a page after it.</p>
            <p><span className="qr-hint">HOLD OFF · PRESS SET · TURN DIGIT</span><br />The lock, where HOLD is disabled.</p>
        </div>

        <Heading sub="Four cards is the panel, so four is what it says">The launcher and its count</Heading>
        <Paragraph>Sixteen apps on this board, which is every app the tree registers, in the order the registry lists them, because that is the order the firmware's own launcher uses and a tile that moves between revisions is a tile a person has to hunt for. Sub-GHz is third, with the radios, where a radio belongs: hb_caps.c gated it on HB_DEV_SX1262 while the board declares HB_DEV_CC1101 and the code it calls is the CC1101 status path, so the gate was wrong by one line and the app was never missing. Nothing is absent from this launcher, so there is no absence line above the cards and no appendix behind them. Four pages of four, because four is what a 170 px panel holds without shrinking the line under the name; the head shows which page and the count under the grid shows how many apps there are, both read from one list. The paging is not a styling choice: on this board the launcher draws four tiles and a footer reading 17 MORE, cannot scroll, and the pillar rail's clickable flag is cleared in the toolkit, so eleven admitted apps including Settings and Console cannot be opened at all. Every one of the sixteen has a page in this set. The seven security and defence surfaces this proposal adds are not launcher apps and are not counted here.</Paragraph>
        <Rows>
            <Row name="t-embed-cc1101" detail="4 cards a page, 4 pages (4, 4, 4, 4)" value="4 / 16 today" valueKnown />
            <Row name="t-deck" detail="6 cards a page, 3 pages (6, 6, 4), 7 stops in the cycle" value="6 / 18 today" valueKnown />
            <Row name="cardputer" detail="2 cards a page, 8 pages (2 x 8), 3 stops in the cycle" value="2 / 14 today" valueKnown />
        </Rows>
        <Paragraph>The extra stop is the page row on the launcher and the BACK row everywhere else, which is exactly what the app pages already carry today (5, 7 and 3). Paging costs no new object. Wi-Fi is the one page that has to be split before it fits, and its size is not settled: two runs of the same page measured 16 stops and 17, so the split is sized for 17 and the count is re-taken before anything is built on it (register 8).</Paragraph>
    </>;
}

function References() {
    return <>
        <Paragraph>All three are ESP32 multi-tool firmwares and the first two are GPL, so this takes structure and behaviour and writes our own code and artwork. Bruce matters because it runs on this exact board. MK SIGNAL DIV matters because it made the paging decision we need. The simulation he sent is the one that shows the entry screen working.</Paragraph>

        <Heading sub="pr3y/Bruce, now BruceDevices/firmware">Bruce</Heading>
        <Paragraph>Bruce builds one interface file per board. On this board that file sets the encoder to pins 4 and 5, the switch to pin 0, and a separate escape button to pin 6, and everything above it asks for previous, next, select and escape as events. Lists are one component with a visible window computed from the panel (height divided by 25, so twelve rows at 320 px), one detent moves one row, and the selection is kept on screen.</Paragraph>
        <Rows>
            <Row name="Take: the board interface split" detail="Physical controls declared once per board; the UI asks for events, never for a pin. Our dead press is a board-interface bug, so this is the shape of the fix." />
            <Row name="Take: back is an event, not a drawing" detail="Every page and every dialog handles escape itself, which is why Bruce's screens do not need a BACK header to be escapable." />
            <Row name="Take: one list component" detail="A fixed window from the panel height, one detent per row, the selection always visible. One list to fix, not twenty." />
            <Row name="Take: a constant footer" detail="The last row of the panel is always the same kind of information, on every screen." />
            <Row name="Reject: the footer's words" detail="It prints PREV, SEL, NEXT on every board including the encoder one. That names three controls on a device with one knob: the same lie as TURN, PRESS, BACK, one board further along." />
            <Row name="Reject: back on a second pin" detail="Its escape button is pin 6, and LilyGO's page for this board lists a rotary encoder and no second user button. Whether that pin is a button under the shell is unresolved, so the model cannot depend on it." />
            <Row name="Reject: a scrolling window" detail="Twelve rows of window on a panel that shows four puts the rest behind a scrollbar the encoder cannot grab, with nothing saying how much is left. That is the shape that produced 17 MORE." />
            <Row name="Reject: menu depth" detail="Its menus nest into the same list again and again. This design caps the graph at launcher, page, detail, and no list opens another list of its own kind." />
        </Rows>

        <Heading sub="K-Spade/ESP32-DIV, the V2.1 fork">MK SIGNAL DIV</Heading>
        <Paragraph>Its Wi-Fi menu is eight items on page one and three on page two; Bluetooth is eight and four. The page control is a footer button beside the way out, and its label states the direction that exists: Next Page on page one, Prev Page on page two, with the arrow flipping to match. One palette object carries background, foreground, icon, text, line and an accent, and the accent is a single value with eight presets, MK Green the default.</Paragraph>
        <Rows>
            <Row name="Take: paging as a decision" detail="Split the list, put the page control in the footer next to the way out. Four cards on the T-Embed is the same idea at a smaller number." />
            <Row name="Take: a direction, not a number" detail="The control says which way there is something to go, and never offers a direction that is not there." />
            <Row name="Take: one palette with one accent" detail="Our colour problem is a palette problem. One accent slot, separate roles for ink, muted text and rules, instead of one green carrying six meanings." />
            <Row name="Take: mass over lines" detail="Their launcher cards are objects: a plate lighter than the black, a drop shadow, a bevel, rivets. Their lists are quiet by comparison, which is the right split." />
            <Row name="Reject: hand-written page arrays" detail="Eight plus three and eight plus four are typed by hand. A split written by hand drifts the first time a tool is added; ours is computed from the registry and the panel." />
            <Row name="Reject: no page count" detail="Next Page says a page exists, not how many, and nothing on screen says where in the list you are. We show 1/4 in the head and PAGE 1 OF 4 · 16 APPS under the grid, and both of those numbers are cut from the same list." />
            <Row name="Reject: the touch structure" detail="Page tap zones, tap to select, and a footer that is a tap target. On our board the footer control has to be a stop in the cycle, reachable by turning." />
            <Row name="Reject: the accent picker" detail="Eight presets is a settings screen that changes nothing an operator can act on. One accent, and that row goes to region or brightness." />
        </Rows>

        <Heading sub="The simulation he sent">QAREEN UI Simulation</Heading>
        <Paragraph>His own agent's interactive mock, and the reference he actually had in mind. What it gets right, and what this set takes: a status row that carries the scope state, a simulated-data badge, the clock and a drawn battery; a head with the ghost, a breadcrumb and the screen name, with the way back stated once as a pill; a launcher of cards grouped under section headers, each card carrying an icon, a name and a line of description, with the focused card filled solid rather than outlined; and a texture over the whole panel so the black reads as a surface rather than a void. That last one did not survive: see the note on the field.</Paragraph>
        <Rows>
            <Row name="Take: the status row" detail="Scope state on the left, then SIM, clock, battery on the right. Four facts in 13 px, all of them live." />
            <Row name="Take: breadcrumb and title" detail="Where you are in small caps over what you are in large caps. The title band no longer has to invent a slot for the page." />
            <Row name="Take: cards with a description" detail="A name alone makes a card a button; a name and one line make it a place. It is also where an app can say what it will not do." />
            <Row name="Take: filled focus" detail="The focused card is filled with the accent and lifted, not outlined. One place for the eye, and no ambiguity about which object has focus." />
            <Row name="Take: the simulated-data badge" detail="Any data that is simulated says so in the chrome, not in a footnote. Ours says the whole word, SIMULATED, because a three-letter badge is a code the reader has to already know, and a badge that has to be explained is a footnote with a shorter name." />
            <Row name="Reject: emoji as icons" detail="Its cards and rows use emoji. They render differently on every machine, they carry their own colours, and they read as chat rather than as an instrument. Every mark here is drawn geometry on one grid with one stroke weight." />
            <Row name="Reject: 22 apps with no page arithmetic" detail="Its launcher scrolls a single long body. On our panel a scroll hides rows behind a gesture the knob cannot make, so the grid pages and says what range it is showing." />
            <Row name="Reject: the Arabic body copy" detail="Its prose is Arabic inside the screen. Ours stays in the language the firmware prints, with Arabic only where it is a label beside an English one." />
        </Rows>

        <Callout title="What none of them settles" tone="warning">An encoder-only back. Bruce has a button for it, MK SIGNAL DIV has a touchscreen, and the simulation uses HOLD for it too, which is the same bet this page makes. HOLD is still the first thing to build.</Callout>
    </>;
}

function Register() {
    const count = (s: string) => defects.filter((d) => d.sev === s).length;
    return <>
        <Paragraph>His report and the measured inventory, merged: one entry per defect, with the evidence beside it and the fix this design applies. Where his wording and the measurement describe the same thing, the measurement is the evidence and his experience is the reason it matters. The last five entries come from the app sources read at HEAD, ccca0bb, to draw the pages that were missing: a page whose own rule three of its rows break, a pin that shows a level nobody read, a locked row that does not say why, a log that does not say which end is newest, and a log that keeps nothing until a switch is turned on. The last of those is the one the sheet had to be rewritten for twice: the first version told a story about removable media that arrived at 09:16, and the tree has no driver for any. They are in the register because they are the same class of defect as the rest, not because they were found later. The thirty-third is not an app-source finding at all: it is the absence of the machine that would have made the other thirty-two unnecessary to find by hand, and it is the one entry whose fix this set has to draw before anyone should believe the rest. It is drawn as screen 32.</Paragraph>
        <div className="qr-sum"><span><b>{defects.length}</b> defects</span><span><b>{count('P0')}</b> block use</span><span><b>{count('P1')}</b> mislead</span><span><b>{count('P2')}</b> consistency</span></div>
        <div className="qr-reg">{defects.map((d) => <div className="qr-def" key={d.n}>
            <div className="qr-defh"><span className="qr-id">{String(d.n).padStart(2, '0')}</span><span className={`qr-sev ${d.sev.toLowerCase()}`}>{d.sev}</span><h3>{d.title}</h3></div>
            <p>{d.what}</p>
            <p className="qr-evd"><b>Evidence.</b> {d.evidence}</p>
            <p><b>Fix.</b> {d.fix}</p>
        </div>)}</div>
    </>;
}


const COVERAGE: { sim: string; crumb: string; ours: string; state: 'covered' | 'different' | 'missing'; note: string }[] = [
    { sim: 'FIRST-USE TRUST', crumb: 'QAREEN › SETUP', ours: 'Trust offer', screen: 25, state: 'different', note: 'The simulation shows a row that says Verify Trust Anchor. Ours shows the PEM fingerprint as an object to compare against, names the key id it must match, and states that an unwritable chain is a refusal.' },
    { sim: 'DEVICE PIN', crumb: 'QAREEN › LOCK', ours: 'Console PIN, Lock', screen: 24, state: 'covered', note: 'Covered twice: the lock is the big state with no back row, and the PIN pad is the keypad with a wrong-entry state that keeps the try count.' },
    { sim: 'LAUNCHER', crumb: 'QAREEN › HOME', ours: 'Launcher', screen: 2, state: 'covered', note: 'The simulation says 22 apps and pages them. The tree registers sixteen and this board admits sixteen, so ours counts sixteen and pages four to a page with the page number in the head and the count under the grid. Nothing is left out, so there is no absence line above the cards. This is the one screen in the set that fixes the device rather than restyling it: the firmware launcher draws four tiles and a footer reading 17 MORE, cannot scroll, and the pillar rail cannot be clicked at all, so eleven admitted apps including Settings and Console cannot be opened. One gesture between pages is the answer to that.' },
    { sim: 'DEFENSE CENTER', crumb: 'QAREEN › DEFENSE', ours: 'Defence', screen: 14, state: 'different', note: 'The simulation lists three findings. Ours draws the watch itself: the rules it runs as one counted number, the findings it has produced since it started, the lease that says it is still holding the radio, and the two things it watches. It draws no count of listeners: the earlier note here said five, which was a number nothing in the tree produces, and a counter for listeners that do not exist is the fault this sheet exists to remove.' },
    { sim: 'FINDING DETAIL', crumb: 'DEFENSE › FINDING', ours: 'not drawn', state: 'missing', note: 'Missing. The simulation gives severity, source and the mirror rule as rows. It should be a plate with the severity as the big object, and it is the next screen to draw, not a decoration.' },
    { sim: 'BASELINE', crumb: 'DEFENSE › BASELINE', ours: 'not drawn', state: 'missing', note: 'Missing. Capture and drift belong with the defence screen; ours has the counts but no baseline object yet.' },
    { sim: 'CSI MOTION', crumb: 'DEFENSE › CSI', ours: 'CSI motion', screen: 15, state: 'covered', note: 'Ours is the trace with the state word and the threshold line. The simulation gates it behind a baseline; ours says so in the caption rather than on the panel.' },
    { sim: 'MISSION CENTER', crumb: 'QAREEN › MISSIONS', ours: 'Confirm', state: 'missing', note: 'The centre itself is missing. Ours jumps from the launcher to the arm confirmation; the ordering rule (scope, then arm, then work) is stated on the confirmation but has no screen of its own.' },
    { sim: 'CREATE SCOPE', crumb: 'MISSIONS › NEW SCOPE', ours: 'Scope token', screen: 27, state: 'different', note: 'The simulation is a form of four rows. Ours shows the token as a boundary with the permitted effects inside it and the rest outside, because a scope is a thing with an edge.' },
    { sim: 'ARM TO LAUNCH', crumb: 'MISSIONS › CONFIRM', ours: 'Confirm', screen: 17, state: 'covered', note: 'Same screen. The rule for which row the hand lands on is stated once, in the input model: the lit row is the one that changes nothing. On ours that is CANCEL, and START THE SWEEP is one turn away.' },
    { sim: 'GATE REFUSAL', crumb: 'QAREEN › GATE', ours: 'Sub-GHz row', screen: 8, state: 'different', note: 'Ours puts the refusal in the row that was refused. The sub-GHz pages have no send row to refuse, because this build has no transmit path: the tune page names the country the band is legal in, and its footer offers no send at all. The full-panel refusal screen is gone: it made a refused action look like a fault and took the operator off the screen they were working on.' },
    { sim: 'ASSET RECON', crumb: 'MISSIONS › RECON', ours: 'Access points', screen: 6, state: 'different', note: 'Ours is the network list with a signal meter per row and a page count; the simulation adds a per-asset detail row.' },
    { sim: 'EVIDENCE CASES', crumb: 'MISSIONS › EVIDENCE', ours: 'Evidence chain', screen: 28, state: 'different', note: 'Cases are a list; a chain is what can break, so ours draws the chain and names the record the break is at.' },
    { sim: 'PERMISSIONS', crumb: 'QAREEN › CONSENT', ours: 'Write access', screen: 29, state: 'different', note: 'The simulation cycles ALLOW, ASK, DENY per capability. Ours shows the write grant with its cover and its revoke. The full consent matrix is not drawn.' },
    { sim: 'CAPABILITIES', crumb: 'QAREEN › CLAIMS REGISTER', ours: 'Claims register', screen: 32, state: 'covered', note: 'Ours is screen 32, and it is the machine the rest of the set leans on: one row per capability, and beside it what the tree contains. PRESENT, PARTLY and ABSENT are the tree\'s states and not a verdict, and the line under the grid says that no test names any of them, so the page cannot print BUILT for something nobody has exercised.' },
    { sim: 'BOARD & MODULES', crumb: 'QAREEN › HARDWARE', ours: 'Board & modules', screen: 35, state: 'covered', note: 'Ours is screen 35: every part the board profile declares, with what this build can do with it. It is load bearing rather than decorative, because the NFC refusal only holds if the board\'s own list agrees that the part is there.' },
    { sim: 'WI-FI LAB', crumb: 'LABS › WI-FI', ours: 'Wi-Fi list', screen: 6, state: 'covered', note: 'Ours is the scan list: eleven networks, strongest first and said so on the panel, six rows to a page with the range in the header. The channel-bar screen is gone with this revision: it drew the same eleven a second time, and a radar field behind Wi-Fi signal implies a direction the radio does not have.' },
    { sim: 'AP DETAIL', crumb: 'WI-FI › AP', ours: 'not drawn', state: 'missing', note: 'Missing. Signal, channel, BSSID and the passive actions need a screen; the list row is not one.' },
    { sim: 'BLE LAB', crumb: 'LABS › BLE', ours: 'BLE scan', screen: 7, state: 'covered', note: 'Ours is the sweep with the found rows and the elapsed time.' },
    { sim: 'SUB-GHZ LAB', crumb: 'LABS › SUB-GHZ', ours: 'Sub-GHz gauge and spectrum', screen: 8, state: 'different', note: 'The simulation is honest that the driver is not written: UI SHELL ONLY. Ours draws the two pages that app has, a band with the threshold rule and a gauge for the tune, and both carry the same line at the top: the module is detected and there is no receive path in this build. The board ships a CC1101; the tree gated the app on a different radio while the code it calls is the CC1101 status path, which is a one-line fault in the gate and is being fixed, so the app is in the launcher like any other and the missing half is the receive path, not the chip and not the app.' },
    { sim: 'NFC LAB', crumb: 'LABS › NFC', ours: 'NFC reader', screen: 10, state: 'covered', note: 'The simulation says PN532 NOT PRESENT. Ours reports the reader and states what it cannot do in the same breath: the PN532 answers a probe, and the poll returns an error unconditionally, so no identifier is read and the success branch is dead code. Emulation is not implemented either. The page is drawn that way and offers no press for a poll that cannot succeed, which is the honest shape of a feature that is half built rather than a page that hides it.' },
    { sim: 'IR LAB', crumb: 'LABS › IR', ours: 'IR hex', screen: 11, state: 'covered', note: 'Ours shows the captured frame with the window highlighted; the simulation says the learn path is a shell.' },
    { sim: 'GPIO', crumb: 'LABS › GPIO', ours: 'Pin control', screen: 12, state: 'covered', note: 'Ours is screen 12, and it answers the defect the register carries instead of restating it: the page offers the pins the board has not claimed, refuses the claimed ones by naming the holder, and shows the level it wrote read back beside the row, because a write that is not read back is a call that returned. The simulation offered a toggle and no read-back, and the row that used to say this page was not drawn was wrong.' },
    { sim: 'SENSORS', crumb: 'LABS › SENSORS', ours: 'Sensors', screen: 13, state: 'covered', note: 'The simulation draws an I2C inventory and so does ours, with the reason beside every row and the reason naming the chip: no driver: MPU6050 says the part is on the board and this build cannot read it, which is a different fact from a bus that answered nothing. A failed read is red and says so, and the page never draws a zero for a chip it could not read, because a zero is a reading and this is the absence of one.' },
    { sim: 'LOGS', crumb: 'SYSTEM › JOURNAL', ours: 'What got written', screen: 21, state: 'covered', note: 'Ours is the ring and the store, not a file path: whether persistence is on comes first, then what that means for the interval behind you, then what the ring and the file each hold. The newest line is at the top and the page says so, and the count names how much of the ring is on this page. Clear asks for two presses here even though the firmware\'s clear fires on one press and asks nothing, which is the defect in the register; the row is drawn as the destructive row it is.' },
    { sim: 'SYSTEM MONITOR', crumb: 'SYSTEM › MONITOR', ours: 'What the board reports', screen: 16, state: 'covered', note: 'Ours keeps the source mark: a figure the board profile supplied is drawn grey and the key names the grey, an unread one carries --, and only a measurement is white. The key names the two marks the rows actually carry, and there is only one key. The radio row is the lease, mode and holder, which is the one load-bearing figure on the page and the only place in the set where it appears.' },
    { sim: 'TERMINAL', crumb: 'SYSTEM › TERMINAL', ours: 'Terminal', screen: 22, state: 'covered', note: 'Preset commands, no free text: the panel has no keyboard and ours says so.' },
    { sim: 'SETTINGS', crumb: 'SYSTEM › SETTINGS', ours: 'Settings', screen: 23, state: 'covered', note: 'Ours is the switch list with the checkbox drawn and the focused row filled.' },
    { sim: 'MGMT TRANSFER', crumb: 'SYSTEM › TRANSFER', ours: 'not drawn', state: 'missing', note: 'Missing. The local management access point with an off state and an address.' },
    { sim: 'TIME & POWER', crumb: 'SYSTEM › POWER', ours: 'not drawn', state: 'missing', note: 'Missing. Battery, charge state and the sleep rule; the status row carries a battery but there is no screen that explains it.' },
    { sim: 'ABOUT QAREEN', crumb: 'QAREEN › ABOUT', ours: 'About', screen: 33, state: 'covered', note: 'Ours is screen 33. It prints what the device can answer and the device\'s own word where it cannot: the image carries no build date and never hashes itself, so two rows read UNMEASURED and NOT SET rather than a version string copied off a build machine. The row that counted this as covered before the page existed was the fault this table is meant to catch.' },
    { sim: 'HARDWARE ABSENT', crumb: 'QAREEN › HARDWARE', ours: 'Board & modules', screen: 35, state: 'covered', note: 'Ours is the same page as the row above, screen 35, and it says absent by name: MICROSD is declared by the profile and has no driver in the tree, and MPU6050 is on the board with nothing to read it. A missing module is also said in the row it affects, so the operator does not have to open a page to find out why a reading is not there.' },
    { sim: 'RADIO BUSY', crumb: 'QAREEN › ARBITRATION', ours: 'Radio busy', screen: 34, state: 'covered', note: 'Ours is screen 34. One radio, one tenant: it names the task holding the part, the tasks queued behind it, and the one action that takes it away, which stops a running mission and therefore asks for a second press. A page that only said BUSY would leave a dead panel and no way to see who had it.' },
    { sim: 'WATCHDOG RESTART', crumb: 'QAREEN › RECOVERY', ours: 'Stopped', screen: 18, state: 'covered', note: 'Ours keeps the fault code and offers reboot and recovery, and writes nothing to the volume.' },
];

// The two numbers the sheet quotes anywhere, cut from the table itself.
/* One marker decides "the tree has this page": a plan screen and a refused screen are both
 * drawn and neither is built, so both answer no here. */
const notInBuild = (s: Screen) => Boolean(s.plan || s.refused);
const COV_DRAWN = COVERAGE.filter((r) => r.screen).length;
const COV_BUILT = COVERAGE.filter((r) => r.screen && !notInBuild(screens[r.screen - 1])).length;
const PLANNED_NAMES = screens.filter((s) => s.plan).map((s) => s.name.toLowerCase());

const NOT_IN_TREE = [
    'The eight-LED ring around the knob is the simulator drawing a flourish. No measured page on the firmware drives addressable LEDs, so it is not drawn here; if the board carries them, that is a measurement to take before a screen claims them.',
    'The simulator\'s own controls (previous, next, reset) are browser chrome. The board has one encoder and one press, so nothing here is built on them.',
    'The simulation fills its panels with SIM values, and the chrome badge that says so now says it in a word a person reads: SIMULATED. It means the panel is showing a simulated run of the firmware, so the clock, the battery, the signal strengths and the numbers on these screens are that run\'s examples and not readings taken off a board. That is a different claim from the one the screens make where the firmware itself cannot know something: those places print the device\'s own words for missing data, UNMEASURED, NOT SET, NOT IMPLEMENTED, and never a zero, which is the fix the register applies to the sheet\'s invented build dates. The two are kept apart on purpose: SIMULATED is about this page, UNMEASURED is about the device.',
];

function Coverage() {
    const drawn = COVERAGE.filter((r) => r.screen).length;
    const built = COVERAGE.filter((r) => r.screen && !notInBuild(screens[r.screen - 1])).length;
    const missing = COVERAGE.length - drawn;
    return <div className="qr-cov">
        <p className="qr-covlead">Thirty-four screens in the simulation he sent, walked one by one from its own navigation, against this set. Where ours answers the same job with a different object, the row says how. Where ours has nothing, the row says so rather than pretending the gap is a design decision. Two columns do the work COVERED was doing badly: <b>Drawn</b> means this sheet has a screen for the job, and <b>Built</b> means the tree has that page. Built is not typed in by hand: it is read from the same PLANNED marker the screens themselves carry, so a drawing cannot be counted as coverage again. Of the {COVERAGE.length} rows, {built} are built, {drawn} are drawn, and {missing} are missing; {drawn - built} of the drawn rows are pages this proposal asks for and the firmware does not have. One rule was applied to every screen in the set and is stated here rather than assumed: where an action cannot succeed today, the screen says so in a sentence and the footer carries no press for it.</p>
        <div className="qr-covhead"><span>In the simulation</span><span>Here</span><span>Drawn</span><span>Built</span><span>Relation</span></div>
        {COVERAGE.map((r) => {
            const d = !!r.screen;
            const b = d && !notInBuild(screens[r.screen! - 1]);
            return <div className={`qr-covr ${r.state}`} key={r.sim + r.crumb}>
                <div className="qr-covname"><b>{r.sim}</b><span>{r.crumb}</span></div>
                <div className="qr-covours">{r.ours}</div>
                <div className={`qr-covd${d ? ' yes' : ''}`}>{d ? 'YES' : 'NO'}</div>
                <div className={`qr-covb${b ? ' yes' : ''}`}>{b ? 'YES' : 'NO'}</div>
                <div className="qr-covstate">{r.state}</div>
                <p className="qr-covnote">{r.note}</p>
            </div>;
        })}
        <p className="qr-covlead"><b>{screens.filter((x) => x.plan).length} of the {screens.length} screens in this set are promises</b>, and here are the {screens.filter((x) => x.plan).length}: {screens.filter((x) => x.plan).map((x) => `${x.n} ${x.name}`).join(', ')}. The other {screens.length - screens.filter((x) => x.plan).length} draw a page the tree has. The register on the previous page is what keeps the promise honest: a planned screen is allowed to draw a page that does not exist yet, and is not allowed to print a capability the tree does not have.</p>
        <p className="qr-covlead">Every screen in this set is accounted for above or here. The simulation does not walk these {screens.filter((x) => !COVERAGE.some((r) => r.screen === x.n)).length} of ours: {screens.filter((x) => !COVERAGE.some((r) => r.screen === x.n)).map((x) => `${x.n} ${x.name}`).join(', ')}. They are in the set because this set covers the job; the simulation simply had no row for it.</p>
        <h4 className="qr-covh">What the simulation shows that the tree cannot do</h4>
        <ul className="qr-covlist">{NOT_IN_TREE.map((t, i) => <li key={i}>{t}</li>)}</ul>
    </div>;
}

/* The register the screens page through, printed whole. Every claim the set makes
   is a row here, and the states are the same three words the panel prints plus the
   one this sheet needs for a thing nobody has measured. */
function ClaimsRegister() {
    const count = (w: string) => CLAIMS.filter((c) => c.v === w).length;
    return <div className="qr-cov qr-claims">
        <p className="qr-covlead">{CLAIMS.length} claims, and two fields on every row: what the code has, and what a test has named. {CLAIMS.filter((c) => c.v!.startsWith('PRESENT')).length} read PRESENT, {CLAIMS.filter((c) => c.v!.startsWith('PARTLY')).length} PARTLY, {CLAIMS.filter((c) => c.v!.startsWith('ABSENT')).length} ABSENT. The second field is UNTESTED on all {CLAIMS.length} of them, because no test names any of them, so no row can be read as proof of anything. PRESENT means a call exists in the file the row names and a page in this set rests on it. PARTLY means the call exists and the thing the capability is named for does not. ABSENT means the file has no such call. A claim that could not say where it lives in the tree would not be in this table.</p>
        <div className="qr-clhead"><span>Capability</span><span>Where it lives in the tree</span><span>Code / Test</span></div>
        {CLAIMS.map((c) => <div className={`qr-clr${c.state ? ' ' + c.state : ''}`} key={c.t}>
            <b>{c.t}</b><span>{c.loc || c.d}</span><span className="qr-covstate">{c.v}</span>
        </div>)}
    </div>;
}

function ScreenSet() {
    return <>
        <Paragraph>Each screen appears twice: a design view in a case, and beside it the same screen at the panel's real size, 170 by 320 pixels. Both are the same HTML, so what fits in one fits in the other. The identity is the one he responded to: black, ghost white, acid green on the focused object only, the stitched mouth for a refusal.</Paragraph>
        <Heading sub="The whole set in one look">Contact sheet</Heading>
        <Paragraph>Every screen in this set at the panel's real size, one after another in reading order, so the whole thing can be judged as a set instead of a dozen separate pictures. Nothing here is a mock-up: each panel is the same HTML that is drawn full size further down the page, rendered at 170 by 320.</Paragraph>
        <div className="qr-contact"><div className="qr-cgrid">{screens.map((s) => <figure className="qr-cs" key={s.n}>
            <Device s={s} />
            <figcaption><b>{s.n}</b> {s.name}</figcaption>
        </figure>)}</div></div>
        <Callout title="Rebuilt after looking at the references" tone="note">The first draft was read off drawing constants and it showed: sixteen variations of one text list. These screens come from three running panels instead. Their launcher is cards, their feature screens are one instrument under a dense header, and the simulation he sent adds the chrome: a status row with the scope and a SIM badge, a ghost and a breadcrumb over the title, and a filled card for focus. Their underlay and their scanline are the two things this set took and then gave back, because at 170 px they cost the contrast the type needs.</Callout>
        <Heading sub="Mass, not lines">What changed</Heading>
        <Bullets items={[
            'Chrome. A status row carrying the scope state, a SIMULATED badge, the clock and a drawn battery; a head with the ghost, the breadcrumb and the screen name, with the way back stated once as a pill; a footer of three gesture hints. The panel now looks like a device that is running.',
            'Mass. Cards are objects: a plate lighter than the black, a bevel, a shadow, and a filled accent for the one that has focus. Lists stay quiet, because a list is a list.',
            'The texture came out. A radar field, a raster and a trace lattice were drawn under the content at about an eighth of the text brightness, the way theirs does, and at 170 px they took the contrast the type needs: the panel is black with plates on it and nothing under them. Their black reads as a surface because their panel is 240 px wide. Ours is 170, and the texture was the first thing to go.',
            'One widget per screen. Cards for the launcher, a sorted list with a signal meter for Wi-Fi, a spectrum for RF scan, a gauge for sub-GHz, a running trace for motion, a hex dump for IR, a keypad for the PIN, a tick rail for the boot check that only appears when it fails, a big state for arming and for a fault, a console for the terminal, checkboxes for settings, a ring and store for the log, a module grid for the defence counts, a stat table with the source mark for the monitor.',
            'Icons, not emoji. Every mark is drawn geometry on a 24 unit grid at one stroke weight: no emoji, no borrowed artwork, no glyph that renders differently on another machine.',
            'The icon audit, mark by mark. Two were redrawn because they said the wrong thing with the label covered: NFC was concentric arcs with a dot, which reads as a broadcast, and is now a tag with the read field coming off its edge; IR was a rounded rectangle with a line and dots, which reads as a device, and is now a handset throwing a beam. One more went the same way: the three-dot mark that stood for TURN read as more options on every platform there is, so turning is now the knob with an arrow round it, and a generic row has a marker and a line. Kept as they were, because covering the label still leaves the thing legible: grid, wave, chip, folder, lock, antenna, shield, bell, wifi, bluetooth, sub-GHz, radar, motion, pin, log lines, terminal, settings, info, gauge, keypad, check, document, battery, power, alert, list, fingerprint, keycard, chain link, key, eye. Added for the security family, drawn on the same grid at the same weight: fingerprint, keycard, chain, key.',
            'Colour spent on state. The accent marks the focused object, the one number that matters, and the refusal mark. Everything else is grey plate and ghost white.',
        ]} />
        <div className="qr-set">{screens.map((s) => <figure className="qr-item" key={s.n}>
            <div className="qr-pair">
                <div className="qr-case">
                    <div className="qr-brand"><Icon name="ghost" />QAREEN</div>
                    <div className="qr-zoom"><Device s={s} /></div>
                </div>
                <div className="qr-raw"><div className="qr-size">Actual size · 170 × 320</div><Device s={s} /></div>
            </div>
            <figcaption className="qr-cap"><b>{s.n}. {s.name}</b>{s.note}</figcaption>
        </figure>)}</div>
    </>;
}

export function App() {
    return <FileCard>
        <Header
            title="Qareen: one knob, no lies"
            fact="9 Dec 2026"
            intro={`The board has one control, so the interface has three gestures. This is the input model that follows from it, the merged defect register, ${screens.length} screens at the panel${String.fromCharCode(39)}s real size, each with its own composition, and a coverage list against the simulation he sent.`}
        />
        <Group label="Part 1" heading="The input model">
            <InputModel />
            <BackEverywhere />
        </Group>
        <Group label="Part 2" heading="Three references, and what they do not settle">
            <References />
        </Group>
        <Group label="Part 3" heading="The defect register">
            <Register />
        </Group>
        <Group label="Part 4" heading="The screen set">
            <ScreenSet />
        </Group>
        <Group label="Part 5" heading="Coverage: his simulation against this set">
            <Heading sub="The machine behind the rule, printed whole">The claims register</Heading>
            <ClaimsRegister />
            <Coverage />
        </Group>
        <Group label="What is not settled" heading="Open questions">
            <Text>
                <Bullets items={[
                    `How much of this is drawn and how much is built. The coverage table answers it per row rather than in a sentence, and the number is not flattering: of the thirty-four jobs his simulation walks, the tree has the page for ${COV_BUILT} and this sheet draws ${COV_DRAWN}. The difference, ${COV_DRAWN - COV_BUILT} rows, is pages this proposal asks for and the firmware does not have, and they are where the security work sits: ${PLANNED_NAMES.join(', ')}. Drawing them is not building them, and the sheet now says so on every row instead of marking them covered.`,
                    'Whether the knob press is dead on the board itself. It reads that way from the input path and the simulator needed a workaround to work at all, but nobody has measured it on hardware. Item 1 is P0 until someone does.',
                    'Wi-Fi\'s cycle size. Two measurement runs of the same page disagree by one (16 and 17 on t-embed-cc1101). The split is sized for the larger of the two, 17, and the figure is still to be re-taken.',
                    'The registered app count. The tree registers sixteen apps at HEAD: ble, csi, defense, files, gpio, ir, logs, mission, monitor, nfc, recon, sensors, settings, subghz, terminal, wifi, and all sixteen are in this launcher. The earlier draft was wrong three times about that number, and the last error is the one worth recording: subghz was hidden because hb_caps.c:16 gates it on HB_DEV_SX1262 while the board row at hb_caps.c:46 declares HB_DEV_CC1101, and the code the app calls is the CC1101 status path, so the gate named the wrong radio and the app was never absent. Fixing the gate is a line of work in the firmware, not a new feature, and the page that changes here is none: the app was always going to draw the band and the tune, and now it is a tile like the other fifteen. Registration is not availability and availability is per board: nfc and ir are unavailable on t-deck. What is genuinely missing on this board is the sub-GHz receive path, and both of its pages say so above the first number.',
                    'HOLD is a read of the tree, not a measurement. hb_input_indev.c:123-125 calls hb_ui_back() the moment the hold completes, hb_ui_back() stops the app, clears it and shows the home, and the chevron click handler is a one-line wrapper over that same function, so the gesture has a path back in the code. What the panel does when a press is delivered is unmeasured. The reading this page once carried, turn and press changing 0 of 244,080 pixels, has been withdrawn by the person who took it: the simulator it came from moves its own page, so the instrument was not measuring what it claimed. The input flags that went with it are gone for the same reason, because a harness whose input path was dropping the turn cannot certify what it reports about input. Neither is repeated here. The instrument that would settle it is being built, a check that drives the hold and asserts the frame changes, with a control that fails when the input is not delivered, and the claims register row for HOLD moves when that check has a name.',
                    'The button on pin 6. Three sources say it is there: the vendor README calls it BOARD_USER_KEY 6, the schematic puts IO6 on SW3, and Bruce maps the same pin as a separate button read as Esc. Nobody here has pressed it, because there is no board in the room, so it stays a claim with sources rather than a measurement. The firmware has never read it, so the input model does not depend on it and the pin page lists it as claimed by the button rather than free.',
                    'The keyboard boards. On t-deck and cardputer a keyboard key is a real back key; the model above keeps HOLD working there and lets the key do the same thing, but that is a decision to confirm, not a measurement.',
                    'The Arabic line on the launcher. The simulation puts Arabic inside the screen; this set carries none, because the firmware has no shaping and no bidi, so the line renders unjoined and reversed. Whether it ships bilingual text at all is a decision, not a measurement.',
                ]} />
            </Text>
        </Group>
        <Closing>Screens and register drawn from the report he sent on 9 Dec. Each reading names the tree it came from: the inventory and the launcher counts at 87862e4, the console page from dfd8123 with e40d064 on top of it, the firmware version from hb_versions.h in the same tree, and the simulation from the QAREEN UI Simulation he sent. Nothing on this page has been built into the firmware.</Closing>
    </FileCard>;
}
