#!/usr/bin/env python3
"""Pin the exact already-qualified hardened worker, without recompiling it."""
import json
import pathlib
import re
import sys
from stage_sdk_probe import ROOT, require_hash, require_aarch64, sha256

PIN = ROOT / 'third_party/auth-preview-artifact.json'
OUT = '.sdk-build/auth-v003.s6MiTE6M'
SDK = '76771e3b2603bbe0d1b61d0e70861e345ae96af5'
IMAGE = 'sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008'
SOURCE_FILES = ('CMakeLists.txt','session.h','mega_backend.h','mega_backend.cpp','qualify.cpp','self_test.h','self_test.cpp','test_main.cpp')
TRANSPORT = 'third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch'
EVIDENCE = ('source-sha256.txt','worker-sha256.txt','runtime-dependencies.txt','elf-hardening.txt','elf-versions.txt','version-caps.txt','sdk-commit.txt','transport-patch-sha256.txt','builder-image-id.txt')

def small_text(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > 65536:
        raise ValueError('Invalid evidence: '+str(path))
    return path.read_text()

def derive(root):
    out=root / OUT
    if out.is_symlink() or out.resolve().parent != (root / '.sdk-build').resolve():
        raise ValueError('Unexpected local build directory')
    if small_text(out/'sdk-commit.txt').strip()!=SDK or small_text(out/'builder-image-id.txt').strip()!=IMAGE:
        raise ValueError('Wrong SDK or builder')
    patch_hash=sha256(root/TRANSPORT)
    if small_text(out/'transport-patch-sha256.txt').strip()!=patch_hash:
        raise ValueError('Strict transport patch changed')
    source={}
    for line in small_text(out/'source-sha256.txt').splitlines():
        m=re.fullmatch(r'([a-f0-9]{64})  (\S+)',line)
        if not m or m[2] not in SOURCE_FILES or m[2] in source: raise ValueError('Invalid source manifest')
        require_hash(root/'sdk-probe/auth-next'/m[2],m[1]); source[m[2]]=m[1]
    if set(source)!=set(SOURCE_FILES): raise ValueError('Missing candidate sources')
    expected=small_text(out/'worker-sha256.txt').strip()
    if not re.fullmatch(r'[a-f0-9]{64}',expected): raise ValueError('Invalid binary hash')
    require_hash(out/'megafish-auth-qualify',expected); require_aarch64(out/'megafish-auth-qualify')
    elf=small_text(out/'elf-hardening.txt')
    if not re.search(r'Type:\s+DYN',elf) or not re.search(r'Machine:\s+AArch64',elf) or 'GNU_RELRO' not in elf or 'BIND_NOW' not in elf or not re.search(r'GNU_STACK.*RW\s+0x',elf) or re.search(r'\((RPATH|RUNPATH)\)',elf):
        raise ValueError('Hardening evidence does not match qualified worker')
    deps=small_text(out/'runtime-dependencies.txt')
    if any(x in deps for x in ('not found','/megafish-sdk-work/','/tmp/','/input/')): raise ValueError('Unexpected runtime dependency')
    # This is local evidence only; neither the logs nor hashes are independent trust roots.
    return dict(kind='hardened-public-only-account-preview-v1',sdk_commit=SDK,builder_image_id=IMAGE,probe_directory=OUT,probe_sha256=expected,transport_patch_sha256=patch_hash,source_sha256=source,evidence_sha256={n:sha256(out/n) for n in EVIDENCE},qualification='Developer-reported device SSH qualification 2026-12-12; no authenticated account use; independent provenance unresolved.')

if __name__=='__main__':
    try:
        data=derive(ROOT)
        if PIN.exists():
            if PIN.is_symlink() or json.loads(PIN.read_text())!=data: raise ValueError('Existing hardened artifact pin differs')
        else: PIN.write_text(json.dumps(data,indent=2)+'\n')
        print('Previously qualified hardened SDK pinned:', data['probe_sha256'])
    except (OSError,ValueError,KeyError) as exc:
        print('BLOCKED:',exc,file=sys.stderr);sys.exit(1)
