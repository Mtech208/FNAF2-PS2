#!/usr/bin/env python3
"""
fnaf2_events.py - Vuelca frames, objetos y EVENTOS (logica real) de
FiveNightsatFreddys2.exe a texto legible.

Formato de eventos tomado del decomp (CEventProgram.load, CEventGroup.create,
CCnd/CAct.create, CParam.create, CExp.create). Los nombres de condiciones /
acciones / expresiones se sacan de los switch del propio decomp.

Uso:
  python3 fnaf2_events.py <exe> <decomp_dir> <salida_dir>
"""
import os, re, sys, struct, zlib, mmap, json

_CND_TBL = None
# ---------------------------------------------------------------- nombres
def _cases(text):
    out = {}
    for m in re.finditer(r'case\s+(\(int\)\s*ushort\.MaxValue|-?\d+)[^:\n]*:\s*\n?\s*\w+\s*=\s*\(\w+\)\s*new\s+(?:[\w.]+\.)?(\w+)\(\)', text):
        k = m.group(1)
        k = 65535 if 'ushort' in k else int(k)
        out[k] = m.group(2)
    return out

def load_names(decomp):
    def split(path, fn):
        t = open(os.path.join(decomp, path), encoding='utf-8', errors='ignore').read()
        i = t.index(fn)
        body = t[i:]
        j = body.find('default:')
        return _cases(body[:j]), _cases(body[j:])
    cnd_x, cnd_e = split('Conditions/CCnd.cs', 'public static CCnd create')
    act_x, act_e = split('Actions/CAct.cs', 'public static CAct create')
    exp_x, exp_e = split('Expressions/CExp.cs', 'public static CExp create')
    global _CND_TBL
    _CND_TBL = (cnd_x, cnd_e)
    return dict(cnd=_CND_TBL, act=(act_x, act_e), exp=(exp_x, exp_e))

SPECIAL_CND = {0xFFD60002: 'CND_CMPVAR(idx,expr)*'}

def lookup(tbl, code):
    if tbl is _CND_TBL and (code & 0xFFFFFFFF) in SPECIAL_CND:
        return SPECIAL_CND[code & 0xFFFFFFFF]
    exact, masked = tbl
    if code in exact:
        return exact[code]
    m = ((code & 0xFFFF0000) ^ 0x80000000) - 0x80000000
    if m in masked:
        return masked[m] + '#%d' % (code & 0xFFFF)
    return 'UNK_%08X' % (code & 0xFFFFFFFF)

# ---------------------------------------------------------------- chunks
# ---------------------------------------------------------------- crypto (port de CTFAK Decryption.cs)
BUILD = 288
MAGIC = 54
_table = None

def key_string(s):
    out = bytearray()
    for ch in s:
        c = ord(ch)
        if c & 0xFF: out.append(c & 0xFF)
        if (c >> 8) & 0xFF: out.append((c >> 8) & 0xFF)
    return bytes(out)

def make_key_combined(data):
    n = len(data)
    k = bytearray(data) + bytearray(256 - n)
    last = MAGIC; v = MAGIC
    for i in range(n + 1):
        v = ((v << 7) + (v >> 1)) & 0xFF
        k[i] ^= v
        last = (last + k[i] * ((v & 1) + 2)) & 0xFF
    k[n + 1] = last
    return bytes(k)

def init_table(mk):
    buf = list(range(256))
    rot = lambda x: ((x << 7) | (x >> 1)) & 0xFF
    accum = MAGIC; h = MAGIC; never_reset = True
    i2 = 0; key = 0
    for i in range(256):
        h = rot(h)
        if never_reset:
            accum = (accum + (2 if (h & 1) == 0 else 3)) & 0xFF
            accum = (accum * mk[key]) & 0xFF
        if h == mk[key]:
            h = rot(MAGIC); key = 0; never_reset = False
        i2 = (i2 + ((h ^ mk[key]) + buf[i])) & 0xFF
        buf[i2], buf[i] = buf[i], buf[i2]
        key = (key + 1) & 0xFF
    return buf

def set_key(name, copyright, editor):
    global _table
    kb = key_string(name or '') + key_string(copyright or '') + key_string(editor or '')
    _table = init_table(make_key_combined(kb))

def transform(chunk):
    t = list(_table); i = 0; i2 = 0
    out = bytearray(chunk)
    for j in range(len(out)):
        i = (i + 1) & 0xFF
        i2 = (i2 + t[i]) & 0xFF
        t[i2], t[i] = t[i], t[i2]
        out[j] ^= t[(t[i] + t[i2]) & 0xFF]
    return bytes(out)

def read_chunk_payload(d, pos, flags, size, cid=0):
    raw = bytes(d[pos:pos + size])
    if flags == 0:
        return raw
    if flags == 1:
        dsz, csz = struct.unpack_from('<II', raw, 0)
        return zlib.decompress(raw[8:8 + csz])
    if flags == 2:
        return transform(raw) if _table else None
    if flags == 3:
        if not _table:
            return None
        dsz = struct.unpack_from('<I', raw, 0)[0]
        rd = bytearray(raw[4:])
        if (cid & 1) == 1 and BUILD > 284:
            rd[0] ^= ((cid & 0xFF) ^ (cid >> 8)) & 0xFF
        rd = transform(bytes(rd))
        csz = struct.unpack_from('<I', rd, 0)[0]
        return zlib.decompress(rd[4:4 + csz])

def iter_chunks(d, start, end):
    q = start
    while q + 8 <= end:
        cid, fl, sz = struct.unpack_from('<HHi', d, q)
        yield cid, fl, q + 8, sz
        q += 8 + sz
        if cid == 0x7F7F:
            break

def find_pack(d):
    p = d.find(b'PAMU', 1 << 20)
    return p

# ---------------------------------------------------------------- objetos
OBJ_TYPES = {0: 'quickbackdrop', 1: 'backdrop', 2: 'active', 3: 'string',
             4: 'question', 5: 'score', 6: 'lives', 7: 'counter', 8: 'rtf',
             9: 'subapp', -1: 'system'}

def utf16z(b):
    s = b.decode('utf-16le', errors='ignore')
    return s.split('\x00')[0]

def parse_objects(d, pos, size):
    """0x2229: i32 count + objinfo; cada objinfo = sub-chunks hasta 0x7F7F"""
    objs = {}
    cnt = struct.unpack_from('<i', d, pos)[0]
    q = pos + 4
    for _ in range(cnt):
        handle = None; typ = None; name = ''
        while True:
            cid, fl, sz = struct.unpack_from('<HHi', d, q)
            p = q + 8
            q = p + sz
            if cid == 0x7F7F:
                break
            if cid == 0x4444:
                pl = read_chunk_payload(d, p, fl, sz, cid)
                if pl:
                    handle, typ = struct.unpack_from('<Hh', pl, 0)
            elif cid == 0x4445:
                pl = read_chunk_payload(d, p, fl, sz, cid)
                if pl:
                    name = utf16z(pl)
        if handle is not None:
            objs[handle] = dict(type=typ, name=name)
    return objs

# ---------------------------------------------------------------- eventos
class R:
    def __init__(s, b, o=0): s.b = b; s.o = o
    def i16(s): v = struct.unpack_from('<h', s.b, s.o)[0]; s.o += 2; return v
    def u16(s): v = struct.unpack_from('<H', s.b, s.o)[0]; s.o += 2; return v
    def i32(s): v = struct.unpack_from('<i', s.b, s.o)[0]; s.o += 4; return v
    def u8(s): v = s.b[s.o]; s.o += 1; return v

OBJS = {}

def parse_expr(b, names):
    """Devuelve lista de tokens (texto)"""
    r = R(b)
    toks = []
    while r.o < len(b):
        start = r.o
        code = r.i32()
        if code == 0:
            break
        size = r.i16()
        name = lookup(names['exp'], code)
        t = name
        rest = b[r.o:start + size]
        if code == 65535 and len(rest) >= 4:
            t = str(struct.unpack_from('<i', rest, 0)[0])
        elif code == 1572863 and len(rest) >= 8:
            t = repr(struct.unpack_from('<d', rest, 0)[0])
        elif code == 262143:
            t = repr(utf16z(rest))
        else:
            tp = code & 0xFFFF
            if (tp >= 2 and tp < 0x8000) or tp == 0xFFF9:
                if len(rest) >= 4:
                    oi, oil = struct.unpack_from('<hh', rest, 0)
                    ob = OBJS.get(oi & 0x7FFF)
                    if name.startswith('UNK_'):
                        name = 'EXT%d.exp%d' % (code & 0xFFFF, (code >> 16) & 0xFFFF)
                    t = '%s[%s' % (name, ob['name'] if ob else 'oi%d' % oi)
                    if len(rest) >= 6:
                        t += ',n=%d' % struct.unpack_from('<h', rest, 4)[0]
                    t += ']'
        toks.append(t)
        r.o = start + size
    return toks

CMP = {0: '==', 1: '!=', 2: '<=', 3: '<', 4: '>=', 5: '>'}

def parse_param(b, names, o):
    r = R(b, o)
    size = r.i16(); code = r.i16()
    body = b[o + 4:o + size]
    d = dict(code=code)
    br = R(body)
    try:
        if code == 1:
            d['oiList'], d['oi'], d['type'] = br.i16(), br.i16(), br.i16()
            ob = OBJS.get(d['oi'] & 0x7FFF)
            if ob: d['obj'] = ob['name']
        elif code in (3, 4, 10, 11, 12, 17, 26, 31, 32, 37, 43, 49, 50, 57, 58, 60, 61):
            d['v'] = br.i16()
        elif code in (5, 25, 29, 34, 48, 56):
            d['v'] = br.i32()
        elif code == 2:
            d['ms'] = br.i32(); d['loops'] = br.i32()
        elif code == 13:
            d['every_ms'] = br.i32()
        elif code in (6, 7, 35, 36):
            d['snd'] = br.i16(); d['flags'] = br.i16()
        elif code in (15, 22, 23, 27, 28, 45, 46, 52, 53, 54, 59, 62):
            cmpv = br.i16()
            d['cmp'] = CMP.get(cmpv, cmpv)
            d['expr'] = ' '.join(parse_expr(body[2:], names))
        elif code == 38:
            d['grpFlags'], d['grpId'] = br.i16(), br.i16()
        elif code == 39:
            br.o += 4; d['id'] = br.i16()
        elif code in (40, 41, 63):
            d['s'] = utf16z(body)
        elif code in (47, 51):
            d['v'] = [br.i16(), br.i16()]
        elif code == 42:
            d['ms'] = br.i32(); d['loops'] = br.i32(); d['cmp'] = CMP.get(br.i16())
        elif code in (14, 44):
            d['key'] = br.i16()
        elif code in (9, 16, 18, 21):
            vals = [br.i16() for _ in range(6)]
            d['pos'] = dict(parent=vals[0], flags=vals[1], x=vals[2], y=vals[3])
            pb = OBJS.get(vals[0] & 0x7FFF)
            if pb: d['pos']['parent_name'] = pb['name']
            if code in (9, 21):
                br.o = 20
                d['create_oi'] = struct.unpack_from('<h', body, 22)[0] if len(body) >= 24 else None
        elif code == 19:
            d['zone'] = [br.i16() for _ in range(4)]
        else:
            d['raw'] = body.hex()
    except Exception as e:
        d['err'] = str(e); d['raw'] = body.hex()
    return d, o + size

def parse_event(b, o, names, kind):
    r = R(b, o)
    size = r.i16()
    code = r.i32()
    oi = r.i16(); oil = r.i16()
    fl = r.u8(); fl2 = r.u8(); npar = r.u8(); deft = r.u8()
    if kind == 'cnd':
        r.i16()  # identifier
    name = lookup(names['cnd' if kind == 'cnd' else 'act'], code)
    params = []
    po = r.o
    for _ in range(npar):
        p, po = parse_param(b, names, po)
        params.append(p)
    return dict(name=name, code=code, oi=oi, oiList=oil, flags=fl, neg=bool(fl2 & 1), params=params), o + size

def parse_events(b, names):
    q = 0
    groups = []
    while q + 4 <= len(b):
        tag = b[q:q + 4]; q += 4
        if tag == b'ER>>':
            q += 6          # maxObjects, maxOi, nPlayers
            q += 34         # 17 contadores de condiciones
            nq = struct.unpack_from('<h', b, q)[0]; q += 2
            q += 4 * nq
        elif tag == b'ERes':
            q += 4          # tamano (formato PC: sin nEvents)
        elif tag == b'ERev':
            size = struct.unpack_from('<i', b, q)[0]; q += 4
            end = q + size
            while q < end:
                gsz = struct.unpack_from('<h', b, q)[0]
                ncond, nact = b[q + 2], b[q + 3]
                flags = struct.unpack_from('<H', b, q + 4)[0]
                ident = struct.unpack_from('<H', b, q + 10)[0]
                o = q + 16
                conds, acts = [], []
                for _ in range(ncond):
                    e, o = parse_event(b, o, names, 'cnd'); conds.append(e)
                for _ in range(nact):
                    e, o = parse_event(b, o, names, 'act'); acts.append(e)
                if o - q != abs(gsz):
                    print('  AVISO: grupo size mismatch', o - q, abs(gsz))
                groups.append(dict(flags=flags, ident=ident, conds=conds, acts=acts))
                q += abs(gsz)
        elif tag == b'<<ER':
            break
        else:
            break
    return groups

# ---------------------------------------------------------------- main
def main():
    exe, decomp, out = sys.argv[1:4]
    os.makedirs(out, exist_ok=True)
    f = open(exe, 'rb')
    d = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    names = load_names(decomp)
    print('nombres: cnd', len(names['cnd'][0]), len(names['cnd'][1]),
          'act', len(names['act'][0]), len(names['act'][1]),
          'exp', len(names['exp'][0]), len(names['exp'][1]))
    p = find_pack(d)
    q = p + 16
    objs = {}
    frames = []
    app_name = copyright = editor = ''
    for cid, fl, pos, sz in iter_chunks(d, q, len(d)):
        if cid in (0x2224, 0x223B, 0x222E):
            pl = read_chunk_payload(d, pos, fl, sz, cid)
            s = utf16z(pl) if pl else ''
            if cid == 0x2224: app_name = s
            elif cid == 0x223B: copyright = s
            else:
                editor = s
                set_key(app_name, copyright, editor)
                print('clave fijada con:', repr(app_name), repr(copyright), repr(editor))
        elif cid == 0x2229:
            objs = parse_objects(d, pos, sz)
        elif cid == 0x3333:
            fr = dict(name='', events=None)
            for c2, f2, p2, s2 in iter_chunks(d, pos, pos + sz):
                if c2 not in (0x3335, 0x333D):
                    continue
                pl = read_chunk_payload(d, p2, f2, s2, c2)
                if c2 == 0x3335 and pl:
                    fr['name'] = utf16z(pl)
                elif c2 == 0x333D and pl:
                    fr['events'] = pl
            frames.append(fr)
    OBJS.update(objs)
    print('objetos:', len(objs), 'frames:', len(frames))
    json.dump({str(k): v for k, v in objs.items()}, open(os.path.join(out, 'objects.json'), 'w'), indent=1)

    def oname(oi):
        o = objs.get(oi & 0x7FFF)
        return ('%s' % o['name']) if o else 'oi%d' % oi

    for i, fr in enumerate(frames):
        if not fr['events']:
            continue
        groups = parse_events(fr['events'], names)
        fn = os.path.join(out, 'frame_%02d.txt' % i)
        with open(fn, 'w', encoding='utf-8') as w:
            w.write('# Frame %d "%s"  (%d grupos)\n\n' % (i, fr['name'], len(groups)))
            for gi, g in enumerate(groups):
                w.write('== grupo %d flags=0x%04X\n' % (gi, g['flags']))
                for c in g['conds']:
                    w.write('  IF %s%s [%s] %s\n' % ('NOT ' if c['neg'] else '', c['name'],
                            oname(c['oi']) if (c['code'] & 0xFFFF) < 0x8000 else '-',
                            json.dumps(c['params'], ensure_ascii=False)))
                for a in g['acts']:
                    w.write('    DO %s [%s] %s\n' % (a['name'], oname(a['oi']) if (a['code'] & 0xFFFF) < 0x8000 else '-',
                            json.dumps(a['params'], ensure_ascii=False)))
                w.write('\n')
        print('frame', i, fr['name'], len(groups), 'grupos')

if __name__ == '__main__':
    main()
