#!/usr/bin/env python3
"""
fnaf2_layout.py - Posiciones (x, y, capa) de todos los objetos colocados en cada frame del .exe.
Sirve para colocar EXACTAMENTE el HUD (danger 1/2, barras, textos, botones) como el original.

Uso: python3 tools/fnaf2_layout.py FiveNightsatFreddys2.exe decomp salida_dir
Genera layout_frame_NN.txt. NO PROBADO contra el .exe real: el chunk de instancias es 0x3338
(20 bytes por instancia: handle, objectInfo, x, y, parentType, parentHandle, layer, reserved).
"""
import os, sys, struct, mmap
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fnaf2_events as fe

def main():
    exe, decomp, out = sys.argv[1:4]
    os.makedirs(out, exist_ok=True)
    f = open(exe, 'rb'); d = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    fe.load_names(decomp)
    p = fe.find_pack(d); q = p + 16
    objs = {}; app = cp = ed = ''; fi = 0
    for cid, fl, pos, sz in fe.iter_chunks(d, q, len(d)):
        if cid in (0x2224, 0x223B, 0x222E):
            pl = fe.read_chunk_payload(d, pos, fl, sz, cid)
            s = fe.utf16z(pl) if pl else ''
            if cid == 0x2224: app = s
            elif cid == 0x223B: cp = s
            else: ed = s; fe.set_key(app, cp, ed)
        elif cid == 0x2229:
            objs = fe.parse_objects(d, pos, sz)
        elif cid == 0x3333:
            name = ''; inst = None; hdr = None
            for c2, f2, p2, s2 in fe.iter_chunks(d, pos, pos + sz):
                pl = fe.read_chunk_payload(d, p2, f2, s2, c2)
                if pl is None: continue
                if c2 == 0x3335: name = fe.utf16z(pl)
                elif c2 == 0x3334 and len(pl) >= 8: hdr = struct.unpack_from('<ii', pl, 0)
                elif c2 == 0x3338: inst = pl
            if inst:
                n = struct.unpack_from('<i', inst, 0)[0]
                with open(os.path.join(out, 'layout_frame_%02d.txt' % fi), 'w', encoding='utf-8') as w:
                    w.write('# Frame %d "%s"  tamano=%s  instancias=%d\n' % (fi, name, hdr, n))
                    w.write('# handle  x  y  capa  nombre\n')
                    for k in range(n):
                        h, info, x, y, pt, ph, layer, res = struct.unpack_from('<HHiiHHHH', inst, 4 + k * 20)
                        o = objs.get(info) or objs.get(h) or {}
                        w.write('%5d %6d %6d  L%d  %s\n' % (info, x, y, layer, o.get('name', '?')))
                print('frame', fi, name, n, 'instancias')
            fi += 1

if __name__ == '__main__':
    main()
