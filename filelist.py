"""The game's list of files (the manifest), and getting along with EchoLazyTablet (Tomski889/EchoLazyTablet).

That tablet mod keeps ready-made copies of the list, one per arena map, hologram arm look and graphics level, and its
buttons copy one over the live list. A mod installed on top of them would vanish at the first tap. The tablet's own
installer builds all of them again from whatever is in the game, so our mods go in underneath: the copies come out here,
the PLAY tab stays, and "Repair" in the tablet installer brings the rest back on top of us.
"""
import json, os, shutil, struct, sys
from pathlib import Path
import zstandard

NAME = '48037dc70b0ecab2'
STOCK_PACKAGES = 3
TABLET = 'Open the tablet mod\'s installer (EchoLazyTablet), click Uninstall there, install this, then install the tablet mod again.'


def stop(text): sys.exit(f'\n{text}\nNothing was changed.')


class Manifest:
    """Header, rows (32 bytes: type, name, frame, offset, size, -), infos (40 bytes), frames (16 bytes: package, offset, packed, size)."""
    def __init__(self, d):
        if d[:4] != b'ZSTD': stop('The game\'s file list has an unknown format.')
        raw = zstandard.ZstdDecompressor().decompress(d[24:], struct.unpack_from('<Q', d, 8)[0])
        n, i, f = (struct.unpack_from('<Q', raw, o + 0x20)[0] for o in (0x10, 0x50, 0x90))
        if n != i or 0xC0 + 72 * n + 16 * f != len(raw): stop('The game\'s file list has an unknown layout.')
        self.head = bytearray(raw[:0xC0])
        self.rows = [bytearray(raw[o:o + 32]) for o in range(0xC0, 0xC0 + 32 * n, 32)]
        self.infos = [raw[o:o + 40] for o in range(0xC0 + 32 * n, 0xC0 + 72 * n, 40)]
        self.frames = [struct.unpack_from('<4I', raw, o) for o in range(0xC0 + 72 * n, len(raw), 16)]
        self.packages = struct.unpack_from('<I', raw)[0]
        self.index()

    def index(self):
        self.at = {struct.unpack_from('<QQ', r): k for k, r in enumerate(self.rows)}
        self.first = {}
        for k, r in enumerate(self.rows): self.first.setdefault(bytes(r[:8]), k)

    def package_of(self, key): return self.frames[struct.unpack_from('<I', self.rows[self.at[key]], 16)[0]][0]

    def used(self): return {self.frames[struct.unpack_from('<I', r, 16)[0]][0] for r in self.rows}

    def read(self, key, package):
        frame, offset, size = struct.unpack_from('<III', self.rows[self.at[key]], 16)
        number, at, packed, full = self.frames[frame]
        with open(package(number), 'rb') as f:
            f.seek(at)
            return zstandard.ZstdDecompressor().decompress(f.read(packed), full)[offset:offset + size]

    def put(self, key, frame, offset, size):
        if key not in self.at:
            like = self.first[struct.pack('<Q', key[0])]
            self.at[key] = len(self.rows)
            self.rows.append(bytearray(struct.pack('<QQ', *key) + bytes(12) + self.rows[like][28:]))
            self.infos.append(struct.pack('<QQ', *key) + self.infos[like][16:])
        struct.pack_into('<III', self.rows[self.at[key]], 16, frame, offset, size)

    def skip_files(self, package, free):
        """Steps over package files another tool left behind. `free`: numbers that are ours to use."""
        while self.packages not in free and package(self.packages).exists():
            self.frames.append((self.packages, package(self.packages).stat().st_size, 0, 0))
            self.packages += 1

    def take_out(self, ours, before, extra=()):
        """Rows in the packages `ours` go back to what `before` has for them, or go; so do the rows `extra`.
        Whatever other mods did since stays. A package with later ones behind it keeps its number, empty."""
        old = {}
        for k, f in enumerate(self.frames): old.setdefault(f, k)
        rows, infos = [], []
        for r, info in zip(self.rows, self.infos):
            key = struct.unpack_from('<QQ', r)
            if key in extra: continue
            if self.frames[struct.unpack_from('<I', r, 16)[0]][0] in ours:
                if key not in before.at: continue
                k = before.at[key]
                frame, offset, size = struct.unpack_from('<III', before.rows[k], 16)
                if before.frames[frame] not in old: stop('A mod that was there before is gone, so its files cannot be put back.\nUse "Repair game files" in the Echo VR launcher, then install your mods again.')
                r, info = bytearray(before.rows[k]), before.infos[k]
                struct.pack_into('<III', r, 16, old[before.frames[frame]], offset, size)
            rows.append(r); infos.append(info)
        while self.packages - 1 in ours: self.packages -= 1
        frames, new, kept = [], {}, set()
        for k, f in enumerate(self.frames):
            if f[0] in ours:
                if f[0] >= self.packages or f[0] in kept: continue
                kept.add(f[0]); f = (f[0], 0, 0, 0)
            new[k] = len(frames); frames.append(f)
        for r in rows: struct.pack_into('<I', r, 16, new[struct.unpack_from('<I', r, 16)[0]])
        self.rows, self.infos, self.frames = rows, infos, frames
        self.index()

    def save(self, path):
        # An end record per package, then a zero record: evr-runtime leaves EchoCombat and event lobbies off without them.
        # EchoLazyTablet ends its list another way, and cannot be repaired or removed if its own end record is there twice.
        known = {f[0] for f in self.frames if f[0] >= STOCK_PACKAGES and not f[3]}
        ends = [0] * self.packages
        for p, offset, packed, size in self.frames:
            if size: ends[p] = max(ends[p], offset + packed)
        ends = [(p, e, 0, 0) for p, e in enumerate(ends)]
        tablet = Path(f'{path}.echoqueue.json').exists()
        frames = self.frames + ([e for e in ends[STOCK_PACKAGES:] if e[0] not in known] if tablet else ends + [(0, 0, 0, 0)])
        struct.pack_into('<I', self.head, 0, self.packages)
        for o, count, size in ((0x10, len(self.rows), 32), (0x50, len(self.infos), 40), (0x90, len(frames), 16)):
            struct.pack_into('<Q', self.head, o, count * size)
            struct.pack_into('<QQ', self.head, o + 0x20, count, count)
        raw = b''.join([bytes(self.head), *map(bytes, self.rows), *self.infos, *(struct.pack('<4I', *f) for f in frames)])
        packed = zstandard.ZstdCompressor(level=9).compress(raw)
        write(path, struct.pack('<4sIQQ', b'ZSTD', 16, len(raw), len(packed)) + packed)


def write(path, data):
    tmp = Path(str(path) + '.tmp')
    tmp.write_bytes(data)
    os.replace(tmp, path)


def without_tablet_copies(live, raw, package):
    """`raw`, a file list, as it was before the tablet mod made its copies. -> (list, files to delete, package numbers to delete)"""
    folder, kept = live.parent, Path(f'{live}.premaps')
    side = lambda s: Path(f'{live}{s}')
    looks, maps = sorted(folder.glob(f'{NAME}.holo-*')), sorted(folder.glob(f'{NAME}.map-*'))
    high, low, record = side('.potato-high'), side('.potato-low'), side('.potato.json')
    potato = sorted(folder.glob(f'{NAME}.potato-*'))
    copies = [*looks, *maps, *potato]
    if not copies: return raw, [], set()
    numbers = set()
    if (kept / 'packages.txt').exists(): numbers |= {int(n) for n in (kept / 'packages.txt').read_text().split()}
    if looks and side('.echotool').exists(): numbers.add(int(side('.echotool').read_text()))
    if record.exists(): numbers.add(json.loads(record.read_text())['package'])
    if not any(f.read_bytes() == raw for f in copies if f.stat().st_size == len(raw)):
        if Manifest(raw).used() & numbers: stop('The tablet mod and another mod are mixed in the game\'s files.\n' + TABLET)
        return raw, [], set()                      # copies left over from an earlier time; the game does not use them
    which = '.potato-high' if high.exists() else ''
    clean = side(which + '.echotool-base') if looks and side('.echotool').exists() else (kept if kept.is_dir() else folder) / (NAME + which)
    if not clean.exists(): stop('The tablet mod\'s own backup is missing.\n' + TABLET)
    out = clean.read_bytes()
    if min(numbers, default=STOCK_PACKAGES) < STOCK_PACKAGES or Manifest(out).used() & numbers: stop('The tablet mod\'s files are not as expected.\n' + TABLET)
    numbers = {n for n in numbers if n >= Manifest(out).packages}
    return out, [*copies, kept, side('.maps.bin'), record, *([side('.echotool'), side('.echotool-base')] if looks else [])], numbers


def delete(paths):
    for p in paths:
        if p.is_dir(): shutil.rmtree(p)
        else: p.unlink(missing_ok=True)


def drop_packages(numbers, count, package):
    """Deletes package files; one the list still counts is left empty, or the game would not load."""
    for n in numbers:
        if n < count: write(package(n), b'')
        else: package(n).unlink(missing_ok=True)
