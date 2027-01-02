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
PREFIX = 'harbour-storagem_'
VERBATIM = {
    ('AppearancePage', 'Sailfish'),
    ('EditFileRequestDialog', 'YYYY-MM-DDThh:mm:ssZ'),
    ('LiveAccountPage', 'Newuser Storage M'),
    ('SyncOptionsDialog', '*.tmp, cache, thumbs-*'),
}
CORRUPTED_CHARACTERS = re.compile(r'[\u2047\ufffd]')
PORTUGUESE_TERMS = {
    'Appearance': 'Aspecto',
    'Download': 'Descarregar',
    'Make available offline': 'Guardar na aplicação',
    'Offline': 'No dispositivo',
    'Offline files': 'Ficheiros guardados no dispositivo',
    'Search files': 'Pesquisar ficheiros',
    'Upload': 'Carregar',
}
ENGLISH_OFFLINE = re.compile(r'\boff[- ]?line\b', re.IGNORECASE)
REQUIRE_TRANSLATION = {
    'All transfers', 'Choose a storage folder', 'Choose folder', 'Clear', 'Clear selection',
    'Clear transfer history', 'Continuous', 'Copy diagnostic report', 'Default download folder',
    'Default sync folder', 'Filter by filename', 'Internal storage', 'Memory card',
    'No matching transfers.', 'Reset default folders', 'Single page', 'Transfer type',
}
DISTINCT_ACTIONS = (
    (('CloudActionDialog', 'Open'), ('CloudActionDialog', 'Send')),
    (('CloudWorkspace', 'Incoming'), ('CloudWorkspace', 'Outgoing')),
    (('CloudWorkspace', 'Upload'), ('SaveDownloadDialog', 'Download')),
    (('DeviceCentrePage', 'Pause backup'), ('DeviceCentrePage', 'Resume backup')),
    (('FileActionDialog', 'Move to Rubbish Bin'), ('FileActionDialog', 'Delete permanently')),
    (('ItemActionsPage', 'Create public link'), ('ItemActionsPage', 'Remove public link')),
    (('SelectionControls', 'All'), ('SelectionControls', 'Clear')),
    (('TransfersPage', 'Pause queue'), ('TransfersPage', 'Run queue')),
    (('UploadDialog', 'Select this folder'), ('UploadDialog', 'Deselect this folder')),
)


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
        entries = list(messages(path))
        catalogue = dict(entries)
        if len(entries) != len(catalogue):
            raise SystemExit(f'{language}: duplicate message keys.')
        if catalogue.keys() != expected:
            missing = expected - catalogue.keys()
            extra = catalogue.keys() - expected
            raise SystemExit(f'{language}: {len(missing)} missing and {len(extra)} obsolete messages.')
        labels = {}
        for key, translation in catalogue.items():
            context, source, _, plural = key
            if translation is None or translation.get('type'):
                raise SystemExit(f'{language}: unfinished message in {context}: {source}')
            forms = [node.text for node in translation.findall('numerusform')] if plural else [translation.text]
            tokens = Counter(PLACEHOLDER.findall(source))
            if not forms or any(not text or Counter(PLACEHOLDER.findall(text)) != tokens for text in forms):
                raise SystemExit(f'{language}: invalid translation in {context}: {source}')
            if any(CORRUPTED_CHARACTERS.search(text) for text in forms):
                raise SystemExit(f'{language}: corrupted character in {context}: {source}')
            if (context, source) in VERBATIM and forms != [source]:
                raise SystemExit(f'{language}: altered literal in {context}: {source}')
            if language != 'en' and source in REQUIRE_TRANSLATION and forms == [source]:
                raise SystemExit(f'{language}: English fallback in {context}: {source}')
            if language == 'pt':
                term = PORTUGUESE_TERMS.get(source)
                if (term is not None and forms != [term]) or any(ENGLISH_OFFLINE.search(text) for text in forms):
                    raise SystemExit(f'{language}: inconsistent terminology in {context}: {source}')
            if not plural:
                labels[context, source] = forms[0]
        for first, second in DISTINCT_ACTIONS:
            if labels[first] == labels[second]:
                raise SystemExit(f'{language}: indistinguishable actions: {first[1]} and {second[1]}')
        print(f'{language}: {len(catalogue)} messages checked')

    pending = sorted(known - catalogues.keys())
    if pending:
        print('Catalogues awaiting completion:', ', '.join(pending))
        if options.require_all:
            raise SystemExit(1)


if __name__ == '__main__':
    main()
