#!/usr/bin/env python3
"""Stage freshly built CI binaries and notices; never reuse workstation pins."""
import hashlib,json,pathlib,shutil,subprocess,sys
from stage_sdk_probe import archive_notices,sdk_notices,require_aarch64,require_hash

dest,out,sdk,archives=map(pathlib.Path,sys.argv[1:5])
image_ref,image=sys.argv[5:7]
root=pathlib.Path(__file__).resolve().parents[1]
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
assert image_ref=='ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64@sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008'
assert len(image)==71 and image.startswith('sha256:') and all(c in '0123456789abcdef' for c in image[7:])
commit=subprocess.check_output(['git','-C',str(sdk),'rev-parse','HEAD'],text=True).strip()
assert commit=='76771e3b2603bbe0d1b61d0e70861e345ae96af5'
dest.mkdir()
notices=dest/'notices'
counts={'mega-sdk':sdk_notices(sdk,notices/'mega-sdk')}
archive_pins={'cryptopp890.zip':'4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c','libsodium-1.0.22.tar.gz':'adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349','libuv-v1.53.0.tar.gz':'cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64'}
for name,pin in archive_pins.items():
    require_hash(archives/name,pin)
    counts[name]=archive_notices(archives/name,notices/name)
crypto=out/'vault-crypto'
assert (crypto/'include/sodium.h').is_file() and (crypto/'libsodium.a').is_file()
shutil.copytree(crypto,dest/'vault-crypto')
workers={}
for name,installed in [('megafish-auth-qualify','megafish-sdk-probe'),('megafish-live-worker','megafish-live-worker')]:
    binary=out/name
    require_aarch64(binary)
    shutil.copyfile(binary,dest/installed)
    (dest/installed).chmod(0o755)
    require_hash(dest/installed,sha(binary))
    workers[installed]=dict(sha256=sha(binary),evidence={suffix:sha(out/(name+'-'+suffix+'.txt')) for suffix in ('hardening','dependencies','versions','caps')})
# Retain the exact evidence beside notices, including runtime inventory. These
# files describe this CI build, not the previously device-qualified binary.
evidence=notices/'ci-build-evidence'
evidence.mkdir()
for p in out.glob('*.txt'): shutil.copyfile(p,evidence/p.name)
manifest=dict(schema=2,kind='native-ci-build',sdk_commit=commit,builder_image_ref=image_ref,builder_image_id=image,source_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),transport_patch_sha256=sha(root/'third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch'),archive_sha256=archive_pins,notices=counts,workers=workers,vault_library_sha256=sha(crypto/'libsodium.a'),qualification='Fresh pinned-source build and offline checks; device acceptance and independent supply-chain verification outstanding. Input hashes may differ after RPM stripping.')
codecs=out/'image-codecs'
if codecs.is_dir():
    codec_sources={}
    codec_files={}
    for row in (root/'third_party/image-codecs.lock').read_text().splitlines():
        if not row or row.startswith('#'):
            continue
        name,digest,url=row.split()
        require_hash(archives/name,digest)
        codec_sources[name]=dict(sha256=digest,url=url)
    target=dest/'image-codecs'
    target.mkdir()
    executables=[codecs/'megafish-preview']
    for name in ('libde265','libheif','libraw_r'):
        library,=codecs.glob(name+'.so.*')
        executables.append(library)
    for binary in executables:
        require_aarch64(binary)
        shutil.copyfile(binary,target/binary.name)
        (target/binary.name).chmod(0o755)
        require_hash(target/binary.name,sha(binary))
        codec_files[binary.name]=sha(binary)
    shutil.copytree(codecs/'notices',notices/'image-codecs')
    manifest['image_codecs']=dict(sources=codec_sources,binaries=codec_files)
(dest/'sdk-provenance.json').write_text(json.dumps(manifest,indent=2)+'\n')
