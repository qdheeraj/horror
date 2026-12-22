// WebGL 2 standing in for the hand written GLES 3.0 subset in src/gfx/gl.h. The two APIs share
// the same enum numbers, so most calls pass straight through; what needs translating is the rest:
// wasm only sees integers, so WebGL objects travel through a handle table, and the calls that
// speak in pointers or C strings are unpacked here. The wasm module imports these from the module
// "gl" (see the GLF macro), which is this object.
'use strict';
window.GameGL = function (canvas, getMemory) {
    const gl = canvas.getContext('webgl2', {
        antialias: false, alpha: false, depth: true, stencil: false,
        preserveDrawingBuffer: true, powerPreference: 'high-performance'
    });
    if (!gl) return null;

    const U8 = () => new Uint8Array(getMemory().buffer);
    const U32 = () => new Uint32Array(getMemory().buffer);
    const F32 = () => new Float32Array(getMemory().buffer);
    const DV = () => new DataView(getMemory().buffer);
    const textDec = new TextDecoder(), textEnc = new TextEncoder();

    function cstr(p) {
        const b = U8(); let e = p; while (b[e]) e++;
        return textDec.decode(b.subarray(p, e));
    }

    // objects on this side, small integers on the wasm side
    const objs = new Map(); let nextH = 1;
    const H = o => { const h = nextH++; objs.set(h, o); return h; };
    const O = h => objs.get(h) || null;
    const fromJs = jsFn => (...a) => H(gl[jsFn](...a));
    const outArray = jsFn => (n, ptr) => { const u = U32(); for (let i = 0; i < n; i++) u[(ptr >> 2) + i] = H(gl[jsFn]()); };
    const delArray = jsFn => (n, ptr) => { const u = U32(); for (let i = 0; i < n; i++) gl[jsFn](O(u[(ptr >> 2) + i])); };

    const locs = new Map(); let nextLoc = 1;
    let unpackAlign = 4;

    const imp = {};
    const passthrough = (
        'glActiveTexture glBlendFunc glBlitFramebuffer glCheckFramebufferStatus glClear glClearColor ' +
        'glColorMask glCullFace glDepthMask glDisable glDrawArrays glDrawElements glEnable ' +
        'glEnableVertexAttribArray glGenerateMipmap glInvalidateFramebuffer glLinkProgram ' +
        'glPolygonOffset glRenderbufferStorageMultisample glTexStorage3D ' +
        'glTexSubImage3D glVertexAttribIPointer glVertexAttribPointer glViewport').split(' ');
    for (const n of passthrough) {            // glCreateProgram -> createProgram, same spelling otherwise
        const js = n[2].toLowerCase() + n.slice(3);
        if (typeof gl[js] !== 'function') { console.error('[gl] no such method on WebGL2:', n); continue; }
        imp[n] = (...a) => gl[js](...a);
    }
    // creators hand back a handle; deleters and binders take them back
    imp.glCreateShader = fromJs('createShader');
    imp.glCreateProgram = fromJs('createProgram');
    imp.glGenBuffers = outArray('createBuffer');
    imp.glGenTextures = outArray('createTexture');
    imp.glGenFramebuffers = outArray('createFramebuffer');
    imp.glGenRenderbuffers = outArray('createRenderbuffer');
    imp.glGenVertexArrays = outArray('createVertexArray');
    imp.glDeleteShader = h => gl.deleteShader(O(h));
    imp.glDeleteTextures = delArray('deleteTexture');
    imp.glDeleteFramebuffers = delArray('deleteFramebuffer');
    imp.glDeleteRenderbuffers = delArray('deleteRenderbuffer');
    imp.glAttachShader = (p, s) => gl.attachShader(O(p), O(s));
    imp.glBindAttribLocation = (p, i, namePtr) => gl.bindAttribLocation(O(p), i, cstr(namePtr));
    imp.glBindBuffer = (target, b) => gl.bindBuffer(target, O(b));
    imp.glBindFramebuffer = (target, f) => gl.bindFramebuffer(target, O(f));
    imp.glBindRenderbuffer = (target, r) => gl.bindRenderbuffer(target, O(r));
    imp.glBindTexture = (target, t) => gl.bindTexture(target, O(t));
    imp.glBindVertexArray = v => gl.bindVertexArray(O(v));
    imp.glCompileShader = s => gl.compileShader(O(s));
    imp.glLinkProgram = p => gl.linkProgram(O(p));
    imp.glUseProgram = p => gl.useProgram(O(p));
    imp.glFramebufferRenderbuffer = (t, a, rt, r) => gl.framebufferRenderbuffer(t, a, rt, O(r));
    imp.glFramebufferTexture2D = (t, a, tt, tex, level) => gl.framebufferTexture2D(t, a, tt, O(tex), level);

    imp.glGetShaderiv = (sh, pname, p) => DV().setInt32(p, gl.getShaderParameter(O(sh), pname) ? 1 : 0, true);
    imp.glGetProgramiv = (pr, pname, p) => DV().setInt32(p, gl.getProgramParameter(O(pr), pname) ? 1 : 0, true);
    function infoLog(fetch) {
        return (obj, max, lenPtr, buf) => {
            const bytes = textEnc.encode(fetch(O(obj)) || '');
            const n = Math.max(0, Math.min(bytes.length, max - 1));
            U8().set(bytes.subarray(0, n), buf); U8()[buf + n] = 0;
            if (lenPtr) DV().setInt32(lenPtr, n, true);
        };
    }
    imp.glGetShaderInfoLog = infoLog(o => gl.getShaderInfoLog(o));
    imp.glGetProgramInfoLog = infoLog(o => gl.getProgramInfoLog(o));
    imp.glShaderSource = (sh, count, strPtr, lenPtr) => {
        const d = DV(), parts = [];
        for (let i = 0; i < count; i++) {
            const p = d.getUint32(strPtr + i * 4, true);
            let len = lenPtr ? d.getUint32(lenPtr + i * 4, true) : 0;
            if (!len) { const b = U8(); let e = p; while (b[e]) e++; len = e - p; }
            parts.push(textDec.decode(U8().subarray(p, p + len)));
        }
        gl.shaderSource(O(sh), parts.join(''));
    };
    imp.glGetUniformLocation = (pr, namePtr) => {
        const loc = gl.getUniformLocation(O(pr), cstr(namePtr));
        if (!loc) return -1;
        const id = nextLoc++; locs.set(id, loc); return id;
    };
    imp.glUniform1i = (id, x) => { const l = locs.get(id); if (l) gl.uniform1i(l, x); };
    imp.glUniform1f = (id, x) => { const l = locs.get(id); if (l) gl.uniform1f(l, x); };
    imp.glUniform4f = (id, a, b, c, d) => { const l = locs.get(id); if (l) gl.uniform4f(l, a, b, c, d); };
    imp.glUniform4fv = (id, count, p) => { const l = locs.get(id); if (l) gl.uniform4fv(l, F32().subarray(p >> 2, (p >> 2) + count * 4)); };
    imp.glUniformMatrix4fv = (id, count, trans, p) => {
        const l = locs.get(id); if (l) gl.uniformMatrix4fv(l, !!trans, F32().subarray(p >> 2, (p >> 2) + count * 16));
    };
    imp.glPixelStorei = (pname, param) => { if (pname === 0xCF5) unpackAlign = param; gl.pixelStorei(pname, param); };
    const pixelsOf = (w, h, d, format, type, pixels) => {
        const fmt = format === 0x1908 ? 4 : 1;                             // RGBA : RED (+ depth, by type)
        const typ = type === 0x1401 ? 1 : type === 0x1403 ? 2 : 4;         // ubyte : ushort : else 4
        const row = Math.ceil(w * fmt * typ / unpackAlign) * unpackAlign;
        return U8().subarray(pixels, pixels + row * h * d);
    };
    imp.glTexSubImage3D = (target, level, x, y, z, w, h, d, format, type, pixels) => {
        gl.texSubImage3D(target, level, x, y, z, w, h, d, format, type, pixelsOf(w, h, d, format, type, pixels));
    };
    imp.glBufferData = (target, size, data, usage) => {
        if (data) gl.bufferData(target, U8().subarray(data, data + size), usage);
        else gl.bufferData(target, size, usage);
    };
    imp.glInvalidateFramebuffer = (target, n, ptr) => {
        const u = U32(), a = [];
        for (let i = 0; i < n; i++) a.push(u[(ptr >> 2) + i]);
        gl.invalidateFramebuffer(target, a);
    };
    imp.glTexParameteri = (t, p, v) => {                     // kept chatty until the odd value is found
        gl.texParameteri(t, p, v);
        const e = gl.getError();
        if (e) console.warn('[gl] texParameteri pname=0x' + p.toString(16) + ' param=0x' + v.toString(16) + ' err=0x' + e.toString(16));
    };
    // texture uploads carry a pointer into wasm memory; size the view the way GL sizes the read
    imp.glTexImage2D = (target, level, internal, w, h, border, format, type, pixels) => {
        gl.texImage2D(target, level, internal, w, h, border, format, type,
            pixels ? pixelsOf(w, h, 1, format, type, pixels) : null);
    };

    return { imports: imp, gl };
};
