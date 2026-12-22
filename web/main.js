// Boots the game in the page: pulls the asset manifest into memory, instantiates the wasm build,
// then feeds it frames, keys, touches and sound. Everything platform shaped lives here so the C++
// stays unaware of browsers. Serve the repository root over http (python3 -m http.server) and open /.
'use strict';
(async function () {
    const params = new URLSearchParams(location.search);
    const forceTouch = params.get('touch') === '1';
    const wantAct = params.has('act') ? parseInt(params.get('act'), 10) : null;
    const wantGod = params.get('god') === '1';
    const wantQuality = params.has('quality') ? parseInt(params.get('quality'), 10) : 1;

    const overlay = document.getElementById('loading');
    const label = document.getElementById('loading-text');
    const barFill = document.getElementById('loading-bar-fill');
    const canvas = document.getElementById('game');
    const setStatus = t => { if (label) label.textContent = t; };

    // ---- assets: every file under assets/, fetched up front so readAsset stays synchronous ----
    let manifest = [];
    try {
        manifest = (await (await fetch('web/manifest.txt')).text()).split('\n').filter(Boolean);
    } catch (e) { setStatus('web/manifest.txt missing - run web/build.sh'); return; }
    const cache = new Map();
    let got = 0;
    try {
        await Promise.all(manifest.map(async p => {
            const r = await fetch('assets/' + p);
            if (!r.ok) throw new Error('HTTP ' + r.status + ' for ' + p);
            cache.set(p, new Uint8Array(await r.arrayBuffer()));
            got++;
            if (barFill) barFill.style.width = Math.round(got / manifest.length * 100) + '%';
            setStatus('Loading ' + got + ' / ' + manifest.length);
        }));
    } catch (e) {
        setStatus('Could not load assets: ' + e.message); return;
    }

    // ---- wasm ----
    let mem = null, exp = null;
    const U8 = () => new Uint8Array(mem.buffer);
    const DV = () => new DataView(mem.buffer);
    const textDec = new TextDecoder(), textEnc = new TextEncoder();
    function readStr(p) { const b = U8(); let e = p; while (b[e]) e++; return textDec.decode(b.subarray(p, e)); }
    function copyOut(bytes) { const p = exp.walloc(bytes.length); U8().set(bytes, p); return p; }

    const glPack = window.GameGL(canvas, () => mem);
    if (!glPack) { setStatus('This browser has no WebGL 2.'); return; }

    const touchUI = forceTouch || (navigator.maxTouchPoints || 0) > 0;
    const SAVE_KEY = 'u-knew.save';

    const env = {
        js_log: m => console.log('[game]', readStr(m)),
        js_vibrate: ms => { if (navigator.vibrate) navigator.vibrate(ms); },
        js_quit: () => console.log('[game] quit'),
        js_isTouch: () => touchUI ? 1 : 0,
        js_readAsset: (path, out) => {
            const name = readStr(path), bytes = cache.get(name);
            if (!bytes) {
                console.error('[game] missing asset:', name);
                DV().setUint32(out, 0, true); DV().setUint32(out + 4, 0, true); return;
            }
            const p = copyOut(bytes);                    // may grow memory; take the view after it
            DV().setUint32(out, p, true); DV().setUint32(out + 4, bytes.length, true);
        },
        js_loadSave: out => {
            const s = localStorage.getItem(SAVE_KEY) || '';
            if (!s) { DV().setUint32(out + 4, 0, true); return 0; }
            const b = textEnc.encode(s), p = copyOut(b);
            DV().setUint32(out + 4, b.length, true); return p;
        },
        js_storeSave: (data, len) => localStorage.setItem(SAVE_KEY, textDec.decode(U8().subarray(data, data + len)))
    };

    const wasi = {
        fd_write: (fd, iovs, iovsLen, nwritten) => {
            let total = 0, s = '';
            const d = DV();
            for (let i = 0; i < iovsLen; i++) {
                const p = d.getUint32(iovs + i * 8, true), n = d.getUint32(iovs + i * 8 + 4, true);
                s += textDec.decode(U8().subarray(p, p + n)); total += n;
            }
            if (s.trim()) console[fd === 2 ? 'error' : 'log'](s.replace(/\n$/, ''));
            d.setUint32(nwritten, total, true); return 0;
        },
        fd_close: () => 0,
        fd_sync: () => 0,
        fd_seek: (fd, off, whence, pos) => { DV().setUint32(pos, 0, true); DV().setUint32(pos + 4, 0, true); return 0; },
        fd_fdstat_get: (fd, ptr) => {
            const d = DV(); d.setUint8(ptr, 2); d.setUint16(ptr + 2, 0, true);
            for (let i = 8; i < 24; i += 4) d.setUint32(ptr + i, 0xffffffff, true);
            return 0;
        },
        proc_exit: code => { if (code) console.error('[game] exited with', code); },
        clock_time_get: (id, precision, out) => { DV().setBigUint64(out, BigInt(Date.now()) * 1000000n, true); return 0; },
        random_get: (ptr, len) => { crypto.getRandomValues(U8().subarray(ptr, ptr + len)); return 0; },
        environ_sizes_get: (cnt, buf) => { DV().setUint32(cnt, 0, true); DV().setUint32(buf, 0, true); return 0; },
        environ_get: () => 0,
        args_sizes_get: (cnt, buf) => { DV().setUint32(cnt, 0, true); DV().setUint32(buf, 0, true); return 0; },
        args_get: () => 0,
        sched_yield: () => 0
    };

    let bytes;
    try {
        const resp = await fetch('web/game.wasm');
        bytes = await resp.arrayBuffer();
    } catch (e) { setStatus('web/game.wasm missing - run web/build.sh'); return; }

    let instance;
    try {
        const result = await WebAssembly.instantiate(bytes, {
            gl: glPack.imports, env, wasi_snapshot_preview1: wasi
        });
        instance = result.instance;
    } catch (e) {
        setStatus('wasm failed: ' + e.message); console.error(e); return;
    }
    exp = instance.exports; mem = exp.memory;
    window.__game = exp;              // the screenshot tool drives the game through this
    exp._start();                                  // static constructors, then main() returns

    // ---- sound: created up front (suspended until the first gesture) ----
    let actx = null, audioPtr = 0, outView = null;
    try {
        actx = new (window.AudioContext || window.webkitAudioContext)();
        exp.g_audioInit(Math.round(actx.sampleRate));
        audioPtr = exp.walloc(4096 * 2 * 4);
        const proc = actx.createScriptProcessor(4096, 1, 2);
        proc.onaudioprocess = e => {
            if (!outView || outView.buffer !== mem.buffer) outView = new Float32Array(mem.buffer, audioPtr, 4096 * 2);
            exp.g_audio(audioPtr, 4096);
            e.outputBuffer.getChannelData(0).set(outView.subarray(0, 4096));
            e.outputBuffer.getChannelData(1).set(outView.subarray(4096));
        };
        const wake = actx.createOscillator(), mute = actx.createGain();
        mute.gain.value = 0; wake.connect(mute); mute.connect(proc); proc.connect(actx.destination); wake.start();
    } catch (e) { console.warn('audio unavailable', e); }
    function ensureAudio() { if (actx && actx.state !== 'running') actx.resume().catch(() => {}); }

    // ---- game ----
    exp.g_setTouch(touchUI ? 1 : 0);
    exp.g_init(wantQuality, touchUI ? 1 : 0);

    function resize() {
        const dpr = Math.min(window.devicePixelRatio || 1, 2);
        const w = Math.max(1, Math.floor(innerWidth * dpr)), h = Math.max(1, Math.floor(innerHeight * dpr));
        if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; exp.g_resize(w, h); }
    }
    resize();
    window.addEventListener('resize', resize);

    const xy = e => {
        const r = canvas.getBoundingClientRect();
        return [(e.clientX - r.left) * canvas.width / r.width, (e.clientY - r.top) * canvas.height / r.height];
    };
    const locked = () => document.pointerLockElement === canvas;

    // mouse: locked means look + buttons, unlocked means the game's own menus and phone
    canvas.addEventListener('pointerdown', e => {
        ensureAudio();
        if (e.pointerType === 'mouse' && exp.g_state() === 2 && exp.g_wantsMouse()) {
            if (!locked()) { canvas.requestPointerLock && canvas.requestPointerLock(); return; }
            canvas.setPointerCapture(e.pointerId);
            exp.g_key(e.button === 2 ? 1011 : 1010, 1);
            return;
        }
        try { canvas.setPointerCapture(e.pointerId); } catch (_) {}
        const [x, y] = xy(e);
        exp.g_pointer(e.pointerId | 0, x, y, 0);
    });
    canvas.addEventListener('pointermove', e => {
        if (e.pointerType === 'mouse' && locked()) { exp.g_mouseLook(e.movementX, e.movementY); return; }
        if (e.pointerType === 'mouse' && exp.g_state() !== 2) {
            const [x, y] = xy(e); exp.g_pointer(1, x, y, 1); return;
        }
        if (e.pointerType !== 'mouse') {
            const [x, y] = xy(e); exp.g_pointer(e.pointerId | 0, x, y, 1);
        }
    });
    const release = e => {
        if (e.pointerType === 'mouse' && locked()) { exp.g_key(e.button === 2 ? 1011 : 1010, 0); return; }
        if (e.pointerType === 'mouse' && exp.g_state() !== 2) { exp.g_pointer(1, 0, 0, 2); return; }
        if (e.pointerType !== 'mouse') exp.g_pointer(e.pointerId | 0, 0, 0, 2);
    };
    canvas.addEventListener('pointerup', release);
    canvas.addEventListener('pointercancel', release);
    canvas.addEventListener('contextmenu', e => e.preventDefault());
    document.addEventListener('pointerlockchange', () => {
        if (!locked() && exp.g_state() === 2 && !touchUI) { exp.g_key(1007, 1); exp.g_key(1007, 0); }
    });

    // ---- keyboard ----
    function keyCode(e) {
        switch (e.key) {
            case 'ArrowLeft': return 1001; case 'ArrowRight': return 1002;
            case 'ArrowUp': return 1003; case 'ArrowDown': return 1004;
            case 'Shift': return 1005; case 'Control': return 1006;
            case 'Escape': return 1007; case 'Enter': return 1008;
            case ' ': return 1009; case 'Backspace': return 1012;
        }
        return e.key && e.key.length === 1 ? e.key.toUpperCase().charCodeAt(0) : null;
    }
    window.addEventListener('keydown', e => {
        ensureAudio();
        const k = keyCode(e);
        if (k !== null) { exp.g_key(k, 1); if (k < 1000 || k === 1009 || k === 1001 || k === 1002 || k === 1003 || k === 1004) e.preventDefault(); }
    });
    window.addEventListener('keyup', e => { const k = keyCode(e); if (k !== null) exp.g_key(k, 0); });

    document.addEventListener('visibilitychange', () => { if (document.hidden) exp.g_suspend(); });
    canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); exp.g_contextLost(); });

    // ---- frame loop ----
    let last = performance.now(), frames = 0, armed = false, glErrs = 0;
    function tick(now) {
        const dt = Math.min(0.05, Math.max(0, (now - last) / 1000));
        last = now;
        resize();
        exp.g_frame(dt);
        if (!armed && exp.g_state() !== 0) {
            armed = true;
            if (overlay) overlay.remove();
            if (wantGod) exp.g_god(1);
            if (wantAct !== null && !isNaN(wantAct)) exp.g_startAct(wantAct);
        }
        if (locked() && !exp.g_wantsMouse()) document.exitPointerLock();
        if (++frames % 120 === 0 && glErrs < 5) {
            const err = glPack.gl.getError();
            if (err) { console.error('[gl] error 0x' + err.toString(16)); glErrs++; }
        }
        requestAnimationFrame(tick);
    }
    requestAnimationFrame(tick);
})();
