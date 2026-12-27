#!/usr/bin/env python3
"""fnaf2_exe.py - utilidades compartidas para leer FiveNightsatFreddys2.exe (reusa el cifrado de fnaf2_events.py)."""
import os, sys, struct, zlib, mmap, importlib.util

def load_events_module():
    here = os.path.dirname(os.path.abspath(__file__))
    for cand in (os.path.join(here, 'fnaf2_events.py'), os.path.join(here, '..', 'fnaf2_events.py'), 'fnaf2_events.py'):
        if os.path.exists(cand):
            spec = importlib.util.spec_from_file_location('fnaf2_events', cand)
            m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
            return m
    sys.exit('No encuentro fnaf2_events.py (ponlo junto a este script)')

def open_game(exe):
    ev = load_events_module()
    f = open(exe, 'rb')
    d = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    p = ev.find_pack(d)
    if p < 0:
        sys.exit('No encuentro el bloque PAMU en el exe')
    app = cp = ed = ''
    chunks = {}
    for cid, fl, pos, sz in ev.iter_chunks(d, p + 16, len(d)):
        if cid in (0x2224, 0x223B, 0x222E):
            pl = ev.read_chunk_payload(d, pos, fl, sz, cid)
            s = ev.utf16z(pl) if pl else ''
            if cid == 0x2224: app = s
            elif cid == 0x223B: cp = s
            else:
                ed = s
                ev.set_key(app, cp, ed)
        else:
            chunks.setdefault(cid, []).append((fl, pos, sz))
    return ev, d, chunks

def chunk_payload(ev, d, chunks, cid):
    out = []
    for fl, pos, sz in chunks.get(cid, []):
        out.append(ev.read_chunk_payload(d, pos, fl, sz, cid))
    return out
