import os
import pathlib
import stat
import subprocess
import tarfile
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

class RpmStagePermissions(unittest.TestCase):
    def test_private_umask_build_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            stage = pathlib.Path(directory)
            source = stage / 'harbour-drivefish-for-mega-0.0.3'
            rpm = stage / 'rpm'
            source.mkdir(mode=0o700)
            rpm.mkdir(mode=0o700)
            (source / 'sdk-artifacts').mkdir(mode=0o700)
            spec = rpm / 'harbour-drivefish-for-mega.spec'
            notice = source / 'sdk-artifacts' / 'notice.txt'
            worker = source / 'sdk-artifacts' / 'worker'
            for file in (spec, notice, worker):
                file.write_text('public build input\n')
                file.chmod(0o600)
            worker.chmod(0o700)
            subprocess.run(['bash', '-c', 'umask 077; exec bash "$@"', '_',
                            str(ROOT / 'tools/package-rpm-inputs.sh'), str(source), str(rpm)], check=True)
            archive = rpm / (source.name + '.tar.bz2')
            for file in (spec, archive):
                self.assertEqual(stat.S_IMODE(file.stat().st_mode), 0o644)
            self.assertEqual(stat.S_IMODE(stage.stat().st_mode), 0o700)
            self.assertEqual(stat.S_IMODE(rpm.stat().st_mode), 0o755)
            with tarfile.open(archive) as tf:
                for member in tf.getmembers():
                    self.assertTrue(member.mode & 0o004)
                    if member.isdir():
                        self.assertEqual(member.mode, 0o755)
                self.assertEqual(tf.getmember(source.name + '/sdk-artifacts/worker').mode, 0o755)
                self.assertEqual(tf.getmember(source.name + '/sdk-artifacts/notice.txt').mode, 0o644)

if __name__ == '__main__':
    unittest.main()
