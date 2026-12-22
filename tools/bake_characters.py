#!/usr/bin/env python3
"""Builds assets/chr/*.chr + atlases from the CC0 MakeHuman base mesh.

Only needed when a character changes; the baked output is committed.
Expects a work dir holding these checkouts (see docs/ASSETS.md):
    mh/   makehumancommunity/makehuman
    mha/  dmaugis/makehuman-py3-assets
    hg/   NastyFFM/HumanGenWeb             (skin textures)
    vrm/  ffunch/vrm-avatar-maker          (cloth + hair textures)
    libmo.so  meshoptimizer built as a shared lib
usage: bake_characters.py WORKDIR [name ...]
"""
import sys, os, json, ctypes, struct
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

W = sys.argv[1]
ONLY = sys.argv[2:]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'chr')
MH = W + '/mh/makehuman/data'
AW, AH = 2048, 1024
# atlas slots: x, y, w, h
SLOT = dict(head=(0, 0, 560, 1016), body=(568, 0, 448, 460), hair=(568, 468, 448, 300),
            shoes=(568, 776, 240, 240), eye=(816, 776, 104, 104), brow=(816, 888, 200, 100),
            teeth=(928, 776, 60, 60), cloth=(1024, 0, 1024, 1024))
HEAD_SRC = (0.628, 0.165, 1.0, 0.845)     # head island in the skin texture (image space)

BONES = ['pelvis', 'spine1', 'spine2', 'spine3', 'neck', 'head', 'jaw']
for s in 'LR':
    BONES += [b + s for b in ('clav', 'uparm', 'loarm', 'hand', 'finga', 'fingb', 'thigh', 'calf', 'foot')]
BI = {b: i for i, b in enumerate(BONES)}
PARENT = dict(pelvis=None, spine1='pelvis', spine2='spine1', spine3='spine2', neck='spine3', head='neck', jaw='head')
HEADJ = dict(pelvis='root', spine1='spine04', spine2='spine03', spine3='spine02', neck='neck01', head='head', jaw='jaw')
for s in 'LR':
    PARENT.update({'clav'+s: 'spine3', 'uparm'+s: 'clav'+s, 'loarm'+s: 'uparm'+s, 'hand'+s: 'loarm'+s, 'finga'+s: 'hand'+s,
                   'fingb'+s: 'finga'+s, 'thigh'+s: 'pelvis', 'calf'+s: 'thigh'+s, 'foot'+s: 'calf'+s})
    HEADJ.update({'clav'+s: 'clavicle.'+s, 'uparm'+s: 'upperarm01.'+s, 'loarm'+s: 'lowerarm01.'+s, 'hand'+s: 'wrist.'+s,
                  'finga'+s: 'finger3-1.'+s, 'fingb'+s: 'finger3-2.'+s, 'thigh'+s: 'upperleg01.'+s,
                  'calf'+s: 'lowerleg01.'+s, 'foot'+s: 'foot.'+s})


def mapbone(n):
    s = n[-1] if n[-2:] in ('.L', '.R') else ''
    b = n.split('.')[0]
    if b.startswith('finger1') or b.startswith('metacarpal') or b == 'wrist': return 'hand'+s
    if b.startswith('finger'): return ('finga' if b.endswith('-1') else 'fingb')+s
    if b.startswith('toe') or b == 'foot': return 'foot'+s
    if b.startswith('lowerleg'): return 'calf'+s
    if b.startswith('upperleg'): return 'thigh'+s
    if b.startswith('lowerarm'): return 'loarm'+s
    if b.startswith('upperarm'): return 'uparm'+s
    if b in ('clavicle', 'shoulder01'): return 'clav'+s
    if b in ('root', 'pelvis', 'spine05'): return 'pelvis'
    if b == 'spine04': return 'spine1'
    if b == 'spine03': return 'spine2'
    if b in ('spine02', 'spine01', 'breast'): return 'spine3'
    if b.startswith('neck'): return 'neck'
    if b in ('jaw', 'special04', 'oris04', 'oris05', 'oris06', 'oris07') or b.startswith('tongue'): return 'jaw'
    return 'head'


def load_obj(path):
    v, vt, f, grp, cur = [], [], [], [], ''
    for l in open(path, encoding='latin1'):
        if l.startswith('v '): v.append([float(x) for x in l.split()[1:4]])
        elif l.startswith('vt '): vt.append([float(x) for x in l.split()[1:3]])
        elif l.startswith('g '): cur = l.split()[1]
        elif l.startswith('f '):
            c = [tuple(int(k) - 1 if k else 0 for k in p.split('/')[:2]) for p in l.split()[1:]]
            for i in range(1, len(c) - 1):
                f.append((c[0], c[i], c[i+1])); grp.append(cur)
    return np.array(v), np.array(vt), np.array(f), np.array(grp)


BV, BT, BF, BG = load_obj(MH + '/3dobjs/base.obj')
RIG = json.load(open(MH + '/rigs/default.mhskel'))
BW = np.zeros((len(BV), len(BONES)), np.float32)
for b, lst in json.load(open(MH + '/rigs/default_weights.mhw'))['weights'].items():
    a = np.array(lst); BW[a[:, 0].astype(int), BI[mapbone(b)]] += a[:, 1]
BW /= np.maximum(BW.sum(1, keepdims=True), 1e-6)


def target(name):
    d = np.zeros_like(BV)
    for l in open(MH + '/targets/' + name + '.target', encoding='latin1'):
        p = l.split()
        if len(p) == 4 and p[0].isdigit(): d[int(p[0])] = [float(x) for x in p[1:]]
    return d


def proxy(path, V):
    """fit a .mhclo onto morphed body verts -> verts, weights, deleted body verts"""
    sc, rows, dele, mode = {}, [], [], ''
    for l in open(path, encoding='latin1'):
        p = l.split()
        if not p or p[0].startswith('#'): continue
        if p[0] in ('x_scale', 'y_scale', 'z_scale'): sc[p[0][0]] = (int(p[1]), int(p[2]), float(p[3]))
        elif p[0] == 'verts': mode = 'v'
        elif p[0] == 'delete_verts': mode = 'd'; p = p[1:]
        elif p[0][0].isalpha(): continue
        if mode == 'v' and p[0] != 'verts': rows.append([float(x) for x in p])
        elif mode == 'd':
            i = 0
            while i < len(p):
                if i+2 < len(p) and p[i+1] == '-': dele += range(int(p[i]), int(p[i+2])+1); i += 3
                else: dele.append(int(p[i])); i += 1
    s = np.array([abs(V[sc[a][0], k]-V[sc[a][1], k])/sc[a][2] if a in sc else 1.0 for k, a in enumerate('xyz')])
    P, Q = [], []
    for r in rows:
        if len(r) == 1: P.append(V[int(r[0])]); Q.append(BW[int(r[0])])
        else:
            i = [int(x) for x in r[:3]]; w = np.array(r[3:6]); o = np.array(r[6:9]) if len(r) > 6 else np.zeros(3)
            P.append(w @ V[i] + o*s); Q.append(np.maximum(w, 0) @ BW[i])
    Q = np.array(Q); return np.array(P), Q/np.maximum(Q.sum(1, keepdims=True), 1e-6), dele


def align(a, b):
    a = a/np.linalg.norm(a); b = b/np.linalg.norm(b)
    v = np.cross(a, b); c = a @ b
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K/(1+c)


def noise3(p, seed=0):
    r = np.random.RandomState(seed).rand(64, 64, 64).astype(np.float32)
    return ndimage.map_coordinates(r, [p[..., i].ravel() % 64 for i in range(3)], order=1, mode='grid-wrap').reshape(p.shape[:-1])


def fbm(p, seed=0, oct=4):
    s = 0; a = .5
    for o in range(oct): s = s + a*noise3(p*2**o + 7*o, seed+o); a *= .5
    return s


def smooth(a, b, x): t = np.clip((x-a)/(b-a), 0, 1); return t*t*(3-2*t)


def lum(a): return a @ np.array([.3, .59, .11])


def tint(im, col, keep=.0, gain=1.0):
    """repaint cloth to a colour while keeping its shading and wear"""
    a = np.asarray(im, np.float32)/255; l = lum(a)[..., None]
    m = max(np.median(l[(l > .03) & (l < .97)]), .05)
    return Image.fromarray(np.uint8(np.clip((l/m*np.array(col)*(1-keep)+a*keep)*gain, 0, 1)*255))


MO = ctypes.CDLL(W + '/libmo.so'); MO.meshopt_simplify.restype = ctypes.c_size_t


def simplify(idx, pos, target, err):
    src = np.ascontiguousarray(idx.reshape(-1), np.uint32); dst = np.zeros_like(src)
    p = np.ascontiguousarray(pos, np.float32); e = ctypes.c_float()
    n = MO.meshopt_simplify(dst.ctypes.data_as(ctypes.c_void_p), src.ctypes.data_as(ctypes.c_void_p), ctypes.c_size_t(len(src)),
                            p.ctypes.data_as(ctypes.c_void_p), ctypes.c_size_t(len(p)), ctypes.c_size_t(12),
                            ctypes.c_size_t(int(target)*3), ctypes.c_float(err), ctypes.c_uint(0), ctypes.byref(e))
    o = np.zeros(n, np.uint32)
    MO.meshopt_optimizeVertexCache(o.ctypes.data_as(ctypes.c_void_p), dst[:n].copy().ctypes.data_as(ctypes.c_void_p), ctypes.c_size_t(n), ctypes.c_size_t(len(p)))
    return o


def skin_tex(sex, age, dark):
    a = Image.open(f'{W}/hg/data/skins/{age}_caucasian_{sex}.jpg').convert('RGB')
    b = Image.open(f'{W}/hg/data/skins/{age}_african_{sex}.jpg').convert('RGB')
    return Image.blend(a, b, dark)


def bake(name, c, zombie):
    sex, age = c['sex'], c['age']
    base = {'old': 'old', 'young': 'young', 'child': 'child', 'mid': 'young'}[age]
    d = np.zeros_like(BV)
    for eth, w in (('caucasian', .5), ('asian', .2), ('african', .3)): d += w*target(f'macrodetails/{eth}-{sex}-{base}')
    if age == 'mid': d = .65*d + .35*target(f'macrodetails/caucasian-{sex}-old')
    fat = c.get('fat', 0)
    if zombie: fat -= .55
    k = 'maxweight' if fat > 0 else 'minweight'
    f = min(abs(fat), 1)
    d += (1-f)*target(f'macrodetails/universal-{sex}-{base}-averagemuscle-averageweight') + f*target(f'macrodetails/universal-{sex}-{base}-averagemuscle-{k}')
    for t, w in c.get('face', {}).items(): d += w*target(t)
    if zombie:
        for s in 'lr':
            d += .9*target(f'cheek/{s}-cheek-volume-decr') + .7*target(f'cheek/{s}-cheek-bones-incr')
        d += .6*target('head/head-fat-decr') + .5*target('head/head-age-incr')
    V = BV + d

    J = {j: V[ix].mean(0) for j, ix in RIG['joints'].items()}
    H = np.array([J[HEADJ[b] + '____head'] for b in BONES])
    # hips: thigh starts at the ball joint, pelvis at mid hip height
    H[BI['pelvis'], 1] = H[BI['thighL'], 1] + .25

    parts = []   # verts, weights, tris(vertex,uv), uvs, slot, fn uv->slot
    dele = np.zeros(len(V), bool)

    def add(P, Q, F, T, slot, src=(0, 0, 1, 1)): parts.append([P, Q, F, T, slot, src])

    if not c.get('arms'):
        for g, tex in (('clothes', c['cloth']), ('clothes', c['shoes']), ('hair', c.get('hair')), ('eyebrows', c.get('brow', 'eyebrow001'))):
            if not tex: continue
            root = f'{W}/mha/base/{g}/{tex}/{tex}'
            P, Q, dv = proxy(root + '.mhclo', V)
            _, T, F, _ = load_obj(root + '.obj')
            dele[[i for i in dv if i < len(V)]] = True
            if g == 'hair':       # rigid to the skull unless it hangs down
                up = P[:, 1] > J['head____head'][1]; Q = Q.copy(); Q[up] = 0; Q[up, BI['head']] = 1
            add(P, Q, F, T, {'clothes': 'cloth' if tex == c['cloth'] else 'shoes', 'hair': 'hair', 'eyebrows': 'brow'}[g])
        P, Q, _ = proxy(MH + '/eyes/low-poly/low-poly.mhclo', V)
        _, T, F, _ = load_obj(MH + '/eyes/low-poly/low-poly.obj')
        Q = np.zeros_like(Q); Q[:, BI['head']] = 1
        add(P, Q, F, T, 'eye')
        for g, b in (('helper-upper-teeth', 'head'), ('helper-lower-teeth', 'jaw')):
            Q = np.zeros_like(BW); Q[:, BI[b]] = 1
            add(V, Q, BF[BG == g], BT, 'teeth')
    body = BF[BG == 'body']
    if c.get('arms'):
        q = sum(BW[:, BI[b+s]] for s in 'LR' for b in ('loarm', 'hand', 'finga', 'fingb'))
        body = body[(q[body[:, :, 0]] > .4).all(1)]
    else: body = body[~dele[body[:, :, 0]].all(1)]
    uvc = BT[body[:, :, 1]].mean(1); hs = HEAD_SRC
    inhead = (uvc[:, 0] > hs[0]) & (1-uvc[:, 1] > hs[1]) & (1-uvc[:, 1] < hs[3])
    if inhead.any(): add(V, BW, body[inhead], BT, 'head', hs)
    add(V, BW, body[~inhead], BT, 'body', (0, 0, 1, 1))

    # merge -> unique (pos, uv) verts
    pos, wei, uv, tri, slotv = [], [], [], [], []
    vid = []; n = 0
    for pi, (P, Q, F, T, slot, src) in enumerate(parts):
        flat = F.reshape(-1, 2); u, inv = np.unique(flat, axis=0, return_inverse=True); inv = inv.reshape(-1)
        t = T[u[:, 1]].copy(); t[:, 1] = 1-t[:, 1]
        t = (t-[src[0], src[1]])/[src[2]-src[0], src[3]-src[1]]
        x, y, w, h = SLOT[slot]
        if slot == 'teeth': t = np.clip(t, .2, .8)
        t = np.clip(t, .003, .997)
        uv.append((t*[w, h]+[x, y])/[AW, AH]); pos.append(P[u[:, 0]]); wei.append(Q[u[:, 0]])
        vid.append(u[:, 0] + pi*100000); slotv += [slot]*len(u); tri.append(inv.reshape(-1, 3)+n); n += len(u)
    pos, wei, uv, tri, vid, slotv = np.concatenate(pos), np.concatenate(wei), np.concatenate(uv), np.concatenate(tri), np.concatenate(vid), np.array(slotv)

    # straighten into the engine rest pose: limbs hang along -Y so every joint is a plain euler
    H0 = H.copy(); R = [np.eye(3)]*len(BONES)
    chain = {}
    for s, sx in (('L', 1), ('R', -1)):
        chain['uparm'+s] = ('loarm'+s, (.10*sx, -1, 0)); chain['loarm'+s] = ('hand'+s, (.05*sx, -1, .06)); chain['hand'+s] = ('finga'+s, (.02*sx, -1, .05))
        chain['thigh'+s] = ('calf'+s, (.02*sx, -1, 0)); chain['calf'+s] = ('foot'+s, (.0, -1, -.02))
    for i, b in enumerate(BONES):
        if b in chain: R[i] = align(H0[BI[chain[b][0]]]-H0[i], np.array(chain[b][1], float))
        elif b[:-1] in ('finga', 'fingb'): R[i] = R[BI['hand'+b[-1]]]
    N = np.zeros_like(H)
    for i, b in enumerate(BONES):
        p = PARENT[b]
        N[i] = H0[i] if p is None else N[BI[p]] + R[BI[p]] @ (H0[i]-H0[BI[p]])
    out = np.zeros_like(pos)
    for i in range(len(BONES)): out += wei[:, i:i+1]*((pos-H0[i]) @ R[i].T + N[i])
    floor = out[:, 1].min() if not c.get('arms') else 0
    out[:, 1] -= floor; N[:, 1] -= floor; out *= .1; N *= .1

    # smooth normals over position-welded verts
    fn = np.cross(out[tri[:, 1]]-out[tri[:, 0]], out[tri[:, 2]]-out[tri[:, 0]])
    _, weld = np.unique(vid, return_inverse=True); weld = weld.reshape(-1); acc = np.zeros((weld.max()+1, 3))
    for k in range(3): np.add.at(acc, weld[tri[:, k]], fn)
    nor = acc[weld]; nor /= np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-9)

    full = len(tri); lods = []
    # brows sit flush with the skin and hair is cards: keep those out of the aggressive pass
    for ratio, err in ((min(1, 11000/full), .006), (min(1, 3400/full), .03), (min(1, 1100/full), .1)):
        lods.append(simplify(tri, out, full*ratio, err))
    remap = -np.ones(len(out), int); used = np.unique(np.concatenate(lods)); remap[used] = np.arange(len(used))
    lods = [remap[l].astype(np.uint16) for l in lods]
    allpos, alluv, alltri = out, uv, tri
    out, nor, uv, wei = out[used], nor[used], uv[used], wei[used]
    top = np.argsort(-wei, 1)[:, :4]; w4 = np.take_along_axis(wei, top, 1); w4 /= w4.sum(1, keepdims=True)
    w8 = np.round(w4*255).astype(int); w8[:, 0] += 255-w8.sum(1)
    with open(f'{OUT}/{name}.chr', 'wb') as fo:
        fo.write(struct.pack('<4sIIIIII', b'CHR1', len(out), len(BONES), 3, *[len(l) for l in lods]))
        for i, b in enumerate(BONES): fo.write(struct.pack('<ifff', -1 if PARENT[b] is None else BI[PARENT[b]], *N[i]))
        rec = np.zeros(len(out), dtype=[('p', '<f4', 3), ('n', 'i1', 4), ('t', '<u2', 2), ('b', 'u1', 4), ('w', 'u1', 4)])
        rec['p'] = out; rec['n'][:, :3] = np.round(nor*127); rec['t'] = np.round(uv*65535); rec['b'] = top; rec['w'] = w8
        fo.write(rec.tobytes()); [fo.write(l.tobytes()) for l in lods]

    # ---- atlas ----
    at = Image.new('RGB', (AW, AH), (40, 34, 30)); al = Image.new('L', (AW, AH), 255)

    def put(im, slot, src=None):
        x, y, w, h = SLOT[slot]
        if src: im = im.crop([int(src[0]*im.width), int(src[1]*im.height), int(src[2]*im.width), int(src[3]*im.height)])
        im = im.resize((w, h), Image.LANCZOS)
        at.paste(im.convert('RGB'), (x, y))
        if im.mode == 'RGBA': al.paste(im.getchannel('A'), (x, y))
    TX = W + '/vrm/web/assets/textures/'
    sk = skin_tex(sex, 'middleage' if age == 'mid' else 'young' if age == 'child' else age, c['skin'])
    put(sk, 'body'); put(sk, 'head', HEAD_SRC)
    if not c.get('arms'):
        cl = Image.open(TX + c['cloth'] + '.jpg').convert('RGB')
        if 'dye' in c:                       # top / bottom halves of the sheet are shirt / trousers
            a = np.asarray(cl, np.float32); hcut = c.get('cut', .42); n0 = int(cl.height*hcut)
            up, lo = Image.fromarray(np.uint8(a[:n0])), Image.fromarray(np.uint8(a[n0:]))
            if c['dye'][0]: up = tint(up, c['dye'][0], .08)
            if c['dye'][1]: lo = tint(lo, c['dye'][1], .08)
            cl.paste(up, (0, 0)); cl.paste(lo, (0, n0))
        put(cl, 'cloth'); put(tint(Image.open(TX + c['shoes'] + '.jpg').convert('RGB'), (.16, .12, .1), .2), 'shoes')
        if c.get('hair'):
            h = Image.open(TX + c['hair'] + '.webp').convert('RGBA'); g = lum(np.asarray(h, np.float32)[..., :3]/255)
            col = np.array(c.get('haircol', (.055, .043, .038))); g = g/max(g[np.asarray(h)[..., 3] > 128].mean(), .01)
            rgb = np.clip(col*(.35+.65*g[..., None]), 0, 1)
            h2 = Image.fromarray(np.uint8(np.dstack([rgb*255, np.asarray(h)[..., 3]])), 'RGBA'); put(h2, 'hair')
        b = Image.open(TX + c.get('brow', 'eyebrow001') + '.webp').convert('RGBA'); a = np.asarray(b).copy(); a[..., :3] = [26, 20, 18]; put(Image.fromarray(a), 'brow')
        put(Image.open(TX + 'eye_brown.jpg').convert('RGB'), 'eye'); put(Image.new('RGB', (8, 8), (214, 200, 176)), 'teeth')
    A = np.asarray(at, np.float32)/255

    # texel -> body position, so grime and wounds run across seams
    h2, w2 = AH//2, AW//2; pm = np.zeros((h2, w2, 3), np.float32); ok = np.zeros((h2, w2), bool)
    g = np.linspace(0, 1, 14); bu, bv = np.meshgrid(g, g); m = bu+bv <= 1.0001; bu, bv = bu[m], bv[m]
    for a_, b_ in zip(bu, bv):
        p = allpos[alltri[:, 0]]*(1-a_-b_)+allpos[alltri[:, 1]]*a_+allpos[alltri[:, 2]]*b_
        t = alluv[alltri[:, 0]]*(1-a_-b_)+alluv[alltri[:, 1]]*a_+alluv[alltri[:, 2]]*b_
        X = np.clip((t[:, 0]*w2).astype(int), 0, w2-1); Y = np.clip((t[:, 1]*h2).astype(int), 0, h2-1); pm[Y, X] = p; ok[Y, X] = True
    ix = ndimage.distance_transform_edt(~ok, return_distances=False, return_indices=True); pm = pm[ix[0], ix[1]]
    pm = np.stack([ndimage.zoom(pm[..., i], 2, order=1) for i in range(3)], -1)
    head = N[BI['head']]; jaw = N[BI['jaw']]; hh = allpos[:, 1].max()
    skin = np.zeros((AH, AW), bool); 
    for s in ('head', 'body'): x, y, w, h = SLOT[s]; skin[y:y+h, x:x+w] = True
    clo = np.zeros((AH, AW), bool)
    for s in ('cloth', 'shoes'): x, y, w, h = SLOT[s]; clo[y:y+h, x:x+w] = True
    eyeP = np.array([J['eye.L____head'], J['eye.R____head']]); eyeP[:, 1] -= floor; eyeP *= .1
    eyeP = eyeP + (N[BI['head']]-H0[BI['head']]*.1+[0, floor*.1, 0])
    mouth = (eyeP.mean(0)+[0, -.075, .03])*1.0
    n1, n2 = fbm(pm*22, 3), fbm(pm*60, 9)
    # everyday grime
    dirt = smooth(.45, .75, n1)*.22; A[clo] *= (1-dirt[clo])[:, None]
    if zombie:
        l = lum(A)[..., None]
        grey = l*np.array([.86, .90, .80])*1.02
        blot = smooth(.42, .62, fbm(pm*14, 21))[..., None]
        dead = grey*(1-blot*.55)+blot*.55*np.array([.30, .26, .31])
        ridge = 1-np.abs(fbm(pm*26, 33, 3)*2/.875-1); vein = smooth(.965, .998, ridge)[..., None]*.38
        dead = dead*(1-vein)+vein*np.array([.16, .13, .22])
        S = A.copy(); S[skin] = (A*.22+dead*.78)[skin]
        # sockets
        de = np.minimum(np.linalg.norm((pm-eyeP[0])*[1, 1.15, .6], axis=-1), np.linalg.norm((pm-eyeP[1])*[1, 1.15, .6], axis=-1))
        soc = (smooth(.036, .012, de)*.86)[..., None]
        S[skin] = (S*(1-soc)+soc*np.array([.10, .045, .05]))[skin]
        # blood: mouth/chin/chest, both hands, and torn patches
        dm = np.linalg.norm((pm-mouth)*[1, .75, .7], axis=-1)
        drip = smooth(mouth[1]+.02, mouth[1]-.03, pm[..., 1])*smooth(.075, .01, np.abs(pm[..., 0]))*smooth(mouth[1]-.62, mouth[1]-.05, pm[..., 1])*(pm[..., 2] > 0)
        hand = smooth(.10, -.06, np.minimum(np.linalg.norm(pm-N[BI['fingaL']], axis=-1), np.linalg.norm(pm-N[BI['fingaR']], axis=-1))-.02)
        streak = fbm(pm*[90, 9, 60], 41)
        b = np.clip(smooth(.062, .012, dm)*1.0 + drip*1.0 + hand*.9, 0, 1.4)
        b = smooth(.34, .62, b*(.35+streak*1.1))
        gash = smooth(.655, .70, fbm(pm*11, 55)); raw = smooth(.70, .75, fbm(pm*11, 55))
        S = S*(1-gash[..., None]*.9)+gash[..., None]*.9*np.array([.20, .035, .03]); S[skin] = (S*(1-raw[..., None])+raw[..., None]*np.array([.07, .012, .015]))[skin]
        bc = np.array([.24, .022, .018])*(.1+1.7*n2*smooth(.2,.6,streak))[..., None]
        S = S*(1-b[..., None]*.94)+b[..., None]*.94*bc
        soil = smooth(.40, .66, n1); S[clo] = (S*(1-soil[..., None]*.6)+soil[..., None]*.6*S*np.array([.42, .36, .30]))[clo]
        A2 = A; A = S
        for s in ('hair',): x, y, w, h = SLOT[s]; A[y:y+h, x:x+w] = A2[y:y+h, x:x+w]*.9
        x, y, w, h = SLOT['eye']; e = Image.open(TX+'eye_ice.jpg').convert('RGB').resize((w, h)); e = np.asarray(e, np.float32)/255
        A[y:y+h, x:x+w] = np.clip(lum(e)[..., None]*.35+np.array([.55, .54, .46]), 0, 1)
        x, y, w, h = SLOT['teeth']; A[y:y+h, x:x+w] = np.array([.46, .36, .22])*(.6+.6*np.random.RandomState(4).rand(h, w, 1))
        x, y, w, h = SLOT['brow']; A[y:y+h, x:x+w] = A2[y:y+h, x:x+w]
    Image.fromarray(np.uint8(np.clip(A, 0, 1)*255)).save(f'{OUT}/{name}.jpg', quality=88)
    al.crop((568, 468, 1016, 988)).save(f'{OUT}/{name}_a.png', optimize=True)
    print(name, 'h=%.2f' % allpos[:, 1].max(), 'v', len(out), 'tris', [len(l)//3 for l in lods], flush=True)


C = dict(
    arun=dict(sex='male', age='young', skin=.42, cloth='male_casualsuit04', dye=((.42, .16, .13), None), shoes='shoes01', hair='short02'),
    salim=dict(sex='male', age='mid', skin=.52, fat=.45, cloth='male_casualsuit06', dye=((.62, .60, .52), (.23, .21, .19)), shoes='shoes03', hair='short01', brow='eyebrow004'),
    priya=dict(sex='female', age='young', skin=.36, cloth='female_casualsuit01', dye=((.50, .33, .10), (.13, .15, .24)), shoes='shoes02', hair='long01', brow='eyebrow002'),
    kamla=dict(sex='female', age='old', skin=.45, fat=.35, cloth='female_casualsuit02', dye=((.30, .13, .28), (.20, .17, .22)), shoes='shoes02', hair='ponytail01', haircol=(.42, .40, .38), brow='eyebrow003'),
    dadaji=dict(sex='male', age='old', skin=.48, cloth='male_casualsuit03', shoes='shoes03', hair='short04', haircol=(.55, .53, .50), brow='eyebrow004'),
    tte=dict(sex='male', age='mid', skin=.46, fat=.2, cloth='male_elegantsuit01', shoes='shoes03', hair='short01', brow='eyebrow003'),
    worker=dict(sex='male', age='mid', skin=.62, cloth='male_worksuit01', dye=((.20, .22, .27), (.20, .22, .27)), shoes='shoes01', hair='short04', brow='eyebrow001'),
    meera=dict(sex='female', age='child', skin=.40, cloth='female_sportsuit01', dye=((.62, .50, .16), None), shoes='shoes02', hair='braid01', brow='eyebrow002'),
)
os.makedirs(OUT, exist_ok=True)
for n, c in C.items():
    for z in (False, True):
        nm = n + ('_z' if z else '')
        if z and n == 'meera': continue
        if not ONLY or nm in ONLY: bake(nm, c, z)
if not ONLY or 'arms' in ONLY: bake('arms', dict(sex='male', age='young', skin=.42, arms=True), False)
