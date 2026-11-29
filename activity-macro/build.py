"""Windows LLVM build of the foreground repost tweak; no Apple SDK headers required."""
from pathlib import Path
import subprocess, json, zipfile, struct, hashlib, sys, copy

ROOT=Path(__file__).resolve().parent
LLVM=Path(r'C:\Program Files\LLVM\bin')
def run(*args):
    result=subprocess.run([str(x) for x in args],capture_output=True,text=True)
    if result.returncode:
        print(result.stdout);print(result.stderr);result.check_returncode()
    return result.stdout

source=(ROOT/'RepostSettings.m').read_text(encoding='utf-8').replace('@RP_HTML','@'+json.dumps((ROOT/'settings.html').read_text(encoding='utf-8'),ensure_ascii=False))
(ROOT/'RepostSettings.generated.m').write_text(source,encoding='utf-8')
print(run(LLVM/'clang.exe','-target','arm64-apple-ios14.0','-fobjc-arc','-fblocks','-O2','-c',ROOT/'RepostSettings.generated.m','-o',ROOT/'RepostSettings.o'))
symbols=run(LLVM/'llvm-nm.exe','--undefined-only',ROOT/'RepostSettings.o').splitlines()
groups={k:[] for k in ['Foundation','UIKit','WebKit','CoreFoundation','objc','System']}
for symbol in symbols:
    symbol=symbol.strip()
    if not symbol: continue
    if '$' in symbol:
        name=symbol.split('$',1)[1].lstrip('_')
        lib='UIKit' if name.startswith('UI') else 'WebKit' if name.startswith('WK') else 'objc' if name=='NSObject' else 'Foundation'
    elif symbol=='___CFConstantStringClassReference': lib='CoreFoundation'
    elif 'Block' in symbol or 'dispatch' in symbol: lib='System'
    elif symbol.startswith(('_objc_', '__objc_', '_class_', '_object_', '_method_', '_sel_', '_protocol_')) or symbol=='___objc_personality_v0': lib='objc'
    else: lib='System'
    groups[lib].append(symbol)
stubs=[]
for lib,names in groups.items():
    install=f'/usr/lib/lib{lib}.A.dylib' if lib=='objc' else '/usr/lib/libSystem.B.dylib' if lib=='System' else f'/System/Library/Frameworks/{lib}.framework/{lib}'
    p=ROOT/(lib+'.tbd')
    p.write_text('--- !tapi-tbd-v3\narchs: [ arm64 ]\nplatform: ios\ninstall-name: '+install+'\nexports:\n  - archs: [ arm64 ]\n    symbols: [ '+', '.join("'"+s+"'" for s in names)+' ]\n...\n')
    stubs.append(p)
print(run(LLVM/'ld64.lld.exe','-dylib','-arch','arm64','-platform_version','ios','14.0','17.0','-install_name','@rpath/RepostSettings.dylib','-adhoc_codesign','-o',ROOT/'RepostSettings.dylib',ROOT/'RepostSettings.o',*stubs))
print('Built RepostSettings.dylib')

def inject(binary):
    b=bytearray(binary)
    if b[:4]!=b'\xcf\xfa\xed\xfe':raise ValueError('Expected thin little-endian 64-bit Mach-O')
    count,size=struct.unpack_from('<II',b,16)
    off=32;first=len(b)
    for _ in range(count):
        cmd,sz=struct.unpack_from('<II',b,off)
        if cmd==0x19:
            for i in range(struct.unpack_from('<I',b,off+64)[0]):
                p=off+72+i*80
                secsize,secoff=struct.unpack_from('<QI',b,p+40)
                if secsize and secoff:first=min(first,secoff)
        if cmd==0xc:
            start=struct.unpack_from('<I',b,off+8)[0]
            if b[off+start:off+sz].split(b'\0')[0]==b'@rpath/RepostSettings.dylib':raise ValueError('Already injected')
        off+=sz
    name=b'@rpath/RepostSettings.dylib\0';newsize=(24+len(name)+7)&~7
    end=32+size
    if end+newsize>first or any(b[end:end+newsize]):raise ValueError('Insufficient zeroed Mach-O header padding')
    command=struct.pack('<IIIIII',0xc,newsize,24,0,0x10000,0x10000)+name
    b[end:end+newsize]=command.ljust(newsize,b'\0')
    struct.pack_into('<II',b,16,count+1,size+newsize)
    return bytes(b)

if len(sys.argv)>1:
    original=Path(sys.argv[1]);destination=ROOT/'TikTok-47.4.0-Auto-Repost-0.3.0.ipa'
    with zipfile.ZipFile(original) as src, zipfile.ZipFile(destination,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as dst:
        ordered=sorted(src.infolist(),key=lambda x:x.header_offset)
        for idx,item in enumerate(ordered):
            if item.filename=='Payload/TikTok.app/TikTok':
                dst.writestr(item,inject(src.read(item.filename)))
                continue
            # Preserve original compressed streams and metadata without recompression.
            end=ordered[idx+1].header_offset if idx+1<len(ordered) else src.start_dir
            source_offset=item.header_offset
            entry=copy.copy(item);entry.header_offset=dst.fp.tell()
            src.fp.seek(source_offset);remaining=end-source_offset
            while remaining:
                chunk=src.fp.read(min(1048576,remaining))
                if not chunk:raise IOError('Unexpected end of source IPA')
                dst.fp.write(chunk);remaining-=len(chunk)
            dst.filelist.append(entry);dst.NameToInfo[entry.filename]=entry
            dst.start_dir=dst.fp.tell();dst._didModify=True
        dst.write(ROOT/'RepostSettings.dylib','Payload/TikTok.app/Frameworks/RepostSettings.dylib')
    with zipfile.ZipFile(destination) as z:
        assert z.testzip() is None
        assert b'@rpath/RepostSettings.dylib' in z.read('Payload/TikTok.app/TikTok')
        assert z.read('Payload/TikTok.app/Frameworks/RepostSettings.dylib')==(ROOT/'RepostSettings.dylib').read_bytes()
    print(destination)
    print('SHA256',hashlib.sha256(destination.read_bytes()).hexdigest())
