"""Host protocol/packaging tests; the fake SDK is not a native build qualification."""
import importlib.util
import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class WorkerSourceTests(unittest.TestCase):
    def test_source_pin_matches(self):
        import hashlib
        lock = json.loads((ROOT / 'third_party/sdk-probe-artifact.json').read_text())
        self.assertEqual(lock['probe_kind'], 'native-init-public-request-v1')
        for name, key in [('worker.cpp', 'worker_source_sha256'), ('worker-target.cmake', 'worker_target_sha256')]:
            self.assertEqual(hashlib.sha256((ROOT / 'sdk-probe' / name).read_bytes()).hexdigest(), lock[key])
        self.assertEqual(lock['previous_probe_sha256'], 'e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a')

    def test_lock_observation_guards(self):
        cpp = (ROOT / 'src/diagnostics.cpp').read_text()
        self.assertIn('req->setUserInteractionMode(SecretManager::PreventInteraction)', cpp)
        self.assertIn('step_ == Stored && QGuiApplication::applicationState() != Qt::ApplicationActive', cpp)
        self.assertIn('lockObservation && result.code() == Result::Failed', cpp)
        self.assertIn('result.errorCode() == Result::CollectionIsLockedError', cpp)
        self.assertIn('&& !absent && !lockedDenial', cpp)
        self.assertIn('lockTimer_.start(20000)', cpp)
        self.assertIn('App inactivity alone is not proof', cpp)
        self.assertIn('LOCK_OBSERVATION %1 start_ms=%2 end_ms=%3 outcome=%4', cpp)
        self.assertNotIn('DeviceLockKeepUnlocked', cpp)

    def test_worker_fixed_operations(self):
        worker = (ROOT / 'sdk-probe/worker.cpp').read_text()
        self.assertIn('api.getMiscFlags(&listener)', worker)
        self.assertIn('static_cast<const char*>(nullptr)', worker)
        self.assertIn('setrlimit(RLIMIT_CORE', worker)
        self.assertNotIn('api.login(', worker)
        self.assertNotIn('api.fastLogin(', worker)
        self.assertNotIn('api.dumpSession(', worker)
        build = (ROOT / 'tools/build-sdk-worker.sh').read_text()
        self.assertIn('docker network disconnect bridge', build)
        self.assertIn('--target megafish-sdk-worker', build)
        self.assertNotIn('zypper ', build)
        self.assertNotIn('curl ', build)


@unittest.skipUnless(shutil.which('c++'), 'Host C++ compiler not available; native target build is mandatory')
class WorkerMockTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = pathlib.Path(cls.tmp.name)
        # Deliberately synthetic SDK interface. Compile the real worker and
        # exercise its control flow; this does not confirm the upstream ABI.
        (cls.root / 'megaapi.h').write_text(r'''
#pragma once
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <thread>
namespace mega {
class MegaApi;
class MegaRequest {};
class MegaError {
public:
    enum { API_OK = 0 };
    explicit MegaError(int code): code_(code) {}
    int getErrorCode() { return code_; }
private: int code_;
};
class MegaRequestListener {
public:
    virtual ~MegaRequestListener() = default;
    virtual void onRequestFinish(MegaApi*, MegaRequest*, MegaError*) {}
};
class MegaApi {
public:
    MegaApi(const char* key, const char* path, const char*) {
        if (!key || *key || path) std::abort();
        std::cout << "synthetic SDK log" << std::endl;
    }
    ~MegaApi() { if (thread_.joinable()) thread_.join(); }
    static unsigned long base64ToHandle(const char*) { return 1; }
    static char* handleToBase64(unsigned long) {
        auto p = new char[9]; std::strcpy(p, "AQIDBAUG"); return p;
    }
    int isLoggedIn() { return 0; }
    void getMiscFlags(MegaRequestListener* listener) {
        int code = std::getenv("MOCK_ERROR") ? -22 : 0;
        thread_ = std::thread([this, listener, code] {
            MegaError error(code); MegaRequest request;
            listener->onRequestFinish(this, &request, &error);
        });
    }
private: std::thread thread_;
};
}
''')
        cls.binary = cls.root / 'worker'
        subprocess.run(['c++', '-std=c++17', '-pthread', '-Wall', '-Wextra', '-Werror', '-I', str(cls.root), str(ROOT / 'sdk-probe/worker.cpp'), '-o', str(cls.binary)], check=True, capture_output=True, text=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def run_worker(self, *args, env=None):
        return subprocess.run([str(self.binary), *args], capture_output=True, text=True, timeout=5, env=env)

    def test_offline_modes(self):
        p = self.run_worker(); self.assertEqual(p.returncode, 0); self.assertEqual(p.stdout.strip(), 'MEGA SDK handle round trip: PASS (offline SDK API only)')
        p = self.run_worker('--initialise'); self.assertEqual(p.returncode, 0); self.assertEqual(p.stdout.strip(), 'MEGAFISH INIT PASS')

    def test_unknown_and_extra_arguments_refused(self):
        for args in [('--login',), ('--initialise', 'extra')]:
            p = self.run_worker(*args); self.assertEqual(p.returncode, 2); self.assertEqual(p.stdout, '')

    def test_public_callback_or_root_refusal(self):
        p = self.run_worker('--public-request')
        if os.getuid() == 0:
            self.assertEqual(p.returncode, 2)
            self.assertEqual(p.stdout, '')
        else:
            self.assertEqual(p.returncode, 0)
            self.assertEqual(p.stdout.strip(), 'MEGAFISH PUBLIC PASS')
            p = self.run_worker('--public-request', env=dict(os.environ, MOCK_ERROR='1'))
            self.assertEqual(p.returncode, 5)
            self.assertEqual(p.stdout.strip(), 'MEGAFISH PUBLIC ERROR -22')


if __name__ == '__main__':
    unittest.main()
