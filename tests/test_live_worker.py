import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class LiveTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_protocol(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=pathlib.Path(tmp)/'live-test'
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(ROOT/'sdk/worker/protocol_test.cpp'),'-o',str(exe)],check=True)
            self.assertIn(b'LIVE PROTOCOL TESTS PASS',subprocess.check_output([str(exe)],timeout=10))
    def test_gui_separation(self):
        cpp=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/livebrowser.inc').read_text()+(ROOT/'src/lifecycle.inc').read_text();qml=(ROOT/'qml/pages/LiveAccountPage.qml').read_text();worker=(ROOT/'sdk/worker/main.cpp').read_text();spec=(ROOT/'rpm/harbour-storagem.spec').read_text()
        for needle in ('QProcess','PR_SET_DUMPABLE','RLIMIT_CORE','applicationStateChanged','p->kill()','entries_.clear()'):
            self.assertIn(needle,cpp)
        workspace=(ROOT/'src/ramworkspace.h').read_text()
        self.assertIn('mf::ram::workspace',cpp)
        self.assertIn('fs.f_type == TMPFS_MAGIC',workspace)
        self.assertIn('(info.st_mode & 0777) == 0700',workspace)
        stop=cpp.split('void LiveAccount::stop(',1)[1]
        self.assertLess(stop.index('offline_.cancelNodeCache();'),stop.index('cache_.reset();'))
        for needle in ('QSettings','StoreSecretRequest','dumpSession','qDebug'):
            self.assertNotIn(needle,cpp)
        self.assertIn('TextInput.Password',qml);self.assertIn('onClearInput',qml)
        for needle in ('PR_SET_PDEATHSIG','PR_SET_NO_NEW_PRIVS','PR_SET_DUMPABLE','TMPFS_MAGIC','clearenv()'):
            self.assertIn(needle,worker)
        self.assertIn('/usr/share/harbour-storagem/libexec/drivefish-live-worker',spec)
    def test_interactive_sign_in_guards(self):
        page=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        controller=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/lifecycle.inc').read_text()
        app=(ROOT/'qml/harbour-storagem.qml').read_text()
        self.assertIn('initialPage: Component { LiveAccountPage {} }',app)
        self.assertIn('page.status === PageStatus.Active',page)
        submit=page.split('function submitPassword()',1)[1].split('readonly property bool showPasswordForm',1)[0]
        self.assertLess(submit.index('status !== PageStatus.Active'),submit.index('liveAccount.login('))
        self.assertIn('onClicked: page.submitPassword()',page)
        self.assertNotIn('PageStatus.Deactivating',page)
        self.assertIn('applicationStateChanged',controller)
        self.assertIn('backgroundTimer_.start',controller)
        self.assertIn('display_status_ind',controller)
        self.assertIn('tklock_mode_ind',controller)
        self.assertIn('resumeForeground()',controller)
        self.assertIn('LiveAccount liveAccount(uiPrefs, LiveAccount::Mode::Interactive);',(ROOT/'src/main.cpp').read_text())
        arm=controller.split('void LiveAccount::armWithTree(',1)[1].split('void LiveAccount::send',1)[0]
        self.assertLess(arm.index('!foreground()'),arm.index('setrlimit('))
        self.assertLess(arm.index('!prepareCache(std::move(tree))'),arm.index('new QProcess'))
        self.assertNotIn('canBegin',arm)
