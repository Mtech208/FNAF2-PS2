#!/usr/bin/env python3
"""
fnaf2_anims.py - saca del .exe, para cada objeto 'active', sus animaciones y los handles de imagen de cada
fotograma. Con eso se corrigen los sprites que no coinciden (por ejemplo CAM 05 con Toy Chica) en vez de adivinar ids.

  python3 tools/fnaf2_anims.py FiveNightsatFreddys2.exe  out/  [--offset N]

Escribe out/animations.csv (objeto, animacion, direccion, fotogramas) y include/anim_map_generated.h con
F2_TEX_* para los casos que el port necesita. 'handle' = numero de imagen del banco; el id de textura del port suele
ser el mismo o con un desplazamiento fijo: el script lo comprueba contra ids que el port ya usa (anclas) y lo imprime.
"""
import os, sys, struct, argparse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fnaf2_exe import open_game

def read_object_infos(ev, d, chunks):
    """0x2229 = banco de objetos: cada objeto = subchunks 0x4444 (cabecera), 0x4445 (nombre), 0x4446 (propiedades)"""
    out = {}
    for fl, pos, sz in chunks.get(0x2229, []):
        cnt = struct.unpack_from('<i', d, pos)[0]
        q = pos + 4
        for _ in range(cnt):
            handle = typ = None; name = ''; props = None
            while True:
                cid, f2, s2 = struct.unpack_from('<HHi', d, q); p = q + 8; q = p + s2
                if cid == 0x7F7F: break
                pl = ev.read_chunk_payload(d, p, f2, s2, cid)
                if cid == 0x4444 and pl: handle, typ = struct.unpack_from('<Hh', pl, 0)
                elif cid == 0x4445 and pl: name = ev.utf16z(pl)
                elif cid == 0x4446: props = pl
            if handle is not None: out[handle] = dict(type=typ, name=name, props=props)
    return out

def read_animations(props):
    """ObjectCommon -> {anim_index: {direction: [handles]}}  (offsets relativos al inicio del bloque)"""
    if not props or len(props) < 12: return None
    anim_off = struct.unpack_from('<h', props, 4)[0]
    if anim_off <= 0 or anim_off >= len(props): return None
    base = anim_off
    size, count = struct.unpack_from('<hh', props, base)
    offs = struct.unpack_from('<%dh' % count, props, base + 4)
    anims = {}
    for ai, ao in enumerate(offs):
        if ao == 0: continue
        abase = base + ao
        if abase + 64 > len(props): continue
        dir_offs = struct.unpack_from('<32h', props, abase)
        dirs = {}
        for di, dof in enumerate(dir_offs):
            if dof == 0: continue
            dbase = abase + dof
            if dbase + 8 > len(props): continue
            minsp, maxsp, rep, back, nfr = struct.unpack_from('<BBhhh', props, dbase)
            if nfr < 0 or dbase + 8 + nfr * 2 > len(props): continue
            dirs[di] = list(struct.unpack_from('<%dH' % nfr, props, dbase + 8))
        if dirs: anims[ai] = dirs
    return anims

# (macro, objeto, animacion): lo que el port necesita y hoy adivina
WANTED = [
    ('F2_TEX_CAM5_TOY_CHICA',        'Active 16', 52),
    ('F2_TEX_MUSIC_WARNING',         'danger 1',   0),
    ('F2_TEX_MUSIC_WARNING_URGENT',  'danger 1',  12),
]
# anclas: (objeto, animacion, id que el port YA usa para ese fotograma)
ANCHORS = [('Active 16', 13, 38), ('Active 16', 14, 39), ('Active 16', 15, 32), ('Active 16', 16, 33),
           ('Active 16', 60, 198), ('Active 16', 68, 206), ('Active 16', 100, 379), ('Active 16', 49, 442)]

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('exe'); ap.add_argument('outdir'); ap.add_argument('--offset', type=int)
    ap.add_argument('--header', default='include/anim_map_generated.h')
    a = ap.parse_args()
    ev, d, chunks = open_game(a.exe)
    objs = read_object_infos(ev, d, chunks)
    print('objetos:', len(objs))
    table = {}
    os.makedirs(a.outdir, exist_ok=True)
    with open(os.path.join(a.outdir, 'animations.csv'), 'w', encoding='utf-8') as f:
        f.write('objeto,tipo,animacion,direccion,fotogramas\n')
        for h, o in sorted(objs.items()):
            if o['type'] != 2: continue
            an = read_animations(o['props'])
            if not an: continue
            table[o['name']] = an
            for ai, dirs in sorted(an.items()):
                for di, fr in sorted(dirs.items()):
                    f.write('%s,%d,%d,%d,%s\n' % (o['name'], o['type'], ai, di, ' '.join(map(str, fr))))
    print('objetos activos con animaciones leidas:', len(table))
    if not table:
        print('No se pudo leer ninguna animacion: el formato de ObjectCommon difiere. Bytes de un objeto activo:')
        for h, o in objs.items():
            if o['type'] == 2 and o['props']: print(o['name'], o['props'][:96].hex()); break
        sys.exit(1)
    def first(obj, ai):
        dirs = table.get(obj, {}).get(ai)
        if not dirs: return None
        fr = dirs[min(dirs)]
        return fr[0] if fr else None
    offs = {}
    for obj, ai, port_id in ANCHORS:
        hnd = first(obj, ai)
        if hnd is not None: offs[port_id - hnd] = offs.get(port_id - hnd, 0) + 1
        print('ancla %-10s anim %3d: handle %s  id del port %d' % (obj, ai, hnd, port_id))
    off = a.offset if a.offset is not None else (max(offs, key=offs.get) if offs else 0)
    print('desplazamiento handle->id elegido: %+d  (votos: %s)' % (off, offs))
    with open(a.header, 'w', encoding='utf-8') as f:
        f.write('/* generado por tools/fnaf2_anims.py (handle de imagen %+d) */\n' % off)
        for macro, obj, ai in WANTED:
            hnd = first(obj, ai)
            if hnd is None: f.write('/* %s: %s anim %d no encontrado */\n' % (macro, obj, ai)); print('  falta', macro); continue
            f.write('#define %s %d\n' % (macro, hnd + off)); print('  %s = %d' % (macro, hnd + off))
    print('escrito', a.header)

if __name__ == '__main__':
    main()
