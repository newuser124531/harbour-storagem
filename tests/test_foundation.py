import configparser
import importlib.util
import json
import os
import pathlib
import shutil
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

ROOT = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('release_meta', ROOT / 'tools/release_meta.py')
meta = importlib.util.module_from_spec(spec)
spec.loader.exec_module(meta)


class SourceTests(unittest.TestCase):
    def test_version_and_desktop(self):
        version = (ROOT / 'VERSION').read_text().strip()
        self.assertRegex(version, r'^\d+\.\d+\.\d+(?:\.\d+)?$')
        self.assertIn(f'Version: {version}', (ROOT / 'rpm/harbour-drivefish-for-mega.spec').read_text())
        desktop = configparser.ConfigParser(interpolation=None)
        desktop.read(ROOT / 'harbour-megafish.desktop')
        self.assertEqual(desktop['X-Sailjail']['Permissions'].split(';'),
                         ['Internet', 'Secrets', 'Downloads', 'Documents', 'Pictures', 'Videos', 'Music', 'RemovableMedia', 'Sharing'])
        self.assertEqual(desktop['Desktop Entry']['Name'], 'DriveFish for MEGA')
        self.assertEqual(desktop['Desktop Entry']['Icon'], 'harbour-megafish')
        self.assertEqual(desktop['Desktop Entry']['X-Share-Methods'], 'upload;importlink;')
        self.assertEqual(desktop['X-Share Method upload']['SupportsMultipleFiles'], 'yes')
        self.assertEqual(desktop['X-Sailjail']['OrganizationName'], 'org.megafish')
        self.assertEqual(desktop['X-Sailjail']['ApplicationName'], 'MegaFish')
        command = desktop['Desktop Entry']['Exec'].split()
        self.assertEqual(command, ['harbour-megafish', '%u'])
        self.assertEqual(desktop['Desktop Entry']['MimeType'].split(';')[:-1], [
            'x-url-handler/mega.nz', 'x-url-handler/www.mega.nz',
            'x-url-handler/mega.co.nz', 'x-scheme-handler/mega'])
        self.assertEqual(desktop['X-Share Method importlink']['Capabilities'].split(';'),
                         ['text/x-url', 'text/uri-list', 'text/plain'])
        self.assertEqual(desktop['X-Sailjail']['ExecDBus'], '/usr/bin/' + command[0] + ' --share')
        bus_name = '.'.join(desktop['X-Sailjail'][key] for key in ('OrganizationName', 'ApplicationName'))
        main = (ROOT / 'src/main.cpp').read_text()
        self.assertIn(f'const auto service=QStringLiteral("{bus_name}");', main)
        self.assertIn('bus.registerService(service)', main)
        self.assertIn('app->setApplicationDisplayName(QStringLiteral("DriveFish for MEGA"));', main)
        self.assertIn('app->setApplicationName(QStringLiteral("MegaFish"));', main)
        self.assertIn('app->setOrganizationName(QStringLiteral("org.megafish"));', main)
        self.assertIn('bus.registerObject(QStringLiteral("/share/importlink"), &linkReceiver', main)
        self.assertLess(main.index('view->setSource('), main.index('bus.registerService('))
        sharing = (ROOT / 'qml/components/NativeSharing.qml').read_text()
        self.assertIn('method: "upload"', sharing)
        self.assertIn('registerName: false', sharing)
        self.assertIn('ShareResource.FilePathType', sharing)
        self.assertIn('ShareResource.StringDataType', sharing)

    def test_shared_upload_review(self):
        window = (ROOT / 'qml/harbour-megafish.qml').read_text()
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

    def test_icons(self):
        for n in (86, 108, 128, 256):
            data = (ROOT / f'icons/{n}x{n}/harbour-megafish.png').read_bytes()
            self.assertEqual(data[:8], b'\x89PNG\r\n\x1a\n')
            self.assertEqual(struct.unpack('>II', data[16:24]), (n, n))

    def test_security_invariants(self):
        cpp = (ROOT / 'src/diagnostics.cpp').read_text()
        self.assertIn('SecretManager::OwnerOnlyMode', cpp)
        self.assertIn('SecretManager::DeviceLockRelock', cpp)
        self.assertIn('DefaultEncryptedStoragePluginName', cpp)
        self.assertIn('org.sailfishos.secrets.plugin.encryptedstorage.sqlcipher', cpp)
        self.assertIn('if (info.name() == sqlCipher)', cpp)
        self.assertIn('errorName(result.errorCode())', cpp)
        self.assertIn('https://sailfishos.org/', cpp)
        self.assertIn('req->setEncryptionPluginName(storagePlugin_)', cpp)
        self.assertIn('deadline_.start(60000)', cpp)
        self.assertIn('https://g.api.mega.co.nz/cs', cpp)
        self.assertIn('networkManager_.get(request)', cpp)
        self.assertIn('sdkProcess_ != nullptr', (ROOT / 'src/diagnostics.h').read_text())
        self.assertIn('QProcess::FailedToStart', cpp)
        self.assertIn('/usr/libexec/harbour-megafish/megafish-sdk-probe', cpp)
        self.assertIn('QTimer::singleShot(mode == PublicRequest ? 35000 : 15000', cpp)
        self.assertNotIn('ignoreSslErrors(', cpp)
        self.assertNotIn('waitForFinished(', cpp)
        self.assertIn('QSettings::IniFormat', cpp)
        self.assertNotIn('errorMessage()', cpp)
        self.assertNotIn('MegaFish-Diagnostic-v001', cpp)
        self.assertIn('QStringLiteral("MGF")', cpp)
        self.assertIn('QCryptographicHash::Sha256).toHex().left(28)', cpp)
        self.assertIn('SecretManager::DefaultEncryptionPluginName', cpp)
        self.assertIn('Qt::QueuedConnection', cpp)
        self.assertIn('QGuiApplication::applicationState() == Qt::ApplicationActive', cpp)
        self.assertNotIn('login(', cpp)
        self.assertIn('MEGA::SDKlib', (ROOT / 'sdk-probe/CMakeLists.txt').read_text())

    def test_recovery_guards(self):
        cpp = (ROOT / 'src/diagnostics.cpp').read_text()
        qml = (ROOT / 'qml/pages/DiagnosticsPage.qml').read_text()
        self.assertIn('QStandardPaths::AppConfigLocation', cpp)
        self.assertIn('processLock_->tryLock(0)', cpp)
        self.assertIn('if (inFlight == bootId_)', cpp)
        self.assertIn('restartBlocked_ = true', cpp)
        self.assertIn('journal_.setValue(pendingKey, bootId_)', cpp)
        start = cpp.index('journal_.setValue(pendingKey, bootId_)')
        self.assertLess(start, cpp.index('request->startRequest()', start))
        self.assertIn('!guard || pending_ != request', cpp)
        self.assertIn('else if (deleting) clearFixture(success)', cpp)
        self.assertIn('if (deleted && fullCycle)', cpp)
        self.assertIn('enabled: diagnostics.canAdvance', qml)
        self.assertIn('enabled: diagnostics.canCleanup', qml)
        self.assertNotIn('nordpassfish-lab-v0051-', cpp)
        self.assertNotIn('DeviceLockKeepUnlocked', cpp)

    def test_docker_pipeline(self):
        common = (ROOT / 'tools/common.sh').read_text()
        build = (ROOT / 'tools/build.sh').read_text()
        probe = (ROOT / 'tools/probe-sdk.sh').read_text()
        self.assertIn('docker-sailfishos-builder-aarch64:5.2.0.15', common)
        self.assertIn('git archive', build)
        self.assertIn('buildrpm -p -s harbour-drivefish-for-mega.spec', build)
        self.assertIn('linux/arm64', build)
        self.assertIn('linux/arm64', probe)
        self.assertNotIn('--privileged', build + probe)
        self.assertNotIn('SFDK', build + probe)

    def test_sdk_pin(self):
        lock = (ROOT / 'third_party/mega-sdk.lock').read_text()
        self.assertIn('https://github.com/meganz/sdk.git', lock)
        self.assertIn('MEGA_SDK_TAG=v10.22.0', lock)
        self.assertIn('MEGA_SDK_COMMIT=76771e3b2603bbe0d1b61d0e70861e345ae96af5', lock)

    def test_target_selection(self):
        self.assertEqual(meta.select_target('├── SailfishOS-5.0.0.62-aarch64 sdk-provided\nSailfishOS-5.0.0.62-armv7hl'), 'SailfishOS-5.0.0.62-aarch64')
        with self.assertRaises(ValueError):
            meta.select_target('SailfishOS-5.0.0.62-aarch64\nSailfishOS-5.0.0.72-aarch64')
        with self.assertRaises(ValueError):
            meta.select_target('SailfishOS-5.0.0.62-i486')

    def test_device_selection(self):
        text = '#0 "Sailfish OS Emulator"\n    emulator autodetected\n#1 "My Jolla"\n    hardware manually configured\n'
        self.assertEqual(meta.select_device(text), 'My Jolla')
        with self.assertRaises(ValueError):
            meta.select_device(text + '#2 "Other Jolla"\n hardware')
        with self.assertRaises(ValueError):
            meta.select_device('#0 "Emulator"\n emulator')


class ProvenanceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        (self.root / 'VERSION').write_text('0.0.1\n')
        (self.root / 'RPMS').mkdir()
        self.rpm = self.root / 'RPMS/harbour-drivefish-for-mega-0.0.1-1.aarch64.rpm'
        self.rpm.write_bytes(b'\xed\xab\xee\xdbsynthetic fixture')
        self.root_patch = patch.object(meta, 'ROOT', self.root)
        self.head_patch = patch.object(meta, 'git_head', return_value='a' * 40)
        self.root_patch.start(); self.head_patch.start()
        self.addCleanup(self.root_patch.stop); self.addCleanup(self.head_patch.stop)

    def test_record_verify(self):
        self.assertEqual(meta.record('SailfishOS-5.0.0.62-aarch64'), 'RPMS/' + self.rpm.name)
        self.assertEqual(meta.verify(), 'RPMS/' + self.rpm.name)

    def test_sdk_provenance_required_and_tamper_refused(self):
        (self.root / 'VERSION').write_text('0.0.2\n')
        new = self.rpm.with_name('harbour-drivefish-for-mega-0.0.2-1.aarch64.rpm')
        self.rpm.rename(new)
        (self.root / 'third_party').mkdir()
        lock = {'sdk_commit': 'a' * 40, 'probe_sha256': 'b' * 64}
        (self.root / 'third_party/sdk-probe-artifact.json').write_text(json.dumps(lock))
        with self.assertRaises(FileNotFoundError):
            meta.record('SailfishOS-5.2.0.15-aarch64')
        manifest = self.root / 'dist/sdk-provenance.json'
        manifest.write_text(json.dumps({'sdk_commit': lock['sdk_commit'], 'input_probe_sha256': lock['probe_sha256']}))
        meta.record('SailfishOS-5.2.0.15-aarch64')
        self.assertEqual(meta.verify(), 'RPMS/' + new.name)
        manifest.write_text('{}')
        with self.assertRaisesRegex(ValueError, 'SDK provenance checksum'):
            meta.verify()

    def test_tampered_rpm_refused(self):
        meta.record('SailfishOS-5.0.0.62-aarch64')
        self.rpm.write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'checksum'):
            meta.verify()

    def test_wrong_revision_refused(self):
        meta.record('SailfishOS-5.0.0.62-aarch64')
        with patch.object(meta, 'git_head', return_value='b' * 40):
            with self.assertRaisesRegex(ValueError, 'revision'):
                meta.verify()

    def test_wrong_architecture_refused(self):
        self.rpm.rename(self.rpm.with_name(self.rpm.name.replace('aarch64', 'x86_64')))
        with self.assertRaises(ValueError):
            meta.record('SailfishOS-5.0.0.62-aarch64')

    def test_wrong_magic_refused(self):
        self.rpm.write_bytes(b'not rpm')
        with self.assertRaisesRegex(ValueError, 'magic'):
            meta.record('SailfishOS-5.0.0.62-aarch64')

    def test_multiple_rpms_refused(self):
        (self.rpm.parent / 'harbour-drivefish-for-mega-0.0.1-2.aarch64.rpm').write_bytes(b'fixture')
        with self.assertRaises(ValueError):
            meta.record('SailfishOS-5.0.0.62-aarch64')

    def test_bad_path_refused(self):
        meta.record('SailfishOS-5.0.0.62-aarch64')
        p = self.root / 'dist/build-info.json'
        info = json.loads(p.read_text()); info['rpm'] = '../wrong.rpm'; p.write_text(json.dumps(info))
        with self.assertRaisesRegex(ValueError, 'outside'):
            meta.verify()


class PublishGuardTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        tools = self.root / 'tools'
        tools.mkdir()
        for name in ('ci-publish.sh', 'publish-private.sh'):
            shutil.copy(ROOT / 'tools' / name, tools / name)
        self.version = '0.38.0'
        (self.root / 'VERSION').write_text(self.version + '\n')
        docs = self.root / 'docs'
        docs.mkdir()
        tracker = docs / 'MegaFish-feature-tracker.md'
        tracker.write_text(f'Release version `{self.version}`\n')
        (docs / f'RELEASE-{self.version}.md').write_text('Release notes\n')
        subprocess.run(['git', 'init', '-q', '-b', 'main'], cwd=self.root, check=True)
        subprocess.run(['git', 'add', '.'], cwd=self.root, check=True)
        subprocess.run(['git', '-c', 'user.name=Test', '-c', 'user.email=test@example.invalid',
                        'commit', '-qm', 'Draft fixture'], cwd=self.root, check=True)
        head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=self.root, text=True).strip()

        output = self.root / 'dist/ci-release'
        output.mkdir(parents=True)
        rpm = output / f'harbour-drivefish-for-mega-{self.version}-1.aarch64.rpm'
        rpm.write_bytes(b'fixture rpm')
        self.codecs = output / f'drivefish-for-mega-{self.version}-corresponding-source.tar.gz'
        self.codecs.write_bytes(b'fixture codec source')
        provenance = output / 'sdk-provenance.json'
        provenance.write_text('{}')
        shutil.copy(tracker, output / f'drivefish-for-mega-{self.version}-feature-tracker.md')
        for file in (rpm, self.codecs):
            (output / (file.name + '.sha256')).write_text(f'{meta.sha256(file)}  {file.name}\n')
        info = dict(version=self.version, commit=head, rpm=rpm.name, sha256=meta.sha256(rpm),
                    corresponding_source=self.codecs.name, corresponding_source_sha256=meta.sha256(self.codecs),
                    sdk_provenance_sha256=meta.sha256(provenance), feature_tracker_sha256=meta.sha256(tracker))
        (output / 'build-info.json').write_text(json.dumps(info))

        bin_dir = self.root / 'bin'
        bin_dir.mkdir()
        gh = bin_dir / 'gh'
        gh.write_text("""#!/bin/sh
case "$*" in
  "api repos/newuser124531/drivefish-for-mega --jq .private") echo "$MOCK_PRIVATE";;
  "api repos/newuser124531/drivefish-for-mega/git/ref/heads/main --jq .object.sha") echo "$MOCK_HEAD";;
  "release view "*) exit 1;;
  "release create "*) printf '%s\\n' "$*" >> "$MOCK_LOG";;
  *) exit 71;;
esac
""")
        gh.chmod(0o755)
        self.log = self.root / 'mock.log'
        self.env = dict(os.environ, PATH=str(bin_dir) + os.pathsep + os.environ['PATH'],
                        MOCK_PRIVATE='true', MOCK_HEAD=head, MOCK_LOG=str(self.log))

    def stage(self, *args):
        return subprocess.run(['bash', 'tools/publish-private.sh', *args], cwd=self.root,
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


if __name__ == '__main__': unittest.main()
