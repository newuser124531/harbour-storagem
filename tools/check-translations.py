#!/usr/bin/env python3
"""Check the shipped catalogues against messages extracted by Qt Linguist."""

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
CATALOGUES = ROOT / 'translations'
PLACEHOLDER = re.compile(r'%L?(?:n|[1-9][0-9]?)')
PREFIX = 'harbour-drivefish-for-mega_'


def messages(path):
    for context in ET.parse(path).getroot().findall('context'):
        for message in context.findall('message'):
            key = (context.findtext('name'), message.findtext('source'), message.findtext('comment'),
                   message.get('numerus') == 'yes')
            yield key, message.find('translation')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--lupdate', default='lupdate')
    parser.add_argument('--require-all', action='store_true')
    options = parser.parse_args()
    known = {code for code, _ in json.loads((CATALOGUES / 'languages.json').read_text(encoding='utf-8'))}
    catalogues = {path.stem[len(PREFIX):]: path for path in CATALOGUES.glob(PREFIX + '*.ts')}
    if 'en' not in catalogues or catalogues.keys() - known:
        raise SystemExit('Expected the English catalogue and language codes from languages.json.')
    with tempfile.TemporaryDirectory() as temporary:
        extracted = Path(temporary) / 'source.ts'
        subprocess.run([options.lupdate, 'qml', 'src', '-extensions', 'qml,js,cpp,h,inc',
                        '-no-obsolete', '-locations', 'none', '-ts', extracted], cwd=ROOT, check=True)
        expected = {key for key, _ in messages(extracted)}

    for language, path in sorted(catalogues.items()):
        catalogue = dict(messages(path))
        if catalogue.keys() != expected:
            missing = expected - catalogue.keys()
            extra = catalogue.keys() - expected
            raise SystemExit(f'{language}: {len(missing)} missing and {len(extra)} obsolete messages.')
        for key, translation in catalogue.items():
            context, source, _, plural = key
            if translation is None or translation.get('type'):
                raise SystemExit(f'{language}: unfinished message in {context}: {source}')
            forms = [node.text for node in translation.findall('numerusform')] if plural else [translation.text]
            tokens = Counter(PLACEHOLDER.findall(source))
            if not forms or any(not text or Counter(PLACEHOLDER.findall(text)) != tokens for text in forms):
                raise SystemExit(f'{language}: invalid translation in {context}: {source}')
        print(f'{language}: {len(catalogue)} messages checked')

    pending = sorted(known - catalogues.keys())
    if pending:
        print('Catalogues awaiting completion:', ', '.join(pending))
        if options.require_all:
            raise SystemExit(1)


if __name__ == '__main__':
    main()
