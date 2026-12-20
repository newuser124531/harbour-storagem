import pathlib
import unittest
ROOT = pathlib.Path(__file__).resolve().parents[1]

class WorkspaceTests(unittest.TestCase):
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
