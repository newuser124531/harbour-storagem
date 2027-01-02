import pathlib
import re
import shutil
import subprocess
import unittest
ROOT = pathlib.Path(__file__).resolve().parents[1]

class WorkspaceTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_cached_reconnect_refresh_waits_for_current_idle_folder(self):
        workspace = (ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        readiness = workspace.split('readonly property bool canRefreshAfterReconnect:', 1)[1]
        readiness = readiness.split('readonly property bool writableShare:', 1)[0].strip()
        method = workspace.split('    function refreshAfterReconnect()', 1)[1].split('    function search()', 1)[0]
        script = r'''
const assert = require('node:assert/strict');
let requests = 0, current = true, routeReady = true, selecting = false, pickingFolder = false;
let scrollAnchor = '', gridMode = false;
const visibleEntries = [{id: 'first'}, {id: 'under-scroll'}];
const list = { moving: false, indexAt: () => 1 };
const grid = { moving: false, indexAt: () => 0 };
const liveAccount = { reconnectRefreshReady: false, refreshAfterReconnect() {
    requests++;
    this.reconnectRefreshReady = false;
}};
''' + 'function ready() { return (' + readiness + '); }\n' + r'''
function tryRefresh() {
    let canRefreshAfterReconnect = ready();
    function refreshAfterReconnect()''' + method + r'''
    refreshAfterReconnect();
}
tryRefresh();
assert.equal(requests, 0);
liveAccount.reconnectRefreshReady = true;
for (const block of [
    value => current = !value,
    value => routeReady = !value,
    value => selecting = value,
    value => pickingFolder = value,
    value => list.moving = value
]) {
    block(true);
    tryRefresh();
    assert.equal(requests, 0);
    block(false);
}
tryRefresh();
assert.equal(requests, 1);
assert.equal(scrollAnchor, 'under-scroll');
scrollAnchor = '';
tryRefresh();
assert.equal(requests, 1);
'''
        subprocess.run(['node', '-e', script], check=True, timeout=10)

    def test_live_view_guards_and_actions(self):
        header=(ROOT/'src/liveaccount.h').read_text()
        controller=(ROOT/'src/liveaccount.cpp').read_text()+(ROOT/'src/livebrowser.inc').read_text()
        workspace='\n'.join((ROOT/'qml/pages'/name).read_text() for name in ('CloudWorkspace.qml','CloudFileRow.qml','FileActionDialog.qml','UploadDialog.qml','ItemActionsPage.qml','SettingsPage.qml','SelectionActionsPage.qml','PasteDialog.qml'))
        page=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        self.assertIn('!id_.isEmpty()&&viewMode_.isEmpty()',header)
        self.assertIn('if(!active()||busy()||viewMode_==QStringLiteral("RUBBISH"))return;',controller)
        self.assertIn('viewMode_.clear();viewTerm_.clear();requestedView_.clear();requestedTerm_.clear()',controller)
        self.assertIn('mf::views::virtualPage(page)',controller)
        self.assertIn('ids.size()>selectionLimit()',controller)
        self.assertIn('mf::views::batch(command.toStdString(),parsed)',controller)
        self.assertIn('viewMode_!=QStringLiteral("RUBBISH")',controller)
        self.assertIn('else if(mf::views::virtualPage(page))return false',controller)
        self.assertIn('requestView(viewMode_,viewTerm_,0)',controller)
        # Qt 5.6 returns QList<QString> from mid(), while both refresh helpers take QStringList pointers.
        self.assertIn('const QStringList remaining(items.mid(count));',controller)
        self.assertIn('requestFolder(id_,0,&remaining)',controller)
        self.assertIn('requestView(viewMode_,viewTerm_,0,&remaining)',controller)
        for term in ('SEARCH','FAVOURITES','RECENT','PHOTOS','RUBBISH'):
            self.assertIn('"'+term+'"',workspace)
        self.assertIn('liveAccount.openView(targetView, searchTerm)',workspace)
        for action in ('locate','pick','paste','favourite','restore','trashMany','setSort','refresh'):
            self.assertIn('liveAccount.'+action+'(',workspace)
        self.assertIn('DialogHeader',workspace)
        self.assertIn('onAccepted:',workspace)
        self.assertIn('liveAccount.canPaste',workspace)
        self.assertIn('SilicaListView',workspace)
        self.assertIn('ContextMenu',workspace)
        self.assertIn('workspaceLoader.item.clearFields()',page)
        self.assertIn('active: liveAccount.sessionActive',page)
        self.assertIn('workspaceLoader.status === Loader.Error',page)
        self.assertIn('onClearInput:',page)
        self.assertIn('Text.PlainText',workspace)
        self.assertNotIn('QSettings',controller)
        self.assertNotIn('dumpSession',controller)

    def test_cloud_preview_consumes_private_download(self):
        replies=(ROOT/'src/livebrowser.inc').read_text()
        preview=(ROOT/'src/sharing.inc').read_text().split('void LiveAccount::finishCloudPreview',1)[1]
        workspace=(ROOT/'qml/pages/CloudWorkspace.qml').read_text()
        self.assertLess(replies.index('kind == DownloadReply && previewAfterDownload_'), replies.index('publishDownload(source,'))
        self.assertIn('finishCloudPreview(complete, cancelled)',replies)
        self.assertIn('privateRamDirectory()',preview)
        self.assertLess(preview.index('QFile::remove(source)'),preview.index('emit filePreviewReady'))
        self.assertNotIn('publishDownload',preview)
        activate=workspace.split('function activateEntry(entry)',1)[1].split('function showActions(entry)',1)[0]
        self.assertRegex(activate,r'if \(liveAccount.canPreview\(entry\)\)\s*\{\s*liveAccount.previewCloud\(entry.id\)')
        self.assertIn('showActions(entry)',activate)
        self.assertNotIn('liveAccount.openFile',activate)

    def test_rubbish_and_album_controls_submit_before_leaving(self):
        pages = ROOT / 'qml/pages'
        actions = (pages / 'ItemActionsPage.qml').read_text()
        trash = actions.split('title: qsTr("Move to Rubbish Bin")', 1)[1].split('HubRow', 1)[0]
        self.assertIn('enabled: liveAccount.canTrash', trash)
        self.assertLess(trash.index('liveAccount.trashNode(page.itemId)'), trash.index('pageStack.pop()'))
        self.assertNotIn('discard.execute', trash)
        self.assertIn('visible: !rubbish && !shared && !!entry.linked', actions)
        grid = (pages / 'CloudGridTile.qml').read_text()
        self.assertIn('liveAccount.changeAlbum("REMOVE", liveAccount.viewTerm, tile.entry.id)', grid)
        self.assertIn('liveAccount.trashNode(tile.entry.id)', grid)
        picker = (pages / 'AlbumsPage.qml').read_text()
        self.assertIn('liveAccount.changeAlbumItems("ADD", modelData.id, page.itemIds)', picker)
        backend = (ROOT / 'sdk/backend/live_management.inc').read_text()
        trash = backend.split('if(command.action==Action::Trash){', 1)[1].split('const bool rename', 1)[0]
        self.assertIn('api_->moveNode(node.get(),rubbish.get(),folders_.back().get())', trash)
        self.assertIn('confirmNode(handle,rubbish->getHandle()', trash)
        self.assertNotIn('noCollision', trash)

    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_batch_selection_survives_cancelled_actions(self):
        source = (ROOT / 'qml/pages/SelectionActionsPage.qml').read_text()
        methods = source[source.index('    function confirm('):source.index('    Connections {')]
        script = r'''
const assert = require('node:assert/strict');
const ids = ['one', 'two'];
const ready = false, mediaReady = true, albumEligible = true;
const viewMode = 'ALBUM', viewTerm = 'album';
const browser = {clearFields() { throw new Error('Selection was cleared before submission'); }};
const Qt = {resolvedUrl: name => name};
const pushed = [];
const pageStack = {replace(url, options) { pushed.push({url, options}); }};
''' + methods + r'''
confirm('albumRemove');
chooseAlbum();
assert.deepEqual(ids, ['one', 'two']);
assert.deepEqual(pushed[0].options.selectedIds, ids);
assert.deepEqual(pushed[1].options.itemIds, ids);
assert.notEqual(pushed[1].options.itemIds, ids);
'''
        subprocess.run(['node', '-e', script], check=True, timeout=10)

    def test_sailfish_preview_stages_original_before_opening(self):
        source = (ROOT / 'src/sharing.inc').read_text()
        stage = source.split('bool LiveAccount::openSystemPreview', 1)[1].split('void LiveAccount::clearFilePreview', 1)[0]
        self.assertIn('QTemporaryDir', stage)
        self.assertIn('safeName(name)', stage)
        self.assertIn('publishDownload(source, stage->path(), fileName, bytes, false)', stage)
        self.assertLess(stage.index('systemPreviewTimer_.start'), stage.index('QDesktopServices::openUrl(file)'))
        self.assertLess(stage.index('QDesktopServices::openUrl(file)'), stage.rindex('clearSystemPreview();'))
        for signature in ('bool LiveAccount::openOfflinePreview', 'void LiveAccount::finishCloudPreview'):
            preview = source.split(signature, 1)[1]
            self.assertLess(preview.index('if (openWith)'), preview.index('openSystemPreview(source, name, bytes)'))
            self.assertLess(preview.index('openSystemPreview(source, name, bytes)'), preview.index('stageNativePreview'))
        self.assertIn('previewCloudFor(id, 0, false)', source)
        self.assertIn('previewCloudFor(id, 0, true)', source)
        self.assertIn('openOfflinePreview(id, file, false)', source)
        self.assertIn('openOfflinePreview(id, file, true)', source)
        self.assertIn('liveAccount.openWithCloud(itemId)', (ROOT / 'qml/pages/ItemActionsPage.qml').read_text())
        self.assertIn('liveAccount.openWithOffline(page.entry.copy, page.entry.id)',
                      (ROOT / 'qml/pages/OfflineFilePage.qml').read_text())
        lifecycle = (ROOT / 'src/lifecycle.inc').read_text()
        self.assertIn('if (handedOffPreview_) clearSystemPreview();', lifecycle)
        for handler in ('screenState', 'touchLockState'):
            self.assertIn('clearSystemPreview();', lifecycle.split('void LiveAccount::' + handler, 1)[1].split('\n}', 1)[0])

    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_embedded_document_page_and_fallback(self):
        shell = (ROOT / 'qml/harbour-storagem.qml').read_text()
        header = (ROOT / 'src/liveaccount.h').read_text()
        signature = re.search(r'void nativePreviewReady\(([^)]+)\);', header).group(1)
        parameters = [parameter.split()[-1] for parameter in signature.split(',')]
        handler = re.search(r'^\s*onNativePreviewReady: (.+)$', shell, re.MULTILINE).group(1)
        dispatch = 'function nativePreviewReady(' + ', '.join(parameters) + ') { ' + handler + ' }\n'
        methods = shell[shell.index('    function showNativePreview('):shell.index('    LayoutMirroring.enabled:')]
        script = r'''
const assert = require('node:assert/strict');
const home = {}, installed = 'file:///system/PDFDocumentPage.qml';
const preview = {source: 'file:///ram/preview.pdf', document: {modified: false, autoSavePath: 'initial'}};
const Component = {Ready: 1, Error: 2};
const PageStackAction = {Immediate: 0};
let embeddedDocument, embeddedDocumentReturnPage, available = true, loadable = true, destroyed;
let embeddedDocumentTicket, annotatedPdf;
let nativeViewerLookups = 0;
const Qt = {
    createComponent: url => ({status: loadable ? Component.Ready : Component.Error}),
    resolvedUrl: path => path
};
const liveAccount = {
    sailfishPdfViewer: () => { ++nativeViewerLookups; return available ? installed : ''; },
    releasePreviewWhenDestroyed: (page, ticket) => { destroyed = [page, ticket] },
    preparePreviewEdit: ticket => { assert.equal(ticket, 19); return 'file:///ram/edited.pdf'; }
};
const pageStack = {
    currentPage: home,
    stack: [home],
    pushed: [],
    completeAnimation() {},
    push(component, properties) {
        this.pushed.push([component, properties]);
        this.currentPage = component.status === Component.Ready ? preview : {};
        this.stack.push(this.currentPage);
        return this.currentPage;
    },
    find(predicate) { return this.stack.find(predicate); },
    pop(target, action) { this.currentPage = target; this.stack = [target]; }
};
const app = {showNativePreview};
''' + methods + dispatch + r'''
for (const [extension, copy, ticket] of [['odt', '', 17], ['ods', 'copy', 18]]) {
    nativePreviewReady('file:///ram/preview.' + extension, 'office', 'routes.' + extension, copy, 'node', ticket);
    const [page, properties] = pageStack.pushed.at(-1);
    assert.equal(page, 'pages/NativePreviewPage.qml');
    assert.equal(properties.copyId, copy);
    assert.equal(properties.previewTicket, ticket);
}
assert.equal(nativeViewerLookups, 0);
pageStack.pop(home, PageStackAction.Immediate);
nativePreviewReady(preview.source, 'pdf', '<routes>.pdf', 'copy', 'node', 19);
assert.equal(embeddedDocument, preview);
assert.equal(embeddedDocumentReturnPage, home);
assert.deepEqual(destroyed, [preview, 19]);
assert.equal(preview.document.autoSavePath, '');
assert.equal(pageStack.pushed.at(-1)[1].title, '‹routes›.pdf');
assert.equal(pageStack.pushed.at(-1)[1].mimeType, 'application/pdf');
preview.document.modified = true;
saveAnnotatedPdf();
assert.equal(preview.document.autoSavePath, 'file:///ram/edited.pdf');
assert.equal(preview.source, 'file:///ram/preview.pdf');
assert.equal(preview.visible, false);
assert.equal(pageStack.pushed.at(-1)[0], 'pages/PreviewEditPage.qml');
assert.equal(pageStack.pushed.at(-1)[1].previewTicket, 19);
assert.equal(pageStack.pushed.at(-1)[1].awaitingPdf, true);
assert.equal(pageStack.pushed.at(-1)[1].returnPage, home);
loadable = false;
nativePreviewReady('file:///ram/preview.pdf', 'pdf', 'walk.pdf', '', 'pdf', 20);
assert.equal(pageStack.pushed.at(-1)[0], 'pages/NativePreviewPage.qml');
assert.equal(pageStack.pushed.at(-1)[1].previewTicket, 20);
available = false;
nativePreviewReady('file:///ram/preview.mp4', 'video', 'walk.mp4', '', 'video', 21);
assert.equal(pageStack.pushed.at(-1)[0], 'pages/NativePreviewPage.qml');
'''
        subprocess.run(['node', '-e', script], check=True, timeout=10)

    def test_preview_edits_use_native_gallery_and_existing_upload_guards(self):
        photo = (ROOT / 'qml/pages/OfflinePreviewPage.qml').read_text()
        shell = (ROOT / 'qml/harbour-storagem.qml').read_text()
        native = (ROOT / 'qml/viewers/GalleryPhotoEditor.qml').read_text()
        self.assertIn('ImageEditDialog {}', native)
        self.assertIn('app.editPhoto(page, page.previewTicket)', photo)
        self.assertIn('photoEditor.original = edit.photo', shell)
        self.assertIn('item.source = original', shell)
        self.assertIn('item.target = output', shell)
        self.assertIn('!photoEditor.item.editInProgress', shell)
        code = (ROOT / 'src/sharing.inc').read_text()
        self.assertIn('qputenv("TMPDIR", QFile::encodeName(scratch->path()))', code)
        self.assertIn('stagePhotoOriginal(source, suffix', code)
        self.assertIn('if (!previewEdit_.exportingPdf) releasePreview(ticket);', code)
        save = code.split('bool LiveAccount::savePreviewEdit', 1)[1].split('\n}', 1)[0]
        self.assertIn('previewEdit_.account != accountIdentity_', save)
        self.assertIn('!canMutate() || key != id_', save)
        self.assertLess(save.index('mf::upload::stage'), save.index('send(frame, UploadReply'))
        self.assertIn('"EDIT-PUT "', save)
        self.assertIn('"UPLOAD "', save)

    def test_office_open_with_uses_the_currently_staged_original(self):
        source = (ROOT / 'src/sharing.inc').read_text()
        handoff = source.split('bool LiveAccount::openStagedPreview', 1)[1].split('int LiveAccount::nextPreviewTicket', 1)[0]
        self.assertIn('ticket != previewTicket_', handoff)
        self.assertIn('!foreground() || screenOff_ || touchLocked_', handoff)
        self.assertIn('openSystemPreview(source.filePath(), name, quint64(source.size()))', handoff)
        page = (ROOT / 'qml/pages/NativePreviewPage.qml').read_text()
        self.assertIn('if (kind === "office" || kind === "pdf") return liveAccount.openStagedPreview(previewTicket, fileName)', page)
        self.assertIn('liveAccount.storeBuild ? "BundledPdfViewport" : "PdfViewport"', page)
        self.assertNotIn('externalPdf', page)
        self.assertIn('top: page.kind === "office" ? parent.top : heading.bottom', page)
        self.assertIn('onOpenWithRequested: viewer.item.handoffFailed = !page.openWith()', page)
        viewport = (ROOT / 'qml/viewers/OfficeTextViewport.qml').read_text()
        self.assertIn('\nSilicaFlickable {', viewport)
        self.assertIn('boundsBehavior: Flickable.DragOverBounds', viewport)
        self.assertIn('\n    PreviewFileMenu {', viewport)
        self.assertIn('onOpenWithRequested: surface.openWithRequested()', viewport)
        menu = (ROOT / 'qml/components/PreviewFileMenu.qml').read_text()
        self.assertIn('\nPullDownMenu {', menu)
        self.assertIn('onClicked: actions.openWithRequested()', menu)

    @unittest.skipUnless(shutil.which('node'), 'JavaScript runtime required')
    def test_spreadsheet_grid_labels_columns_and_escapes_cells(self):
        viewport = (ROOT / 'qml/viewers/OfficeTextViewport.qml').read_text()
        markup = viewport.split('    function cellsMarkup', 1)[1].split('\n    function resizeText', 1)[0]
        highlight = (ROOT / 'qml/SourcePreview.js').read_text().split('\n', 1)[1]
        script = highlight + '\nconst SourcePreview = {escapeText};\nfunction cellsMarkup' + markup + r'''
const assert = require('node:assert/strict');
const result = cellsMarkup('1\tRoute\t\t<img src=remote>\n7\t3 & 4');
assert.equal((result.match(/<table/g) || []).length, 1);
assert.match(result, /<th>A<\/th><th>B<\/th><th>C<\/th>/);
assert.match(result, /<th>1<\/th><td>Route<\/td><td><\/td><td>&lt;img src=remote&gt;<\/td>/);
assert.match(result, /<th>7<\/th><td>3 &amp; 4<\/td>/);
assert.doesNotMatch(result, /<img/);
'''
        subprocess.run(['node', '-e', script], check=True, timeout=10)
