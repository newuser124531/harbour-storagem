#!/usr/bin/env python3
"""Validate build inputs and extract the upstream licence notices."""
import hashlib
import os
import pathlib
import re
import stat
import struct
import tarfile
import zipfile

def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def require_hash(path, expected):
    if path.is_symlink() or not path.is_file() or sha256(path) != expected:
        raise ValueError('Missing or SHA-256 mismatch: ' + str(path))


def require_aarch64(path):
    with path.open('rb') as stream:
        header = stream.read(64)
    if (len(header) != 64 or header[:6] != b'\x7fELF\x02\x01'
            or struct.unpack_from('<H', header, 18)[0] != 183
            or struct.unpack_from('<H', header, 16)[0] not in (2, 3)):
        raise ValueError('Expected 64-bit little-endian AArch64 ELF executable')


def is_notice(name):
    name = name.lower()
    return bool(re.match(r'^(?:licen[cs]e|copying|copyright|notice|unlicense|ofl|ftl)(?:[._-].*|$)', name))


def safe_path(name):
    p = pathlib.PurePosixPath(name)
    if p.is_absolute() or '..' in p.parts or '\\' in name or not p.parts:
        raise ValueError('Unsafe notice path: ' + name)
    return p


def write_notice(destination, relative, data):
    if not data or len(data) > 2 * 1024 * 1024:
        raise ValueError('Empty or unexpectedly large notice: ' + str(relative))
    path = destination / safe_path(str(relative))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def archive_notices(archive, destination):
    count = 0
    if archive.suffix == '.zip':
        with zipfile.ZipFile(archive) as z:
            for item in z.infolist():
                if item.is_dir() or not is_notice(pathlib.PurePosixPath(item.filename).name):
                    continue
                mode = item.external_attr >> 16
                if stat.S_ISLNK(mode) or item.file_size > 2 * 1024 * 1024:
                    raise ValueError('Invalid zip notice: ' + item.filename)
                write_notice(destination, item.filename, z.read(item))
                count += 1
    else:
        with tarfile.open(archive, 'r:*') as t:
            for item in t:
                if not item.isfile() or not is_notice(pathlib.PurePosixPath(item.name).name):
                    continue
                if item.size > 2 * 1024 * 1024:
                    raise ValueError('Oversized tar notice: ' + item.name)
                with t.extractfile(item) as stream:
                    write_notice(destination, item.name, stream.read())
                count += 1
    if not count:
        raise ValueError('No upstream licence/notice found in ' + archive.name)
    return count


def sdk_notices(sdk, destination):
    count = 0
    for parent, dirs, files in os.walk(sdk, followlinks=False):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.') and not (pathlib.Path(parent) / d).is_symlink())
        for filename in sorted(files):
            if not is_notice(filename):
                continue
            file = pathlib.Path(parent) / filename
            if file.is_symlink() or not file.is_file():
                continue
            if file.stat().st_size > 2 * 1024 * 1024:
                raise ValueError('Oversized SDK notice: ' + str(file))
            write_notice(destination, file.relative_to(sdk), file.read_bytes())
            count += 1
    if not count:
        raise ValueError('No SDK licence/notice found')
    return count
