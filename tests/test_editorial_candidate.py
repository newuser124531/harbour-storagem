import pathlib
import shutil
import subprocess
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class EditorialTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
    def test_session_export_protocol(self):
        with tempfile.TemporaryDirectory() as td:
            binary=pathlib.Path(td)/'export'
            subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(ROOT/'tests/session_export_test.cpp'),'-o',str(binary)],check=True)
            self.assertIn(b'DRIVEFISH SESSION EXPORT TESTS PASS',subprocess.check_output([str(binary)],timeout=10))
    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_layout(self):
        js=(ROOT/'qml/layout.js').read_text().replace('.pragma library','',1)
        js+=r'''
const assert=require('node:assert/strict');
assert.deepEqual(appearanceScales(0, 0, 0), {density:0.72, text:0.82, icons:0.72});
assert.deepEqual(appearanceScales(1, 1, 2), {density:1, text:1, icons:1.45});
assert.deepEqual(appearanceScales(2, 2, 2), {density:1.35, text:1.35, icons:1.45});
let top={x:20,y:0,width:70,height:35}, bottom={x:20,y:780,width:70,height:20};
assert.deepEqual(safeInsets(true,false,800,top,bottom),{top:35,bottom:20});
assert.deepEqual(safeInsets(true,true,800,top,bottom),{top:20,bottom:35});
assert.deepEqual(safeInsets(false,false,800,top,bottom),{top:0,bottom:0});
assert.deepEqual(safeInsets(true,false,800,null,{y:780,width:0,height:20}),{top:0,bottom:0});
assert.deepEqual(safeInsets(true,false,800,{y:NaN,width:20,height:50},null),{top:0,bottom:0});
assert.equal(fileKind({directory:true,name:'document.pdf'}),'folder');
assert.equal(fileKind({directory:false,name:'REPORT.PDF'}),'pdf');
assert.equal(fileKind({directory:false,name:'table.xlsx'}),'sheet');
assert.equal(fileKind({directory:false,name:'photo.JPEG'}),'image');
assert.equal(fileKind({directory:false,name:'photo.HEIC'}),'image');
assert.equal(fileKind({directory:false,name:'camera.CR3'}),'image');
assert.equal(fileKind({directory:false,name:'movie.mp4'}),'video');
assert.equal(gridColumns(360, 160),2);
assert.equal(gridColumns(640, 160),4);
assert.equal(gridColumns(1080, 160),5);
const selected=['older','visible'];
assert.deepEqual(extendSelection(selected,[{id:'visible'},{id:'new'},{id:'over'}],3),
    ['older','visible','new']);
assert.deepEqual(selected,['older','visible']);
assert.deepEqual(extendSelection([], [{id:'a'}, {id:'a'}, {id:''}, {id:'b'}], 24), ['a','b']);
assert.deepEqual(groupedEntries([
    {id:'file-2',directory:false},{id:'folder-2',directory:true},
    {id:'file-1',directory:false},{id:'folder-1',directory:true}
]).map(row=>row.id),['folder-2','folder-1','file-2','file-1']);
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)

    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_source_preview_escapes_markup(self):
        js=(ROOT/'qml/SourcePreview.js').read_text().replace('.pragma library','')
        js+=r'''
const assert=require('node:assert/strict');
const colors={keyword:'#0000ff', string:'#008800', number:'#aa8800', comment:'#999999'};
assert.equal(languageFor('test.PY'),'python');
assert.equal(languageFor('paper.tex'),'latex');
assert.equal(languageFor('README.md'),'markup');
assert.equal(languageFor('report.txt'),'');
const html=highlight('def demo():\n    return "<img src=data:bad>&"', 'python', colors);
assert.ok(html.includes('>def</span>') && html.includes('&lt;img') && html.includes('&amp;'));
assert.ok(!html.includes('<img'));
assert.ok(highlight("\\section{Test}", 'latex', colors).includes('>\\section</span>'));
assert.ok(highlight('# Heading', 'markup', colors).includes('># Heading</span>'));
assert.equal(invalidJson('configuration.json','{"enabled":true}'),false);
assert.equal(invalidJson('configuration.json','{"enabled":}'),true);
assert.equal(invalidJson('configuration.jsonl','{"first":1}\n{"second":2}\n'),false);
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)
    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_press_and_hold_toggles_selection(self):
        browser=(ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        selection=browser[browser.index('    function beginSelection(entry)'):browser.index('    function selectVisible()')]
        for delegate in ('CloudFileRow.qml', 'CloudGridTile.qml'):
            source=(ROOT/'qml/pages'/delegate).read_text()
            self.assertIn('if (canToggleSelection) browser.beginSelection(entry)',source)
            self.assertRegex(source,r'openMenuOnPressAndHold: [^\n]+ && !canToggleSelection')
        js=r'''
const assert = require('node:assert/strict');
const liveAccount = {selectionLimit: 2};
let canSelect = false;
let selecting = false;
let batchIds = [];
''' + selection + r'''
beginSelection({id: 'one'});
assert.equal(selecting, false);
canSelect = true;
beginSelection({id: ''});
assert.equal(selecting, false);
beginSelection({id: 'one'});
assert.equal(selecting, true);
assert.deepEqual(batchIds, ['one']);
beginSelection({id: 'two'});
beginSelection({id: 'three'});
assert.deepEqual(batchIds, ['one', 'two']);
beginSelection({id: 'one'});
assert.deepEqual(batchIds, ['two']);
beginSelection({id: 'two'});
assert.deepEqual(batchIds, []);
assert.equal(selecting, true);
beginSelection(null);
assert.deepEqual(batchIds, []);
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)
    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_workspace_tabs_restore_browsing_branches(self):
        shell=(ROOT/'qml/harbour-drivefish-for-mega.qml').read_text()
        navigation=shell[shell.index('    function showTransfers()'):shell.index('    Connections {')]
        js=r'''
const assert = require('node:assert/strict');
const Qt = {resolvedUrl: path => path, qsTr: text => text};
const qsTr = Qt.qsTr;
const PageStackAction = {Immediate: 0};
const makePage = (url, properties = {}) => ({...properties, workspaceRoute: () => ({page: url, properties})});
const root = {objectName: 'liveAccountPage', workspaceTabRoot: 'drive'};
let stack = [root, makePage('folder', {folder: 'saved-folder'})];
const pageStack = {
    busy: false,
    get currentPage() { return stack[stack.length - 1]; },
    find: fn => stack.slice().reverse().find(fn),
    previousPage: page => stack[stack.indexOf(page) - 1],
    pop: page => { stack.length = stack.indexOf(page) + 1; },
    push: pages => { stack.push(...pages.map(route => makePage(route.page, route.properties))); },
    replaceAbove: (page, pages) => { pageStack.pop(page); pageStack.push(pages); },
    replace: url => { stack.pop(); stack.push(makePage(url)); }
};
const liveAccount = {active: true};
const uiPrefs = {photosTab: false};
const workspaceHistory = {};
Object.defineProperty(globalThis, 'currentWorkspaceTab', {
    get: () => stack.slice().reverse().find(page => page.workspaceTabRoot).workspaceTabRoot
});
''' + navigation + r'''
switchWorkspaceTab('photos');
assert.equal(pageStack.currentPage.folder, 'saved-folder');
switchWorkspaceTab('offline');
assert.equal(currentWorkspaceTab, 'offline');
stack.push(makePage('queue', {history: true}));
switchWorkspaceTab('drive');
assert.equal(pageStack.currentPage.folder, 'saved-folder');
switchWorkspaceTab('offline');
assert.equal(pageStack.currentPage.history, true);
uiPrefs.photosTab = true;
switchWorkspaceTab('photos');
assert.equal(currentWorkspaceTab, 'photos');
assert.equal(pageStack.currentPage.section, 'media');
switchWorkspaceTab('drive');
showTransfers();
assert.equal(currentWorkspaceTab, 'offline');
assert.equal(pageStack.currentPage.workspaceRoute().page, 'pages/TransfersPage.qml');
assert.equal(pageStack.previousPage(pageStack.currentPage).workspaceTabRoot, 'offline');
switchWorkspaceTab('drive');
showOffline('saved-file');
assert.equal(currentWorkspaceTab, 'offline');
assert.equal(pageStack.currentPage.copyId, 'saved-file');
assert.equal(pageStack.previousPage(pageStack.currentPage).workspaceTabRoot, 'offline');
showOffline();
assert.equal(pageStack.currentPage.workspaceTabRoot, 'offline');
liveAccount.active = false;
switchWorkspaceTab('drive');
assert.equal(currentWorkspaceTab, 'offline');
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)

    def test_storage_and_ui_boundaries(self):
        storage=(ROOT/'src/rememberedsession.cpp').read_text()
        gui=(ROOT/'src/accountgui.inc').read_text()
        worker=(ROOT/'sdk/worker/session_export.h').read_text()
        workspace=(ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        shell=(ROOT/'qml/harbour-drivefish-for-mega.qml').read_text()
        for marker in ('org.sailfishos.secrets.plugin.encryptedstorage.sqlcipher','SecretManager::OwnerOnlyMode','SecretManager::DeviceLockKeepUnlocked','SecretManager::PreventInteraction','SecretManager::SystemInteraction','inflight-boot','epoch==epoch_','DeleteCollectionRequest'):
            self.assertIn(marker,storage)
        self.assertIn('return !pending.isEmpty()&&pending==boot_;',storage)
        self.assertIn('if(pendingOnCurrentBoot())',storage)
        self.assertIn('background_&&silent&&!mutating&&backgroundEnabled()&&ownsJournal()',storage)
        self.assertIn('(mutating&&!persist(phase_,true))',storage)
        timeout=storage.split('void RememberedSession::requestTimedOut()',1)[1].split('void RememberedSession::run(',1)[0]
        self.assertLess(timeout.index('abandonRead()'),timeout.index('available_=false'))
        self.assertLess(timeout.index('return;\n    }'),timeout.index('available_=false'))
        self.assertIn('message_.clear();\n        emit restored(token);',storage)
        refresh=storage.split('void RememberedSession::refresh(',1)[1].split('void RememberedSession::writeSecret()',1)[0]
        self.assertIn('token_.append(recordPrefix).append(vaultKey).append(token)',refresh)
        self.assertIn('phase_==QStringLiteral("saved") ? QStringLiteral("refreshing") : QStringLiteral("recovering")',refresh)
        self.assertIn('persist(change,false)',refresh)
        browser=(ROOT/'src/livebrowser.inc').read_text()
        self.assertIn('const bool revokeSaved = usingSavedSession_',browser)
        journal_lines='\n'.join(l for l in storage.splitlines() if 'journal_.setValue' in l)
        self.assertNotIn('token_',journal_lines)
        self.assertIn('if(!exited)return true;',gui)
        self.assertLess(worker.index('Operation::Suspend'),worker.index('io.reply(reply)'))
        self.assertIn('remembered_.invalidate()', (ROOT/'src/lifecycle.inc').read_text())
        offline=(ROOT/'qml/pages/OfflinePage.qml').read_text()
        dock=(ROOT/'qml/components/WorkspaceDock.qml').read_text()
        self.assertIn('uiPrefs.photosTab',dock)
        for destination in ('TransfersPage.qml','SyncsPage.qml'):
            self.assertIn('pageStack.push(Qt.resolvedUrl("'+destination+'"))',offline)
        self.assertIn('pageStack.replaceAbove(rootPage, destination',shell)
        self.assertIn('property string section: "drive"',workspace)
        self.assertIn('if(initial)root();',gui)
        self.assertIn('topMargin: app.topSafeInset',workspace)
        self.assertIn('app.bottomSafeInset',workspace)
        self.assertIn('Screen.topCutout',shell)
        self.assertIn('pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml")',workspace)
        transfers=(ROOT/'qml/pages/TransfersPage.qml').read_text()
        self.assertIn('transferId: modelData.id',transfers)
        self.assertIn('liveAccount.openTransfer(page.transferId)',(ROOT/'qml/pages/TransferDetailsPage.qml').read_text())
        i=gui.index('void LiveAccount::openTransfer')
        self.assertIn('row.value(QStringLiteral("success")).toBool()',gui[i:])
        self.assertIn('!file.isSymLink()',gui)
        self.assertIn('Screen.bottomCutout',shell)
        self.assertIn('sdk/vault/envelope_test.cpp',(ROOT/'tools/ci-sdk.sh').read_text())
