"""Puts the summer 2019 lobby into Echo VR, or takes it out again.

  install.py [game folder]               install (or update)
  install.py [game folder] --remove      put the game's files back

One package file is added next to the game's own, and the game's list of files (the manifest) points at it. The summer
lobby goes in under names of its own: EchoLobbies.dll shows it, and without that plugin the game shows its normal lobby.
Everything that was there before is kept and put back by --remove. Nothing the game shipped with is changed.
"""
import hashlib, json, os, re, shutil, struct, subprocess, sys
from pathlib import Path
import zstandard

HERE = Path(__file__).resolve().parent
NAME = '48037dc70b0ecab2'
DATA = Path('_data/5932408047/rad15/win10')
LOBBY, ARCHIVE = 0xd09afd15b1c75c04, 0x2a41cf1c1d9e5d32
INI = """; Summer=1: the summer 2019 lobby. Summer=0: the normal lobby.
; With CDN maps on, the event lobby of the Echo VR launcher is shown instead.
[EchoLobbies]
Summer=1
"""


def stop(text): sys.exit(f'\n{text}\nNothing was changed.')


def step(percent, text): print(f'@{percent} {text}', flush=True)      # the installer window shows these


class Manifest:
    """Header, rows (32 bytes: type, name, frame, offset, size, -), infos (40 bytes), frames (16 bytes: package, offset, packed, size)."""
    def __init__(self, path):
        d = Path(path).read_bytes()
        if d[:4] != b'ZSTD': stop('The game\'s file list has an unknown format.')
        raw = zstandard.ZstdDecompressor().decompress(d[24:], struct.unpack_from('<Q', d, 8)[0])
        n, i, f = (struct.unpack_from('<Q', raw, o + 0x20)[0] for o in (0x10, 0x50, 0x90))
        if n != i or 0xC0 + 72 * n + 16 * f != len(raw): stop('The game\'s file list has an unknown layout.')
        self.head = bytearray(raw[:0xC0])
        self.rows = [bytearray(raw[o:o + 32]) for o in range(0xC0, 0xC0 + 32 * n, 32)]
        self.infos = [raw[o:o + 40] for o in range(0xC0 + 32 * n, 0xC0 + 72 * n, 40)]
        self.frames = [struct.unpack_from('<4I', raw, o) for o in range(0xC0 + 72 * n, len(raw), 16)]
        self.packages = struct.unpack_from('<I', raw)[0]
        self.at = {struct.unpack_from('<QQ', r): k for k, r in enumerate(self.rows)}
        self.first = {}
        for k, r in enumerate(self.rows): self.first.setdefault(bytes(r[:8]), k)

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

    def save(self, path):
        # An end record per package, then a zero record: evr-runtime leaves EchoCombat and event lobbies off without them.
        ends = [0] * self.packages
        for p, offset, packed, size in self.frames:
            if size: ends[p] = max(ends[p], offset + packed)
        frames = self.frames + [(p, e, 0, 0) for p, e in enumerate(ends)] + [(0, 0, 0, 0)]
        struct.pack_into('<I', self.head, 0, self.packages)
        for o, count, size in ((0x10, len(self.rows), 32), (0x50, len(self.infos), 40), (0x90, len(frames), 16)):
            struct.pack_into('<Q', self.head, o, count * size)
            struct.pack_into('<QQ', self.head, o + 0x20, count, count)
        raw = b''.join([bytes(self.head), *map(bytes, self.rows), *self.infos, *(struct.pack('<4I', *f) for f in frames)])
        packed = zstandard.ZstdCompressor(level=9).compress(raw)
        tmp = Path(str(path) + '.tmp')
        tmp.write_bytes(struct.pack('<4sIQQ', b'ZSTD', 16, len(raw), len(packed)) + packed)
        os.replace(tmp, path)


def find_game(given):
    tries = [given] if given else []
    if not given:
        try:   # the Echo VR launcher's own list of installs
            d = json.loads((Path(os.environ['LOCALAPPDATA']) / 'EchoVR_Launcher' / 'launcher.json').read_text('utf-8'))
            tries = [v['root'] for v in sorted(d['versions'], key=lambda v: v['id'] != d.get('selected'))]
        except (OSError, KeyError, ValueError, TypeError): pass
    for t in tries:
        for g in (Path(t), Path(t) / 'ready-at-dawn-echo-arena', Path(t) / 'Software' / 'ready-at-dawn-echo-arena'):
            if (g / 'bin/win10/echovr.exe').is_file(): return g
    if given: stop(f'No Echo VR in {given}')
    return find_game(input('Drag your ready-at-dawn-echo-arena folder here and press Enter: ').strip().strip('"') or stop('No folder given.'))


def join(a, b):
    """The load list a with the entries only b has (the 2019 arena mod adds some to the lobby's)."""
    n, m = (struct.unpack_from('<I', x, 4)[0] for x in (a, b))
    mine = {a[8 + 16 * i:24 + 16 * i] for i in range(n)}
    new = [e for e in (b[8 + 16 * i:24 + 16 * i] for i in range(m)) if e not in mine]
    return a[:4] + struct.pack('<I', n + len(new)) + a[8:8 + 16 * n] + b''.join(new) + a[8 + 16 * n:]


def main():
    args = sys.argv[1:]
    game = find_game(next((a for a in args if not a.startswith('--')), None))
    live, win = game / DATA / 'manifests' / NAME, game / 'bin/win10'
    base, note, kept = Path(f'{live}.before-2019-summer-lobby'), Path(f'{live}.2019-summer-lobby'), win / '2019-summer-lobby-backup'
    md5 = lambda p: hashlib.md5(p.read_bytes()).hexdigest()
    package = lambda n: game / DATA / 'packages' / f'{NAME}_{n}'
    print(f'Echo VR: {game}')
    if b'echovr.exe' in subprocess.run(['tasklist'], capture_output=True).stdout.lower(): stop('Close Echo VR first.')
    old = json.loads(note.read_text()) if note.exists() else None
    if old and old['md5'] != md5(live):
        stop('Another mod or an update changed the game\'s files after the summer lobby went in.\nTake that mod out first (or use the launcher\'s "Repair game files" and delete ' + note.name + ').')
    if '--remove' in args:
        if not old: stop('The summer lobby is not installed.')
        step(30, 'Putting the game back')
        shutil.copy2(base, live)
        note.unlink()
        package(old['package']).unlink(missing_ok=True)
        for f in old['files']:
            if (kept / f).exists(): shutil.copy2(kept / f, win / f)
            else: (win / f).unlink(missing_ok=True)
        for f in (win / 'scripts/y2019').glob('*.dll.log*'): f.unlink()      # written by our script files
        for d in ('scripts/y2019', 'scripts', 'plugins'):
            if d in old['folders'] and not any((win / d).iterdir()): (win / d).rmdir()
        shutil.rmtree(kept, ignore_errors=True)
        base.unlink()
        return print('\nThe summer lobby is out; the game is as it was before.')

    layer, src = json.loads((HERE / 'data/summer.json').read_text()), HERE / 'data/summer.pkg'
    step(5, 'Checking the files')
    sha = hashlib.sha256()
    with open(src, 'rb') as f:
        while part := f.read(1 << 24): sha.update(part)
    if sha.hexdigest() != layer['sha256']: stop(f'{src.name} is damaged: download the mod again.')
    step(20, 'Reading the game\'s file list')
    m = Manifest(base if old else live)
    own = {(int(t, 16), int(a, 16)) for t, _, a in layer['lobby']}
    if own & set(m.at): stop('A summer lobby from another mod is already in the game. Take it out first.')
    number = m.packages
    if not old and package(number).exists(): stop(f'{package(number).name} already exists but the game does not use it. Move it away first.')
    if shutil.disk_usage(game).free < 2 * src.stat().st_size: stop('Not enough free disk space.')
    # the lobby's own load list and effects as they are now: the 2019 arena mod changes both
    first, frames = len(m.frames), list(layer['frames'])
    archive, effects = m.read((ARCHIVE, LOBBY), package), m.read((int(layer['effects'][0], 16), LOBBY), package)
    with_arena = hashlib.sha256(effects).hexdigest() == layer['effects'][2]
    rows = {(int(t, 16), int(n, 16)): (f, o, s) for t, n, f, o, s in layer['rows']}
    second = rows.pop((int(layer['effects'][0], 16), int(layer['effects'][3], 16)))
    if with_arena: rows[int(layer['effects'][0], 16), int(layer['effects'][1], 16)] = second
    key = ARCHIVE, int(layer['archive'], 16)
    frame, offset, size = rows.pop(key)
    with open(src, 'rb') as f:
        f.seek(frames[frame][0])
        mine = zstandard.ZstdDecompressor().decompress(f.read(frames[frame][1]), frames[frame][2])[offset:offset + size]
    joined = join(mine, archive)
    extra = zstandard.ZstdCompressor(level=12).compress(joined)
    end = src.stat().st_size
    m.frames += [(number, *f) for f in frames] + [(number, end, len(extra), len(joined))]
    m.packages += 1
    for t, a in ((int(t, 16), int(a, 16)) for t, a in layer['probes']):      # a second name for the normal lobby's row: how the plugin notices a CDN lobby
        if (t, a) not in m.at: m.put((t, a), *struct.unpack_from('<III', m.rows[m.at[t, LOBBY]], 16))
    for k, (f, o, s) in rows.items():
        if k not in m.at: m.put(k, first + f, o, s)                          # files the 2019 arena has too stay the arena's
    m.put(key, len(m.frames) - 1, 0, len(joined))

    files = {f.relative_to(HERE / 'files').as_posix(): f for f in (HERE / 'files').rglob('*') if f.is_file()}
    names = sorted([*files, 'plugins/EchoLobbies.txt', 'plugins/EchoLobbies.ini'])
    folders = old['folders'] if old else [d for d in ('plugins', 'scripts', 'scripts/y2019') if not (win / d).exists()]
    if not old:
        shutil.copy2(live, base)
        shutil.rmtree(kept, ignore_errors=True)
        for f in names:
            if (win / f).exists():
                (kept / f).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(win / f, kept / f)
    step(45, 'Copying files')
    with open(package(number), 'wb') as out, open(src, 'rb') as f:
        shutil.copyfileobj(f, out, 1 << 24)
        out.write(extra)
    for f, p in files.items():
        (win / f).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, win / f)
    table, ini = win / 'plugins/EchoLobbies.txt', win / 'plugins/EchoLobbies.ini'
    lines = [x for x in table.read_text().splitlines() if x.split()[-1:] not in (['summer'], ['probe'])] if table.exists() else ['# type name ours when']
    lines += [f'{t} {n} {a} summer' for t, n, a in layer['lobby']] + [f'{t} {LOBBY:016x} {a} probe' for t, a in layer['probes']]
    table.write_text('\n'.join(lines) + '\n')
    text = ini.read_text() if ini.exists() else INI
    if not old: text = re.sub(r'(?m)^Summer=.*', 'Summer=1', text) if re.search(r'(?m)^Summer=', text) else text.replace('[EchoLobbies]', '[EchoLobbies]\nSummer=1', 1)
    ini.write_text(text)
    step(75, 'Saving')
    m.save(live)
    note.write_text(json.dumps({'package': number, 'md5': md5(live), 'files': names, 'folders': folders}))
    print('\nInstalled' + (', together with the 2019 arena' if with_arena else '') + '.')
    print('Last step: open the Echo VR launcher, go to Mods and tick "Local plugins".')


if __name__ == '__main__':
    main()
