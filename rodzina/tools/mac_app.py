"""Składa aplikację na Maca: python3 tools/mac_app.py ARM64 X86_64 ASSETS.PAK WYNIK.zip
Łączy obie architektury w jeden plik, tworzy „KroniX Rodzina.app”, podpisuje ją (ad hoc: codesign na Macu, rcodesign
gdzie indziej, jeśli jest) i pakuje z zachowaniem praw do uruchamiania. Bez Maca i bez SDK Apple."""
import os, plistlib, shutil, struct, subprocess, sys, zipfile

NAME = "KroniX Rodzina"
VERSION = "2.0.0"


def universal(files):
    """Nagłówek „fat”: oba programy w jednym pliku, każdy wyrównany do 16 KB."""
    kinds = {"arm": (0x0100000C, 0), "x86": (0x01000007, 3)}
    out, blob = struct.pack(">II", 0xCAFEBABE, len(files)), b""
    pos = 1 << 14
    for kind, path in files:
        data = open(path, "rb").read()
        cpu, sub = kinds[kind]
        assert struct.unpack("<II", data[:8]) == (0xFEEDFACF, cpu), path + ": zła architektura"
        out += struct.pack(">IIIII", cpu, sub, pos, len(data), 14)
        blob += data + b"\0" * (-len(data) % (1 << 14))
        pos += len(data) + (-len(data) % (1 << 14))
    return out + b"\0" * ((1 << 14) - len(out)) + blob


README = """KroniX: Rodzina na Maca (macOS 11 lub nowszy, Apple Silicon i Intel)

1. Przeciągnij „KroniX Rodzina” do Programów (albo zostaw tutaj) i kliknij dwa razy.
2. Za pierwszym razem macOS powie, że nie może sprawdzić aplikacji. Kliknij „Gotowe”, wejdź w
   Ustawienia systemowe > Prywatność i ochrona, zjedź na dół i przy „KroniX Rodzina” kliknij „Otwórz mimo to”.
   To pytanie pojawia się tylko raz.

Gdyby system pisał, że aplikacja jest uszkodzona, otwórz Terminal, wpisz (ze spacją na końcu)
     xattr -dr com.apple.quarantine
przeciągnij ikonę gry do okna Terminala i wciśnij Enter.

Sterowanie jak na Windows. Różnice: celowanie i garda także klawiszem Option (wygodniej na gładziku),
pełny ekran: Ctrl+Cmd+F, wyjście: Cmd+Q.
Zapisy i dziennik błędów (kronix_log.txt): Finder > Idź > Idź do folderu:
     ~/Library/Application Support/KroniX Rodzina
"""


def main():
    arm, x86, pak, dst = sys.argv[1:5]
    app = os.path.join("build", NAME + ".app")
    if os.path.isdir(app):
        shutil.rmtree(app)
    os.makedirs(app + "/Contents/MacOS")
    os.makedirs(app + "/Contents/Resources")
    exe = app + "/Contents/MacOS/KroniX_Rodzina"
    open(exe, "wb").write(universal([("arm", arm), ("x86", x86)]))
    os.chmod(exe, 0o755)
    shutil.copyfile(pak, app + "/Contents/Resources/assets.pak")
    shutil.copyfile("res/kronix.icns", app + "/Contents/Resources/kronix.icns")
    open(app + "/Contents/PkgInfo", "w").write("APPL????")
    plistlib.dump({
        "CFBundleName": NAME, "CFBundleDisplayName": "KroniX: Rodzina", "CFBundleIdentifier": "gra.kronix.rodzina",
        "CFBundleExecutable": "KroniX_Rodzina", "CFBundleIconFile": "kronix", "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": VERSION, "CFBundleVersion": VERSION, "CFBundleInfoDictionaryVersion": "6.0",
        "CFBundleDevelopmentRegion": "pl", "LSMinimumSystemVersion": "11.0", "LSApplicationCategoryType": "public.app-category.adventure-games",
        "NSHighResolutionCapable": True, "NSPrincipalClass": "NSApplication", "GCSupportsControllerUserInteraction": True,
        "LSSupportsGameMode": True,
    }, open(app + "/Contents/Info.plist", "wb"))
    sign = os.environ.get("RCODESIGN") or shutil.which("rcodesign")
    if shutil.which("codesign"):
        subprocess.check_call(["codesign", "--force", "--deep", "-s", "-", app])
    elif sign:
        subprocess.check_call([sign, "sign", app], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else:
        print("uwaga: brak rcodesign, aplikacja ma tylko podpis z łączenia")
    if os.path.exists(dst):
        os.remove(dst)
    with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        i = zipfile.ZipInfo("Jak uruchomić.txt", (2026, 1, 1, 0, 0, 0))
        i.create_system, i.external_attr, i.compress_type = 3, 0o100644 << 16, zipfile.ZIP_DEFLATED
        z.writestr(i, README)
        for root, dirs, files in os.walk(app):
            dirs.sort()
            for f in sorted(files):
                p = os.path.join(root, f)
                i = zipfile.ZipInfo(os.path.relpath(p, "build"), (2026, 1, 1, 0, 0, 0))
                i.create_system = 3
                i.external_attr = (0o100755 if os.access(p, os.X_OK) else 0o100644) << 16
                i.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(i, open(p, "rb").read())
    print("%s: %.1f MB" % (dst, os.path.getsize(dst) / 1e6))


main()
