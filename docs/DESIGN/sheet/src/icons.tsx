import React from 'react';

/* Our own glyphs, drawn for this screen set on a 24 unit grid.
   Two-pixel strokes at 24 px so a launcher icon reads as an object, not a tick.
   Nothing here is traced from another project. */
const paths: Record<string, React.ReactNode> = {
    grid: <><rect x="3" y="3" width="7" height="7" rx="1" /><rect x="14" y="3" width="7" height="7" rx="1" /><rect x="3" y="14" width="7" height="7" rx="1" /><rect x="14" y="14" width="7" height="7" rx="1" /></>,
    wave: <><path d="M2 12h3l2.4-7 3.2 14 2.6-9 1.8 2h6" /></>,
    chip: <><rect x="7" y="7" width="10" height="10" rx="1" /><path d="M10 3v4M14 3v4M10 17v4M14 17v4M3 10h4M3 14h4M17 10h4M17 14h4" /></>,
    folder: <><path d="M3 6.5h6l2 2.2h10v10.3a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1z" /></>,
    lock: <><rect x="4.5" y="10.5" width="15" height="10" rx="1.6" /><path d="M8 10.5V7.6a4 4 0 0 1 8 0v2.9" /><circle cx="12" cy="15.4" r="1.5" /></>,
    caret: <><path d="M3 6l4.4 5L3 16" /><path d="M11 18h9" /></>,
    antenna: <><path d="M12 21V9" /><path d="M8 9a5.4 5.4 0 0 1 8 0" /><path d="M5 5.6a10 10 0 0 1 14 0" /><circle cx="12" cy="20.4" r="1.1" /></>,
    shield: <><path d="M12 2.6l8 2.9v6.3c0 4.6-3.4 7.6-8 9.6-4.6-2-8-5-8-9.6V5.5z" /></>,
    bell: <><path d="M6 17V11a6 6 0 0 1 12 0v6l2 2.4H4z" /><path d="M10 21h4" /></>,
    /* Three dots read as "more options" on every platform there is, so it is no longer
       used for a gesture or a row. TURN is the knob itself with an arrow round it. */
    turn: <><path d="M19.4 12a7.4 7.4 0 1 1-2.2-5.2" /><path d="M18.9 8.5l-2.7-.5 1.1 2.7z" fill="currentColor" stroke="none" /></>,
    row: <><rect x="3" y="9.4" width="4.4" height="5.2" rx="1.1" /><path d="M10.4 12h10.6" /></>,
    none: <><circle cx="12" cy="12" r="8.4" /><path d="M6.4 17.6L17.6 6.4" /></>,
    dots: <><circle cx="5" cy="12" r="1.7" /><circle cx="12" cy="12" r="1.7" /><circle cx="19" cy="12" r="1.7" /></>,
    arrow: <><path d="M3 12h16" /><path d="M14 7l5 5-5 5" /></>,
    back: <><path d="M21 12H5" /><path d="M10 7l-5 5 5 5" /></>,
    hold: <><circle cx="12" cy="12" r="8.4" /><path d="M12 7.4V12l3.4 2.4" /></>,
    ghost: <><path d="M12 2.4c4.8 0 7.6 3.3 7.6 8v11.2l-2.7-2.2-2.5 2.2-2.4-1.8-2.4 1.8-2.5-2.2-2.7 2.2V10.4c0-4.7 2.8-8 7.6-8z" /><circle cx="9.2" cy="10.4" r="1.5" /><circle cx="14.8" cy="10.4" r="1.5" /><path d="M9 15.2h1.6M11.2 15.2h1.6M13.4 15.2h1.6" /></>,
    wifi: <><path d="M4 9.6a12 12 0 0 1 16 0" /><path d="M7 13.2a7.6 7.6 0 0 1 10 0" /><path d="M10 16.8a3.4 3.4 0 0 1 4 0" /><circle cx="12" cy="20" r="1.2" /></>,
    bt: <><path d="M12 2.4v19.2" /><path d="M12 2.4l5.6 4.8-11.2 9.6" /><path d="M12 21.6l5.6-4.8-11.2-9.6" /></>,
    nfc: <><rect x="2.4" y="7.2" width="10.4" height="9.6" rx="1.8" /><circle cx="5.6" cy="12" r="1" /><path d="M15.6 9.2a4 4 0 0 1 0 5.6" /><path d="M18.2 6.8a7.6 7.6 0 0 1 0 10.4" /><path d="M20.8 4.4a11.2 11.2 0 0 1 0 15.2" /></>,
    ir: <><rect x="2.4" y="5.6" width="6.4" height="12.8" rx="2" /><circle cx="5.6" cy="9.2" r="1" /><circle cx="5.6" cy="12.4" r="1" /><path d="M11.8 12h7.4" /><path d="M16.4 9.4l3 2.6-3 2.6" /><path d="M12.6 6.6l4.4-1.6M12.6 17.4l4.4 1.6" /></>,
    subghz: <><path d="M7 21V11" /><path d="M7 11l4-8" /><path d="M13.4 6.6a6 6 0 0 1 0 8.8" /><path d="M16.8 3.6a10.6 10.6 0 0 1 0 14.8" /></>,
    scan: <><circle cx="12" cy="12" r="9" /><path d="M12 12l6.4-6.4" /><path d="M12 12a6.4 6.4 0 0 1-6.4-6.4" /><circle cx="12" cy="12" r="1.6" /></>,
    motion: <><path d="M2 17c2.4 0 2.4-6 4.8-6s2.4 6 4.8 6 2.4-10 4.8-10 2.4 4 4.6 4" /></>,
    geo: <><path d="M12 21c4.4-5 6.6-8.2 6.6-11.2A6.6 6.6 0 0 0 5.4 9.8C5.4 12.8 7.6 16 12 21z" /><circle cx="12" cy="9.6" r="2.6" /></>,
    /* SIGINT is a dish taking transmissions out of the air: the dish face, a feed at the
       focus and two waves arriving. The old mark was five bars, which reads as a chart. */
    sigint: <><path d="M8.6 8.6Q6.6 18.4 16.8 16.8" /><path d="M9.9 15.5l3.6-3.6" /><circle cx="14.6" cy="10.7" r="1.3" /><path d="M16.5 7.1a4.8 4.8 0 0 1 3.1 3.1" /><path d="M18.3 3.7a9.2 9.2 0 0 1 5.5 5.5" /><path d="M9.6 15.6l-.7 3.5M6.4 19.1h5.9" /></>,
    logs: <><path d="M4 6h16M4 11h16M4 16h10M4 21h6" /></>,
    term: <><rect x="2.6" y="4" width="18.8" height="16" rx="2" /><path d="M6.4 9.6l3 2.6-3 2.6" /><path d="M12.6 15h5" /></>,
    settings: <><path d="M4 7h16M4 12h16M4 17h16" /><circle cx="9" cy="7" r="2.2" /><circle cx="15" cy="12" r="2.2" /><circle cx="8" cy="17" r="2.2" /></>,
    about: <><circle cx="12" cy="12" r="9" /><path d="M12 11v6" /><circle cx="12" cy="7.8" r="1.2" /></>,
    gauge: <><path d="M4 17a8 8 0 1 1 16 0" /><path d="M12 17l4.4-6" /><circle cx="12" cy="17" r="1.5" /></>,
    keypad: <><rect x="3" y="3" width="18" height="18" rx="2.4" /><circle cx="8.4" cy="8.4" r="1.4" /><circle cx="12" cy="8.4" r="1.4" /><circle cx="15.6" cy="8.4" r="1.4" /><circle cx="8.4" cy="12" r="1.4" /><circle cx="12" cy="12" r="1.4" /><circle cx="15.6" cy="12" r="1.4" /><circle cx="12" cy="15.6" r="1.4" /></>,
    check: <><rect x="3.4" y="3.4" width="17.2" height="17.2" rx="3" /><path d="M7.6 12.2l3 3 5.8-6" /></>,
    card: <><path d="M5 4h9l5 5v11H5z" /><path d="M14 4v5h5" /><path d="M8 13h6M8 16.6h4" /></>,
    batt: <><rect x="2" y="7.5" width="17" height="9" rx="1.6" /><path d="M21 10.4v3.2" /><rect x="4" y="9.5" width="11" height="5" rx=".6" /></>,
    power: <><path d="M12 3v9" /><path d="M7.4 6.4a7.4 7.4 0 1 0 9.2 0" /></>,
    alert: <><path d="M12 3.4l9.2 16.4H2.8z" /><path d="M12 9.6v5" /><circle cx="12" cy="17.4" r="1.1" /></>,
    cardout: <><rect x="4" y="3" width="16" height="18" rx="2" /><path d="M8 8h8M8 12h5" /><path d="M8 16h8" /></>,
    finger: <><path d="M4 13.4V12a8 8 0 0 1 16 0v2.2" /><path d="M7.4 14.2V12a4.6 4.6 0 0 1 9.2 0v4.4" /><path d="M10.8 15V12a1.2 1.2 0 0 1 2.4 0v6.2" /><path d="M6 18.6c1.4-1.6 1.4-4 1.4-4" /></>,
    token: <><rect x="2.6" y="6.4" width="18.8" height="11.2" rx="2" /><path d="M2.6 10.2h18.8" /><rect x="6" y="12.6" width="4.6" height="3.2" rx=".8" /><path d="M13.6 13.2h4.4M13.6 15.4h2.8" /></>,
    chain: <><path d="M9.4 14.6l5.2-5.2" /><path d="M7.8 12.2l-2.2 2.2a3.9 3.9 0 0 0 5.5 5.5l2.2-2.2" /><path d="M16.2 11.8l2.2-2.2a3.9 3.9 0 0 0-5.5-5.5l-2.2 2.2" /></>,
    /* A key entering a slot. The old mark was a circle on a diagonal shaft, which is a
       magnifier: it read as search on a screen that grants permission. */
    key: <><circle cx="5.6" cy="12" r="3" /><path d="M8.6 12h6" /><path d="M12.4 12v2.8" /><path d="M15 12v2.2" /><path d="M18.2 6.6v3.2" /><path d="M18.2 14.2v3.2" /></>,
    eye: <><path d="M2 12s3.8-6.4 10-6.4S22 12 22 12s-3.8 6.4-10 6.4S2 12 2 12z" /><circle cx="12" cy="12" r="2.8" /></>,
};

export function Icon({ name, className, strokeWidth = 1.7 }: { name: keyof typeof paths | string; className?: string; strokeWidth?: number }) {
    return <svg className={className} viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth={strokeWidth}
        strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">{paths[name] ?? paths.dots}</svg>;
}

/* The mark: our ghost, horned, eyes in the accent, mouth stitched shut.
   Drawn here as vector geometry on one grid, never an emoji. */
export function StitchedGhost({ size = 64, glow = false }: { size?: number; glow?: boolean }) {
    return <svg viewBox="0 0 100 110" width={size} height={size * 1.1} aria-hidden="true">
        <path d="M32 24 Q33 8 44 3 L47 21 Z" fill="#EDF2E8" />
        <path d="M68 24 Q67 8 56 3 L53 21 Z" fill="#EDF2E8" />
        <path d="M50 12c-21 0-30 18-30 36v48l10-10 10 10 10-10 10 10 10-10 10 10V48c0-18-9-36-30-36z" fill="#EDF2E8" />
        <path d="M31 43l15 6-13 8z" fill="#0A0C09" />
        <path d="M69 43l-15 6 13 8z" fill="#0A0C09" />
        <circle cx="38.5" cy="50.5" r="3.3" fill="#B6FF2E" style={glow ? { filter: 'drop-shadow(0 0 3px #B6FF2E)' } : undefined} />
        <circle cx="61.5" cy="50.5" r="3.3" fill="#B6FF2E" style={glow ? { filter: 'drop-shadow(0 0 3px #B6FF2E)' } : undefined} />
        <path d="M40 72q10 4.5 20 0" stroke="#0A0C09" strokeWidth="2.4" fill="none" strokeLinecap="round" />
        <path d="M44 69v7M50 70.5v7M56 69v7" stroke="#0A0C09" strokeWidth="2.1" strokeLinecap="round" />
    </svg>;
}
