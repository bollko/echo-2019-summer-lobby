"""Builds dist/Echo2019SummerLobby.exe:   build.py <version> <lobby set> <2019 scripts> <the arena mod's lobby effects file> <wing files>
  build.py <version> --data <earlier exe> [<wing files>]     the same with the game data of an earlier release, and files it lacked

lobby set: <type>/<name> files of the converted lobby; wing files: the arena mod's launcher, which the lobby's two wings
use as well (without it the game leaves both wings out); 2019 scripts: the six original script DLLs. Neither is in this
repository: they hold game data. scripts/b.cmd, lobbies/b.cmd and setup/b.cmd come first."""
import glob, hashlib, importlib.util, json, shutil, struct, sys, zipfile
from pathlib import Path
import zstandard
HERE = Path(__file__).resolve().parent
sys.path[:0] = [r'E:\echo halloween\theatre', r'E:\echo halloween\tools', r'E:\echo halloween\oldlook']
import lobbies as LB      # not in this repository: joins the arena mod's effect rows with ours
EMBED = sorted(glob.glob(r'E:\echo-arcade\build\python-3.12.*-embed-amd64.zip'))[-1]
FRAME = 512 << 10
LOBBY = LB.LOBBY
ARCHIVE, EFFECTS = LB.ARCHIVE, LB.EFFECTS


def read(folder): return {(int(p.parent.name, 16), int(p.name, 16)): p.read_bytes() for p in sorted(Path(folder).glob('*/*')) if p.is_file() and len(p.parent.name) == 16 == len(p.name)}


def layer(name, files, out, more):
    groups, size = [[]], 0
    for k in files:
        if groups[-1] and size + len(files[k]) > FRAME: groups.append([]); size = 0
        groups[-1].append(k); size += len(files[k])
    pkg, frames, rows = bytearray(), [], []
    for g in groups:
        raw = b''.join(files[k] for k in g); packed = zstandard.ZstdCompressor(level=12, threads=6).compress(raw); at = 0
        for k in g: rows.append((f'{k[0]:016x}', f'{k[1]:016x}', len(frames), at, len(files[k]))); at += len(files[k])
        frames.append((len(pkg), len(packed), len(raw))); pkg += packed
    out.writestr(f'data/{name}.pkg', bytes(pkg), zipfile.ZIP_STORED)
    out.writestr(f'data/{name}.json', json.dumps({**more, 'sha256': hashlib.sha256(pkg).hexdigest(), 'frames': frames, 'rows': rows}))
    print(name, len(files), 'files', len(pkg) >> 20, 'MB')


def program(p):
    out = HERE / 'dist/Echo2019SummerLobby.exe'      # the window, the zip, its length and a mark (setup/setup.cs reads it from the end)
    with open(out, 'wb') as f, open(p, 'rb') as z:
        f.write((HERE / 'setup/setup.exe').read_bytes()); shutil.copyfileobj(z, f, 1 << 24)
        f.write(struct.pack('<Q', p.stat().st_size) + b'ECHOLOB1')
    p.unlink()
    print(out, out.stat().st_size >> 20, 'MB', hashlib.sha256(out.read_bytes()).hexdigest())


if __name__ == '__main__' and sys.argv[2] == '--data':
    p = HERE / 'dist/payload.zip'
    new = {'install.py': HERE / 'install.py', 'filelist.py': HERE / 'filelist.py', 'README.md': HERE / 'README.md'}
    with zipfile.ZipFile(sys.argv[3]) as old, zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
        change = {}
        if len(sys.argv) > 4:
            j, pkg = json.loads(old.read('data/summer.json')), bytearray(old.read('data/summer.pkg'))
            for (t, n), d in read(sys.argv[4]).items():
                assert (f'{t:016x}', f'{n:016x}') not in {(a, b) for a, b, *_ in j['rows']}
                if not d: j['rows'].append((f'{t:016x}', f'{n:016x}', len(j['frames']) - 1, 0, 0)); continue      # an empty block would read as an end record
                packed = zstandard.ZstdCompressor(level=12).compress(d)
                j['rows'].append((f'{t:016x}', f'{n:016x}', len(j['frames']), 0, len(d))); j['frames'].append((len(pkg), len(packed), len(d))); pkg += packed
            j['sha256'] = hashlib.sha256(pkg).hexdigest(); change = {'data/summer.json': json.dumps(j).encode(), 'data/summer.pkg': bytes(pkg)}
        for i in old.infolist(): z.writestr(i.filename, change[i.filename] if i.filename in change else new[i.filename].read_bytes() if i.filename in new else sys.argv[1] if i.filename == 'VERSION' else old.read(i), i.compress_type)
        if 'filelist.py' not in old.namelist(): z.write(new['filelist.py'], 'filelist.py')
    program(p)
elif __name__ == '__main__':
    version, ours, y2019, arena = sys.argv[1], {**read(sys.argv[2]), **read(sys.argv[5])}, Path(sys.argv[3]), Path(sys.argv[4]).read_bytes()
    x = lambda n: f'{n:016x}'
    table = [(t, n, LB.alias(t, n + 4)) for n in LOBBY for t, m in sorted(ours) if m == n]
    files = {(t, LB.alias(t, n + 4) if n in LOBBY else n): d for (t, n), d in ours.items()}
    second = LB.alias(EFFECTS, LOBBY[0] + 5)      # the effects table for people who have the 2019 arena too
    files[EFFECTS, second] = LB.join_effects(ours[EFFECTS, LOBBY[0]], arena)
    more = {'lobby': [(x(t), x(n), x(a)) for t, n, a in table], 'archive': x(LB.alias(ARCHIVE, LOBBY[0] + 4)),
            'effects': [x(EFFECTS), x(LB.alias(EFFECTS, LOBBY[0] + 4)), hashlib.sha256(arena).hexdigest(), x(second)],
            'probes': [(x(t), x(LB.alias(t, LOBBY[0] + 1))) for t in LB.PROBES]}
    (HERE / 'dist').mkdir(exist_ok=True)
    p = HERE / 'dist/payload.zip'
    with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
        layer('summer', files, z, more)
        for f in ('install.py', 'filelist.py', 'README.md'): z.write(HERE / f, f)
        z.write(HERE / 'minhook/LICENSE.txt', 'MinHook-LICENSE.txt'); z.writestr('VERSION', version)
        z.write(HERE / 'lobbies/EchoLobbies.dll', 'files/plugins/EchoLobbies.dll')
        originals = sorted(y2019.glob('*.dll')); assert len(originals) == 6
        for f in originals:
            z.write(f, 'files/scripts/y2019/' + f.name); z.write(HERE / 'scripts/shim.dll', 'files/scripts/' + f.name)
        with zipfile.ZipFile(EMBED) as e:
            for i in e.infolist():
                d = e.read(i); z.writestr('python/' + i.filename, d.replace(b'#import site', b'import site') + b'\nLib/site-packages\n' if i.filename.endswith('._pth') else d)
        lib = Path(importlib.util.find_spec('zstandard').origin).parent
        for f in lib.rglob('*'):
            if f.is_file() and '__pycache__' not in f.parts: z.write(f, f'python/Lib/site-packages/zstandard/{f.relative_to(lib).as_posix()}')
    program(p)
