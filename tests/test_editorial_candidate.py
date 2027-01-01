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
assert.deepEqual(appearanceScales(0, 0, 0), {density:0.72, text:0.82, icons:1});
assert.deepEqual(appearanceScales(1, 1, 1), {density:1, text:1, icons:1.45});
assert.deepEqual(appearanceScales(2, 2, 2), {density:1.35, text:1.26, icons:1.85});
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
assert.equal(fileKind({directory:false,name:'clip.HEVC'}),'video');
assert.equal(fileKind({directory:false,name:'clip.h265'}),'video');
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
assert.equal(languageFor('README.MD'),'markdown');
assert.equal(languageFor('README.rst'),'markup');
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
    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_markdown_preview_formats_and_escapes(self):
        js = (ROOT / 'qml/SourcePreview.js').read_text().split('\n', 1)[1]
        js += r'''
const assert = require('node:assert/strict');
const markup = renderMarkdown([
    '# Coast notes ###',
    'A **bold** and _italic_ note with `code`.',
    '- First',
    '- Second',
    '1. Third',
    '',
    'Survey',
    '------',
    '> Quote',
    '```html',
    '  <img src="local">',
    '```',
    '',
    '![Photo](https://extra.invalid/) and [note](file:///private.txt)',
    '<img src="https://extra.invalid/"><a href="unsafe">Link</a>'
].join('\r\n'));
assert.match(markup, /<h1>Coast notes<\/h1>/);
assert.match(markup, /<p>A <b>bold<\/b> and <i>italic<\/i> note with <code>code<\/code>\.<\/p>/);
assert.match(markup, /<ul><li>First<\/li><li>Second<\/li><\/ul><ol><li>Third<\/li><\/ol>/);
assert.match(markup, /<h2>Survey<\/h2><blockquote>Quote<\/blockquote>/);
assert.match(markup, /<pre>&nbsp; &lt;img src="local"&gt;\n<\/pre>/);
assert.match(markup, /Photo and note/);
assert.doesNotMatch(markup, /<img|<a|file:\/\/\//);
assert.match(renderMarkdown('~~~py\n  **literal**'), /<pre>&nbsp; \*\*literal\*\*\n<\/pre>/);
'''
        subprocess.run(['node', '-e', js], check=True, timeout=10)

    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_press_and_hold_toggles_selection(self):
        browser=(ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        selection=browser[browser.index('    function beginSelection(entry)'):browser.index('    function selectVisible()')]
        row=(ROOT/'qml/pages/CloudFileRow.qml').read_text()
        self.assertIn('if (canToggleSelection) browser.beginSelection(entry)',row)
        self.assertRegex(row,r'openMenuOnPressAndHold: [^\n]+ && !canToggleSelection')
        tile=(ROOT/'qml/pages/CloudGridTile.qml').read_text()
        self.assertIn('if (canToggleSelection && !albumMenu) browser.beginSelection(entry)',tile)
        self.assertIn('openMenuOnPressAndHold: enabled && showActions && (albumMenu || !canToggleSelection)',tile)
        self.assertIn('browser.targetView === "ALBUM"',tile)
        js=r'''
const assert = require('node:assert/strict');
const liveAccount = {selectionLimit: 2, selectedBrowserEntries: ids => ids.map(id => ({id}))};
let canSelect = false;
let supportsSelection = true, routeReady = true, viewIdentity = 'folder//';
let selecting = false;
let batchIds = [];
let selectionIdentity = '', statusNotice = '', pendingSelectionId = '', pendingSelectionIdentity = '';
const noticeTimer = {restart() {}};
function clearFields() { selecting = false; batchIds = []; selectionIdentity = ''; }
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
clearFields();
canSelect = false;
selectAfterReturning('one');
assert.equal(pendingSelectionId, 'one');
assert.equal(selecting, false);
canSelect = true;
applyPendingSelection();
assert.deepEqual(batchIds, ['one']);
assert.equal(pendingSelectionId, '');
beginSelection({id: 'two'});
finishBatchSelection('other', '', '', ['one'], 'ignore');
assert.deepEqual(batchIds, ['one', 'two']);
finishBatchSelection('folder', '', '', ['one'], 'one left');
assert.deepEqual(batchIds, ['two']);
assert.equal(statusNotice, 'one left');
finishBatchSelection('folder', '', '', ['two'], '');
assert.equal(selecting, false);
canSelect = false;
selectAfterReturning('old');
viewIdentity = 'other//';
canSelect = true;
applyPendingSelection();
assert.deepEqual(batchIds, []);
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)
    @unittest.skipUnless(shutil.which('node'),'JavaScript runtime required')
    def test_offline_home_displays_files_below_compact_actions(self):
        page = (ROOT / 'qml/pages/OfflinePage.qml').read_text()
        header = page.split('header: Column', 1)[1].split('delegate: CloudFileRow', 1)[0]
        self.assertIn('page.showCopies ? page.snapshotRows : page.displayedFiles', page)
        for action, target in [('Transfers', 'TransfersPage'), ('Sync and backup', 'SyncsPage'),
                               ('Offline storage', 'OfflineLimitDialog')]:
            self.assertIn('title: qsTr("' + action + '")', header)
            self.assertIn('Qt.resolvedUrl("' + target + '.qml")', header)
        self.assertEqual(header.count('compactAction: true'), 3)
        self.assertNotIn('ActionControl', header)
        self.assertIn('page.searchOpen || page.filtering', header)
        self.assertIn('fileTypePicker.currentIndex = 0', page)
        self.assertNotIn('In Drive, use an item', page)

    def test_offline_shortcut_uses_current_page_stack(self):
        shell=(ROOT/'qml/harbour-drivefishm.qml').read_text()
        navigation=shell[shell.index('    function offlineRoot()'):shell.index('    Component.onCompleted:')]
        js=r'''
const assert = require('node:assert/strict');
const Qt = {resolvedUrl: path => path};
const PageStackAction = {Immediate: 0};
const offline = 'pages/OfflinePage.qml', transfers = 'pages/TransfersPage.qml';
function makePage(url, properties = {}) {
    return {url, ...properties, objectName: url === offline && !properties.copyId ? 'offlineRoot' : ''};
}
const root = makePage('drive'), folder = makePage('folder');
let stack = [root, folder];
const pageStack = {
    busy: false,
    get currentPage() { return stack[stack.length - 1]; },
    find: fn => stack.slice().reverse().find(fn),
    pop: page => { stack.length = stack.indexOf(page) + 1; },
    push: (pages, properties) => {
        if (typeof pages === 'string') stack.push(makePage(pages, properties));
        else stack.push(...pages.map(route => makePage(route.page, route.properties)));
    }
};
const liveAccount = {active: true};
''' + navigation + r'''
showOffline('saved-file');
assert.equal(pageStack.currentPage.copyId, 'saved-file');
assert.equal(stack[2].objectName, 'offlineRoot');
showTransfers();
assert.equal(pageStack.currentPage.url, transfers);
assert.equal(stack.length, 4);
showOffline();
assert.equal(pageStack.currentPage.objectName, 'offlineRoot');
assert.equal(stack[1], folder);
pageStack.pop(folder);
showTransfers();
assert.equal(stack[2].objectName, 'offlineRoot');
assert.equal(pageStack.currentPage.url, transfers);
liveAccount.active = false;
showOffline();
assert.equal(pageStack.currentPage.url, transfers);
'''
        subprocess.run(['node','-e',js],check=True,timeout=10)

    def test_storage_and_ui_boundaries(self):
        storage=(ROOT/'src/rememberedsession.cpp').read_text()
        gui=(ROOT/'src/accountgui.inc').read_text()
        worker=(ROOT/'sdk/worker/session_export.h').read_text()
        workspace=(ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        shell=(ROOT/'qml/harbour-drivefishm.qml').read_text()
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
        self.assertIn('onClicked: app.showOffline()',workspace)
        self.assertNotIn('WorkspaceDock',shell)
        for destination in ('TransfersPage.qml','SyncsPage.qml'):
            self.assertIn('pageStack.push(Qt.resolvedUrl("'+destination+'"))',offline)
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
