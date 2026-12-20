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
            self.assertEqual(subprocess.check_output([str(exe)],timeout=10),b'DRIVEFISH DRIVE/REPLY PASS\n')
