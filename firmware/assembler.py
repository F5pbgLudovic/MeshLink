"""Assemble les fichiers a publier. Usage : python assembler.py <dossier de compilation> <boot_app0.bin> <dossier officiel 2.7.26> <sortie> [programme du buzzer, .uf2]
Le dossier officiel fournit l'image de fichiers et le programme de mise a jour sans fil, repris sans changement."""
import sys, os, glob, re, shutil
build, boot0, off, out = sys.argv[1:5]
rd = lambda p: open(p, 'rb').read()
def full(app):
    img = bytearray(b'\xff' * 0x10000)
    for a, p in ((0, build + '/bootloader.bin'), (0x8000, build + '/partitions.bin'), (0xe000, boot0)):
        d = rd(p); img[a:a + len(d)] = d
    return bytes(img) + app
if __name__ == '__main__':
    app = [p for p in glob.glob(build + '/firmware-*.bin') if 'factory' not in p]
    assert len(app) == 1, app
    v = re.search(rb'FACE_VERSION "([^"]+)"', rd(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'radioface', 'RadioFace.h')))[1]
    d = rd(app[0]); assert d[0] == 0xE9 and len(d) < 0x5C0000 and b'MeshLink ' + v + b': face ready' in d
    os.makedirs(out, exist_ok=True); n = out + '/MeshLink-ecran-%s-' % v.decode()
    open(n + 'mise-a-jour.bin', 'wb').write(d); open(n + 'complet.bin', 'wb').write(full(d))
    shutil.copyfile(glob.glob(off + '/littlefs-*-tft-*.bin')[0], n + 'fichiers.bin'); shutil.copyfile(off + '/mt-esp32s3-ota.bin', n + 'ota.bin')
    if len(sys.argv) > 5:
        u = rd(sys.argv[5]); assert u[:4] == b'UF2\n' and len(u) % 512 == 0; open(n + 'buzzer.uf2', 'wb').write(u)
    for f in sorted(os.listdir(out)): print(f, os.path.getsize(out + '/' + f))
