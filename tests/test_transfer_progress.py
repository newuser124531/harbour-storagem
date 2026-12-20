import pathlib
import subprocess
import tempfile
import unittest
import shutil
ROOT=pathlib.Path(__file__).resolve().parents[1]

class TransferProgressTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_private_atomic_progress(self):
        source=r'''
#include "progress.h"
#include <cassert>
#include <fstream>
using namespace mf::progress;
int main(int argc,char** argv){
    assert(argc==2);std::string dir=argv[1];Sample s;
    assert(mf::download::maxBytes==256u*1024u*1024u);
    std::uint64_t down=0,up=0;
    assert(bandwidth(path(dir,limits),down,up)&&!down&&!up);
    {std::ofstream config(path(dir,limits));config<<"1024 256\n";}
    assert(!chmod(path(dir,limits).c_str(),0600));
    assert(bandwidth(path(dir,limits),down,up)&&down==1024&&up==256);
    assert(!chmod(path(dir,limits).c_str(),0644)&&!bandwidth(path(dir,limits),down,up));
    assert(!unlink(path(dir,limits).c_str()));
    assert(reset(dir)&&!read(dir,s));
    assert(parse("1 2 300\n",s)&&s.bytes==1&&s.total==2&&s.speed==300);
    const auto tooLarge = std::string("1 ") + std::to_string(mf::download::maxSavedBytes + 1) + " 0\n";
    assert(!parse(tooLarge, s));
    Sample large;
    assert(parse("1 8589934592 0\n",large)&&large.total==mf::download::maxSavedBytes);
    assert(marker(path(dir,pauseRequest),true));
    assert(marker(path(dir,pauseConfirmed),true));
    assert(reset(dir)&&access(path(dir,pauseRequest).c_str(),F_OK)&&access(path(dir,pauseConfirmed).c_str(),F_OK));
    for(auto bad:{"2 1 0\n","1 2 -1\n","01 2 0\n","1 2 3","1 2 3 4\n","1 2 10000000001\n","1 2 3\nx"})assert(!parse(bad,s));
    assert(publish(dir,s)&&read(dir,s)&&s.bytes==1);
    s.bytes=2;assert(publish(dir,s)&&read(dir,s)&&s.bytes==2);
    assert(!chmod(path(dir,filename).c_str(),0644)&&!read(dir,s));
    assert(reset(dir));assert(!symlink("/dev/null",path(dir,filename).c_str())&&!read(dir,s));
    assert(reset(dir));assert(!mkfifo(path(dir,filename).c_str(),0600)&&!read(dir,s));
    assert(reset(dir));assert(!symlink("/dev/null",path(dir,temporary).c_str())&&!publish(dir,s));
    assert(reset(dir)&&!read(dir,s));
}
'''
        with tempfile.TemporaryDirectory() as td:
            p=pathlib.Path(td);(p/'test.cpp').write_text(source)
            subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'sdk/drive'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
            subprocess.run([str(p/'test'),str(p)],check=True,timeout=10)

    def test_actual_sdk_callback_and_ui_deadline(self):
        worker=(ROOT/'sdk/backend/live_backend.h').read_text()
        controller=(ROOT/'src/liveaccount.cpp').read_text()
        self.assertIn('void onTransferUpdate(',worker)
        self.assertIn('getTransferredBytes()',worker)
        self.assertIn('getSpeed()',worker)
        self.assertEqual(worker.count('make_unique<FileTransfer>(root_,bytes)'),2)
        self.assertIn('sample.total != transferTotal_ || sample.bytes < transferBytes_',controller)
        self.assertIn('pauseChanged || transferPercent_ != previousPercent || transferDetail_ != previousDetail',controller)
        self.assertIn('progressTimer_.stop()',controller)
        self.assertIn('630000',controller)
