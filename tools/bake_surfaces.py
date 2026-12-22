#!/usr/bin/env python3
"""Surface layers (assets/tex/*.jpg) and the sign/decal sheet (assets/tex/decals.png + src/game/decals.inc).
usage: bake_surfaces.py WORKDIR"""
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy import ndimage
W = sys.argv[1]; ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); OUT = ROOT + '/assets/tex'
os.makedirs(OUT, exist_ok=True); R = np.random.RandomState(11); N = 1024


def tile(a, b=160):
    """cross-fade opposite edges so the photo repeats"""
    for ax in (0, 1):
        a = np.moveaxis(a, ax, 0); n = len(a) - b; w = np.linspace(0, 1, b)[:, None, None]; w = w*w*(3-2*w)
        o = a[:n].copy(); o[:b] = a[:b]*w + a[n:n+b]*(1-w); a = np.moveaxis(o, 0, ax)
    return a


def scan(f, gain=1.0):
    im = Image.open(f'{W}/tex/{f}.png').convert('RGB'); s = min(im.size)
    im = im.crop(((im.width-s)//2, 0, (im.width+s)//2, s)).resize((N+160, N+160), Image.LANCZOS)
    a = np.asarray(im, np.float32)
    low = ndimage.gaussian_filter(a, (260, 260, 0)); a = a - .8*(low-low.mean((0, 1)))     # flatten lighting drift
    return np.clip(tile(a)*gain, 0, 255)


def noise(sx, sy, seed=0):
    r = np.random.RandomState(seed).rand(N, N); a = ndimage.gaussian_filter(r, (sy, sx), mode='wrap'); return (a-a.mean())/a.std()


def col(c, v): return np.clip(np.array(c, np.float32)[None, None]*v[..., None], 0, 255)


ply = col((128, 92, 58), 1+.10*noise(1.2, 60, 1)+.07*noise(5, 160, 2)+.02*noise(.6, .6, 3))
yy, xx = np.mgrid[0:N, 0:N]
weave = np.sin(xx*np.pi/4)*np.where((yy//8) % 2, 1, -1)*.12+np.sin(yy*np.pi/4)*.12
jute = col((138, 112, 72), 1+weave+.08*noise(1, 9, 4)+.10*noise(30, 30, 5))
plain = col((200, 200, 200), 1+.012*noise(.7, .7, 6)+.02*noise(14, 14, 7)-.05*np.clip(noise(3, .5, 8)-2.2, 0, 1))
field = col((58, 62, 36), 1+.35*noise(1.2, 1.2, 9)+.25*noise(7, 7, 10)+.2*noise(40, 40, 12))
for i, (n, a) in enumerate([('rexine', scan('rexine', .8)), ('panel', scan('panel', .92)), ('floor', scan('floor', .8)), ('steel', scan('steel', .85)),
                            ('bluepaint', scan('bluepaint')), ('concrete', scan('concrete')), ('gravel', scan('gravel')), ('curtain', scan('curtain')),
                            ('ply', ply), ('jute', jute), ('plain', plain), ('field', field)]):
    Image.fromarray(np.uint8(np.clip(a, 0, 255))).save(f'{OUT}/{i:02d}_{n}.jpg', quality=84)

# ---- signs ----
G = W + '/gf/ofl/'; B = G+'barlowcondensed/BarlowCondensed-'; HI = G+'notosansdevanagari/NotoSansDevanagari[wdth,wght].ttf'; HAND = G+'caveat/Caveat[wght].ttf'
S = Image.new('RGBA', (2048, 1024), (0, 0, 0, 0)); D = ImageDraw.Draw(S); rects = []
cx = cy = rowh = 0


def slot(name, w, h):
    global cx, cy, rowh
    if cx+w > 2048: cx = 0; cy += rowh+4; rowh = 0
    assert cy+h <= 1024, name
    r = (cx, cy, w, h); rects.append((name, r)); cx += w+4; rowh = max(rowh, h); return r


def font(sz, f='SemiBold', wt=600):
    if f in ('hi', 'hand'):
        k = ImageFont.truetype(HI if f == 'hi' else HAND, sz)
        k.set_variation_by_axes([100, wt] if f == 'hi' else [wt]); return k
    return ImageFont.truetype(B+f+'.ttf', sz)


def hindi(im, t, sz, cx, cy, c):
    """shape with harfbuzz (matras and conjuncts are wrong otherwise), rasterise with freetype"""
    import uharfbuzz as hb, freetype as ft
    face = ft.Face(HI); face.set_var_design_coords([650, 100] if [a.tag for a in face.get_variation_info().axes][0] == 'wght' else [100, 650]); face.set_pixel_sizes(0, sz)
    hf = hb.Font(hb.Face(hb.Blob.from_file_path(HI))); hf.scale = (sz*64, sz*64); hf.set_variations({'wdth': 100, 'wght': 650})
    buf = hb.Buffer(); buf.add_str(t); buf.guess_segment_properties(); hb.shape(hf, buf)
    x = cx - sum(p.x_advance for p in buf.glyph_positions)/128
    for g, p in zip(buf.glyph_infos, buf.glyph_positions):
        face.load_glyph(g.codepoint, ft.FT_LOAD_RENDER | ft.FT_LOAD_NO_HINTING); b = face.glyph.bitmap
        if b.width:
            m = Image.fromarray(np.array(b.buffer, np.uint8).reshape(b.rows, b.pitch)[:, :b.width])
            im.paste(Image.new('RGBA', m.size, c), (int(x+p.x_offset/64+face.glyph.bitmap_left), int(cy+sz*.30-p.y_offset/64-face.glyph.bitmap_top)), m)
        x += p.x_advance/64


def sign(name, w, h, bg, lines, border=None, worn=.25, frame=2):
    im = Image.new('RGBA', (w, h), bg); d = ImageDraw.Draw(im)
    if border: d.rectangle((frame, frame, w-1-frame, h-1-frame), outline=border, width=max(2, h//60))
    for t, sz, y, c, f in lines:
        if f == 'hi': hindi(im, t, sz, w/2, y, c); continue
        d.text((w/2, y), t, font=font(sz, f), fill=c, anchor='mm')
    a = np.asarray(im, np.float32).copy(); r = np.random.RandomState(len(name)*7)
    g = ndimage.gaussian_filter(r.rand(h, w), 1.1); g = (g-g.mean())/g.std(); g2 = ndimage.gaussian_filter(r.rand(h, w), 14); g2 = (g2-g2.mean())/g2.std()
    a[..., :3] *= np.clip(1-worn*.35*np.clip(g-1, 0, 2)-worn*.3*np.clip(g2, 0, 2), .2, 1)[..., None]
    x, y, _, _ = slot(name, w, h); S.paste(Image.fromarray(np.uint8(np.clip(a, 0, 255)), 'RGBA'), (x, y))


YEL, BLK, BLU, WHT, RED = (226, 176, 30, 255), (22, 20, 18, 255), (24, 48, 96, 255), (226, 222, 208, 255), (150, 24, 20, 255)
for c in ('GS', 'S4', 'S3', 'S2', 'PC', 'B1', 'ENG'): sign('COACH_'+c, 150, 100, YEL, [(c, 88, 48, BLK, 'Bold')], BLK)
sign('CHAIN', 330, 104, RED, [('गाड़ी रोकने के लिए ज़ंजीर खींचिए', 23, 28, WHT, 'hi'), ('TO STOP TRAIN PULL CHAIN', 28, 58, WHT, 'SemiBold'), ('Penalty for improper use Rs. 1000', 18, 85, WHT, 'Medium')], WHT)
sign('TOILET', 200, 104, BLU, [('शौचालय', 38, 36, WHT, 'hi'), ('TOILET', 36, 78, WHT, 'SemiBold')], WHT)
for b in range(8):
    n = b*8+1; sign(f'BAY{b}', 236, 52, WHT, [(f'{n}  {n+3}   {n+1}  {n+4}   {n+2}  {n+5}', 27, 26, BLU, 'SemiBold')], BLU, .4)
sign('ASHAPUR', 760, 236, YEL, [('आशापुर जं.', 70, 60, BLK, 'hi'), ('ASHAPUR JN', 84, 142, BLK, 'Bold'), ('MSL 219 m    PF 1', 26, 206, BLK, 'Medium')], BLK, .5)
sign('RANIPUR', 760, 236, YEL, [('रानीपुर', 70, 60, BLK, 'hi'), ('RANIPUR', 84, 142, BLK, 'Bold'), ('MSL 241 m    PF 3', 26, 206, BLK, 'Medium')], BLK, .5)
sign('TICKETS', 440, 110, BLU, [('टिकट घर', 40, 34, WHT, 'hi'), ('CURRENT BOOKING', 38, 80, WHT, 'SemiBold')], WHT)
sign('BIO', 230, 170, (232, 226, 200, 255), [('HANDLE WITH CARE', 24, 24, RED, 'Bold'), ('BIOLOGICAL SAMPLE', 28, 58, BLK, 'Bold'), ('KEEP UPRIGHT  2-8 C', 22, 88, BLK, 'Medium'), ('Consignee: Ashapur Dist. Hospital', 16, 118, BLK, 'Medium'), ('LOT 07 / 12 vials', 18, 144, BLK, 'Medium')], RED)
sign('ROUTE', 330, 300, WHT, [('14033 NIGHT MAIL', 34, 28, BLU, 'Bold'), ('RANIPUR          22:10', 25, 74, BLK, 'Medium'), ('KALI NADI          23:02', 25, 108, BLK, 'Medium'), ('MOTIGARH          23:46', 25, 142, BLK, 'Medium'), ('SURAJ TAL          00:31', 25, 176, BLK, 'Medium'), ('ASHAPUR JN          01:15', 25, 210, BLK, 'SemiBold'), ('Next train on this line: never', 13, 288, (120, 116, 104, 255), 'Medium')], BLU, .6)
sign('LEAN', 300, 60, WHT, [('DO NOT LEAN OUT OF THE WINDOW', 24, 30, RED, 'SemiBold')], RED, .6)
sign('MISSING', 200, 270, (214, 204, 176, 255), [('MISSING', 46, 34, BLK, 'Bold'), ('Seat 13. Coach S2.', 20, 196, BLK, 'Medium'), ('Last seen boarding', 18, 218, BLK, 'Medium'), ('this same train, 1994', 18, 238, BLK, 'Medium')], None, .8)
x, y, w, h = rects[-1][1]; D = ImageDraw.Draw(S); D.rectangle((x+50, y+62, x+150, y+176), fill=(70, 66, 58, 255)); D.ellipse((x+76, y+78, x+124, y+136), fill=(34, 32, 28, 255)); D.pieslice((x+58, y+138, x+142, y+216), 180, 360, fill=(34, 32, 28, 255)); D.rectangle((x+40, y+177, x+160, y+186), fill=(200, 190, 164, 255))
sign('PAPER', 300, 270, (206, 200, 184, 255), [('THE RANIPUR TIMES', 34, 24, BLK, 'Bold'), ('DISTRICT LAB SHUT AFTER', 25, 62, BLK, 'Bold'), ('"MINOR" COLD-ROOM FAULT', 25, 88, BLK, 'Bold')] + [(s, 13, 116+i*17, (70, 66, 58, 255), 'Medium') for i, s in enumerate(['Officials said remaining stock will be moved', 'by the night mail to Ashapur. Two porters who', 'handled the crates have not reported to work.', 'The health officer called it "a fever, nothing', 'more" and asked residents to keep pets indoors.', '', 'Weather: fog after midnight. Moonrise 23:40.', 'Lost: one brass hand-bell, pantry car. Reward.'])], None, .7)
x, y, w, h = slot('SCRAWL', 420, 130); t = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(t); d.text((w/2, 40), "they hear the phone", font=font(58, 'hand', 700), fill=(96, 14, 10, 235), anchor='mm'); d.text((w/2, 96), 'stay low', font=font(52, 'hand', 700), fill=(96, 14, 10, 235), anchor='mm'); S.paste(t.rotate(2), (x, y))
x, y, w, h = slot('DEVNOTE', 260, 110); t = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(t); d.text((w/2, 34), 'Ravi + Sunita 1987', font=font(36, 'hand', 500), fill=(40, 44, 70, 220), anchor='mm'); d.text((w/2, 78), 'ring the bell 7 times', font=font(30, 'hand', 500), fill=(40, 44, 70, 200), anchor='mm'); S.paste(t, (x, y))
bl = np.asarray(Image.open(W+'/tex/blood.png').convert('RGB'), np.float32)/255


def blood(name, box, w, h, blur=0, rot=0):
    im = Image.fromarray(np.uint8(bl*255)).crop(box).rotate(rot, fillcolor=(255, 255, 255)).resize((w, h), Image.LANCZOS)
    if blur: im = im.filter(ImageFilter.GaussianBlur(blur))
    a = np.asarray(im, np.float32)/255; al = np.clip((1-a[..., 1])*1.35-.08, 0, 1)
    e = np.minimum.outer(np.minimum(np.arange(h), np.arange(h)[::-1]), np.full(w, 1e9)); e = np.minimum(e, np.minimum(np.arange(w), np.arange(w)[::-1])); al *= np.clip(e/12, 0, 1)
    rgb = np.clip(a*np.array([.42, .10, .09]), 0, 1); x, y, _, _ = slot(name, w, h)
    S.paste(Image.fromarray(np.uint8(np.dstack([rgb, al])*255), 'RGBA'), (x, y))


blood('HAND', (200, 60, 1330, 980), 256, 208); blood('SPLAT', (640, 260, 1400, 900), 256, 216, 0, 40)
f = (ndimage.gaussian_filter(R.rand(256, 256), 9)-.5)*60; yy, xx = np.mgrid[0:256, 0:256]; r = np.hypot(xx-128, yy-128)/128
al = np.clip((.74+f*.28-r)*7, 0, 1)*np.clip((1-r)*9, 0, 1)*.93; v = .8+.4*ndimage.gaussian_filter(R.rand(256, 256), 2); x, y, _, _ = slot('POOL', 256, 256)
S.paste(Image.fromarray(np.uint8(np.clip(np.dstack([v*.15, v*.014, v*.012, al]), 0, 1)*255), 'RGBA'), (x, y))
x, y, _, _ = slot('BLOB', 128, 128); yy, xx = np.mgrid[0:128, 0:128]; r = np.hypot(xx-63.5, yy-63.5)/64; al = np.clip(1-r, 0, 1)**1.6
S.paste(Image.fromarray(np.uint8(np.dstack([0*r, 0*r, 0*r, al*.8])*255), 'RGBA'), (x, y))
x, y, _, _ = slot('TREE', 250, 250); t = np.zeros((250, 250)); r = np.random.RandomState(5)
yy, xx = np.mgrid[0:250, 0:250]
for i in range(150):
    a = r.rand()*6.28; q = r.rand()**.5; px, py, s = 125+np.cos(a)*q*88, 100+np.sin(a)*q*72, 7+r.rand()*14
    t = np.maximum(t, ((xx-px)**2+(yy-py)**2 < s*s*(.6+.8*r.rand(250, 250)))*1.0)
t = np.maximum(t, (np.abs(xx-125-(yy-150)*.05) < 5+(yy-150)*.03)*(yy > 110)*1.0); t = ndimage.gaussian_filter(t, .7)
sh = .5+.5*ndimage.gaussian_filter(r.rand(250, 250), 1.2); S.paste(Image.fromarray(np.uint8(np.clip(np.dstack([sh*.16, sh*.19, sh*.12, t]), 0, 1)*255), 'RGBA'), (x, y))
S.save(OUT+'/decals.png', optimize=True)
with open(ROOT+'/src/game/decals.inc', 'w') as f:
    f.write('// generated by tools/bake_surfaces.py - x, y, w, h in the 2048x1024 sheet\n')
    for n, r in rects: f.write('DECAL(%s, %d, %d, %d, %d)\n' % (n, *r))
print(len(rects), cy+rowh)
