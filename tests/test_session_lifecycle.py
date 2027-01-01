import os
import pathlib
import subprocess
import tempfile
import time
import unittest
import shutil
ROOT=pathlib.Path(__file__).resolve().parents[1]

class LifecycleTests(unittest.TestCase):
    def test_reconnect_trace_collects_one_attempt_and_only_cleans_its_files(self):
        with tempfile.TemporaryDirectory() as td:
            home = pathlib.Path(td)
            config = home / '.config/io.github.newuser124531/StorageM'
            config.mkdir(parents=True)
            journal = config / 'remembered-session-v1.ini'
            journal.write_text('untouched')
            ssh = home / 'ssh'
            ssh.write_text('#!/bin/sh\n[ "$1" = -T ] && [ "$2" = -- ] && [ "$3" = jolla ] || exit 99\nexec sh -c "$4"\n')
            ssh.chmod(0o700)
            env = dict(os.environ, HOME=str(home), XDG_CONFIG_HOME=str(home / '.config'),
                       PATH=str(home) + os.pathsep + os.environ['PATH'])
            command = ['bash', ROOT / 'tools/reconnect-debug.sh', 'jolla', 'cold']
            with subprocess.Popen(command, env=env, text=True, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE) as collector:
                trace = config / 'reconnect-debug'
                request = trace / 'request'
                deadline = time.monotonic() + 5
                try:
                    while not request.is_file() and time.monotonic() < deadline:
                        time.sleep(0.02)
                    self.assertEqual(request.read_text(), 'cold\n')
                    self.assertEqual(trace.stat().st_mode & 0o777, 0o700)
                    request.unlink()
                    report = trace / 'report'
                    self.assertEqual(report.stat().st_mode & 0o777, 0o600)
                    report.write_text('DRIVEFISH_RECONNECT_TRACE_START cold\n'
                                      'DRIVEFISH_RECONNECT_MEGA_SESSION_MS 15 TREE_MS 200\n'
                                      'DRIVEFISH_RECONNECT_TRACE_DONE\n')
                    stdout, stderr = collector.communicate(timeout=5)
                    self.assertEqual(collector.returncode, 0, stderr)
                    self.assertIn('DRIVEFISH_RECONNECT_MEGA_SESSION_MS 15 TREE_MS 200', stdout)
                    self.assertFalse(trace.exists())
                    self.assertEqual(journal.read_text(), 'untouched')
                finally:
                    if collector.poll() is None:
                        collector.terminate()

    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_lifecycle_boundaries(self):
        source=r'''
#include "session_lifecycle.h"
#include <cassert>
int main(){
    using namespace mf::lifecycle;
    assert(!expired(-1,1000000));
    assert(!expired(1000,1000)&&!expired(1000,300999));
    assert(expired(1000,301000)&&expired(1000,999));
    assert(screenOff("off")&&screenOff("lpm_off")&&!screenOff("on")&&!screenOff("dim"));
    assert(touchLocked("locked")&&touchLocked("silent-locked")&&touchLocked("locked-delay"));
    assert(!touchLocked("unlocked")&&!touchLocked("silent-unlocked")&&!touchLocked(""));
}
'''
        with tempfile.TemporaryDirectory() as td:
            p=pathlib.Path(td);(p/'test.cpp').write_text(source)
            subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
            subprocess.run([str(p/'test')],check=True,timeout=10)
    def test_deferred_replies_and_expiration(self):
        life=(ROOT/'src/lifecycle.inc').read_text()
        gui=(ROOT/'src/liveaccount.cpp').read_text()
        reply=(ROOT/'src/livebrowser.inc').read_text()
        self.assertIn('backgroundSince_<0',life)
        self.assertIn('backgroundTimer_.start',life)
        self.assertIn('if(process_)stop(reason)',life)
        self.assertIn('if(!foreground()&&!backgroundCommand(expected_)&&!(syncing()&&canRunBackgroundSync())&&',reply)
        self.assertIn('!(exited&&(expected_==LogoutReply||expected_==SessionReply||expected_==SwitchReply)))return;',reply)
        self.assertIn('displayKnown_ && lockKnown_ && !screenOff_ && !touchLocked_',life)
        self.assertIn('prefs_.automaticSync() && prefs_.backgroundSync()',life)
        self.assertIn('if(process_&&process_->bytesAvailable()>0)receive(process_)',life)
        self.assertIn('wipe(pendingLogin_)',gui)
        self.assertIn('submitPendingLogin()',reply)
        self.assertIn('openDownload(name)',reply)
        self.assertIn('offline_.lock()',life)
        self.assertNotIn('req_tklock_mode_change',life)
        self.assertNotIn('req_display_state_',life)

    def test_offline_unlock_keeps_saved_token_out_of_worker(self):
        account=(ROOT/'src/accountgui.inc').read_text()
        secrets=(ROOT/'src/rememberedsession.cpp').read_text()
        app=(ROOT/'src/liveaccount.h').read_text()
        offline=(ROOT/'qml/pages/OfflinePage.qml').read_text()
        page=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()

        unlock=account.split('void LiveAccount::unlockOfflineStorage()',1)[1].split('void LiveAccount::storageDiagnostic',1)[0]
        self.assertIn('remembered_.restore(true,true)',unlock)
        self.assertNotIn('restoreSaved(',unlock)
        self.assertNotIn('arm(',unlock)
        delivery=secrets.split('else if (action == DeliverOffline)',1)[1].split('else if(action==Deliver ||',1)[0]
        self.assertIn('emit vaultKey(id_,key)',delivery)
        self.assertIn('eraseBytes(key)',delivery)
        self.assertNotIn('emit restored',delivery)
        self.assertIn('defer(offlineOnly ? DeliverOffline : DeliverSaved)',secrets)
        self.assertIn('token_.swap(key)',secrets)
        self.assertIn('!sessionActive() || offline_.accepts(accountIdentity_)',app)
        self.assertIn('liveAccount.unlockOfflineStorage()',offline)
        self.assertIn('visible: liveAccount.hasSavedSession || liveAccount.offlineReady',page)

    def test_recovery_and_remote_signout_keep_the_existing_key(self):
        secrets=(ROOT/'src/rememberedsession.cpp').read_text()
        header=(ROOT/'src/rememberedsession.h').read_text()
        browser=(ROOT/'src/livebrowser.inc').read_text()
        guard=secrets.split('bool RememberedSession::canUnlockVault()',1)[1].split('bool RememberedSession::foregroundWaiting()',1)[0]
        restore=secrets.split('void RememberedSession::restore(',1)[1].split('void RememberedSession::readSecret(',1)[0]
        recover=secrets.split('}else if(phase_=="recovering"){',1)[1].split('}else',1)[0]
        logout=browser.split('else if(kind==LogoutReply){',1)[1].split('\n    }',1)[0]

        self.assertIn('!background_',guard)
        self.assertIn('!pendingOnCurrentBoot()',guard)
        self.assertIn('phase_==QStringLiteral("removing")',guard)
        self.assertIn('phase_==QStringLiteral("revoked")',guard)
        self.assertIn('interactive && foreground() && canUnlockVault()',restore)
        self.assertIn('readSecret(true,true)',restore)
        self.assertIn('readSecret(interactive,false)',restore)
        self.assertIn('phase_==QStringLiteral("saved")',header.split('bool canRestore()',1)[1].split('\n',1)[0])
        self.assertIn('persist(QStringLiteral("revoked"),false)',recover)
        self.assertIn('remembered_.markRevoked()',logout)
        self.assertNotIn('remembered_.erase',logout)

    def test_password_sign_in_can_opt_in_to_safe_session_storage(self):
        page = (ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        login = (ROOT/'src/liveaccount.cpp').read_text()
        account = (ROOT/'src/accountgui.inc').read_text()
        header = (ROOT/'src/liveaccount.h').read_text()

        self.assertEqual(page.count('page.submitPassword()'), 2)
        self.assertIn('rememberOption.enabled && rememberOption.checked', page)
        self.assertIn('rememberAfterLogin_ = rememberSignIn && canRememberOnSignIn()', login)
        self.assertIn('rememberAfterLogin_ = false;', login.split('void LiveAccount::stop(', 1)[1])
        self.assertIn('!accountIdentity_.isEmpty() && canRememberOnSignIn() && canRemember()', account)
        self.assertIn('remembered_.refresh(token,offline_.key_)', account)
        self.assertIn('!sessionActive() || offline_.accepts(accountIdentity_)', header)
        self.assertIn('sharedPaths_.isEmpty() && !storageBusy()', header)
    def test_profile_cleanup_requires_verified_code_and_keeps_copies_by_default(self):
        page = (ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        dialog = (ROOT/'qml/pages/ProfileCleanupDialog.qml').read_text()
        account = (ROOT/'src/accountgui.inc').read_text()
        request = (ROOT/'src/devicecoderequest.cpp').read_text()
        vault = (ROOT/'src/vaultstorage.inc').read_text()
        permissions = (ROOT/'rpm/StorageMSecurityCode.permission').read_text()

        self.assertIn('enabled: liveAccount.canCleanUpSavedProfile', page)
        self.assertIn('checked: false', dialog)
        self.assertIn('cleanUpSavedProfile(profile, deleteCopies.checked)', dialog)
        self.assertIn('message().service() == owner.value()', request)
        declaration = (ROOT/'src/devicecoderequest.h').read_text()
        callbacks = declaration.split('public slots:', 1)[1].split('private:', 1)[0]
        self.assertIn('Q_SCRIPTABLE Q_NOREPLY void PermissionGranted(uint method);', callbacks)
        self.assertIn('Q_SCRIPTABLE Q_NOREPLY void Aborted();', callbacks)
        self.assertLess(request.index('if (!fromAuthenticator()) {'), request.index('complete(verified)'))
        self.assertIn('const bool verified = method == securityCode;', request)
        self.assertIn('DRIVEFISH_DEVICE_CODE_DBUS_ERROR', request)
        self.assertIn('DRIVEFISH_DEVICE_CODE_TIMEOUT', request)
        self.assertIn('&DeviceCodeRequest::diagnostic, this, &LiveAccount::storageDiagnostic', account)
        self.assertNotIn('Confirmation', request)
        cleanup = account.split('void LiveAccount::finishProfileCleanup()', 1)[1]
        cleanup = cleanup.split('void LiveAccount::resumeRemembered', 1)[0]
        self.assertLess(cleanup.index('!cleanupVerified_'), cleanup.index('purgeProfileCopies(profile)'))
        self.assertLess(cleanup.index('profile != remembered_.profile()'), cleanup.index('remembered_.erase(true, removeCopies)'))
        self.assertIn('deleteCopies && !OfflineVault::purgeProfileCopies(profile, true)', cleanup)
        self.assertIn('if (deleteCopies) removeCopies = [profile]', cleanup)
        self.assertIn('if (checkOnly) return true;', vault)
        self.assertIn('!tidyVault(base, slot, active, false)', vault)
        self.assertEqual(permissions.count('dbus-system.call'), 2)
        self.assertNotIn('dbus-system.talk', permissions)

    def test_denied_collection_removal_preserves_profile_and_vault(self):
        secrets = (ROOT/'src/rememberedsession.cpp').read_text()
        branch = secrets.split('if (!timedOut_ && deleting && result.errorCode() == Result::PermissionsError)', 1)[1]
        branch = branch.split('else if(timedOut_', 1)[0]
        self.assertIn('persist(phase_, false)', branch)
        self.assertNotIn('accounts_.remove', branch)
        self.assertNotIn('done(true', branch)
        deletion = secrets.split('void RememberedSession::deleteCollection', 1)[1]
        deletion = deletion.split('void RememberedSession::defer', 1)[0]
        self.assertLess(deletion.index('run(r, true,'), deletion.index('!removeCopies()'))
        self.assertLess(deletion.index('!removeCopies()'), deletion.index('accounts_.remove(id_)'))

    def test_sign_in_pulley_stays_inside_the_safe_area(self):
        page = (ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        self.assertIn('topMargin: app.topSafeInset', page)
        self.assertIn('clip: true', page)
        self.assertIn('highlightColor: active ? app.accent : "transparent"', page)
        self.assertIn('WorkspaceHeading {\n                pulley: true', page)
        self.assertIn('visible: liveAccount.canStartFreshSignIn', page)
        self.assertIn('onClicked: liveAccount.selectAccount("")', page)

    def test_about_support_report_can_be_copied_without_signing_in(self):
        login=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        settings=(ROOT/'qml/pages/SettingsPage.qml').read_text()
        page=(ROOT/'qml/pages/AboutPage.qml').read_text()
        account=(ROOT/'src/accountgui.inc').read_text()
        secrets=(ROOT/'src/rememberedsession.cpp').read_text()
        spec=(ROOT/'rpm/harbour-storagem.spec').read_text()
        copy_row=page.split('kind: "copy"',1)[1].split('HubRow',1)[0]
        report=account.split('bool LiveAccount::copySupportReport()',1)[1].split('void LiveAccount::openSavedVault',1)[0]
        journal=secrets.split('QString RememberedSession::diagnosticState()',1)[1].split('bool RememberedSession::foregroundWaiting',1)[0]

        self.assertIn('Qt.resolvedUrl("SettingsPage.qml")',login)
        self.assertIn('Qt.resolvedUrl("AboutPage.qml")',settings)
        self.assertIn('liveAccount.copySupportReport()',copy_row)
        self.assertNotIn('enabled:',copy_row)
        self.assertIn('clipboard->setText',report)
        self.assertIn('CLOCK_BOOTTIME',report)
        self.assertIn('report += storageLog_',report)
        self.assertIn('remembered_.diagnosticState()',report)
        for private_data in ('log_', 'accountInfo_', 'accountIdentity_', 'offline_.', 'restore(', 'token_'):
            self.assertNotIn(private_data,report)
        for private_data in ('id_', 'boot_', 'message_', 'token_'):
            self.assertNotIn(private_data,journal)
        self.assertIn("'%{name} %{version}-%{release}' > %{buildroot}%{_datadir}/%{app_identity}/build-version",spec)
