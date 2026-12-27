#!/usr/bin/env python3
"""
fnaf2_sounds.py - saca del .exe el banco de sonidos del original y lo deja con los NUMEROS que usa el
volcado de eventos (snd 0 = zumbido de linterna, snd 62 = grito...), para que el port suene igual.

  python3 tools/fnaf2_sounds.py FiveNightsatFreddys2.exe  assets_ps2/snd  [--sfx-dir assets_ps2/sfx] [--inc include/snd_map_generated.inc]

Escribe:
  assets_ps2/snd/snd_<N>.wav   cada sonido, PCM 16 bit (el port lo busca ahi primero; ya no hace falta tabla)
  assets_ps2/snd/sounds.csv    numero, nombre original, frecuencia, canales, bits, duracion, tamano
  (con --sfx-dir) include/snd_map_generated.inc   equivalencia snd->sfx_N por DURACION, por si prefieres
                                                  seguir usando los sfx_N ya convertidos
Si el formato del banco no se reconoce, imprime un volcado hexadecimal: mandalo y se ajusta el lector.
"""
import os, sys, struct, zlib, wave, argparse, io
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fnaf2_exe import open_game, chunk_payload

def wav_info(b):
    """(fmt_tag, channels, rate, bits, data_offset, data_len) o None"""
    if len(b) < 44 or b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        return None
    off = 12; fmt = None
    while off + 8 <= len(b):
        cid = b[off:off+4]; sz = struct.unpack_from('<I', b, off+4)[0]
        if cid == b'fmt ' and sz >= 16:
            fmt = struct.unpack_from('<HHIIHH', b, off+8)
        elif cid == b'data':
            if fmt is None: return None
            return fmt[0], fmt[1], fmt[2], fmt[5], off + 8, min(sz, len(b) - off - 8)
        off += 8 + sz + (sz & 1)
    return None

def to_pcm16(b):
    info = wav_info(b)
    if not info: return None
    tag, ch, rate, bits, o, n = info
    data = b[o:o+n]
    if tag == 1 and bits == 16:
        return b
    if tag == 1 and bits == 8:
        data = b''.join(struct.pack('<h', (x - 128) << 8) for x in data); bits = 16
    else:
        return None                     # ADPCM u otros: se avisa fuera
    out = io.BytesIO(); w = wave.open(out, 'wb'); w.setnchannels(ch); w.setsampwidth(2); w.setframerate(rate)
    w.writeframes(data); w.close(); return out.getvalue()

def try_item(buf, p):
    """Prueba los formatos conocidos de item del banco (CTFAK SoundItem). Devuelve (handle,name,wav,nextpos) o None."""
    if p + 28 > len(buf): return None
    handle, checksum, refs, dsz, flags, reserved, nlen = struct.unpack_from('<iiiiIii', buf, p)
    q = p + 28
    if not (0 <= nlen < 600 and 0 < dsz < 200 * 1024 * 1024): return None
    # variante comprimida (flags sin bit 0x20): size + zlib(nombre + wav)
    for compressed in ((flags & 0x20) == 0, (flags & 0x20) != 0):
        if compressed:
            if q + 4 > len(buf): continue
            csz = struct.unpack_from('<i', buf, q)[0]
            if not (0 < csz <= len(buf) - q - 4): continue
            try: blob = zlib.decompress(buf[q+4:q+4+csz])
            except Exception: continue
            nxt = q + 4 + csz
        else:
            blob = buf[q:q+dsz+nlen*2+2]; nxt = None
        for nbytes in (nlen * 2, nlen):
            name_b, rest = blob[:nbytes], blob[nbytes:]
            if rest[:4] == b'RIFF':
                try: name = name_b.decode('utf-16le' if nbytes == nlen * 2 else 'latin1').rstrip('\x00')
                except Exception: name = '?'
                wi = struct.unpack_from('<I', rest, 4)[0] + 8
                wav = rest[:wi]
                if nxt is None: nxt = q + nbytes + wi
                return handle, name, wav, nxt
    return None

def parse_bank(buf):
    count = struct.unpack_from('<i', buf, 0)[0]
    items = []; p = 4
    for i in range(count):
        r = try_item(buf, p)
        if r is None:
            # resincronizar buscando el siguiente 'RIFF' no ayuda con certeza: mejor avisar
            print('Aviso: no pude leer el item %d/%d en el offset %d. Bytes: %s' % (i, count, p, buf[p:p+64].hex()))
            break
        items.append(r[:3]); p = r[3]
    return count, items

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('exe'); ap.add_argument('outdir')
    ap.add_argument('--sfx-dir'); ap.add_argument('--inc')
    a = ap.parse_args()
    ev, d, chunks = open_game(a.exe)
    pls = [x for x in chunk_payload(ev, d, chunks, 0x6668) if x]
    if not pls:
        sys.exit('El exe no tiene chunk 0x6668 (banco de sonidos) legible. Chunks: %s' % sorted(hex(k) for k in chunks))
    buf = pls[0]
    count, items = parse_bank(buf)
    print('banco de sonidos: %d sonidos declarados, %d leidos' % (count, len(items)))
    if not items:
        print('Primeros 128 bytes del banco:', buf[:128].hex()); sys.exit(1)
    os.makedirs(a.outdir, exist_ok=True)
    rows = []; bad = 0
    handles = [h for h, _, _ in items]
    seq = handles == list(range(len(handles)))
    print('handles consecutivos desde 0: %s  (los snd del volcado usan este numero)' % seq)
    for h, name, wav in items:
        pcm = to_pcm16(wav)
        if pcm is None:
            bad += 1; info = wav_info(wav); print('  snd %d %r: formato no PCM (%s), se guarda tal cual' % (h, name, info and info[0])); pcm = wav
        info = wav_info(pcm)
        tag, ch, rate, bits, o, n = info if info else (0, 0, 0, 0, 0, 0)
        dur = n / float(max(1, rate * ch * max(1, bits // 8)))
        open(os.path.join(a.outdir, 'snd_%d.wav' % h), 'wb').write(pcm)
        rows.append((h, name, rate, ch, bits, dur, len(wav)))
    with open(os.path.join(a.outdir, 'sounds.csv'), 'w', encoding='utf-8') as f:
        f.write('snd,nombre,hz,canales,bits,segundos,bytes_originales\n')
        for r in rows: f.write('%d,%s,%d,%d,%d,%.3f,%d\n' % r)
    print('escritos %d archivos en %s (%d no eran PCM)' % (len(rows), a.outdir, bad))
    if a.sfx_dir and a.inc:
        sf = []
        for fn in os.listdir(a.sfx_dir):
            if fn.startswith('sfx_') and fn.endswith('.wav'):
                try:
                    w = wave.open(os.path.join(a.sfx_dir, fn), 'rb'); sf.append((int(fn[4:-4]), w.getnframes() / float(w.getframerate()))); w.close()
                except Exception: pass
        used = set(); lines = []; amb = 0
        for h, name, rate, ch, bits, dur, _ in sorted(rows, key=lambda r: -r[5]):
            cand = sorted((abs(dur - d2), n) for n, d2 in sf if n not in used)
            if cand and cand[0][0] < max(0.03, dur * 0.01):
                tie = len(cand) > 1 and cand[1][0] - cand[0][0] < 0.005
                if tie: amb += 1
                used.add(cand[0][1]); lines.append('    { %d, %d },   /* %s (%.2fs -> sfx_%d)%s */' % (h, 804 + cand[0][1], name, dur, cand[0][1], '  AMBIGUO' if tie else ''))
        open(a.inc, 'w', encoding='utf-8').write('/* generado por tools/fnaf2_sounds.py por duracion */\n' + '\n'.join(sorted(lines, key=lambda s: int(s.split('{')[1].split(',')[0]))) + '\n')
        print('equivalencias escritas en %s: %d de %d (%d ambiguas)' % (a.inc, len(lines), len(rows), amb))

if __name__ == '__main__':
    main()
