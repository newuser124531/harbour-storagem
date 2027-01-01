#include "../src/officereader.h"
#include <QFile>
#include <QTemporaryDir>
#include <cassert>
#include <zlib.h>

namespace {
void pack(QByteArray& bytes, quint32 value, int width)
{
    for (int i = 0; i < width; ++i)
        bytes.append(char((value >> (8 * i)) & 0xff));
}

struct Part {
    QByteArray name;
    QByteArray xml;
    bool deflated;
    bool badChecksum;
    Part(const QByteArray& partName, const QByteArray& partXml, bool compressed = false, bool corrupt = false)
        : name(partName), xml(partXml), deflated(compressed), badChecksum(corrupt) {}
};

QByteArray deflatePart(const QByteArray& input)
{
    QByteArray packed(int(compressBound(input.size())), '\0');
    z_stream stream = {};
    assert(deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK);
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.constData()));
    stream.avail_in = input.size();
    stream.next_out = reinterpret_cast<Bytef*>(packed.data());
    stream.avail_out = packed.size();
    assert(deflate(&stream, Z_FINISH) == Z_STREAM_END);
    packed.truncate(int(stream.total_out));
    assert(deflateEnd(&stream) == Z_OK);
    return packed;
}

QString fixture(const QTemporaryDir& directory, const QString& name, std::initializer_list<Part> parts)
{
    QByteArray bytes, central;
    for (const auto& part : parts) {
        quint32 checksum = quint32(crc32(0, reinterpret_cast<const Bytef*>(part.xml.constData()), part.xml.size()));
        if (part.badChecksum) ++checksum;
        const auto data = part.deflated ? deflatePart(part.xml) : part.xml;
        QByteArray fields;
        pack(fields, 20, 2);
        pack(fields, 0, 2);
        pack(fields, part.deflated ? 8 : 0, 2);
        pack(fields, 0, 4);
        pack(fields, checksum, 4);
        pack(fields, data.size(), 4);
        pack(fields, part.xml.size(), 4);
        pack(fields, part.name.size(), 2);
        pack(fields, 0, 2);
        pack(central, 0x02014b50, 4);
        pack(central, 20, 2);
        central += fields;
        central += QByteArray(10, '\0');
        pack(central, bytes.size(), 4);
        central += part.name;
        pack(bytes, 0x04034b50, 4);
        bytes += fields + part.name + data;
    }
    const int offset = bytes.size();
    bytes += central;
    pack(bytes, 0x06054b50, 4);
    pack(bytes, 0, 4);
    pack(bytes, parts.size(), 2);
    pack(bytes, parts.size(), 2);
    pack(bytes, central.size(), 4);
    pack(bytes, offset, 4);
    pack(bytes, 0, 2);
    QFile file(directory.path() + QLatin1Char('/') + name);
    assert(file.open(QIODevice::WriteOnly));
    assert(file.write(bytes) == bytes.size());
    file.close();
    return file.fileName();
}
}

int main()
{
    QTemporaryDir directory;
    assert(directory.isValid());
    for (const auto* suffix : {"docx", "odt", "xlsx", "ods", "pptx", "odp"})
        assert(mf::supportsOfficePreview(QString::fromLatin1(suffix)));
    for (const auto* suffix : {"doc", "xls", "ppt"})
        assert(!mf::supportsOfficePreview(QString::fromLatin1(suffix)));
    const QByteArray word =
        "<w:document xmlns:w='http://schemas.openxmlformats.org/wordprocessingml/2006/main'>"
        "<w:body><w:p><w:r><w:t>Text &amp; &lt;b&gt;</w:t><w:tab/><w:t>Second</w:t></w:r></w:p>"
        "<w:p><w:r><w:t>Next paragraph</w:t></w:r></w:p></w:body></w:document>";
    const auto docx = mf::readOfficePreview(fixture(directory, "sample.docx", {{"word/document.xml", word, true}}));
    assert(docx.text == "Text & <b>\tSecond\nNext paragraph\n" && !docx.table && !docx.truncated);
    assert(docx.markup.contains("Text &amp; &lt;b&gt;") && !docx.markup.contains("<script"));
    const auto styled = mf::readOfficePreview(fixture(directory, "styled.docx", {
        {"word/document.xml", "<w:document xmlns:w='http://schemas.openxmlformats.org/wordprocessingml/2006/main'>"
            "<w:body><w:p><w:pPr><w:pStyle w:val='Heading1'/></w:pPr>"
            "<w:r><w:rPr><w:b/></w:rPr><w:t>Coast</w:t></w:r></w:p>"
            "<w:tbl><w:tr><w:tc><w:p><w:r><w:t>Walk</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
            "</w:body></w:document>"}
    }));
    assert(styled.markup.contains("<h2><b>Coast</b></h2>"));
    assert(styled.markup.contains("<tr><td><p>Walk</p></td></tr>"));
    assert(mf::readOfficePreview(fixture(directory, "mislabeled.doc", {{"word/document.xml", word}})).text.isEmpty());
    QFile oversized(fixture(directory, "oversized.docx", {{"word/document.xml", word}}));
    assert(oversized.resize(mf::maxOfficePreviewBytes + 1));
    assert(mf::readOfficePreview(oversized.fileName()).text.isEmpty());
    const auto dtd = "<!DOCTYPE file [<!ENTITY e 'expanded'>]>" + word;
    assert(mf::readOfficePreview(fixture(directory, "dtd.docx", {{"word/document.xml", dtd}})).text.isEmpty());
    assert(mf::readOfficePreview(fixture(directory, "crc.docx", {{"word/document.xml", word, true, true}})).text.isEmpty());
    assert(mf::readOfficePreview(fixture(directory, "duplicate.docx", {
        {"word/document.xml", word}, {"word/document.xml", word}})).text.isEmpty());
    const QByteArray odf =
        "<o:document-content xmlns:o='urn:oasis:names:tc:opendocument:xmlns:office:1.0' "
        "xmlns:t='urn:oasis:names:tc:opendocument:xmlns:text:1.0' "
        "xmlns:s='urn:oasis:names:tc:opendocument:xmlns:table:1.0'>";
    const auto odt = mf::readOfficePreview(fixture(directory, "sample.odt", {{"content.xml", odf +
        "<o:body><o:text><t:h>Title</t:h><t:p>Two<t:s t:c='2'/>spaces</t:p></o:text></o:body></o:document-content>"}}));
    assert(odt.text == "Title\nTwo  spaces\n" && !odt.table);
    assert(odt.markup.contains("<h2>Title</h2>") && odt.markup.contains("spaces</p>"));
    const auto figure = mf::readOfficePreview(fixture(directory, "figure.odt", {
        {"content.xml", "<o:document-content xmlns:o='urn:oasis:names:tc:opendocument:xmlns:office:1.0' "
            "xmlns:d='urn:oasis:names:tc:opendocument:xmlns:drawing:1.0' xmlns:x='http://www.w3.org/1999/xlink'>"
            "<o:body><o:text><d:frame><d:image x:href='Pictures/figure.png'/></d:frame>"
            "<d:frame><d:image x:href='https://example.invalid/figure.png'/></d:frame>"
            "</o:text></o:body></o:document-content>"},
        {"Pictures/figure.png", QByteArray::fromBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+aAloAAAAASUVORK5CYII=")}
    }));
    assert(figure.images.size() == 1 && figure.markup.contains("storagem-preview-asset-0"));
    assert(!figure.markup.contains("example.invalid"));
    const auto ods = mf::readOfficePreview(fixture(directory, "sample.ods", {{"content.xml", odf +
        "<o:body><o:spreadsheet><s:table s:name='Example'><s:table-row s:number-rows-repeated='6'/>"
        "<s:table-row s:number-rows-repeated='2'><s:table-cell s:number-columns-repeated='2'/>"
        "<s:table-cell o:value='15'/><s:table-cell><t:p>value</t:p></s:table-cell></s:table-row>"
        "</s:table></o:spreadsheet></o:body></o:document-content>", true}}));
    assert(ods.text == "Example\n7\t\t\t15\tvalue\n8\t\t\t15\tvalue\n" && ods.table && !ods.truncated);
    assert(ods.sheets.size() == 1 && ods.sheets.first().toMap().value("name") == QStringLiteral("Example"));
    const auto odfChart = mf::readOfficePreview(fixture(directory, "chart.ods", {
        {"content.xml", odf + "<o:body><o:spreadsheet><s:table s:name='Walks'>"
            "<s:table-row><s:table-cell o:value='4'/></s:table-row>"
            "<s:table-row><s:table-cell o:value='6'/></s:table-row>"
            "</s:table></o:spreadsheet></o:body></o:document-content>"},
        {"Object 1/content.xml", "<o:document-content xmlns:o='urn:oasis:names:tc:opendocument:xmlns:office:1.0' "
            "xmlns:c='urn:oasis:names:tc:opendocument:xmlns:chart:1.0'>"
            "<o:body><o:chart><c:chart><c:plot-area><c:series c:values-cell-range-address='$Walks.$A$1:.$A$2'/>"
            "</c:plot-area></c:chart></o:chart></o:body></o:document-content>"}
    }));
    assert(odfChart.charts.size() == 1 && odfChart.charts.first().toList() == (QVariantList{4.0, 6.0}));
    const QByteArray sheets =
        "xmlns='http://schemas.openxmlformats.org/spreadsheetml/2006/main'";
    const QByteArray rels =
        "<Relationships xmlns='http://schemas.openxmlformats.org/package/2006/relationships'>"
        "<Relationship Id='rId1' Target='/xl/worksheets/sheet2.xml'/>"
        "<Relationship Id='rId2' Target='worksheets/sheet1.xml'/>"
        "<Relationship Id='external' Target='https://example.invalid/sheet.xml' TargetMode='External'/>"
        "</Relationships>";
    const auto xlsx = mf::readOfficePreview(fixture(directory, "sample.xlsx", {
        {"xl/_rels/workbook.xml.rels", rels},
        {"xl/workbook.xml", "<workbook " + sheets + " xmlns:r='http://schemas.openxmlformats.org/officeDocument/2006/relationships'>"
            "<sheets><sheet name='First' r:id='rId1'/><sheet name='Second' r:id='rId2'/>"
            "<sheet name='Unlinked' r:id='external'/></sheets></workbook>"},
        {"xl/sharedStrings.xml", "<sst " + sheets + "><si><r><t>Rich </t></r><r><t>text</t></r></si></sst>"},
        {"xl/worksheets/sheet1.xml", "<worksheet " + sheets + "><sheetData><row r='1'>"
            "<c r='A1' t='inlineStr'><is><t>inline</t></is></c></row></sheetData></worksheet>"},
        {"xl/worksheets/sheet2.xml", "<worksheet " + sheets + "><sheetData><row r='3'>"
            "<c r='B3' t='s'><v>0</v></c><c r='C3'><f>1+1</f><v>2</v></c>"
            "</row></sheetData></worksheet>", true}}));
    assert(xlsx.text == "First\n3\t\tRich text\t2\n\nSecond\n1\tinline\n" && xlsx.table && xlsx.truncated);
    assert(xlsx.sheets.size() == 2 && xlsx.sheets.at(1).toMap().value("rows") == QStringLiteral("1\tinline\n"));
    const auto workbook = mf::readOfficePreview(fixture(directory, "chart.xlsx", {
        {"xl/_rels/workbook.xml.rels", rels},
        {"xl/workbook.xml", "<workbook " + sheets + " xmlns:r='http://schemas.openxmlformats.org/officeDocument/2006/relationships'>"
            "<sheets><sheet name='Walks' r:id='rId1'/></sheets></workbook>"},
        {"xl/styles.xml", "<styleSheet " + sheets + "><cellXfs><xf numFmtId='0'/><xf numFmtId='9'/></cellXfs></styleSheet>"},
        {"xl/worksheets/sheet2.xml", "<worksheet " + sheets + "><sheetData>"
            "<row r='1'><c r='A1'><v>4</v></c><c r='B1' s='1'><v>0.25</v></c></row>"
            "<row r='2'><c r='A2'><v>6</v></c></row></sheetData></worksheet>"},
        {"xl/charts/chart1.xml", "<c:chartSpace xmlns:c='http://schemas.openxmlformats.org/drawingml/2006/chart'>"
            "<c:chart><c:plotArea><c:barChart><c:ser><c:val><c:numRef><c:f>Walks!$A$1:$A$2</c:f>"
            "</c:numRef></c:val></c:ser></c:barChart></c:plotArea></c:chart></c:chartSpace>"}
    }));
    assert(workbook.text.contains("25%"));
    assert(workbook.charts.size() == 1 && workbook.charts.first().toList() == (QVariantList{4.0, 6.0}));
    const auto odp = mf::readOfficePreview(fixture(directory, "sample.odp", {{"content.xml", odf +
        "<o:body><o:presentation><t:p>Outline</t:p></o:presentation></o:body></o:document-content>"}}));
    assert(odp.text == "Outline\n" && !odp.table && !odp.truncated);
    const QByteArray presentationNs =
        "xmlns='http://schemas.openxmlformats.org/presentationml/2006/main'";
    const QByteArray presentationRels =
        "<Relationships xmlns='http://schemas.openxmlformats.org/package/2006/relationships'>"
        "<Relationship Id='rId6' Target='slides/slide4.xml'/></Relationships>";
    const auto pptx = mf::readOfficePreview(fixture(directory, "sample.pptx", {
        {"ppt/_rels/presentation.xml.rels", presentationRels},
        {"ppt/presentation.xml", "<presentation " + presentationNs +
            " xmlns:r='http://schemas.openxmlformats.org/officeDocument/2006/relationships'>"
            "<sldIdLst><sldId id='261' r:id='rId6'/></sldIdLst></presentation>"},
        {"ppt/slides/slide4.xml", "<sld " + presentationNs +
            " xmlns:a='http://schemas.openxmlformats.org/drawingml/2006/main'><a:p><a:r><a:t>Slide</a:t>"
            "</a:r></a:p></sld>", true}}));
    assert(pptx.text == "1\nSlide\n" && !pptx.table && !pptx.truncated);
    const QByteArray longDocument = "<w:document xmlns:w='http://schemas.openxmlformats.org/wordprocessingml/2006/main'>"
        "<w:p><w:r><w:t>" + QByteArray(185000, 'x') + "</w:t></w:r></w:p></w:document>";
    const auto capped = mf::readOfficePreview(fixture(directory, "long.docx", {{"word/document.xml", longDocument, true}}));
    assert(capped.truncated && capped.text.size() == 180000);
}
