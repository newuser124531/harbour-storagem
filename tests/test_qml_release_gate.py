import pathlib
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]

class QmlReleaseGateTests(unittest.TestCase):
    def test_startup_and_packaging(self):
        spec=(ROOT/'rpm/harbour-drivefish-for-mega.spec').read_text()
        parser=(ROOT/'tests/qml_syntax.cpp').read_text()
        checker=(ROOT/'tools/check-qml.sh').read_text()
        main=(ROOT/'src/main.cpp').read_text()
        page=(ROOT/'qml/pages/LiveAccountPage.qml').read_text()
        self.assertIn('bash tools/check-qml.sh %{buildroot}%{_datadir}/%{app_identity}/qml',spec)
        self.assertIn('parser.parse()',parser)
        self.assertIn('Item { Item {}; Item {} }',parser)
        self.assertIn('test "$version" = 5.6.3',checker)
        self.assertIn('view->status()!=QQuickView::Ready||!view->rootObject()',main)
        self.assertIn('qml/StartupError.qml',main)
        self.assertNotIn('QStringLiteral("--check-qml")',main)
        self.assertIn('source: Qt.resolvedUrl("CloudWorkspace.qml")',page)
        self.assertNotIn('}; Label {',(ROOT/'qml/pages/CloudWorkspace.qml').read_text())
