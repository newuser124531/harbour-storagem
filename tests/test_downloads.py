import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class DownloadTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_local_publication(self):
        code=r'''
#include "download.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace mf::download;
static void fixture(const std::string& p,const std::string& value){std::ofstream f(p,std::ios::binary);f<<value;f.close();assert(!chmod(p.c_str(),0600));}
static std::string content(const std::string& p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1],source=root+"/payload",dest=root+"/Downloads";
    assert(!mkdir(dest.c_str(),0700));fixture(source,"abc\n");
    assert(publish(source,dest,"example.txt",4)==Save::Complete);
    assert(content(dest+"/example.txt")=="abc\n");
    struct stat st{};assert(!stat((dest+"/example.txt").c_str(),&st)&&S_ISREG(st.st_mode)&&(st.st_mode&0777)==0600);
    fixture(source,"xyz\n");assert(publish(source,dest,"example.txt",4)==Save::Exists);assert(content(dest+"/example.txt")=="abc\n");
    assert(!symlink((dest+"/example.txt").c_str(),(dest+"/link").c_str()));
    assert(publish(source,dest,"link",4)==Save::Exists);assert(content(dest+"/example.txt")=="abc\n");
    for(auto name:{"../escape","/absolute","hidden/name",".hidden","bad\\name","bad\nname",""})assert(publish(source,dest,name,4)==Save::Error);
    assert(publish(source,dest,"short.txt",3)==Save::Error);
    assert(publish(source,dest,"long.txt",5)==Save::Error);
    assert(publish(source,dest,"big.txt",maxBytes+1)==Save::Error);
    assert(!chmod(source.c_str(),0644));assert(publish(source,dest,"public.txt",4)==Save::Error);assert(!chmod(source.c_str(),0600));
    assert(!link(source.c_str(),(root+"/hardlink").c_str()));assert(publish(source,dest,"aliased.txt",4)==Save::Error);assert(!unlink((root+"/hardlink").c_str()));
    assert(!symlink(source.c_str(),(root+"/source-link").c_str()));assert(publish(root+"/source-link",dest,"linked.txt",4)==Save::Error);
    assert(!symlink(dest.c_str(),(root+"/dest-link").c_str()));assert(publish(source,root+"/dest-link","elsewhere.txt",4)==Save::Error);
    assert(!mkfifo((root+"/fifo").c_str(),0600));assert(publish(root+"/fifo",dest,"fifo.txt",0)==Save::Error);
    const std::string stage=".megafish-save-J4k2PA",privateFolder=dest+"/"+stage;
    const auto staged=privateFolder+"/"+payload;
    assert(!mkdir(privateFolder.c_str(),0700));
    fixture(staged,"some contents");
    assert(!truncate(staged.c_str(),maxBytes+1));
    assert(publishSaved(dest,stage,"example.txt",maxBytes+1)==Save::Exists);
    assert(content(dest+"/example.txt")=="abc\n");
    assert(publishSaved(dest,stage,"link",maxBytes+1)==Save::Exists);
    assert(publishSaved(dest,stage,"large.bin",maxBytes+2)==Save::Error);
    assert(!chmod(privateFolder.c_str(),0755));
    assert(publishSaved(dest,stage,"large.bin",maxBytes+1)==Save::Error);
    assert(!chmod(privateFolder.c_str(),0700));
    assert(publishSaved(dest,"../"+stage,"large.bin",maxBytes+1)==Save::Error);
    const int locked=open(staged.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    assert(locked>=0&&!flock(locked,LOCK_EX|LOCK_NB));
    assert(publishSaved(dest,stage,"large.bin",maxBytes+1)==Save::Error);
    assert(!close(locked));
    assert(publishSaved(dest,stage,"large.bin",maxBytes+1)==Save::Complete);
    assert(!unlink(staged.c_str()));assert(!rmdir(privateFolder.c_str()));
    assert(!stat((dest+"/large.bin").c_str(),&st)&&st.st_nlink==1&&std::uint64_t(st.st_size)==maxBytes+1);
    assert(!unlink((dest+"/large.bin").c_str()));
    fixture(source,"");assert(publish(source,dest,"empty.txt",0)==Save::Complete);assert(content(dest+"/empty.txt").empty());
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            p=pathlib.Path(tmp);src=p/'test.cpp';src.write_text(code);exe=p/'test'
            subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'sdk-probe/drive-next'),str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe),str(p)],check=True,timeout=10)
            self.assertEqual(sorted(x.name for x in (p/'Downloads').iterdir()),['empty.txt','example.txt','link'])

    def test_permission_and_pin(self):
        import sys
        sys.path.insert(0,str(ROOT/'tools'))
        self.addCleanup(lambda: sys.path.pop(0))
        import pin_live_worker as pin
        with tempfile.TemporaryDirectory() as tmp:
            root=pathlib.Path(tmp)
            (root/'VERSION').write_text('0.0.4.2\n')
            self.assertEqual(pin.pin_file(root).name,'manage-worker-artifact.json')
        self.assertIn('drive-next/download.h',pin.SOURCE_FILES)
        self.assertIn('drive-next/download.h',(ROOT/'tools/disposable-account.sh').read_text())
        self.assertIn('RLIMIT_FSIZE',(ROOT/'sdk-probe/live-next/main.cpp').read_text())
        self.assertIn('Permissions=Internet;Secrets;Downloads',(ROOT/'harbour-megafish.desktop').read_text())
        self.assertIn('QStandardPaths::DownloadLocation',(ROOT/'src/liveaccount.cpp').read_text())
        self.assertIn('SaveDownloadDialog.qml',(ROOT/'qml/pages/ItemActionsPage.qml').read_text())
        self.assertIn('liveAccount.downloadTo(itemId, localFolder,',(ROOT/'qml/pages/SaveDownloadDialog.qml').read_text())
