#!/usr/bin/env python3
"""qt-notices.py: the notices of the software that is part of Qt itself, for the "licenses" folder.

  python3 tools/qt-notices.py <qtbase's source> windows > third_party/qt/Notices-windows.txt
  python3 tools/qt-notices.py <qtbase's source> macos   > third_party/qt/Notices-macos.txt

They're taken from Qt's own records (its qt_attribution.json files) for the parts of Qt that EmuLoader
ReLoaded has with it there, leaving out what is only for other systems. Make them again when the version
of Qt changes: the source has to be the version the program is built with. (On Linux, the distribution's
own files are used: tools/make-appimage.sh.)
"""
import glob, json, os, re, sys

MODULES = {"windows": {"qtcore", "qtgui"},  # (built in: Core, Gui, Widgets)
           "macos": {"qtcore", "qtgui", "qtnetwork", "qtdbus"}}
OTHER = {"android-native-style", "android-gradle-wrapper", "dejayvu", "vera_font", "xcb-xinput"}  # other systems
NOT_IN = {"windows": OTHER | {"qeventdispatcher_cf", "cocoa-platform-plugin", "forkfd", "pixman"},
          "macos": OTHER | {"iaccessible2", "wintab", "d3d12memoryallocator", "rhi-miniengine-d3d12-mipmap"}}


def version(root):
    return re.search(r'QT_REPO_MODULE_VERSION "([\d.]+)"', open(os.path.join(root, ".cmake.conf")).read())[1]


def read(path):
    return open(path, encoding="utf-8", errors="replace").read().replace("\r", "").strip("\n")


def license_texts(root, where, a):
    files = a.get("LicenseFiles") or a.get("LicenseFile") or []
    files = [files] if isinstance(files, str) else files
    if files:
        return [read(os.path.join(where, f)) for f in files]
    found = []  # (newer versions of Qt keep the common ones in one folder)
    for name in re.split(r"\s+(?:AND|OR|WITH)\s+", a.get("LicenseId", "")):
        p = os.path.join(root, "LICENSES", name + ".txt")
        if name and os.path.exists(p):
            found.append(read(p))
    return found


def main():
    root, system = sys.argv[1].rstrip("/"), sys.argv[2]
    parts = []
    for f in sorted(glob.glob(root + "/src/**/qt_attribution.json", recursive=True)):
        d = json.loads(open(f, encoding="utf-8").read(), strict=False)
        for a in d if isinstance(d, list) else [d]:
            if a.get("QDocModule") in MODULES[system] and a["Id"].lower() not in NOT_IN[system]:
                parts.append((os.path.dirname(f), a))
    parts.sort(key=lambda p: p[1]["Name"].lower())
    out = [f"Software that is part of Qt {version(root)}", "",
           "EmuLoader ReLoaded uses Qt (see Qt.md). Qt has the software below in it, by other authors and each under",
           "its own license. The names, copyrights and licenses are from Qt's source code.", ""]
    out += ["  " + a["Name"] for _, a in parts]
    seen = {}
    for where, a in parts:
        c = a.get("Copyright") or ""
        c = "\n".join(c) if isinstance(c, list) else c
        if a.get("CopyrightFile"):
            c = read(os.path.join(where, a["CopyrightFile"]))
        out += ["", "=" * 100, a["Name"] + (f" ({a['Version']})" if a.get("Version") else ""), a.get("Homepage", ""),
                "License: " + a.get("License", a.get("LicenseId", "")), "", c.strip()]
        texts = license_texts(root, where, a)
        if not texts and "public domain" not in a.get("License", "").lower():
            print("no license text:", a["Id"], "|", a.get("License"), file=sys.stderr)
        for t in texts:
            out += ["", "-" * 100, f"(The license's text is under {seen[t]}, above.)" if t in seen else t]
            seen.setdefault(t, a["Name"])
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    print(re.sub(r"\n{3,}", "\n\n", "\n".join(l.rstrip() for l in "\n".join(out).split("\n"))))


main()
