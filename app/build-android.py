# Compile dist/PhoneMeshLink.apk : python app/build-android.py
# Il faut un JDK 17, Gradle 8.7 et le SDK Android (platforms;android-34, ndk;26.1.10909125, cmake;3.22.1).
# MESHLINK_TOOLCHAIN : dossier qui contient jdk, gradle et sdk ; LVGL_DIR : sources de LVGL 9.3.0.
import os, secrets, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
P = ROOT + '/app/android'
T = os.environ.get('MESHLINK_TOOLCHAIN', ROOT + '/_build/android/toolchain')
env = dict(os.environ, JAVA_HOME=T + '/jdk', LVGL_DIR=os.environ.get('LVGL_DIR', ROOT + '/_build/sim/lvgl').replace('\\', '/'))
os.makedirs(ROOT + '/_build/android', exist_ok=True)
sdk = os.path.realpath(T + '/sdk')
if ' ' in sdk: # le NDK n'admet pas d'espace dans son chemin : raccourci de dossier
    link = ROOT + '/_build/android/sdk'
    if not os.path.exists(link): subprocess.run(['cmd', '/c', 'mklink', '/J', os.path.normpath(link), os.path.normpath(sdk)], check=True)
    sdk = link
open(P + '/local.properties', 'w').write('sdk.dir=' + os.path.abspath(sdk).replace('\\', '/').replace(':', '\\:') + '\n')
if not os.path.exists(P + '/cle.jks'): # a sauvegarder : sans elle, une mise a jour oblige a desinstaller
    w = secrets.token_urlsafe(24)
    open(P + '/cle.properties', 'w').write('motdepasse=' + w + '\n')
    subprocess.run([T + '/jdk/bin/keytool', '-genkeypair', '-keystore', P + '/cle.jks', '-alias', 'meshlink', '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000', '-storepass', w, '-keypass', w, '-dname', 'CN=F5PBG'], check=True, capture_output=True)
if subprocess.run([T + '/gradle/bin/gradle.bat', '--no-daemon', '-q', 'assembleRelease'], cwd=P, env=env).returncode: sys.exit('Echec de la compilation')
os.makedirs(ROOT + '/dist', exist_ok=True)
o = f'{ROOT}/_build/android/essai.apk' if 'MESHLINK_ABI' in os.environ or 'MESHLINK_DEPOT' in os.environ else f'{ROOT}/dist/PhoneMeshLink.apk'
shutil.copy(ROOT + '/_build/android/app/outputs/apk/release/app-release.apk', o)
print('OK', os.path.getsize(o))
