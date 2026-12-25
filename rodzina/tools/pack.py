"""Pakuje assets/** do jednego pliku build/assets.pak, który kompilator wtapia w .exe (engine/core/kx_pak.c).

Format: 'KXPK', u32 liczba, wpisy po 56 bajtów (nazwa 48, u32 przesunięcie, u32 długość), dane co 16 bajtów.
Nazwa = nazwa pliku bez katalogu. Wymaga tylko czystego Pythona 3.
"""
import os
import struct
import sys

out, root = sys.argv[1], sys.argv[2]
files = sorted(os.path.join(d, f) for d, _, fs in os.walk(root) for f in fs if not f.endswith(('.md', '.txt')))
names = [os.path.basename(f) for f in files]
if len(set(names)) != len(names):
    sys.exit('powtórzone nazwy plików w ' + root)
pos = 8 + 56 * len(files)
head, body = [b'KXPK' + struct.pack('<I', len(files))], []
for n, f in zip(names, files):
    b = open(f, 'rb').read()
    if len(n.encode()) > 47:
        sys.exit('za długa nazwa: ' + n)
    pad = -pos % 16
    body.append(b'\0' * pad + b)
    pos += pad
    head.append(struct.pack('<48sII', n.encode(), pos, len(b)))
    pos += len(b)
data = b''.join(head + body)
if not os.path.exists(out) or open(out, 'rb').read() != data:
    open(out, 'wb').write(data)
print('zasoby:', len(files), 'plików,', len(data) // 1024, 'KB')
