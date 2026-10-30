#!/usr/bin/env python3
"""Builds the fictional demo DBROOTs used by the Windows demo.

Outputs (deterministic, no personal data):
    data/DBROOT_FULL/db_audio.db   36 tracks, 542-byte stock records
    data/DBROOT_FULL/db_artist.db  24-byte group index (stock layout)
    data/DBROOT_FULL/db_album.db
    data/DBROOT_FULL/LIBRARY.txt
    data/DBROOT_EMPTY/db_audio.db  zero bytes
    data/DBROOT_EMPTY/db_artist.db
    data/DBROOT_EMPTY/db_album.db
    data/demo_library.json

Layout (recovered from the device, see src/core/nova_dbroot.h):
    db_audio.db record = 542 bytes
        +0   path[255]   "0:\\MUSICAS\\..."
        +255 name[255]   file name
        +510 album[16]
        +526 artist[16]
    group index = { name[16], u32 count, u32 byte_offset } * N, then a
    24-byte zero terminator, then the member arrays (u32 record offsets).
"""
import json
import os
import struct

import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# Usage: python tools/host/make_demo_data.py [out_dir]   (default: build/demo_data)
DATA = sys.argv[1] if __name__ == "__main__" and len(sys.argv) > 1 else os.path.join(ROOT, "build", "demo_data")
REC = 542

# (title, artist, album) - all fictional. Tags stay <= 15 UTF-8 bytes because
# the stock firmware truncates them to 15.
TRACKS = [
    ("Aurora Boreal", "Luna Prado", "Horizonte"),
    ("Maré de Vidro", "Luna Prado", "Horizonte"),
    ("Sinal de Fumaça", "Luna Prado", "Horizonte"),
    ("Ondas Lentas", "Vela Norte", "Maré Cheia"),
    ("Farol Apagado", "Vela Norte", "Maré Cheia"),
    ("Areia Fria", "Vela Norte", "Maré Cheia"),
    ("Asas de Papel", "Ícaro Neves", "Vento Sul"),
    ("Sol de Inverno", "Ícaro Neves", "Vento Sul"),
    ("Queda Livre", "Ícaro Neves", "Vento Sul"),
    ("Céu de Neon", "Maré Alta", "Noite Clara"),
    ("Rua Sem Fim", "Maré Alta", "Noite Clara"),
    ("Última Luz", "Maré Alta", "Noite Clara"),
    ("Pulso Elétrico", "Nova Kids", "Raio X"),
    ("Fita Cassete", "Nova Kids", "Raio X"),
    ("Domingo em Marte", "Nova Kids", "Raio X"),
    ("Calçada Quente", "Rui Solar", "Cidade Sol"),
    ("Trem das Seis", "Rui Solar", "Cidade Sol"),
    ("Prédio Azul", "Rui Solar", "Cidade Sol"),
    ("Doca Vazia", "Cais 12", "Cais Aberto"),
    ("Sal e Ferrugem", "Cais 12", "Cais Aberto"),
    ("Maré Alta", "Cais 12", "Cais Aberto"),
    ("Gravidade Zero", "Orbe", "Órbita"),
    ("Anel de Poeira", "Orbe", "Órbita"),
    ("Cometa Lento", "Orbe", "Órbita"),
    ("Serra Elétrica", "Trio Âmbar", "Fita Verde"),
    ("Vale de Néon", "Trio Âmbar", "Fita Verde"),
    ("Casa de Campo", "Trio Âmbar", "Fita Verde"),
    ("Neblina", "Eco Sul", "Luz Difusa"),
    ("Passo Largo", "Eco Sul", "Luz Difusa"),
    ("Horizonte Baixo", "Eco Sul", "Luz Difusa"),
    ("Tela Quebrada", "Pixel Azul", "Céu de Vidro"),
    ("Cursor Piscando", "Pixel Azul", "Céu de Vidro"),
    ("Modo Noturno", "Pixel Azul", "Céu de Vidro"),
    ("Trilha de Terra", "Serra Luz", "Poeira Fina"),
    ("Capim Dourado", "Serra Luz", "Poeira Fina"),
    ("Vento Contra", "Serra Luz", "Poeira Fina"),
]


def fix16(s, label):
    b = s.encode("utf-8")
    if len(b) > 15:
        raise SystemExit("%s tag too long for stock DB: %r (%d bytes)" % (label, s, len(b)))
    return b


def audio_record(title, artist, album):
    name = title + ".mp3"
    path = "0:\\MUSICAS\\%s\\%s\\%s" % (artist, album, name)
    pb, nb = path.encode("utf-8"), name.encode("utf-8")
    ab, rb = fix16(album, "album"), fix16(artist, "artist")
    if len(pb) >= 255 or len(nb) >= 255:
        raise SystemExit("path/name too long: " + path)
    rec = bytearray(REC)
    rec[0:len(pb)] = pb
    rec[255:255 + len(nb)] = nb
    rec[510:510 + len(ab)] = ab
    rec[526:526 + len(rb)] = rb
    return bytes(rec)


def group_index(tag_pos):
    groups = {}
    for i, t in enumerate(TRACKS):
        tag = t[tag_pos].encode("utf-8")
        groups.setdefault(tag, []).append(i)
    names = sorted(groups)
    table_len = (len(names) + 1) * 24
    out = bytearray(table_len)
    arrays = bytearray()
    for gi, name in enumerate(names):
        ids = groups[name]
        off = table_len + len(arrays)
        out[gi * 24:gi * 24 + 16] = name[:16].ljust(16, b"\0")
        struct.pack_into("<II", out, gi * 24 + 16, len(ids), off)
        for t in ids:
            arrays += struct.pack("<I", t * REC)
    return bytes(out + arrays)


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def main():
    audio = b"".join(audio_record(*t) for t in TRACKS)
    write(os.path.join(DATA, "DBROOT_FULL", "db_audio.db"), audio)
    write(os.path.join(DATA, "DBROOT_FULL", "db_artist.db"), group_index(1))
    write(os.path.join(DATA, "DBROOT_FULL", "db_album.db"), group_index(2))
    for n in ("db_audio.db", "db_artist.db", "db_album.db"):
        write(os.path.join(DATA, "DBROOT_EMPTY", n), b"")

    lines = ["NOVA OS - biblioteca demonstrativa ficticia",
             "Todos os artistas, albuns e titulos sao inventados.",
             "Nenhum arquivo de audio real esta incluido; a reproducao e simulada.",
             "",
             "Faixa | Artista | Album | Titulo"]
    for i, (title, artist, album) in enumerate(TRACKS, 1):
        lines.append("%02d | %s | %s | %s" % (i, artist, album, title))
    with open(os.path.join(DATA, "DBROOT_FULL", "LIBRARY.txt"), "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(lines) + "\n")

    meta = {
        "fictional": True,
        "note": "Nenhum audio real; reproducao simulada no simulador Windows.",
        "record_bytes": REC,
        "track_count": len(TRACKS),
        "artist_count": len({t[1] for t in TRACKS}),
        "album_count": len({t[2] for t in TRACKS}),
        "tracks": [{"index": i, "title": t, "artist": a, "album": b}
                   for i, (t, a, b) in enumerate(TRACKS)],
    }
    with open(os.path.join(DATA, "demo_library.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(meta, f, ensure_ascii=False, indent=2)
        f.write("\n")
    print("wrote %d tracks (%d bytes audio db), %d artists, %d albums" %
          (len(TRACKS), len(audio), meta["artist_count"], meta["album_count"]))


if __name__ == "__main__":
    main()
