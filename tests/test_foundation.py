import configparser
import json
import os
import pathlib
import shutil
import struct
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
from hashlib import sha256


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


class SourceTests(unittest.TestCase):
    def test_version_and_desktop(self):
        version = (ROOT / 'VERSION').read_text().strip()
        self.assertRegex(version, r'^\d+\.\d+\.\d+(?:\.\d+)?$')
        self.assertIn(f'Version: {version}', (ROOT / 'rpm/harbour-storagem.spec').read_text())
        project = (ROOT / 'storagem.pro').read_text()
        self.assertIn('TARGET = harbour-storagem', project)
        self.assertIn('DRIVEFISH_VERSION = $$cat($$PWD/VERSION)', project)
        self.assertIn('DEFINES += DRIVEFISH_VERSION=$$DRIVEFISH_VERSION', project)
        self.assertIn('setApplicationVersion(QStringLiteral(QT_STRINGIFY(DRIVEFISH_VERSION)))',
                      (ROOT / 'src/main.cpp').read_text())
        desktop = configparser.ConfigParser(interpolation=None)
        desktop.read(ROOT / 'harbour-storagem.desktop')
        self.assertEqual(desktop['X-Sailjail']['Permissions'].split(';'),
                         ['Internet', 'Secrets', 'Downloads', 'Documents', 'Pictures', 'Videos', 'Music', 'RemovableMedia', 'PublicDir', 'Audio', 'StorageMSecurityCode'])
        self.assertEqual(desktop['Desktop Entry']['Name'], 'Storage M')
        self.assertEqual(desktop['Desktop Entry']['Comment'], 'An unofficial Sailfish OS client for MEGA cloud storage')
        self.assertEqual(desktop['Desktop Entry']['Icon'], 'harbour-storagem')
        self.assertEqual(desktop['Desktop Entry']['X-Share-Methods'], 'upload;importlink;')
        self.assertEqual(desktop['X-Share Method upload']['SupportsMultipleFiles'], 'yes')
        self.assertEqual(desktop['X-Sailjail']['OrganizationName'], 'io.github.newuser124531')
        self.assertEqual(desktop['X-Sailjail']['ApplicationName'], 'StorageM')
        command = desktop['Desktop Entry']['Exec'].split()
        self.assertEqual(command, ['harbour-storagem', '%u'])
        self.assertEqual(desktop['Desktop Entry']['MimeType'].split(';')[:-1], [
            'x-url-handler/mega.nz', 'x-url-handler/www.mega.nz',
            'x-url-handler/mega.co.nz', 'x-url-handler/mega.app', 'x-scheme-handler/mega'])
        self.assertEqual(desktop['X-Share Method importlink']['Capabilities'].split(';'),
                         ['text/x-url', 'text/uri-list', 'text/plain'])
        self.assertEqual(desktop['X-Sailjail']['ExecDBus'], command[0] + ' --share')
        bus_name = '.'.join(desktop['X-Sailjail'][key] for key in ('OrganizationName', 'ApplicationName'))
        main = (ROOT / 'src/main.cpp').read_text()
        self.assertIn(f'const auto service=QStringLiteral("{bus_name}");', main)
        self.assertIn('bus.registerService(service)', main)
        self.assertIn('app->setApplicationDisplayName(QStringLiteral("Newuser Storage M"));', main)
        self.assertIn('app.setApplicationName(QStringLiteral("StorageM"));', main)
        self.assertIn('app.setOrganizationName(QStringLiteral("io.github.newuser124531"));', main)
        self.assertIn('bus.registerObject(QStringLiteral("/share/importlink"), &linkReceiver', main)
        self.assertLess(main.index('view->setSource('), main.index('bus.registerService('))
        sharing = (ROOT / 'qml/components/NativeSharing.qml').read_text()
        self.assertIn('method: "upload"', sharing)
        self.assertIn('registerName: false', sharing)
        self.assertIn('ShareResource.FilePathType', sharing)
        self.assertIn('ShareResource.StringDataType', sharing)

    def test_fresh_package_uses_independent_storage_and_services(self):
        desktop = configparser.ConfigParser(interpolation=None)
        desktop.read(ROOT / 'rpm/harbour-storagem-sync.desktop')
        self.assertEqual(desktop['X-Sailjail']['OrganizationName'], 'io.github.newuser124531')
        self.assertEqual(desktop['X-Sailjail']['ApplicationName'], 'StorageM')
        self.assertEqual(desktop['Desktop Entry']['Exec'], '/usr/bin/harbour-storagem --sync-watch')
        main = (ROOT / 'src/main.cpp').read_text()
        self.assertIn('app.setOrganizationName(QStringLiteral("io.github.newuser124531"));', main)
        self.assertIn('app.setApplicationName(QStringLiteral("StorageM"));', main)
        activation = (ROOT / 'src/linkactivation.h').read_text()
        self.assertIn('"io.github.newuser124531.StorageM.Links"', activation)
        self.assertIn('"io.github.newuser124531.StorageM.Links"', main)
        spec_text = (ROOT / 'rpm/harbour-storagem.spec').read_text()
        self.assertNotRegex(spec_text, r'(?m)^(Provides|Obsoletes|Conflicts):.*harbour-megafish')
        self.assertIn('%global app_identity %{name}', spec_text)
        self.assertNotRegex(spec_text, r'(?m)^Obsoletes:')
        session = (ROOT / 'src/rememberedsession.cpp').read_text()
        self.assertIn('QStringLiteral("SM1")+s.left(28)', session)
        self.assertIn('Secret::Identifier(id_,collection(),plugin)', session)
        self.assertIn('QStringLiteral("/remembered-session-v1.ini")', session)
        self.assertIn('SecretManager::OwnerOnlyMode', session)
        self.assertIn('".storagem-vault-"', (ROOT / 'src/vaultstorage.inc').read_text())
        folders = (ROOT / 'src/foldersync.inc').read_text()
        self.assertIn('QStringLiteral("Newuser Storage M/")', folders)
        service = (ROOT / 'rpm/systemd/harbour-storagem-sync.service').read_text()
        self.assertIn('harbour-storagem-sync.desktop -- /usr/bin/harbour-storagem --sync-watch', service)

    def test_shared_upload_review(self):
        window = (ROOT / 'qml/harbour-storagem.qml').read_text()
        review = (ROOT / 'qml/pages/SharedUploadPage.qml').read_text()
        controller = (ROOT / 'src/sharing.inc').read_text()
        replies = (ROOT / 'src/livebrowser.inc').read_text()
        self.assertIn('onSharedUploadReviewRequested: app.reviewSharedUpload()', window)
        self.assertIn('if (liveAccount.sharedFileCount > 0 && !liveAccount.active)', window)
        self.assertIn('onChanged: app.scheduleSharedUploadReview()', window)
        self.assertIn('onClicked: liveAccount.sendSharedFiles(liveAccount.folderId)', review)
        self.assertIn('if (!canMutate() || folderId != id_', controller)
        intake = controller.split('void LiveAccount::receiveSharedItems', 1)[1].split('void LiveAccount::sendSharedFiles', 1)[0]
        self.assertIn('emit sharedUploadReviewRequested()', intake)
        self.assertIn('liveAccount.expectSharedItems()', (ROOT / 'src/main.cpp').read_text())
        self.assertNotIn('uploadFrom(', intake)
        self.assertIn('sharedUploadMessage_ = tr("Upload complete.")', replies)

    def test_release_sign_in_copy(self):
        page = (ROOT / 'qml/pages/LiveAccountPage.qml').read_text()
        fallback = (ROOT / 'qml/StartupError.qml').read_text()
        browser = (ROOT / 'src/livebrowser.inc').read_text()
        self.assertNotIn('disposable test account', page)
        self.assertNotIn('Error: QML_', page + fallback)
        self.assertIn('stop(tr("Signed out of MEGA."),true)', browser)

    def test_icons(self):
        for n in (86, 108, 128, 172, 256):
            data = (ROOT / f'icons/{n}x{n}/harbour-storagem.png').read_bytes()
            self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
            self.assertEqual(struct.unpack('>II', data[16:24]), (n, n))

    def test_production_package_contains_only_runtime_workers(self):
        spec = (ROOT / 'rpm/harbour-storagem.spec').read_text()
        installed = spec.split('%install', 1)[1].split('%files', 1)[0]
        for worker in ('drivefish-live-worker', 'drivefish-media-worker'):
            self.assertIn(worker, installed)
        for lab in ('demo-worker', 'sdk-probe', 'drivefish-sdk-check', 'DiagnosticsPage.qml'):
            self.assertNotIn(lab, installed)
        self.assertIn('SecretManager::OwnerOnlyMode', (ROOT / 'src/rememberedsession.cpp').read_text())

    def test_docker_pipeline(self):
        build = (ROOT / 'tools/ci-build.sh').read_text()
        self.assertIn('git archive', build)
        self.assertIn('buildrpm -p -s harbour-storagem.spec', build)
        self.assertIn('--rm --pull=never --platform linux/arm64', build)
        self.assertIn('docker image inspect --format', build)
        self.assertNotIn('--privileged', build)
        self.assertIn('docker network disconnect', build)

    def test_store_profile_uses_public_playback_and_separate_staging(self):
        spec = (ROOT / 'rpm/harbour-storagem.spec').read_text()
        build = (ROOT / 'tools/ci-build.sh').read_text()
        player = (ROOT / 'qml/viewers/QtPlayback.qml').read_text()
        desktop = configparser.ConfigParser(interpolation=None)
        desktop.read(ROOT / 'harbour-storagem.desktop')
        self.assertIn('dist/harbour-candidate', build)
        self.assertIn('import QtMultimedia 5.6', player)
        self.assertIn('sed -i \'s/;StorageMSecurityCode$//\'', spec)
        self.assertIn('GalleryViewport GalleryPhotoEditor PdfViewport IsolatedPlayback', spec)
        self.assertIn('third_party/pdf-reader.lock', build)
        self.assertIn('BundledPdfViewport', spec)
        self.assertIn('import DriveFish.Media 1.0', (ROOT / 'qml/viewers/BundledPdfViewport.qml').read_text())
        self.assertIn('X-Share-Methods', desktop['Desktop Entry'])
        self.assertNotIn('Sharing', desktop['X-Sailjail']['Permissions'].split(';'))

    def test_sdk_pin(self):
        lock = (ROOT / 'third_party/mega-sdk.lock').read_text()
        self.assertIn('https://github.com/meganz/sdk.git', lock)
        self.assertIn('MEGA_SDK_TAG=v10.24.0', lock)
        self.assertIn('MEGA_SDK_COMMIT=f9ca0dc74d922ce7925449bed3bc1941824c79c3', lock)


class PublishGuardTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        tools = self.root / 'tools'
        tools.mkdir()
        for name in ('ci-publish.sh', 'publish-private.sh', 'common.sh', 'release_assets.py', 'build_inputs.py'):
            shutil.copy(ROOT / 'tools' / name, tools / name)
        self.version = (ROOT / 'VERSION').read_text().strip()
        (self.root / 'VERSION').write_text(self.version + '\n')
        docs = self.root / 'docs'
        docs.mkdir()
        tracker = docs / 'FEATURE-TRACKER.md'
        tracker.write_text(f'Release version `{self.version}`\n')
        (self.root / 'CHANGELOG.md').write_text(f'# Changelog\n\n## {self.version}\n\n- Release notes\n')
        subprocess.run(['git', 'init', '-q', '-b', 'main'], cwd=self.root, check=True)
        subprocess.run(['git', 'add', '.'], cwd=self.root, check=True)
        subprocess.run(['git', '-c', 'user.name=Test', '-c', 'user.email=test@example.invalid',
                        'commit', '-qm', 'Draft fixture'], cwd=self.root, check=True)
        head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=self.root, text=True).strip()

        output = self.root / 'dist/ci-release'
        output.mkdir(parents=True)
        rpm = output / f'harbour-storagem-{self.version}-1.aarch64.rpm'
        rpm.write_bytes(b'fixture rpm')
        self.codecs = output / f'storagem-{self.version}-corresponding-source.tar.gz'
        self.codecs.write_bytes(b'fixture codec source')
        (output / 'sdk-provenance.json').write_text('{}')
        subprocess.run(['python3', 'tools/release_assets.py', 'record', str(output), self.version,
                        head, 'no', str(tracker), self.codecs.name], cwd=self.root, check=True)

        bin_dir = self.root / 'bin'
        bin_dir.mkdir()
        gh = bin_dir / 'gh'
        gh.write_text("""#!/usr/bin/env python3
import hashlib
import json
import os
from pathlib import Path
import sys

args = sys.argv[1:]
path = Path(os.environ['MOCK_RELEASE'])
release = json.loads(path.read_text()) if path.exists() else None
log = Path(os.environ['MOCK_LOG'])
if args[0] == 'api':
    if '--paginate' in args:
        if 'test("^v0' in args[-1]:
            if os.environ.get('MOCK_LEGACY'):
                print(os.environ['MOCK_LEGACY'])
        elif release:
            print(json.dumps(release))
    elif args[1].endswith('/git/ref/heads/main'):
        print(os.environ['MOCK_HEAD'])
    elif '/git/ref/tags/' in args[1]:
        print(os.environ.get('MOCK_TAG', os.environ['MOCK_HEAD']))
    else:
        print(os.environ['MOCK_PRIVATE'])
elif args[:2] == ['release', 'view']:
    if not release:
        sys.exit(1)
    if args[-1] == '(.isDraft == false and .isPrerelease == true)':
        print(str(not release['draft'] and release.get('prerelease', False)).lower())
    else:
        print(str(release['draft'] or (
            'isDraft,isPrerelease' in args and release.get('prerelease', False))).lower())
elif args[:2] in (['release', 'create'], ['release', 'upload']):
    with log.open('a') as output:
        print(' '.join(args), file=output)
    if args[1] == 'create':
        notes = Path(args[args.index('--notes-file') + 1]).read_text()
        assert '- Release notes' in notes
        release = {'draft': True, 'prerelease': True, 'assets': []}
    for name in args:
        if name.startswith(('dist/ci-release/', 'dist/harbour-candidate/')) or name == 'dist/harbour-validation.txt':
            asset = Path(name)
            assert asset.name not in [row['name'] for row in release['assets']]
            checksum = hashlib.sha256(asset.read_bytes()).hexdigest()
            release['assets'].append({'name': asset.name, 'state': 'uploaded', 'digest': 'sha256:' + checksum})
    path.write_text(json.dumps(release))
elif args[:2] == ['release', 'edit']:
    with log.open('a') as output:
        print(' '.join(args), file=output)
    release['draft'] = False
    release['prerelease'] = '--prerelease=true' in args or os.environ.get('MOCK_STICKY_PRERELEASE') == 'true'
    path.write_text(json.dumps(release))
else:
    sys.exit(71)
""")
        gh.chmod(0o755)
        self.log = self.root / 'mock.log'
        self.release = self.root / 'release.json'
        self.env = dict(os.environ, PATH=str(bin_dir) + os.pathsep + os.environ['PATH'],
                        MOCK_PRIVATE='true', MOCK_HEAD=head, MOCK_LOG=str(self.log),
                        MOCK_RELEASE=str(self.release))

    def stage(self, *args, script='publish-private.sh'):
        return subprocess.run(['bash', f'tools/{script}', *args], cwd=self.root,
                              env=self.env, capture_output=True, text=True, timeout=15)

    def test_no_draft_confirmation_refused(self):
        result = self.stage()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('--draft', result.stderr)
        self.assertFalse(self.log.exists())

    def test_public_repo_refused_before_staging(self):
        self.env['MOCK_PRIVATE'] = 'false'
        result = self.stage('--draft')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('not verified private', result.stderr)
        self.assertFalse(self.log.exists())

    def test_verified_draft_includes_corresponding_source(self):
        result = self.stage('--draft')
        self.assertEqual(result.returncode, 0, result.stderr)
        args = self.log.read_text()
        self.assertIn('--draft --prerelease', args)
        self.assertIn(self.codecs.name, args)
        self.assertIn(self.codecs.name + '.sha256', args)

    def test_tampered_source_prevents_staging(self):
        self.codecs.write_bytes(b'changed')
        self.assertNotEqual(self.stage('--draft').returncode, 0)
        self.assertFalse(self.log.exists())

    def test_build_target_mismatch_prevents_staging(self):
        manifest = self.codecs.parent / 'build-info.json'
        data = json.loads(manifest.read_text())
        data['target'] = 'SailfishOS-x86_64'
        manifest.write_text(json.dumps(data))
        result = self.stage('--draft')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('expected native target', result.stderr)
        self.assertFalse(self.log.exists())

    def test_publish_resumes_verified_draft(self):
        asset = dict(name=self.codecs.name, state='uploaded', digest='sha256:' + digest(self.codecs))
        self.release.write_text(json.dumps(dict(draft=True, assets=[asset])))
        result = self.stage('--publish')
        self.assertEqual(result.returncode, 0, result.stderr)
        release = json.loads(self.release.read_text())
        self.assertFalse(release['draft'])
        self.assertEqual(len(release['assets']), 7)
        log = self.log.read_text()
        self.assertNotIn('release create', log)
        self.assertIn('release upload', log)
        self.assertIn('release edit', log)

    def test_publish_requires_a_regular_release(self):
        self.env['MOCK_STICKY_PRERELEASE'] = 'true'
        result = self.stage('--publish')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('did not confirm a regular published release', result.stderr)

    def test_prerelease_is_verified_and_repeatable(self):
        result = self.stage('--prerelease')
        self.assertEqual(result.returncode, 0, result.stderr)
        release = json.loads(self.release.read_text())
        self.assertFalse(release['draft'])
        self.assertTrue(release['prerelease'])
        self.assertEqual(len(release['assets']), 7)
        log = self.log.read_text()
        self.assertIn('--draft=false --prerelease=true --latest=false', log)
        result = self.stage('--prerelease')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.log.read_text(), log)

    def test_prerelease_leaves_regular_release_alone(self):
        self.release.write_text(json.dumps(dict(draft=False, prerelease=False, assets=[])))
        result = self.stage('--prerelease')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('already has a regular release', result.stderr)
        self.assertFalse(self.log.exists())

    def test_harbour_prerelease_requires_report_for_exact_rpm(self):
        directory = self.root / 'dist/harbour-candidate'
        shutil.move(self.codecs.parent, directory)
        manifest = directory / 'build-info.json'
        data = json.loads(manifest.read_text())
        data['profile'] = 'harbour'
        manifest.write_text(json.dumps(data))
        third_party = self.root / 'third_party'
        third_party.mkdir()
        pin = (ROOT / 'third_party/harbour-validator.lock').read_text().strip()
        (third_party / 'harbour-validator.lock').write_text(pin + '\n')
        report = self.root / 'dist/harbour-validation.txt'
        report.write_text(f'Validator revision: {pin}\nRPM SHA-256: {"0" * 64}\n'
                          f'Validation succeeded: /candidate/{data["rpm"]}\n')
        result = self.stage('--harbour-prerelease', script='ci-publish.sh')
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(self.log.exists())
        report.write_text(f'Validator revision: {pin}\nRPM SHA-256: {data["sha256"]}\n'
                          f'Validation succeeded: /candidate/{data["rpm"]}\n')
        result = self.stage('--harbour-prerelease', script='ci-publish.sh')
        self.assertEqual(result.returncode, 0, result.stderr)
        log = self.log.read_text()
        self.assertIn(f'v{self.version}-harbour.1', log)
        self.assertIn('dist/harbour-validation.txt', log)
        self.assertEqual(len(json.loads(self.release.read_text())['assets']), 8)

    def test_public_check_flags_old_assets_without_writes(self):
        self.env['MOCK_LEGACY'] = 'v0.39.4'
        result = self.stage('--check-public', script='ci-publish.sh')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('v0.39.4', result.stderr)
        self.assertFalse(self.log.exists())

    def test_public_publish_checks_visibility_and_legacy_assets(self):
        result = self.stage('--publish-public', script='ci-publish.sh')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('not verified public', result.stderr)
        self.env.update(MOCK_PRIVATE='false', MOCK_LEGACY='v0.39.4')
        result = self.stage('--publish-public', script='ci-publish.sh')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('v0.39.4', result.stderr)
        self.assertFalse(self.log.exists())
        del self.env['MOCK_LEGACY']
        result = self.stage('--publish-public', script='ci-publish.sh')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(json.loads(self.release.read_text())['draft'])

    def test_publish_preserves_conflicting_draft(self):
        asset = dict(name=self.codecs.name, state='uploaded', digest='sha256:' + '0' * 64)
        self.release.write_text(json.dumps(dict(draft=True, assets=[asset])))
        result = self.stage('--publish')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('different or incomplete asset', result.stderr)
        self.assertFalse(self.log.exists())

    def test_publish_requires_matching_tag(self):
        self.env['MOCK_TAG'] = '0' * 40
        result = self.stage('--publish')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('lightweight tag', result.stderr)
        self.assertFalse(self.log.exists())


if __name__ == '__main__': unittest.main()
