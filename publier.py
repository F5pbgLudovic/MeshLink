# Prepare une version a publier : python publier.py
# Verifie que tout porte le meme numero et que les programmes integres sont les bons, puis remplit dist/publication.
# Ne met rien en ligne : la commande a lancer est affichee a la fin.
import glob, hashlib, os, re, shutil, subprocess, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
rd = lambda p: open(p, encoding='utf8').read()
sha = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
V = re.search(r'Version = "([^"]+)"', rd('src/MainForm.cs'))[1]
bad = []
def ok(v, n):
    print('OK    ' if v else 'ECHEC ', n)
    if not v: bad.append(n)
num = '.'.join(str(int(x)) for x in V.split('.'))
ok('#define VERSION "%s"' % V in rd('app/core/App.h'), 'version des applications')
ok('"FileVersion", "%s"' % V in rd('app/windows/app.rc') and 'FILEVERSION %s,0,0' % num.replace('.', ',') in rd('app/windows/app.rc'), 'version de MeshLinkPC.exe')
ok('AssemblyVersion("%s.0.0")' % num in rd('src/Program.cs') and 'AssemblyFileVersion("%s.0.0")' % num in rd('src/Program.cs'), 'version de MeshLink.exe')
ok("versionName '%s'" % V in rd('app/android/app/build.gradle'), 'version Android (penser aussi a versionCode)')
exe, pc, apk = 'dist/MeshLink.exe', 'dist/MeshLinkPC.exe', 'dist/PhoneMeshLink.apk'
b = open(exe, 'rb').read()
ok(open(pc, 'rb').read() in b, 'MeshLink.exe contient ce MeshLinkPC.exe')
fw = sorted(glob.glob('dist/firmware/MeshLink-ecran-*'))
F = re.search(r'FACE_VERSION "([^"]+)"', rd('firmware/radioface/RadioFace.h'))[1]
ok(len(fw) == 5 and all('MeshLink-ecran-%s-' % F in f and '"%s"' % os.path.basename(f) in rd('src/Installer.cs') for f in fw), 'firmwares du bon numero, attendus par MeshLink.exe')
ok(all((os.path.basename(f) + ' ' + sha(f)).encode() in b for f in fw), 'MeshLink.exe connait ces firmwares')
ok(('MeshLink %s: face ready' % F).encode() in open('dist/firmware/MeshLink-ecran-%s-mise-a-jour.bin' % F, 'rb').read(), 'firmware compile avec ce numero')
new = lambda out, *src: os.path.getmtime(out) > max(os.path.getmtime(f) for p in src for f in glob.glob(p, recursive=True) if os.path.isfile(f))
core = ('app/core/*.*', 'firmware/radioface/*.[ch]', 'firmware/radioface/RadioFace.cpp', 'firmware/radioface/FacePages.cpp', 'firmware/radioface/FaceMore.cpp', 'firmware/radioface/FaceTide.cpp', 'firmware/radioface/FaceVoice.cpp', 'firmware/radioface/FaceWrite.cpp', 'app/core/fonts/*')
ok(new('dist/firmware/MeshLink-ecran-%s-mise-a-jour.bin' % F, 'firmware/radioface/*'), 'firmware plus recent que ses sources')
ok(new(pc, 'app/windows/*', *core), 'MeshLinkPC.exe plus recent que ses sources')
ok(new(exe, 'src/*', 'build.ps1'), 'MeshLink.exe plus recent que ses sources')
ok(new(apk, 'app/android/app/src/**/*', 'app/android/app/build.gradle', *core), 'APK plus recent que ses sources')
ok(not subprocess.run(['git', 'ls-files', '*.jks', '*cle.properties', 'REPRISE.md', 'HISTORIQUE.md', 'dist', '_build'], capture_output=True, text=True).stdout, 'ni cle, ni notes, ni programme dans git')
# Notice et aide : numero, meme plan en francais et en anglais, liens internes
docs = {f: rd(f) for f in ('README.md', 'AIDE.md', 'HELP.md', 'CHANGELOG.md')}
heads = {f: re.findall(r'^(#+) (.*)$', t, re.M) for f, t in docs.items()}
slug = lambda h: ''.join(c for c in h.strip().lower() if c.isalnum() or c in '-_ ').replace(' ', '-') # ancre donnee par GitHub
links = [(f, *l.partition('#')[::2]) for f, t in docs.items() for l in re.findall(r'\]\(([^)\s]+)\)', t) if not l.startswith('http')]
ok('# MeshLink V%s\n' % V in docs['README.md'] and all(docs[f].startswith('# MeshLink %s' % V) for f in ('AIDE.md', 'HELP.md')) and '\n## %s (' % V in docs['CHANGELOG.md'], 'notice, aide et journal des versions au bon numero')
ok([h[0] for h in heads['AIDE.md']] == [h[0] for h in heads['HELP.md']][:-1], 'aide francaise et anglaise sur le meme plan (glossaire en plus en anglais)')
ok(all(os.path.exists(p or f) and (not a or a in [slug(h[1]) for h in heads[p or f]]) for f, p, a in links), 'liens internes de la notice et de l aide')
ok(os.path.exists('dist/notes-v%s.md' % V), 'notes de la version')
if bad: sys.exit('Rien de pret : %d echec(s)' % len(bad))
P = 'dist/publication'
shutil.rmtree(P, ignore_errors=True)
os.makedirs(P)
for f in [exe, pc, apk] + fw: shutil.copy(f, P)
for f in sorted(os.listdir(P)): print(sha(P + '/' + f)[:16], os.path.getsize(P + '/' + f), f)
print('Pret : gh release create v%s dist/publication/* --title "MeshLink V%s" --notes-file dist/notes-v%s.md' % (V, V, V))
