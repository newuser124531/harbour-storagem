import hashlib
import json
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import pin_live_worker as pin

class LiveTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_protocol(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe=pathlib.Path(tmp)/'live-test'
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(ROOT/'sdk-probe/live-next/protocol_test.cpp'),'-o',str(exe)],check=True)
            self.assertIn(b'LIVE PROTOCOL TESTS PASS',subprocess.check_output([str(exe)],timeout=10))
    def test_gui_separation(self):
        cpp=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/livebrowser.inc').read_text()+(ROOT/'src/lifecycle.inc').read_text();qml=(ROOT/'qml/pages/LiveAccountPage.qml').read_text();worker=(ROOT/'sdk-probe/live-next/main.cpp').read_text();spec=(ROOT/'rpm/harbour-drivefish-for-mega.spec').read_text()
        for needle in ('QProcess','PR_SET_DUMPABLE','RLIMIT_CORE','TMPFS_MAGIC','applicationStateChanged','p->kill()','entries_.clear()'):
            self.assertIn(needle,cpp)
        for needle in ('QSettings','StoreSecretRequest','dumpSession','qDebug'):
            self.assertNotIn(needle,cpp)
        self.assertIn('TextInput.Password',qml);self.assertIn('onClearInput',qml);self.assertIn('disposable test account',qml)
        for needle in ('PR_SET_PDEATHSIG','PR_SET_NO_NEW_PRIVS','PR_SET_DUMPABLE','TMPFS_MAGIC','clearenv()'):
            self.assertIn(needle,worker)
        self.assertIn('/usr/libexec/harbour-megafish/megafish-live-worker',spec)
    def test_trial_navigation_independent_of_demo_state(self):
        landing=(ROOT/'qml/pages/AccountPage.qml').read_text()
        page=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        controller=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/lifecycle.inc').read_text()
        app=(ROOT/'qml/harbour-megafish.qml').read_text()
        self.assertIn('initialPage: Component { LiveAccountPage {} }',app)
        self.assertIn('disposable test account',page)
        self.assertIn('!accountPreview.busy && page.status === PageStatus.Active',page)
        self.assertIn('onClicked: liveAccount.login(email.text,password.text,page.passwordSignIn)',page)
        self.assertNotIn('PageStatus.Deactivating',page)
        self.assertIn('applicationStateChanged',controller)
        self.assertIn('backgroundTimer_.start',controller)
        self.assertIn('display_status_ind',controller)
        self.assertIn('tklock_mode_ind',controller)
        self.assertIn('resumeForeground()',controller)
        self.assertIn('LiveAccount liveAccount(accountPreview,uiPrefs);',(ROOT/'src/main.cpp').read_text())
        arm=controller.split('void LiveAccount::arm(){',1)[1].split('void LiveAccount::send',1)[0]
        self.assertLess(arm.index('!foreground()'),arm.index('!demo_->prepareLiveTrial()'))
        self.assertLess(arm.index('!demo_->prepareLiveTrial()'),arm.index('setrlimit('))
        self.assertLess(arm.index('!prepareCache()'),arm.index('new QProcess'))
        self.assertNotIn('canBegin',arm)

    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_trial_handoff_policy(self):
        # Compile the actual small handoff method against a stand-in for the
        # Qt controller. Qt signals, QProcess and Secrets are device tests.
        cpp=(ROOT/'src/accountpreview.cpp').read_text()
        method='bool AccountPreview::prepareLiveTrial() {'+cpp.split('bool AccountPreview::prepareLiveTrial() {',1)[1].split('void AccountPreview::begin()',1)[0]
        harness=r'''#include <cassert>
struct AccountPreview {
    bool fg=true, pending=false, worker_=false, available_=true;
    int stopped=0;
    bool foreground() const {return fg;}
    bool busy() const {return pending;}
    const char* tr(const char* text) const {return text;}
    void failWorker(const char*) {worker_=false; ++stopped;}
    bool prepareLiveTrial();
};
'''+method+r'''
int main(){
    for(bool available : {false,true}) {
        for(bool worker : {false,true}) {
            for(bool busy : {false,true}) {
                for(bool foreground : {false,true}) {
                    AccountPreview a;
                    a.available_=available; a.worker_=worker;
                    a.pending=busy; a.fg=foreground;
                    const bool allowed=foreground&&!busy;
                    assert(a.prepareLiveTrial()==allowed);
                    assert(a.stopped==(allowed&&worker?1:0));
                    assert(a.worker_==(worker&&!allowed));
                    assert(a.pending==busy && a.available_==available);
                }
            }
        }
    }
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            path=pathlib.Path(tmp);src=path/'handoff.cpp';exe=path/'handoff'
            src.write_text('#include <initializer_list>\n'+harness)
            subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror',str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True,timeout=5)

    def test_local_pin_rejects_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            # Reproduce macOS /var -> /private/var even on Linux.
            real_root=pathlib.Path(tmp).resolve()/'private'/'var'/'repo'
            real_root.mkdir(parents=True)
            alias=pathlib.Path(tmp).resolve()/'var'
            alias.symlink_to(real_root.parent, target_is_directory=True)
            root=alias/'repo';out=root/'.sdk-build/live.Test1234';out.mkdir(parents=True)
            (root/'VERSION').write_text('0.0.4.2\n')
            sums=[]
            for name in pin.SOURCE_FILES:
                dest=root/'sdk-probe'/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(ROOT/'sdk-probe'/name,dest);sums.append(pin.sha256(dest)+'  '+name)
            (out/'source-sha256.txt').write_text('\n'.join(sums)+'\n')
            patch=root/pin.TRANSPORT;patch.parent.mkdir(parents=True);patch.write_bytes(b'patch')
            qualified={'probe_sha256':'a'*64};(root/'third_party/auth-preview-artifact.json').write_text(json.dumps(qualified))
            context=dict(target='megafish-live-worker',builder_image_id=pin.IMAGE,sdk_commit=pin.SDK,transport_patch_sha256=pin.sha256(patch),qualified_sha256=qualified['probe_sha256']);(out/'build-context.json').write_text(json.dumps(context))
            for name in ('elf-versions.txt','version-caps.txt','runtime-dependencies.txt'):(out/name).write_text('fixture')
            (out/'elf-hardening.txt').write_text('Type: DYN\nMachine: AArch64\nGNU_RELRO\nBIND_NOW\nGNU_STACK 0 RW 0x10\n')
            elf=bytearray(64);elf[:6]=b'\x7fELF\x02\x01';struct.pack_into('<HH',elf,16,3,183);binary=out/'megafish-live-worker';binary.write_bytes(elf)
            (out/'trial-sha256.txt').write_text(hashlib.sha256(elf).hexdigest()+'\n');lock=pin.pin_file(root);lock.write_text(json.dumps(pin.derive(root,out)))
            self.assertNotEqual(out,out.resolve())
            self.assertEqual(pin.verified(root),pin.verified(real_root))
            self.assertEqual(pin.verified(root)[1],out.resolve())
            binary.write_bytes(elf+b'tamper')
            with self.assertRaises(ValueError):pin.verified(root)
            binary.write_bytes(elf)
            # A symlink to another build directory must still be refused.
            moved=out.with_name('live.Other123')
            out.rename(moved);out.symlink_to(moved.resolve(),target_is_directory=True)
            try:
                with self.assertRaises(ValueError):pin.verified(root)
            finally:
                out.unlink();moved.rename(out)
            # Restoring the exact verified artifact should restore acceptance.
            self.assertEqual(pin.verified(root)[1],out.resolve())
            (root/'sdk-probe/live-next/main.cpp').write_text('modified')
            with self.assertRaises(ValueError):pin.verified(root)
