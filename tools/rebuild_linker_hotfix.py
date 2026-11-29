"""Rebuild the existing 0.2.0 tweak with Apple's SDK and publishable artifacts."""
from pathlib import Path
import copy
import hashlib
import json
import shutil
import subprocess
import sys
import zipfile
from audit_imports import inspect_imports, audit

ROOT = Path(__file__).resolve().parent.parent
WORK = ROOT / "hotfix-work"
SOURCE = WORK / "source"
OUTPUT = ROOT / "hotfix-output"
BASE = "https://github.com/risoekppoo-cyber/q7m4-zorbax-91n6-vexulo/releases/download/v0.2.0-experimental/"
SOURCE_NAME = "TikTok-Auto-Repost-0.2.0-Source.zip"
IPA_NAME = "TikTok-47.4.0-Auto-Repost-0.2.0.ipa"
NEW_IPA = "TikTok-47.4.0-Auto-Repost-0.2.1-hotfix.ipa"
NEW_SOURCE = "TikTok-Auto-Repost-0.2.1-hotfix-Source.zip"
ENTRY = "Payload/TikTok.app/Frameworks/RepostSettings.dylib"

def run(*args):
    subprocess.run([str(x) for x in args], check=True)

def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()

def download(name, expected):
    target = WORK / name
    run("curl", "--fail", "--location", "--retry", "3", "--connect-timeout", "30", "--max-time", "600", BASE + name, "--output", target)
    assert digest(target) == expected, "Input SHA-256 mismatch: " + name
    return target

def package_ipa(original, destination, dylib):
    # Preserve every original compressed stream except the corrected tweak.
    with zipfile.ZipFile(original) as src, zipfile.ZipFile(destination, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=1) as dst:
        ordered = sorted(src.infolist(), key=lambda item: item.header_offset)
        replacements = 0
        for index, item in enumerate(ordered):
            if item.filename == ENTRY:
                dst.writestr(item, dylib)
                replacements += 1
                continue
            end = ordered[index + 1].header_offset if index + 1 < len(ordered) else src.start_dir
            entry = copy.copy(item)
            entry.header_offset = dst.fp.tell()
            src.fp.seek(item.header_offset)
            remaining = end - item.header_offset
            while remaining:
                chunk = src.fp.read(min(1024 * 1024, remaining))
                if not chunk:
                    raise IOError("Unexpected EOF")
                dst.fp.write(chunk)
                remaining -= len(chunk)
            dst.filelist.append(entry)
            dst.NameToInfo[entry.filename] = entry
            dst.start_dir = dst.fp.tell()
            dst._didModify = True
        assert replacements == 1
    with zipfile.ZipFile(original) as before, zipfile.ZipFile(destination) as after:
        assert after.testzip() is None, "IPA CRC validation failed"
        assert set(before.namelist()) == set(after.namelist())
        assert after.read(ENTRY) == dylib
        for item in before.infolist():
            if item.filename != ENTRY:
                new = after.getinfo(item.filename)
                assert (item.CRC, item.file_size, item.compress_size) == (new.CRC, new.file_size, new.compress_size)
        executable = "Payload/TikTok.app/TikTok"
        assert before.read(executable) == after.read(executable), "App executable changed"

def main():
    if sys.platform != "darwin":
        raise RuntimeError("This hotfix builder requires macOS with the iPhoneOS SDK")
    WORK.mkdir(exist_ok=True)
    SOURCE.mkdir(exist_ok=True)
    OUTPUT.mkdir(exist_ok=True)
    source_zip = download(SOURCE_NAME, "701975732b11676209c857e591cbef6a18fed9aeac7a2d71a10e3f8e539cc268")
    original = download(IPA_NAME, "59e4fc5be9c6007954ee1682247f7601ec30998704acc063beca1880aa572f22")
    with zipfile.ZipFile(source_zip) as archive:
        archive.extractall(SOURCE)
    with zipfile.ZipFile(original) as archive:
        old_report = inspect_imports(archive.read(ENTRY))
    (OUTPUT / "previous-imports.json").write_text(json.dumps(old_report, indent=2) + "\n")
    print("Previous unwind bindings:", {s: lib for s, lib in old_report["imports"].items() if "Unwind_" in s}, flush=True)
    # Also fix the original Windows stub generator so the bug cannot recur there.
    builder = SOURCE / "build.py"
    value = builder.read_text()
    old = "    else: lib='objc'"
    new = "    elif symbol.startswith(('_objc_', '__objc_', '_class_', '_object_', '_method_', '_sel_', '_protocol_')) or symbol=='___objc_personality_v0': lib='objc'\n    else: lib='System'"
    assert old in value, "Windows builder layout changed"
    value = value.replace(old, new, 1)
    value = value.replace("TikTok-47.4.0-Auto-Repost-0.2.0.ipa", NEW_IPA)
    value = value.replace("print('Built RepostSettings.dylib')", "print('Built RepostSettings.dylib')\nprint(run(sys.executable, ROOT/'audit_imports.py', ROOT/'RepostSettings.dylib', '--out', ROOT/'imports.json'))")
    builder.write_text(value)
    shutil.copyfile(ROOT / "tools" / "audit_imports.py", SOURCE / "audit_imports.py")
    shutil.copyfile(__file__, SOURCE / "rebuild_linker_hotfix.py")
    for name in ("settings.html", "README.md"):
        path = SOURCE / name
        path.write_text(path.read_text().replace("0.2.0", "0.2.1-hotfix"))
    readme = SOURCE / "README.md"
    readme.write_text("# Linker hotfix 0.2.1\n\nFixes the launch-time missing _Unwind_Resume symbol. The tweak is rebuilt with Apple's iPhoneOS SDK; system C/unwind imports no longer bind to libobjc. Import-library ordinals are audited before packaging. On-device automation still requires testing.\n\n" + readme.read_text())
    source = (SOURCE / "RepostSettings.m").read_text().replace("@RP_HTML", "@" + json.dumps((SOURCE / "settings.html").read_text(), ensure_ascii=False))
    generated = SOURCE / "RepostSettings.generated.m"
    generated.write_text(source)
    sdk = subprocess.check_output(["xcrun", "--sdk", "iphoneos", "--show-sdk-path"], text=True).strip()
    dylib = SOURCE / "RepostSettings.dylib"
    run("xcrun", "--sdk", "iphoneos", "clang", "-target", "arm64-apple-ios14.0", "-isysroot", sdk,
        "-fobjc-arc", "-fblocks", "-O2", "-dynamiclib", "-install_name", "@rpath/RepostSettings.dylib",
        "-framework", "Foundation", "-framework", "UIKit", "-framework", "WebKit", "-framework", "CoreFoundation",
        generated, "-o", dylib)
    run("codesign", "--force", "--sign", "-", dylib)
    run("codesign", "--verify", "--strict", dylib)
    report = audit(inspect_imports(dylib.read_bytes()))
    (OUTPUT / "imports.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Corrected unwind bindings:", {s: lib for s, lib in report["imports"].items() if "Unwind_" in s}, flush=True)
    # Regression tests use the same policy and UI code that the IPA embeds.
    run("node", SOURCE / "test-settings.cjs")
    run("clang", SOURCE / "test-policy.c", "-o", WORK / "test-policy")
    run(WORK / "test-policy")
    package_ipa(original, OUTPUT / NEW_IPA, dylib.read_bytes())
    with zipfile.ZipFile(OUTPUT / NEW_SOURCE, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in ("README.md", "RepostSettings.m", "RepostAutomation.inc", "RPPolicy.h", "settings.html",
                     "build.py", "test-settings.cjs", "test-policy.c", "RepostSettings.dylib", "audit_imports.py", "rebuild_linker_hotfix.py"):
            archive.write(SOURCE / name, name)
    files = [NEW_IPA, NEW_SOURCE, "imports.json", "previous-imports.json"]
    hashes = "".join(digest(OUTPUT / name) + "  " + name + "\n" for name in files)
    (OUTPUT / "SHA256SUMS.txt").write_text(hashes)
    print(hashes, flush=True)
    (OUTPUT / "release-notes.md").write_text(
        "Fixes the launch-time missing _Unwind_Resume symbol in RepostSettings.dylib.\n\n"
        "Rebuilt against Apple's iPhoneOS SDK. Corrected import-library ordinals are recorded in imports.json; "
        "the original incorrect bindings are in previous-imports.json. The Windows builder has also been fixed and now runs the import audit.\n\n"
        "Validation: arm64 iOS compilation, ad-hoc dylib signature verification, import binding audit, settings tests, "
        "all 256 submission-policy combinations, IPA CRCs, exact injected dylib bytes and unchanged other IPA entries.\n\n"
        "Install this IPA as an update in LiveContainer using your existing signing setup. Do not uninstall first. "
        "Automatic reposting remains experimental and has not been runtime-tested on an iPhone. Start with a limit of 1.\n\n"
        "IPA SHA-256: " + digest(OUTPUT / NEW_IPA) + "\n"
    )
    print("Hotfix build and validation complete", flush=True)

if __name__ == "__main__":
    main()
