"""Build the Activity macro tweak with the iPhoneOS SDK."""
from pathlib import Path
import json
import subprocess
import zipfile

from audit_imports import audit, inspect_imports
from rebuild_linker_hotfix import digest, package_ipa, run

root = Path(__file__).resolve().parent.parent
source = root / "activity-macro"
output = root / "macro-output"
output.mkdir(exist_ok=True)
original = output / "base.ipa"
ipa = output / "TikTok-47.4.0-Auto-Repost-0.3.1.ipa"
dylib = output / "RepostSettings.dylib"
source_zip = output / "TikTok-Auto-Repost-0.3.1-Source.zip"

base_url = ("https://github.com/risoekppoo-cyber/q7m4-zorbax-91n6-vexulo/releases/"
            "download/v0.2.1-hotfix/TikTok-47.4.0-Auto-Repost-0.2.1-hotfix.ipa")
run("node", source / "test-settings.cjs")
run("clang", source / "test-policy.c", "-o", output / "test-policy")
run(output / "test-policy")

generated = output / "RepostSettings.generated.m"
html = json.dumps((source / "settings.html").read_text(encoding="utf-8"), ensure_ascii=False)
generated.write_text((source / "RepostSettings.m").read_text().replace("@RP_HTML", "@" + html), encoding="utf-8")
sdk = subprocess.check_output(["xcrun", "--sdk", "iphoneos", "--show-sdk-path"], text=True).strip()
run("xcrun", "--sdk", "iphoneos", "clang", "-target", "arm64-apple-ios14.0", "-isysroot", sdk,
    "-I", source, "-fobjc-arc", "-fblocks", "-O2", "-dynamiclib", "-install_name", "@rpath/RepostSettings.dylib",
    "-framework", "Foundation", "-framework", "UIKit", "-framework", "WebKit", "-framework", "CoreFoundation",
    generated, "-o", dylib)
run("codesign", "--force", "--sign", "-", dylib)
run("codesign", "--verify", "--strict", dylib)
report = audit(inspect_imports(dylib.read_bytes()))
(output / "imports.json").write_text(json.dumps(report, indent=2) + "\n")

run("curl", "--fail", "--location", "--retry", "3", "--connect-timeout", "30", "--max-time", "600",
    base_url, "--output", original)
expected = "4e098978237c3fb0bf4f32dc7e4e00a3fd1db9b66ca55c025b96ccac2c98d7b9"
if digest(original) != expected:
    raise ValueError("Base IPA digest changed")
package_ipa(original, ipa, dylib.read_bytes())
with zipfile.ZipFile(source_zip, "w", zipfile.ZIP_DEFLATED) as archive:
    for path in sorted(source.iterdir()):
        if path.is_file():
            archive.write(path, path.name)
    archive.write(dylib, dylib.name)
    archive.write(root / "tools" / "audit_imports.py", "audit_imports.py")

notes = (source / "README.md").read_text(encoding="utf-8")
(output / "release-notes.md").write_text(notes + "\nIPA SHA-256: " + digest(ipa) + "\n", encoding="utf-8")
print("Validated packaged IPA SHA-256:", digest(ipa), flush=True)
