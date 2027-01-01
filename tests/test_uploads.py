import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class UploadTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_private_snapshot(self):
        code=r'''
#include "upload.h"
#include <cassert>
#include <fstream>
#include <iterator>
using namespace mf::upload;
static void fixture(const std::string& path,const std::string& value){std::ofstream f(path,std::ios::binary);f<<value;f.close();assert(!chmod(path.c_str(),0600));}
static std::string content(const std::string& path){std::ifstream f(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1],source=root+"/Downloads",cache=root+"/cache",target=cache+"/"+payload;
    assert(!mkdir(source.c_str(),0700)&&!mkdir(cache.c_str(),0700));
    std::uint64_t bytes=99;fixture(source+"/test.txt","abc\n");
    assert(stage(source,"test.txt",cache,bytes)&&bytes==4&&content(target)=="abc\n"&&content(source+"/test.txt")=="abc\n");
    struct stat st{};assert(!stat(target.c_str(),&st)&&S_ISREG(st.st_mode)&&(st.st_mode&0777)==0600&&st.st_nlink==1);
    fixture(source+"/test.txt","changed");assert(content(target)=="abc\n");
    assert(!stage(source,"test.txt",cache,bytes)&&bytes==0&&content(target)=="abc\n");assert(!unlink(target.c_str()));
    for(auto invalid:{"../test.txt","/etc/passwd",".hidden","bad/name","a\\b","a\nb",""," trailing","trailing "})assert(!stage(source,invalid,cache,bytes));
    assert(!symlink((source+"/test.txt").c_str(),(source+"/sym").c_str()));assert(!stage(source,"sym",cache,bytes));
    assert(!link((source+"/test.txt").c_str(),(source+"/hard").c_str()));assert(!stage(source,"hard",cache,bytes));assert(!unlink((source+"/hard").c_str()));
    assert(!mkfifo((source+"/fifo").c_str(),0600));assert(!stage(source,"fifo",cache,bytes));
    assert(!mkdir((source+"/folder").c_str(),0700));assert(!stage(source,"folder",cache,bytes));
    fixture(source+"/big","");assert(!truncate((source+"/big").c_str(),mf::download::maxBytes+1));assert(!stage(source,"big",cache,bytes));
    assert(!symlink(source.c_str(),(root+"/source-link").c_str()));assert(!stage(root+"/source-link","test.txt",cache,bytes));
    assert(!symlink(cache.c_str(),(root+"/cache-link").c_str()));assert(!stage(source,"test.txt",root+"/cache-link",bytes));
    assert(!chmod(cache.c_str(),0755));assert(!stage(source,"test.txt",cache,bytes));assert(!chmod(cache.c_str(),0700));
    assert(!symlink((source+"/test.txt").c_str(),target.c_str()));assert(!stage(source,"test.txt",cache,bytes));assert(content(source+"/test.txt")=="changed");assert(!unlink(target.c_str()));
    fixture(source+"/empty","");assert(stage(source,"empty",cache,bytes)&&bytes==0&&content(target).empty());assert(!unlink(target.c_str()));
    const auto native=source+"/test.txt";
    const auto dirfd=open(cache.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat snapshot{};
    assert(dirfd>=0&&!stat(native.c_str(),&snapshot));
    const auto stamp=sourceStamp(snapshot);
    assert(validStamp(stamp));
    const auto len=std::uint64_t(snapshot.st_size);
    assert(!stageFile(source,"test.txt",dirfd,bytes,mf::download::maxSavedBytes,len,stamp,true,
        [](std::uint64_t,std::uint64_t){return false;}));
    assert(access(target.c_str(),F_OK)!=0);
    assert(!stageFile(source,"test.txt",dirfd,bytes,mf::download::maxSavedBytes,len+1,stamp,true,
        [](std::uint64_t,std::uint64_t){return true;}));
    assert(stageFile(source,"test.txt",dirfd,bytes,mf::download::maxSavedBytes,len,stamp,true,
        [](std::uint64_t,std::uint64_t){return true;}));
    assert(bytes==len&&content(native)==content(target));
    assert(!unlink(target.c_str()));assert(!close(dirfd));
    struct stat before{},after{};assert(!stat((source+"/test.txt").c_str(),&before));after=before;assert(sameSource(before,after));++after.st_size;assert(!sameSource(before,after));
    assert(!stat((source+"/test.txt").c_str(),&after));assert(sameSource(before,after));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            p=pathlib.Path(tmp);src=p/'test.cpp';src.write_text(code);exe=p/'test'
            subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-Werror','-I'+str(ROOT/'sdk/drive'),str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe),str(p)],check=True,timeout=10)
            self.assertEqual(list((p/'cache').iterdir()),[])

    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_select_and_share_more_than_eight_items(self):
        picker = (ROOT / 'qml/pages/UploadDialog.qml').read_text()
        choose = picker[picker.index('    function choose(item)'):picker.index('    onDirectoriesChanged:')]
        can_add = next(line.split(': ', 1)[1] for line in picker.splitlines() if
                       'readonly property bool canAddSelection:' in line)
        native = (ROOT / 'qml/components/NativeSharing.qml').read_text()
        share = native.split('onTriggered: {', 1)[1].split('if (bridge.hostWindow)', 1)[0]
        subprocess.run(['node', '-e', '''
const assert = require('node:assert/strict');
let selected = [], sharedDestination = false;
Object.defineProperty(globalThis, 'canAddSelection', {get: () => (''' + can_add + ''')});
''' + choose + '''
const entries = Array.from({length: 20}, (_, i) =>
    ({path: '/local/item-' + i, name: 'item-' + i, directory: i % 2 === 0}));
entries.forEach(choose);
assert.deepEqual(selected, entries);
choose(entries[12]);
assert.equal(selected.length, 19);
choose({path: '/other/item-0', name: 'item-0', directory: false});
assert.equal(selected.length, 19);
selected = [];
sharedDestination = true;
entries.forEach(choose);
assert.deepEqual(selected, [entries[1]]);
const ShareResource = {FilePathType: 'file', StringDataType: 'text'};
const resources = entries.map(({path}) => ({type: 'file', filePath: path}));
const liveAccount = {receiveSharedItems: items =>
    assert.deepEqual(items.map(item => item.path), entries.map(entry => entry.path))};
''' + share], check=True, timeout=10)

    def test_mutation_boundaries(self):
        backend=(ROOT/'sdk/backend/live_backend.h').read_text()
        for needle in ('destination(folder)','noCollision(parent.get(),name)','getChildNode(parent,name.c_str())','options.isSourceTemporary=false','confirmNode(handle,parent->getHandle()','api_->createFolder','code!=mf::ok||overridden'):
            self.assertIn(needle,backend)
        protocol=(ROOT/'sdk/worker/protocol.h').read_text()
        self.assertIn('viewKind.empty()&&folder==current.id',protocol)
        self.assertIn('viewKind=="SHARED"&&folder==viewTarget',protocol)
        self.assertIn('!shared&&!owned?download::Result::Refused',protocol)
        self.assertIn('if(result==download::Result::Complete)current=drive::Page{}',protocol)
        cpp=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/livebrowser.inc').read_text();qml='\n'.join((ROOT/'qml/pages'/name).read_text() for name in ('CloudWorkspace.qml','CloudFileRow.qml','FileActionDialog.qml','UploadDialog.qml'))
        for needle in ('QStandardPaths::DownloadLocation','mf::upload::stage','QFile::remove(cache_->path()','inspect the destination in the official MEGA client','list(folder,0)'):
            self.assertIn(needle,cpp)
        self.assertIn('liveAccount.uploadDeviceFiles(selected.map(',qml)
        self.assertIn('liveAccount.queueDeviceUploads(dialog.selected.map(',qml)
        sharing=(ROOT/'src/sharing.inc').read_text()
        self.assertIn('!approvedDeviceDirectory(directory)',sharing)
        self.assertIn('const auto canonical = readableSharedPath(path)',sharing)
        self.assertIn('folder ? path : readableDeviceFile(path)',sharing)
        self.assertIn('names.contains(name)',sharing)
        self.assertIn('sharedPaths_=sources;',sharing)
        self.assertIn('deviceUploadPaths_=sources;',sharing)
        self.assertIn('liveAccount.makeFolder(nameField.text)',qml)
        self.assertIn('Permissions=Internet;Secrets;Downloads',(ROOT/'harbour-drivefishm.desktop').read_text())

    def test_management_guards(self):
        backend=(ROOT/'sdk/backend/live_backend.h').read_text()
        management=(ROOT/'sdk/backend/live_management.inc').read_text().split('manageNode(const',1)[1].split('bool browse(',1)[0]
        backend+=management
        for needle in ('mf::manage::allowed(page,command)','destination(page.id)','mf::views::matches(node.get(),*selected)','node->getParentHandle()!=parent->getHandle()','noCollision(target.get(),name)','api_->getRubbishNode()','api_->renameNode','api_->moveNode','returned!=handle','confirmNode(copy?returned:handle,target.getHandle()'):
            self.assertIn(needle,management)
        matches=(ROOT/'sdk/drive/mega_views.h').read_text().split('bool matches(',1)[1].split('\n}',1)[0]
        self.assertIn('entry.name==node->getName()',matches)
        self.assertNotIn('api_->remove(',management)
        shared=backend.split('manageShared(const',1)[1].split('#include "live_management.inc"',1)[0]
        self.assertEqual(backend.count('api_->remove('),1)
        self.assertLess(shared.index('mega::MegaShare::ACCESS_FULL'),shared.index('api_->remove('))
        self.assertLess(shared.index('command.action==Action::Trash'),shared.index('api_->remove('))
        protocol=(ROOT/'sdk/worker/protocol.h').read_text()
        self.assertIn('manage::allowed(page,command)?sdk.manageNode(page,command)',protocol)
        qml='\n'.join((ROOT/'qml/pages'/name).read_text() for name in ('CloudWorkspace.qml','CloudFileRow.qml','FileActionDialog.qml','UploadDialog.qml'))
        self.assertIn('onAccepted:',qml)
        self.assertIn('operation==="trash"',qml)
        self.assertIn('liveAccount.trashNode(itemId)',qml)
        self.assertIn('expected_==ManageReply',(ROOT/'src/liveaccount.h').read_text())
