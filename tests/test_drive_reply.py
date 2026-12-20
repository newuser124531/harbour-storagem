import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class DriveReplyTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler unavailable; RPM check mandatory')
    def test_shared_codec_and_event_orders(self):
        with tempfile.TemporaryDirectory() as d:
            exe=pathlib.Path(d)/'test'
            subprocess.run(['c++','-std=c++11','-O2','-Wall','-Wextra','-Werror',str(ROOT/'tests/drive_reply_test.cpp'),'-o',str(exe)],check=True)
            self.assertEqual(subprocess.check_output([str(exe)],timeout=10),b'MEGAFISH DRIVE/REPLY PASS\n')
    def test_lifecycle_and_browser_guards(self):
        cpp=(ROOT/'src/accountpreview.cpp').read_text()
        self.assertIn('&QProcess::started',cpp)
        self.assertIn('workerStarted_&&p->state()==QProcess::Running',cpp)
        self.assertIn('stopWorker(); append(tr("Public demo worker stopped before system authentication."))',cpp)
        self.assertIn('defer(StoreAfterCreate)',cpp)
        self.assertIn('deferredAge_.elapsed()>=10000',cpp)
        self.assertIn('phase_!=Active||!mf::drive::decode',cpp)
        self.assertIn('workerStarted_=false; clearDrive()',cpp)
        self.assertIn('Text.PlainText',(ROOT/'qml/pages/AccountPage.qml').read_text())
        self.assertIn('bash tools/check-drive-api.sh',(ROOT/'tools/build.sh').read_text())
        self.assertNotIn('MegaDrive',cpp)
