#include "officereader.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDate>
#include <QLocale>
#include <QRegularExpression>
#include <cmath>
#include <QHash>
#include <QVector>
#include <QXmlStreamReader>
#include <QtEndian>
#include <algorithm>
#include <zlib.h>

namespace {
constexpr int maxPart = 8 * 1024 * 1024;
constexpr int maxXml = 24 * 1024 * 1024;
constexpr int maxText = 180000;
constexpr int maxColumns = 64;
constexpr int maxSections = 48;

quint16 word(const QByteArray& bytes, int offset)
{
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(bytes.constData() + offset));
}

quint32 dword(const QByteArray& bytes, int offset)
{
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(bytes.constData() + offset));
}

struct Entry {
    quint32 offset;
    quint32 packed;
    quint32 unpacked;
    quint32 checksum;
    quint16 flags;
    quint16 method;
};

class OfficeZip {
public:
    explicit OfficeZip(const QString& path) : file_(path) {}

    bool open()
    {
        if (!file_.open(QIODevice::ReadOnly) || file_.size() < 22 || file_.size() > mf::maxOfficePreviewBytes)
            return false;
        const auto tailPosition = std::max<qint64>(0, file_.size() - 65557);
        const auto tail = read(tailPosition, file_.size() - tailPosition);
        for (int pos = tail.size() - 22; pos >= 0; --pos) {
            if (dword(tail, pos) != 0x06054b50 || pos + 22 + word(tail, pos + 20) != tail.size())
                continue;
            const auto count = word(tail, pos + 10);
            const auto size = dword(tail, pos + 12);
            directory_ = dword(tail, pos + 16);
            if (word(tail, pos + 4) || word(tail, pos + 6) || word(tail, pos + 8) != count ||
                !count || count > 4096 || size > 4 * 1024 * 1024 ||
                directory_ + size != tailPosition + pos)
                return false;
            const auto bytes = read(directory_, size);
            int cursor = 0;
            for (int i = 0; i < count; ++i) {
                if (bytes.size() - cursor < 46 || dword(bytes, cursor) != 0x02014b50)
                    return false;
                const auto length = word(bytes, cursor + 28);
                const int extent = 46 + length + word(bytes, cursor + 30) + word(bytes, cursor + 32);
                if (!length || extent > bytes.size() - cursor || word(bytes, cursor + 34))
                    return false;
                const auto name = bytes.mid(cursor + 46, length);
                if (entries_.contains(name))
                    return false;
                entries_.insert(name, Entry{dword(bytes, cursor + 42), dword(bytes, cursor + 20),
                    dword(bytes, cursor + 24), dword(bytes, cursor + 16),
                    word(bytes, cursor + 8), word(bytes, cursor + 10)});
                cursor += extent;
            }
            return cursor == bytes.size();
        }
        return false;
    }

    bool contains(const QByteArray& name) const { return entries_.contains(name); }
    QList<QByteArray> names() const { return entries_.keys(); }

    QByteArray part(const QByteArray& name)
    {
        const auto it = entries_.constFind(name);
        if (it == entries_.constEnd())
            return {};
        const auto& entry = it.value();
        if (entry.flags & ~quint16(0x080e) || (entry.method != 0 && entry.method != 8) ||
            !entry.unpacked || entry.unpacked > maxPart || entry.packed > maxPart ||
            entry.unpacked > quint32(maxXml - xmlRead_) || qint64(entry.offset) + 30 > directory_)
            return {};
        const auto header = read(entry.offset, 30);
        if (header.size() != 30 || dword(header, 0) != 0x04034b50 ||
            word(header, 6) != entry.flags || word(header, 8) != entry.method ||
            word(header, 26) != name.size())
            return {};
        const qint64 dataOffset = qint64(entry.offset) + 30 + name.size() + word(header, 28);
        if (dataOffset + entry.packed > directory_ || read(qint64(entry.offset) + 30, name.size()) != name)
            return {};
        auto data = read(dataOffset, entry.packed);
        if (quint32(data.size()) != entry.packed)
            return {};
        if (entry.method == 8) {
            QByteArray inflated(int(entry.unpacked), '\0');
            z_stream stream = {};
            stream.next_in = reinterpret_cast<Bytef*>(data.data());
            stream.avail_in = entry.packed;
            stream.next_out = reinterpret_cast<Bytef*>(inflated.data());
            stream.avail_out = entry.unpacked;
            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
                return {};
            const int status = inflate(&stream, Z_FINISH);
            const bool complete = status == Z_STREAM_END && !stream.avail_in &&
                stream.total_out == entry.unpacked;
            inflateEnd(&stream);
            if (!complete)
                return {};
            data.swap(inflated);
        }
        if (quint32(data.size()) != entry.unpacked ||
            crc32(0, reinterpret_cast<const Bytef*>(data.constData()), data.size()) != entry.checksum)
            return {};
        xmlRead_ += data.size();
        return data;
    }

private:
    QByteArray read(qint64 offset, qint64 length)
    {
        return file_.seek(offset) ? file_.read(length) : QByteArray();
    }

    QFile file_;
    QHash<QByteArray, Entry> entries_;
    qint64 directory_ = 0;
    int xmlRead_ = 0;
};

bool next(QXmlStreamReader& xml)
{
    if (xml.atEnd())
        return false;
    const auto token = xml.readNext();
    if (token == QXmlStreamReader::DTD || token == QXmlStreamReader::EntityReference) {
        xml.raiseError(QStringLiteral("Unsupported XML declaration"));
        return false;
    }
    return !xml.atEnd();
}

bool is(const QXmlStreamReader& xml, const char* prefix, const char* name)
{
    // Office packages can freely change prefixes. Compare their namespace suffix.
    return xml.name() == QLatin1String(name) && xml.namespaceUri().endsWith(QLatin1String(prefix));
}

void append(QString& text, const QString& value, bool& truncated)
{
    const auto remaining = maxText - text.size();
    truncated |= value.size() > remaining;
    if (remaining > 0)
        text += value.size() <= remaining ? value : value.left(remaining);
}

void line(QString& text, bool& truncated)
{
    append(text, QStringLiteral("\n"), truncated);
}

QString attribute(const QXmlStreamReader& xml, const char* ns, const char* name)
{
    for (const auto& attr : xml.attributes())
        if (attr.name() == QLatin1String(name) && attr.namespaceUri().endsWith(QLatin1String(ns)))
            return attr.value().toString();
    return {};
}

int repeat(const QXmlStreamReader& xml, const char* name)
{
    const auto number = attribute(xml, ":table:1.0", name);
    bool valid = false;
    const int count = number.toInt(&valid);
    return number.isEmpty() ? 1 : valid && count > 0 ? count : 1;
}

int column(const QStringRef& address)
{
    int result = 0;
    for (const auto c : address) {
        if (c < QLatin1Char('A') || c > QLatin1Char('Z'))
            break;
        result = result * 26 + c.unicode() - 'A' + 1;
        if (result > maxColumns)
            return maxColumns;
    }
    return result - 1;
}

void cell(QString& row, const QString& value, int index, int& previous, bool& truncated)
{
    if (index >= maxColumns) {
        truncated |= !value.isEmpty();
        return;
    }
    index = std::max(index, previous + 1);
    if (index >= maxColumns) {
        truncated |= !value.isEmpty();
        return;
    }
    append(row, QString(index - std::max(0, previous), QLatin1Char('\t')), truncated);
    QString display = value;
    display.replace(QLatin1Char('\n'), QLatin1Char(' ')).replace(QLatin1Char('\t'), QLatin1Char(' '));
    append(row, display, truncated);
    previous = index;
}

bool readOpenDocument(const QByteArray& data, mf::OfficePreview& result, bool spreadsheet)
{
    QXmlStreamReader xml(data);
    QString row, value, cached;
    quint64 rowNumber = 1;
    bool root = false, paragraph = false, inCell = false;
    int rows = 1, columns = 1, previous = -1;
    int sheetStart = 0;
    QString sheetName;
    while (next(xml)) {
        if (xml.isStartElement()) {
            root |= is(xml, ":office:1.0", "document-content");
            if (spreadsheet && is(xml, ":table:1.0", "table")) {
                if (!result.text.isEmpty()) line(result.text, result.truncated);
                sheetName = attribute(xml, ":table:1.0", "name").left(256);
                append(result.text, sheetName, result.truncated);
                line(result.text, result.truncated);
                sheetStart = result.text.size();
                rowNumber = 1;
            } else if (spreadsheet && is(xml, ":table:1.0", "table-row")) {
                rows = repeat(xml, "number-rows-repeated");
                previous = -1;
                row.clear();
            } else if (spreadsheet && (is(xml, ":table:1.0", "table-cell") ||
                                       is(xml, ":table:1.0", "covered-table-cell"))) {
                inCell = true;
                columns = repeat(xml, "number-columns-repeated");
                value.clear();
                cached = attribute(xml, ":office:1.0", "string-value");
                for (const auto* name : {"value", "date-value", "time-value", "boolean-value"}) {
                    if (!cached.isEmpty()) break;
                    cached = attribute(xml, ":office:1.0", name);
                }
            } else if (is(xml, ":text:1.0", "p") || is(xml, ":text:1.0", "h")) {
                paragraph = true;
            } else if (paragraph && is(xml, ":text:1.0", "line-break")) {
                line(inCell ? value : result.text, result.truncated);
            } else if (paragraph && is(xml, ":text:1.0", "tab")) {
                append(inCell ? value : result.text, QStringLiteral("\t"), result.truncated);
            } else if (paragraph && is(xml, ":text:1.0", "s")) {
                const auto count = attribute(xml, ":text:1.0", "c").toInt();
                append(inCell ? value : result.text, QString(qBound(1, count, 1024), QLatin1Char(' ')), result.truncated);
            }
        } else if (xml.isCharacters() && paragraph) {
            append(inCell ? value : result.text, xml.text().toString(), result.truncated);
        } else if (xml.isEndElement()) {
            if (is(xml, ":text:1.0", "p") || is(xml, ":text:1.0", "h")) {
                paragraph = false;
                line(inCell ? value : result.text, result.truncated);
            } else if (inCell && (is(xml, ":table:1.0", "table-cell") ||
                                  is(xml, ":table:1.0", "covered-table-cell"))) {
                inCell = false;
                if (value.endsWith(QLatin1Char('\n'))) value.chop(1);
                if (value.isEmpty()) value = cached;
                const int visible = std::min(columns, maxColumns - 1 - previous);
                for (int n = 0; n < visible; ++n)
                    cell(row, value, previous + 1, previous, result.truncated);
                result.truncated |= visible < columns && !value.isEmpty();
            } else if (spreadsheet && is(xml, ":table:1.0", "table-row")) {
                if (!row.trimmed().isEmpty()) {
                    const int visible = std::min(rows, 256);
                    for (int n = 0; n < visible && result.text.size() < maxText; ++n) {
                        append(result.text, QString::number(rowNumber + n) + QLatin1Char('\t'), result.truncated);
                        append(result.text, row, result.truncated);
                        line(result.text, result.truncated);
                    }
                    result.truncated |= visible < rows || result.text.size() == maxText;
                }
                rowNumber += rows;
            } else if (spreadsheet && is(xml, ":table:1.0", "table")) {
                if (result.sheets.size() < maxSections)
                    result.sheets.append(QVariantMap{{"name", sheetName}, {"rows", result.text.mid(sheetStart)}});
                else
                    result.truncated = true;
            }
        }
    }
    return root && !xml.hasError();
}

bool readParagraphs(const QByteArray& data, const char* ns, const char* container, mf::OfficePreview& result)
{
    QXmlStreamReader xml(data);
    bool root = false, characters = false;
    while (next(xml)) {
        if (xml.isStartElement()) {
            root |= is(xml, ns, container);
            if (is(xml, ns, "t"))
                characters = true;
            else if (is(xml, ns, "tab"))
                append(result.text, QStringLiteral("\t"), result.truncated);
            else if (is(xml, ns, "br"))
                line(result.text, result.truncated);
        } else if (xml.isCharacters() && characters) {
            append(result.text, xml.text().toString(), result.truncated);
        } else if (xml.isEndElement()) {
            if (is(xml, ns, "p")) line(result.text, result.truncated);
            if (is(xml, ns, "t")) characters = false;
        }
    }
    return root && !xml.hasError();
}

const auto spreadsheetNs = "/spreadsheetml/2006/main";
const auto relationshipsNs = "/2006/relationships";

bool sharedStrings(const QByteArray& data, QVector<QString>& strings, bool& truncated)
{
    QXmlStreamReader xml(data);
    bool characters = false;
    QString value;
    while (next(xml)) {
        if (xml.isStartElement() && is(xml, spreadsheetNs, "t"))
            characters = true;
        else if (xml.isCharacters() && characters)
            append(value, xml.text().toString(), truncated);
        else if (xml.isEndElement() && is(xml, spreadsheetNs, "t"))
            characters = false;
        else if (xml.isEndElement() && is(xml, spreadsheetNs, "si")) {
            if (strings.size() < 100000)
                strings.append(value);
            else
                truncated = true;
            value.clear();
        }
    }
    return !xml.hasError();
}

using CellFormats = QVector<int>;

CellFormats cellFormats(const QByteArray& bytes)
{
    CellFormats formats;
    bool cells = false;
    QXmlStreamReader xml(bytes);
    while (next(xml)) {
        if (xml.isEndElement() && is(xml, spreadsheetNs, "cellXfs")) break;
        if (!xml.isStartElement()) continue;
        if (is(xml, spreadsheetNs, "cellXfs")) cells = true;
        if (cells && is(xml, spreadsheetNs, "xf") && formats.size() < 4096)
            formats.append(xml.attributes().value(QLatin1String("numFmtId")).toInt());
    }
    return xml.hasError() ? CellFormats() : formats;
}

QString formattedCell(const QString& raw, int format, bool date1904)
{
    bool valid = false;
    const auto number = raw.toDouble(&valid);
    if (!valid || !std::isfinite(number)) return raw;
    const QLocale locale;
    if (format == 9 || format == 10)
        return locale.toString(number * 100, 'f', format == 9 ? 0 : 2) + QLatin1Char('%');
    if (format >= 14 && format <= 17 && number >= 1 && number < 3000000) {
        // Excel includes a fictitious leap day in the 1900 date system.
        if (!date1904 && int(number) == 60) return QStringLiteral("29/02/1900");
        const QDate start = date1904 ? QDate(1904, 1, 1) :
            (number < 60 ? QDate(1899, 12, 31) : QDate(1899, 12, 30));
        return locale.toString(start.addDays(qint64(number)), QLocale::ShortFormat);
    }
    if (format >= 1 && format <= 4)
        return locale.toString(number, 'f', (format == 2 || format == 4) ? 2 : 0);
    return raw;
}

bool readWorksheet(const QByteArray& data, const QVector<QString>& strings, const CellFormats& formats,
                   bool date1904, mf::OfficePreview& result)
{
    QXmlStreamReader xml(data);
    QString row, value, type;
    quint64 rowNumber = 0;
    bool root = false, characters = false;
    int index = 0, previous = -1, style = -1;
    while (next(xml)) {
        if (xml.isStartElement()) {
            root |= is(xml, spreadsheetNs, "worksheet");
            if (is(xml, spreadsheetNs, "row")) {
                previous = -1;
                bool valid = false;
                const auto number = xml.attributes().value(QLatin1String("r")).toUInt(&valid);
                rowNumber = valid && number ? number : rowNumber + 1;
                row.clear();
            } else if (is(xml, spreadsheetNs, "c")) {
                index = column(xml.attributes().value(QLatin1String("r")));
                type = xml.attributes().value(QLatin1String("t")).toString();
                bool valid = false;
                style = xml.attributes().value(QLatin1String("s")).toInt(&valid);
                if (!valid) style = 0;
                value.clear();
            } else if (is(xml, spreadsheetNs, "v") || is(xml, spreadsheetNs, "t")) {
                characters = true;
            }
        } else if (xml.isCharacters() && characters) {
            append(value, xml.text().toString(), result.truncated);
        } else if (xml.isEndElement()) {
            if (is(xml, spreadsheetNs, "v") || is(xml, spreadsheetNs, "t")) {
                characters = false;
            } else if (is(xml, spreadsheetNs, "c")) {
                if (type == QLatin1String("s")) {
                    bool valid = false;
                    const auto entry = value.toInt(&valid);
                    value = valid && entry >= 0 && entry < strings.size() ? strings.at(entry) : QString();
                } else if (type == QLatin1String("b")) {
                    value = value == QLatin1String("1") ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                } else if ((type.isEmpty() || type == "n") && style >= 0 && style < formats.size()) {
                    value = formattedCell(value, formats.at(style), date1904);
                }
                cell(row, value, index, previous, result.truncated);
            } else if (is(xml, spreadsheetNs, "row") && !row.trimmed().isEmpty()) {
                append(result.text, QString::number(rowNumber) + QLatin1Char('\t'), result.truncated);
                append(result.text, row, result.truncated);
                line(result.text, result.truncated);
            }
        }
    }
    return root && !xml.hasError();
}

QHash<QString, QByteArray> targets(const QByteArray& data, const QByteArray& base, const QByteArray& prefix)
{
    QHash<QString, QByteArray> links;
    QXmlStreamReader xml(data);
    while (next(xml)) {
        if (!xml.isStartElement() || !is(xml, relationshipsNs, "Relationship") ||
            xml.attributes().value(QLatin1String("TargetMode")) == QLatin1String("External"))
            continue;
        const auto id = xml.attributes().value(QLatin1String("Id")).toString();
        auto path = xml.attributes().value(QLatin1String("Target")).toString().toUtf8();
        path = path.startsWith('/') ? path.mid(1) : base + path;
        if (!id.isEmpty() && path.startsWith(base + prefix) && path.endsWith(".xml") &&
            !path.mid(base.size() + prefix.size()).contains('/') && !path.contains(".."))
            links.insert(id, path);
    }
    return xml.hasError() ? QHash<QString, QByteArray>() : links;
}

bool readOpenXmlParts(OfficeZip& zip, mf::OfficePreview& result, bool spreadsheet)
{
    const QByteArray base = spreadsheet ? "xl/" : "ppt/";
    const QByteArray name = spreadsheet ? "workbook.xml" : "presentation.xml";
    const char* ns = spreadsheet ? spreadsheetNs : "/presentationml/2006/main";
    const auto links = targets(zip.part(base + "_rels/" + name + ".rels"), base,
                               spreadsheet ? "worksheets/" : "slides/");
    QVector<QString> strings;
    if (spreadsheet && zip.contains("xl/sharedStrings.xml") &&
        !sharedStrings(zip.part("xl/sharedStrings.xml"), strings, result.truncated))
        return false;
    const auto formats = spreadsheet ? cellFormats(zip.part("xl/styles.xml")) : CellFormats();
    QXmlStreamReader xml(zip.part(base + name));
    bool date1904 = false;
    int sections = 0;
    int readable = 0;
    while (next(xml)) {
        if (spreadsheet && xml.isStartElement() && is(xml, ns, "workbookPr")) {
            const auto flag = xml.attributes().value(QLatin1String("date1904"));
            date1904 = flag == QLatin1String("1") || flag == QLatin1String("true");
        }
        if (!xml.isStartElement() || !is(xml, ns, spreadsheet ? "sheet" : "sldId"))
            continue;
        if (++sections > maxSections || result.text.size() >= maxText) {
            result.truncated = true;
            continue;
        }
        const auto id = attribute(xml, relationshipsNs, "id");
        if (!links.contains(id)) {
            result.truncated = true;
            continue;
        }
        const auto part = zip.part(links.value(id));
        mf::OfficePreview section;
        const bool read = spreadsheet ? readWorksheet(part, strings, formats, date1904, section) :
            readParagraphs(part, "/drawingml/2006/main", "p", section);
        result.truncated |= !read || section.truncated;
        if (!read)
            continue;
        ++readable;
        if (!result.text.isEmpty()) line(result.text, result.truncated);
        const auto heading = spreadsheet ? xml.attributes().value(QLatin1String("name")).toString() :
            QString::number(sections);
        append(result.text, heading, result.truncated);
        line(result.text, result.truncated);
        append(result.text, section.text, result.truncated);
        if (spreadsheet)
            result.sheets.append(QVariantMap{{"name", heading.left(256)}, {"rows", section.text}});
    }
    return !xml.hasError() && readable > 0;
}

const auto wordNs = "/wordprocessingml/2006/main";
const auto drawingNs = "/drawingml/2006/main";
const auto textNs = ":text:1.0";
const auto tableNs = ":table:1.0";
const auto chartNs = "/drawingml/2006/chart";
const auto odfChartNs = ":chart:1.0";
const auto xlink = "http://www.w3.org/1999/xlink";

QByteArray localPart(const QString& target, const QString& directory)
{
    if (target.isEmpty() || target.contains(':') || target.contains('\\')) return {};
    const auto path = QDir::cleanPath(target.startsWith('/') ? target.mid(1) : directory + target);
    if (path.startsWith("../") || path.startsWith('/') || path == "..") return {};
    return path.toUtf8();
}

QHash<QString, QByteArray> imageTargets(OfficeZip& zip)
{
    QHash<QString, QByteArray> result;
    QXmlStreamReader xml(zip.part("word/_rels/document.xml.rels"));
    while (next(xml)) {
        if (!xml.isStartElement() || !is(xml, relationshipsNs, "Relationship")) continue;
        const auto fields = xml.attributes();
        if (!fields.value("Type").endsWith(QLatin1String("/image")) ||
            fields.value("TargetMode") == QLatin1String("External")) continue;
        auto target = localPart(fields.value("Target").toString(), QStringLiteral("word/"));
        if (target.startsWith("word/media/"))
            result.insert(fields.value("Id").toString(), target);
    }
    return xml.hasError() ? QHash<QString, QByteArray>() : result;
}

struct TextStyle {
    bool bold = false;
    bool italic = false;
    bool underline = false;
};

QString styled(const QString& text, const TextStyle& style)
{
    auto value = text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    if (style.bold) value = QStringLiteral("<b>") + value + QStringLiteral("</b>");
    if (style.italic) value = QStringLiteral("<i>") + value + QStringLiteral("</i>");
    if (style.underline) value = QStringLiteral("<u>") + value + QStringLiteral("</u>");
    return value;
}

QHash<QString, TextStyle> odfStyles(const QByteArray& content, const QByteArray& entries)
{
    QHash<QString, TextStyle> styles;
    for (const auto& data : {entries, content}) {
        QXmlStreamReader xml(data);
        QString name;
        while (next(xml)) {
            if (xml.isEndElement() && is(xml, ":style:1.0", "style")) name.clear();
            if (!xml.isStartElement()) continue;
            if (is(xml, ":style:1.0", "style")) name = attribute(xml, ":style:1.0", "name");
            if (!name.isEmpty() && name.size() < 256 && styles.size() < 2048 &&
                is(xml, ":style:1.0", "text-properties")) {
                TextStyle style;
                style.bold = attribute(xml, ":xsl-fo-compatible:1.0", "font-weight") == "bold";
                style.italic = attribute(xml, ":xsl-fo-compatible:1.0", "font-style") == "italic";
                const auto underline = attribute(xml, ":style:1.0", "text-underline-style");
                style.underline = !underline.isEmpty() && underline != "none";
                styles.insert(name, style);
            }
        }
    }
    return styles;
}

QString imageMarkup(OfficeZip& zip, const QByteArray& path, mf::OfficePreview& preview)
{
    if (preview.images.size() >= 8 || !(path.startsWith("Pictures/") || path.startsWith("word/media/")))
        return {};
    auto image = zip.part(path);
    // Only bounded embedded raster images, with no external URLs or active content.
    if (!(image.startsWith("\x89PNG\r\n\x1a\n") || image.startsWith("\xff\xd8\xff") ||
          image.startsWith("GIF87a") || image.startsWith("GIF89a"))) return {};
    if (image.size() > 4 * 1024 * 1024) return {};
    const auto slot = preview.images.size();
    preview.images.append(std::move(image));
    return QStringLiteral("<img src=\"storagem-preview-asset-%1\"/>").arg(slot);
}

QString richDocument(OfficeZip& zip, const QByteArray& data, bool word, mf::OfficePreview& preview)
{
    const auto images = word ? imageTargets(zip) : QHash<QString, QByteArray>();
    const auto styles = word ? QHash<QString, TextStyle>() : odfStyles(data, zip.part("styles.xml"));
    QXmlStreamReader xml(data);
    QString html, paragraph, run;
    TextStyle style;
    QVector<TextStyle> spans;
    bool inText = false, inParagraph = false, bullet = false;
    QString tag;
    while (next(xml)) {
        if (xml.isStartElement()) {
            if (word && is(xml, wordNs, "r")) {
                run.clear();
                style = {};
            } else if (word && (is(xml, wordNs, "b") || is(xml, wordNs, "i") || is(xml, wordNs, "u"))) {
                const auto value = attribute(xml, wordNs, "val");
                const bool enabled = value != "0" && value != "false" && value != "none";
                if (is(xml, wordNs, "b")) style.bold = enabled;
                if (is(xml, wordNs, "i")) style.italic = enabled;
                if (is(xml, wordNs, "u")) style.underline = enabled;
            } else if (word && is(xml, wordNs, "t")) {
                inText = true;
            } else if (word && is(xml, wordNs, "pStyle")) {
                const auto name = attribute(xml, wordNs, "val").toLower();
                if (name == "title" || name == "heading1") tag = QStringLiteral("h2");
                else if (name.startsWith("heading")) tag = QStringLiteral("h3");
            } else if (word && is(xml, wordNs, "numPr")) {
                bullet = true;
            } else if (word && (is(xml, wordNs, "br") || is(xml, wordNs, "tab"))) {
                append(run, is(xml, wordNs, "br") ? QStringLiteral("\n") : QStringLiteral("    "), preview.truncated);
            } else if (word && is(xml, drawingNs, "blip")) {
                append(paragraph, imageMarkup(zip, images.value(attribute(xml, relationshipsNs, "embed")), preview),
                       preview.truncated);
            } else if (!word && is(xml, ":drawing:1.0", "image")) {
                const auto target = localPart(xml.attributes().value(QLatin1String(xlink), QLatin1String("href")).toString(), {});
                append(inParagraph ? paragraph : html, imageMarkup(zip, target, preview), preview.truncated);
            } else if (is(xml, word ? wordNs : textNs, "p") || (!word && is(xml, textNs, "h"))) {
                inParagraph = true;
                paragraph.clear();
                bullet = false;
                tag = is(xml, textNs, "h") ? QStringLiteral("h2") : QStringLiteral("p");
                style = styles.value(attribute(xml, textNs, "style-name"));
                spans.clear();
            } else if (!word && inParagraph && is(xml, textNs, "span")) {
                spans.append(style);
                const auto name = attribute(xml, textNs, "style-name");
                if (styles.contains(name)) {
                    const auto own = styles.value(name);
                    style.bold |= own.bold;
                    style.italic |= own.italic;
                    style.underline |= own.underline;
                }
            } else if (!word && inParagraph && is(xml, textNs, "line-break")) {
                append(paragraph, QStringLiteral("<br/>"), preview.truncated);
            } else if (!word && inParagraph && (is(xml, textNs, "s") || is(xml, textNs, "tab"))) {
                const auto count = is(xml, textNs, "tab") ? 4 : attribute(xml, textNs, "c").toInt();
                append(paragraph, QString(qBound(1, count, 32), QChar(0xa0)), preview.truncated);
            } else if (is(xml, word ? wordNs : tableNs, word ? "tbl" : "table")) {
                append(html, QStringLiteral("<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\">"), preview.truncated);
            } else if (is(xml, word ? wordNs : tableNs, word ? "tr" : "table-row")) {
                append(html, QStringLiteral("<tr>"), preview.truncated);
            } else if (is(xml, word ? wordNs : tableNs, word ? "tc" : "table-cell")) {
                append(html, QStringLiteral("<td>"), preview.truncated);
            } else if (!word && is(xml, textNs, "list")) {
                append(html, QStringLiteral("<ul>"), preview.truncated);
            } else if (!word && is(xml, textNs, "list-item")) {
                append(html, QStringLiteral("<li>"), preview.truncated);
            }
        } else if (xml.isCharacters() && inParagraph) {
            const auto value = xml.text().toString();
            if (word && inText) append(run, value, preview.truncated);
            if (!word) append(paragraph, styled(value, style), preview.truncated);
        } else if (xml.isEndElement()) {
            if (word && is(xml, wordNs, "t")) inText = false;
            else if (word && is(xml, wordNs, "r")) append(paragraph, styled(run, style), preview.truncated);
            else if (!word && is(xml, textNs, "span") && !spans.isEmpty()) style = spans.takeLast();
            else if (is(xml, word ? wordNs : textNs, "p") || (!word && is(xml, textNs, "h"))) {
                if (bullet) paragraph.prepend(QStringLiteral("&#8226; "));
                append(html, QStringLiteral("<%1>%2</%1>").arg(tag, paragraph), preview.truncated);
                inParagraph = false;
            } else if (is(xml, word ? wordNs : tableNs, word ? "tc" : "table-cell")) {
                append(html, QStringLiteral("</td>"), preview.truncated);
            } else if (is(xml, word ? wordNs : tableNs, word ? "tr" : "table-row")) {
                append(html, QStringLiteral("</tr>"), preview.truncated);
            } else if (is(xml, word ? wordNs : tableNs, word ? "tbl" : "table")) {
                append(html, QStringLiteral("</table>"), preview.truncated);
            } else if (!word && is(xml, textNs, "list-item")) {
                append(html, QStringLiteral("</li>"), preview.truncated);
            } else if (!word && is(xml, textNs, "list")) {
                append(html, QStringLiteral("</ul>"), preview.truncated);
            }
        }
        if (html.size() >= maxText) break;
    }
    return xml.hasError() ? QString() : html;
}

QVariantList rangeValues(const QString& reference, const QVariantList& sheets)
{
    // Both OOXML (Sheet!$A$1:$A$5) and OpenDocument ($Sheet.$A$1:.$A$5).
    static const QRegularExpression cell(QStringLiteral("([A-Z]{1,3})\\$?(\\d{1,7})$"));
    const auto parts = reference.split(QLatin1Char(':'));
    if (parts.isEmpty() || parts.size() > 2) return {};
    const auto first = cell.match(parts.first());
    const auto last = cell.match(parts.last());
    if (!first.hasMatch() || !last.hasMatch()) return {};
    auto sheetName = parts.first().left(first.capturedStart()).remove(QLatin1Char('$'));
    if (sheetName.endsWith('!') || sheetName.endsWith('.')) sheetName.chop(1);
    if (sheetName.startsWith(QChar(0x27)) && sheetName.endsWith(QChar(0x27)))
        sheetName = sheetName.mid(1, sheetName.size() - 2).replace("''", "'");
    if (sheetName.contains('[') || sheetName.contains(']')) return {};
    const auto firstCol = column(first.capturedRef(1));
    const auto lastCol = column(last.capturedRef(1));
    const auto firstRow = first.captured(2).toUInt();
    const auto lastRow = last.captured(2).toUInt();
    if (firstCol < 0 || firstCol > lastCol || lastCol >= maxColumns ||
        !firstRow || lastRow < firstRow || (firstCol != lastCol && firstRow != lastRow)) return {};
    for (const auto& sheet : sheets) {
        const auto data = sheet.toMap();
        if (sheetName.isEmpty() ? sheets.size() != 1 : data.value("name").toString() != sheetName) continue;
        QVariantList values;
        for (const auto& line : data.value("rows").toString().split(QLatin1Char('\n'))) {
            const auto fields = line.split(QLatin1Char('\t'));
            const auto row = fields.first().toUInt();
            if (row < firstRow || row > lastRow) continue;
            for (int col = firstCol; col <= lastCol && col + 1 < fields.size(); ++col) {
                const auto str = fields.at(col + 1);
                bool valid = false;
                auto value = str.toDouble(&valid);
                if (!valid) value = QLocale().toDouble(str, &valid);
                if (valid && std::isfinite(value)) values.append(value);
                if (values.size() >= 48) return values;
            }
        }
        return values;
    }
    return {};
}

QVariantList chartNumbers(const QByteArray& bytes, bool xlsx, const QVariantList& sheets)
{
    QVariantList result;
    QXmlStreamReader xml(bytes);
    QString ref;
    bool inSeries = false, inValues = false, inCell = false;
    while (next(xml)) {
        if (xml.isStartElement()) {
            if (xlsx) {
                if (is(xml, chartNs, "ser")) inSeries = true;
                if (inSeries && (is(xml, chartNs, "val") || is(xml, chartNs, "yVal"))) inValues = true;
                if (inValues && is(xml, chartNs, "f")) {
                    ref = xml.readElementText();
                    continue;
                }
                if (inValues && is(xml, chartNs, "pt")) inCell = true;
                if (!inCell || !is(xml, chartNs, "v")) continue;
            } else {
                if (is(xml, odfChartNs, "plot-area")) inSeries = true;
                if (inSeries && ref.isEmpty() && is(xml, odfChartNs, "series"))
                    ref = attribute(xml, odfChartNs, "values-cell-range-address");
                if (!inSeries || !is(xml, tableNs, "table-cell")) continue;
            }
            bool ok = false;
            const auto value = xlsx ? xml.readElementText().toDouble(&ok) :
                attribute(xml, ":office:1.0", "value").toDouble(&ok);
            if (ok && std::isfinite(value)) result.append(value);
            if (result.size() >= 48) break;
        } else if (xml.isEndElement()) {
            if (xlsx && is(xml, chartNs, "pt")) inCell = false;
            if (xlsx && is(xml, chartNs, "ser")) {
                if (result.isEmpty() && !ref.isEmpty()) result = rangeValues(ref, sheets);
                if (!result.isEmpty()) break;
                inSeries = false;
                ref.clear();
            }
            if (xlsx && (is(xml, chartNs, "val") || is(xml, chartNs, "yVal"))) inValues = false;
        }
    }
    if (xml.hasError()) return {};
    if (!xlsx && !ref.isEmpty()) {
        const auto values = rangeValues(ref, sheets);
        if (!values.isEmpty()) return values;
    }
    return result;
}

void readCharts(OfficeZip& zip, bool xlsx, mf::OfficePreview& preview)
{
    auto names = zip.names();
    std::sort(names.begin(), names.end());
    int checked = 0;
    for (const auto& name : names) {
        const bool candidate = xlsx ? name.startsWith("xl/charts/chart") && name.endsWith(".xml") :
            name.endsWith("/content.xml") && !name.startsWith("META-INF/");
        if (!candidate) continue;
        if (++checked > 12 || preview.charts.size() >= 4) break;
        const auto values = chartNumbers(zip.part(name), xlsx, preview.sheets);
        if (!values.isEmpty()) preview.charts.append(QVariant(values));
    }
}
}

bool mf::supportsOfficePreview(const QString& suffix)
{
    return suffix == "docx" || suffix == "odt" || suffix == "xlsx" ||
        suffix == "ods" || suffix == "pptx" || suffix == "odp";
}

mf::OfficePreview mf::readOfficePreview(const QString& path)
{
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (!supportsOfficePreview(suffix))
        return {};
    OfficeZip zip(path);
    if (!zip.open())
        return {};
    OfficePreview result;
    result.table = suffix == "xlsx" || suffix == "ods";
    bool read = false;
    if (suffix == "docx") {
        const auto content = zip.part("word/document.xml");
        read = readParagraphs(content, wordNs, "document", result);
        if (read) result.markup = richDocument(zip, content, true, result);
    } else if (suffix == "odt" || suffix == "ods" || suffix == "odp") {
        const auto content = zip.part("content.xml");
        read = readOpenDocument(content, result, result.table);
        if (read && suffix == "odt") result.markup = richDocument(zip, content, false, result);
    } else if (suffix == "xlsx" || suffix == "pptx") {
        read = readOpenXmlParts(zip, result, result.table);
    }
    if (read && result.table) readCharts(zip, suffix == "xlsx", result);
    if (!read || (result.text.trimmed().isEmpty() && result.markup.isEmpty()))
        return {};
    return result;
}
