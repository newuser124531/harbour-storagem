import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class PreviewSourceTests(unittest.TestCase):
    def test_ui_and_storage(self):
        cpp=(ROOT/'src/accountpreview.cpp').read_text()
        qml=(ROOT/'qml/pages/AccountPage.qml').read_text()
        self.assertIn('SecretManager::OwnerOnlyMode',cpp)
        self.assertIn('SecretManager::DeviceLockRelock',cpp)
        self.assertIn('in-flight-boot',cpp)
        self.assertIn('pending==bootId_',cpp)
        self.assertIn('applicationStateChanged',cpp)
        self.assertIn('backgrounded()',cpp)
        self.assertIn('publicToken',cpp)
        self.assertNotIn('TextField',qml)
        self.assertNotIn('MegaBackend',cpp)
        self.assertIn('LiveAccountPage {}',(ROOT/'qml/harbour-megafish.qml').read_text())
        self.assertIn('MEGAFISH STRICT PUBLIC PASS',(ROOT/'src/diagnostics.cpp').read_text())
        self.assertIn('megafish-demo-worker',(ROOT/'rpm/harbour-drivefish-for-mega.spec').read_text())

@unittest.skipUnless(shutil.which('c++') and os.uname().sysname=='Linux','Linux protocol test; target build still mandatory')
class ProtocolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory()
        cls.bin=pathlib.Path(cls.tmp.name)/'demo'
        subprocess.run(['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-DMEGAFISH_HOST_TEST',str(ROOT/'sdk-probe/auth-next/demo_worker.cpp'),'-o',str(cls.bin)],check=True)
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def run_demo(self,data,args=('--demo-session',)):
        return subprocess.run([str(self.bin),*args],input=data,capture_output=True,timeout=5)
    def test_complete_lifecycle(self):
        p=self.run_demo(b'BEGIN\nMFA\nCONFIRM\nSUSPEND\n')
        self.assertEqual((p.returncode,p.stdout),(0,b'READY\nMFA\nTOKEN MGF-DEMO-SESSION-V003\nACTIVE\nSUSPENDED\n'))
        p=self.run_demo(b'RESTORE MGF-DEMO-SESSION-V003\nREVOKE\n')
        self.assertEqual((p.returncode,p.stdout),(0,b'READY\nACTIVE\nREVOKED\n'))
    def test_refusals(self):
        for data in (b'MFA\n',b'BEGIN\nCONFIRM\n',b'BEGIN\nMFA\nSUSPEND\n',b'RESTORE other\n',b'X'*100+b'\n',b'BEGIN\x00\n',b'BEGIN',b'LOGIN actual\n'):
            with self.subTest(data=data):
                p=self.run_demo(data);self.assertNotEqual(p.returncode,0)
                self.assertNotIn(b'actual',p.stdout+p.stderr)
        self.assertNotEqual(self.run_demo(b'',('--login',)).returncode,0)
    def test_drive_session_and_pagination(self):
        for cmd in (b'LIST ROOT 0\n',b'BEGIN\nMFA\nLIST ROOT 0\n'):
            self.assertNotEqual(self.run_demo(cmd).returncode,0)
        p=self.run_demo(b'RESTORE MGF-DEMO-SESSION-V003\nLIST ROOT 0\nLIST 0000000000000003 0\nLIST 0000000000000003 24\nLIST 0000000000000004 0\nLIST 0000000000000005 0\nREVOKE\n')
        self.assertEqual(p.returncode,0)
        self.assertEqual(p.stdout.count(b'\nEND\n'),4)
        self.assertIn(b'DRIVE|0000000000000003|0000000000000001|24|30|',p.stdout)
        self.assertIn(b'DRIVE-ERROR\n',p.stdout)
        self.assertTrue(p.stdout.endswith(b'REVOKED\n'))
        self.assertNotEqual(self.run_demo(b'RESTORE MGF-DEMO-SESSION-V003\nLIST ROOT -1\n').returncode,0)
    def test_repeated_worker_lifecycle(self):
        for i in range(25):
            with self.subTest(i=i):
                p=self.run_demo(b'RESTORE MGF-DEMO-SESSION-V003\nREVOKE\n')
                self.assertEqual((p.returncode,p.stdout),(0,b'READY\nACTIVE\nREVOKED\n'))
    def test_eof(self):
        self.assertEqual(self.run_demo(b'BEGIN\n').returncode,0)


class PinTests(unittest.TestCase):
    def test_qualified_pin_refuses_tampering(self):
        import hashlib, struct, sys
        sys.path.insert(0,str(ROOT/'tools'))
        import pin_auth_preview as pin
        with tempfile.TemporaryDirectory() as tmp:
            root=pathlib.Path(tmp);out=root/pin.OUT;out.mkdir(parents=True)
            src=root/'sdk-probe/auth-next';src.mkdir(parents=True)
            sums=[]
            for name in pin.SOURCE_FILES:
                shutil.copyfile(ROOT/'sdk-probe/auth-next'/name,src/name)
                sums.append(hashlib.sha256((src/name).read_bytes()).hexdigest()+'  '+name)
            (out/'source-sha256.txt').write_text('\n'.join(sums)+'\n')
            patch=root/pin.TRANSPORT;patch.parent.mkdir(parents=True);patch.write_bytes(b'fixture')
            (out/'transport-patch-sha256.txt').write_text(hashlib.sha256(b'fixture').hexdigest())
            (out/'sdk-commit.txt').write_text(pin.SDK)
            (out/'builder-image-id.txt').write_text(pin.IMAGE)
            for name in ('elf-versions.txt','version-caps.txt','runtime-dependencies.txt'):(out/name).write_text('fixture')
            (out/'elf-hardening.txt').write_text('Type: DYN\nMachine: AArch64\nGNU_RELRO\nBIND_NOW\nGNU_STACK 0 RW 0x10\n')
            header=bytearray(64);header[:6]=b'\x7fELF\x02\x01';struct.pack_into('<HH',header,16,3,183)
            binary=out/'megafish-auth-qualify';binary.write_bytes(header)
            (out/'worker-sha256.txt').write_text(hashlib.sha256(header).hexdigest())
            self.assertEqual(pin.derive(root)['kind'],'hardened-public-only-account-preview-v1')
            binary.write_bytes(header+b'changed')
            with self.assertRaises(ValueError):pin.derive(root)
