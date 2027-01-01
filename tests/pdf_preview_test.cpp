#include "../src/pdfpreview.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cassert>

int main()
{
    QTemporaryDir directory;
    assert(directory.isValid());
    const QDir fixtures(directory.path());
    QFile pdf(fixtures.filePath(QStringLiteral("page.pdf")));
    assert(pdf.open(QIODevice::WriteOnly));
    QByteArray contents("%PDF-1.4\n");
    const QList<QByteArray> objects = {
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 200] /Contents 5 0 R >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Contents 5 0 R >>",
        "<< /Length 26 >>\nstream\n0 0 1 rg 10 10 60 60 re f\nendstream"
    };
    QByteArray offsets("0000000000 65535 f \n");
    for (int i = 0; i < objects.size(); ++i) {
        offsets += QByteArray::number(contents.size()).rightJustified(10, '0') + " 00000 n \n";
        contents += QByteArray::number(i + 1) + " 0 obj\n" + objects.at(i) + "\nendobj\n";
    }
    const auto xref = QByteArray::number(contents.size());
    contents += "xref\n0 6\n" + offsets + "trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n" + xref + "\n%%EOF\n";
    assert(pdf.write(contents) == contents.size());
    pdf.close();

    const auto first = mf::renderPdfPage(pdf.fileName(), 0, {});
    const auto second = mf::renderPdfPage(pdf.fileName(), 1, {});
    assert(first.pageCount == 2 && !first.locked && first.image.height() > first.image.width());
    assert(second.pageCount == 2 && second.image.width() > second.image.height());
    assert(qBlue(first.image.pixel(first.image.width() / 3, first.image.height() * 5 / 6)) == 255);
    assert(qRed(first.image.pixel(first.image.width() / 3, first.image.height() * 5 / 6)) == 0);
    assert(mf::renderPdfPage(pdf.fileName(), 2, {}).image.isNull());
    assert(mf::renderPdfPage(fixtures.filePath(QStringLiteral("missing.pdf")), 0, {}).image.isNull());
}
