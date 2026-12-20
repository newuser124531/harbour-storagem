#!/usr/bin/env python3
"""Pin a locally built disposable GUI worker and its build evidence."""
import json
import pathlib
import re
import sys
from stage_sdk_probe import ROOT, sha256, require_hash, require_aarch64
from pin_auth_preview import IMAGE, SDK, TRANSPORT, small_text

PIN='third_party/live-worker-artifact.json'
DOWNLOAD_PIN='third_party/download-worker-artifact.json'
UPLOAD_PIN='third_party/upload-worker-artifact.json'
MANAGE_PIN='third_party/manage-worker-artifact.json'
def pin_file(root):
    version=root/'VERSION'
    current=version.read_text().strip() if version.is_file() else ''
    return root/({'0.0.4':DOWNLOAD_PIN,'0.0.4.1':UPLOAD_PIN,'0.0.4.2':MANAGE_PIN}.get(current,PIN))
SOURCE_FILES=(
    'auth-next/mega_backend.h',
    'auth-next/session.h',
    'disposable-account/account_details.h',
    'disposable-account/live_activity.inc',
    'disposable-account/live_albums.inc',
    'disposable-account/live_backend.h',
    'disposable-account/live_cloud_actions.inc',
    'disposable-account/live_devices.inc',
    'disposable-account/live_security.inc',
    'disposable-account/live_management.inc',
    'disposable-account/live_file_requests.inc',
    'disposable-account/live_upload_checkpoint.inc',
    'disposable-account/live_request_actions.inc',
    'disposable-account/live_sessions.inc',
    'disposable-account/live_media.inc',
    'disposable-account/live_sharing.inc',
    'disposable-account/main.cpp',
    'disposable-account/target.cmake',
    'disposable-account/trial.h',
    'disposable-account/trial_test.cpp',
    'drive-next/clipboard.h',
    'drive-next/download.h',
    'drive-next/drive.h',
    'drive-next/mega_drive.cpp',
    'drive-next/mega_drive.h',
    'drive-next/mega_metadata.h',
    'drive-next/mega_views.h',
    'drive-next/progress.h',
    'drive-next/upload.h',
    'drive-next/views.h',
    'live-next/account_test.inc',
    'live-next/account_wire.h',
    'live-next/account_access.h',
    'live-next/plans.h',
    'live-next/cloud_actions.h',
    'live-next/device_centre.h',
    'live-next/transfer_batch.h',
    'live-next/drive_mount.inc',
    'live-next/main.cpp',
    'live-next/media_wire.h',
    'live-next/file_requests.h',
    'live-next/mirror_wire.h',
    'live-next/protocol.h',
    'live-next/protocol_test.cpp',
    'live-next/session_export.h',
    'live-next/session_list.h',
    'live-next/sharing.h',
    'live-next/sync_decision.h',
    'live-next/upload_checkpoint.h',
)
EVIDENCE=('source-sha256.txt','trial-sha256.txt','elf-hardening.txt','runtime-dependencies.txt','elf-versions.txt','version-caps.txt','build-context.json')

def derive(root,out):
    root=root.resolve();out=pathlib.Path(out)
    if out.is_symlink() or not out.is_dir() or out.resolve().parent!=(root/'.sdk-build').resolve() or not re.fullmatch(r'live\.[a-zA-Z0-9]{8}',out.name):
        raise ValueError('Unexpected live worker build directory')
    out=out.resolve()
    qualified=json.loads(small_text(root/'third_party/auth-preview-artifact.json'))
    context=json.loads(small_text(out/'build-context.json'))
    if context!={'target':'megafish-live-worker','builder_image_id':IMAGE,'sdk_commit':SDK,'transport_patch_sha256':sha256(root/TRANSPORT),'qualified_sha256':qualified['probe_sha256']}:
        raise ValueError('Live worker build context mismatch')
    source={}
    for line in small_text(out/'source-sha256.txt').splitlines():
        m=re.fullmatch(r'([a-f0-9]{64})  (\S+)',line)
        if not m or m[2] not in SOURCE_FILES or m[2] in source:raise ValueError('Invalid live source manifest')
        require_hash(root/'sdk-probe'/m[2],m[1]);source[m[2]]=m[1]
    if set(source)!=set(SOURCE_FILES):raise ValueError('Missing live worker source hashes')
    expected=small_text(out/'trial-sha256.txt').strip()
    if not re.fullmatch(r'[a-f0-9]{64}',expected):raise ValueError('Invalid live worker hash')
    binary=out/'megafish-live-worker';require_hash(binary,expected);require_aarch64(binary)
    elf=small_text(out/'elf-hardening.txt')
    if not re.search(r'Type:\s+DYN',elf) or not re.search(r'Machine:\s+AArch64',elf) or 'GNU_RELRO' not in elf or 'BIND_NOW' not in elf or not re.search(r'GNU_STACK.*RW\s+0x',elf) or re.search(r'\((RPATH|RUNPATH)\)',elf):raise ValueError('Live worker hardening evidence mismatch')
    if any(x in small_text(out/'runtime-dependencies.txt') for x in ('not found','/megafish-sdk-work/','/tmp/','/input/')):raise ValueError('Unexpected runtime dependency')
    for name in EVIDENCE:small_text(out/name)
    return dict(kind='disposable-gui-management-worker-v1' if (root/'VERSION').is_file() and (root/'VERSION').read_text().strip()=='0.0.4.2' else 'disposable-gui-transfer-worker-v2',probe_directory=out.relative_to(root).as_posix(),probe_sha256=expected,build_context=context,source_sha256=source,evidence_sha256={n:sha256(out/n) for n in EVIDENCE},qualification='Local build integrity only; disposable GUI cloud operations pending device test; not production approved.' if (root/'VERSION').is_file() and (root/'VERSION').read_text().strip()=='0.0.4.2' else 'Local build integrity only; disposable GUI uploads and folder creation pending device test; not production approved.')

def verified(root):
    path=pin_file(root);pin=json.loads(small_text(path));out=root/pin['probe_directory']
    if derive(root,out)!=pin:raise ValueError('Live worker pin mismatch')
    # Keep the original path for derive() so symlinked build directories
    # are rejected. Return the canonical path only after verification.
    return pin,out.resolve(strict=True)

if __name__=='__main__':
    try:
        if len(sys.argv)!=2:raise ValueError('Usage: pin_live_worker.py BUILD_DIR')
        pin=derive(ROOT,pathlib.Path(sys.argv[1]));path=pin_file(ROOT)
        if path.exists() or path.is_symlink():raise ValueError('Live worker already pinned; do not silently replace a reviewed pin')
        path.write_text(json.dumps(pin,indent=2)+'\n');print('Live worker pinned:',pin['probe_sha256'])
    except (OSError,ValueError,KeyError,TypeError) as exc:print('BLOCKED:',exc,file=sys.stderr);sys.exit(1)
