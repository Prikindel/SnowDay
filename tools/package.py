"""Write a portable ZIP and SHA-256 checksums from a local release build."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
dist = root / 'dist'
exe = dist / 'SnowDay.exe'
archive = dist / 'SnowDay-1.2.0-win-x64.zip'
guide = (root / 'README.md').read_text(encoding='utf-8').split('## Сборка')[0]
guide = guide.replace('# ', '').replace('**', '').replace(chr(96), '').replace('\n', '\r\n')
with ZipFile(archive, 'w', compression=ZIP_DEFLATED, compresslevel=9) as z:
    z.write(root / 'third_party/miniaudio/LICENSE', 'SnowDay/miniaudio.LICENSE')
    z.write(exe, 'SnowDay/SnowDay.exe')
    for doc in ('LICENSE', 'SIGNING.md', 'PRIVACY.md'):
        z.write(root / doc, 'SnowDay/' + doc)
    z.writestr('SnowDay/README.txt',guide.replace('#','').encode('utf-8-sig'))
    z.writestr('SnowDay/music/', b'')
with ZipFile(archive) as z:
    assert z.testzip() is None
    assert z.read('SnowDay/SnowDay.exe') == exe.read_bytes()
checks = ''.join(f'{sha256(f.read_bytes()).hexdigest()}  {f.name}\n' for f in (exe,archive,dist/'SnowDay-macOS.zip') if f.exists())
(dist / 'SHA256SUMS.txt').write_text(checks,encoding='ascii')
print(checks,end='')
