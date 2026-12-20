#include "officereader.h"

#include <QFile>
#include <QFileInfo>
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
    while (next(xml)) {
        if (xml.isStartElement()) {
            root |= is(xml, ":office:1.0", "document-content");
            if (spreadsheet && is(xml, ":table:1.0", "table")) {
                if (!result.text.isEmpty()) line(result.text, result.truncated);
                append(result.text, attribute(xml, ":table:1.0", "name"), result.truncated);
                line(result.text, result.truncated);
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

bool readWorksheet(const QByteArray& data, const QVector<QString>& strings, mf::OfficePreview& result)
{
    QXmlStreamReader xml(data);
    QString row, value, type;
    quint64 rowNumber = 0;
    bool root = false, characters = false;
    int index = 0, previous = -1;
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
    QXmlStreamReader xml(zip.part(base + name));
    int sections = 0;
    int readable = 0;
    while (next(xml)) {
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
        const bool read = spreadsheet ? readWorksheet(part, strings, section) :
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
    }
    return !xml.hasError() && readable > 0;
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
    if (suffix == "docx")
        read = readParagraphs(zip.part("word/document.xml"), "/wordprocessingml/2006/main", "document", result);
    else if (suffix == "odt" || suffix == "ods" || suffix == "odp")
        read = readOpenDocument(zip.part("content.xml"), result, result.table);
    else if (suffix == "xlsx" || suffix == "pptx")
        read = readOpenXmlParts(zip, result, result.table);
    if (!read || result.text.trimmed().isEmpty())
        return {};
    return result;
}
