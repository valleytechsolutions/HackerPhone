"""Build public SD resources from an explicit IEEE CSV, never from a device/card."""
import argparse, hashlib, json, pathlib, tempfile, zipfile
from build_vendor_db import build
ROOT=pathlib.Path(__file__).resolve().parents[1]
FOLDERS=('wallpapers','messages','photos','music','tones','ir')
def pack(csv,provenance,destination):
    with tempfile.TemporaryDirectory(prefix='hackerphone-sd-') as temp:
        stage=pathlib.Path(temp)
        for folder in FOLDERS:
            p=stage/'hackerphone'/folder;p.mkdir(parents=True,exist_ok=True)
            (p/'README.txt').write_text('See SD-RESOURCES.md in this pack. Add your own files here.\n',encoding='utf-8')
        count=build(csv,stage/'hackerphone/oui.bin')
        meta=stage/'hackerphone/oui.json';doc=json.loads(meta.read_text());doc.update(provenance);meta.write_text(json.dumps(doc,indent=2)+'\n',encoding='utf-8')
        (stage/'hackerphone/ssids.txt').write_text('HackerPhone-Lab\nValleytech-Test\n',encoding='utf-8')
        for name,source in [('SD-RESOURCES.md',ROOT/'docs/SD-RESOURCES.md'),('PHONE-08.md',ROOT/'docs/PHONE-08.md'),('PHONE-09.md',ROOT/'docs/PHONE-09.md'),('build_vendor_db.py',ROOT/'tools/build_vendor_db.py'),('LICENSE-HACKERPHONE.txt',ROOT/'LICENSE')]:
            (stage/name).write_bytes(source.read_bytes())
        (stage/'DATA-NOTICE.txt').write_text('IEEE MA-L allocation facts, via the pinned JimGat/CYM-SD-Assets CSV mirror.\nSource provenance and hashes: hackerphone/oui.json.\nHackerPhone code is MIT; source data and trademarks retain their own rights.\nNo CYM application code, private captures, messages or credentials are included.\n',encoding='utf-8')
        files={p.relative_to(stage).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in stage.rglob('*') if p.is_file()}
        (stage/'SHA256.json').write_text(json.dumps(files,indent=2)+'\n',encoding='utf-8')
        destination.parent.mkdir(parents=True,exist_ok=True)
        with zipfile.ZipFile(destination,'w',zipfile.ZIP_DEFLATED) as z:
            for p in sorted(stage.rglob('*')):
                if p.is_file():
                    info=zipfile.ZipInfo(p.relative_to(stage).as_posix(),(2026,10,24,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;z.writestr(info,p.read_bytes())
        print(f'SD pack: {count} vendor records, {len(files)+1} public files, {destination.stat().st_size} bytes')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('csv',type=pathlib.Path);p.add_argument('provenance',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args();pack(a.csv,json.loads(a.provenance.read_text()),a.output)
