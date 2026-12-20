import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT=pathlib.Path(__file__).resolve().parents[1]

class DisposableTrialTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_workflow(self):
        with tempfile.TemporaryDirectory() as temp:
            binary=pathlib.Path(temp)/'trial-test'
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(ROOT/'sdk-probe/disposable-account/trial_test.cpp'),'-o',str(binary)],check=True)
            result=subprocess.run([str(binary)],check=True,capture_output=True,text=True,timeout=10)
            self.assertIn('18 synthetic scenarios PASS',result.stdout)
