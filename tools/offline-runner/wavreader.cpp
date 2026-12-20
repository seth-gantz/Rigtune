// SPDX-License-Identifier: GPL-3.0-or-later

#include "wavreader.h"

#include <QFile>
#include <QtEndian>
#include <cstring>

namespace offline {

namespace {

quint16 u16(const char *p)
{
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(p));
}

quint32 u32(const char *p)
{
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(p));
}

// KSDATAFORMAT_SUBTYPE_IEEE_FLOAT: 00000003-0000-0010-8000-00aa00389b71
const unsigned char kFloatGuidTail[14] = {0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80,
                                          0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71
                                         };

} // namespace

bool readWav(const QString &path, Wav &wav, QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("cannot open %1").arg(path);
        return false;
    }
    const QByteArray bytes = file.readAll();
    const char *d = bytes.constData();
    const qint64 size = bytes.size();
    if (size < 12 || std::memcmp(d, "RIFF", 4) != 0 || std::memcmp(d + 8, "WAVE", 4) != 0) {
        error = QStringLiteral("%1 is not a RIFF/WAVE file").arg(path);
        return false;
    }

    bool haveFormat = false;
    qint64 pos = 12;
    while (pos + 8 <= size) {
        const char *chunk = d + pos;
        const qint64 chunkSize = u32(chunk + 4);
        const qint64 body = pos + 8;
        if (body + chunkSize > size) {
            error = QStringLiteral("%1: truncated chunk").arg(path);
            return false;
        }
        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            if (chunkSize < 16) {
                error = QStringLiteral("%1: short fmt chunk").arg(path);
                return false;
            }
            quint16 tag = u16(d + body);
            wav.channelCount = u16(d + body + 2);
            wav.sampleRate = u32(d + body + 4);
            const quint16 bits = u16(d + body + 14);
            if (tag == 0xFFFE && chunkSize >= 40
                    && std::memcmp(d + body + 26, kFloatGuidTail, sizeof(kFloatGuidTail)) == 0) {
                tag = u16(d + body + 24);
            }
            if (tag != 3 || bits != 32) {
                error = QStringLiteral("%1: not 32-bit float (tag %2, %3 bits)").arg(path).arg(tag).arg(bits);
                return false;
            }
            haveFormat = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            if (!haveFormat || wav.channelCount == 0) {
                error = QStringLiteral("%1: data before fmt").arg(path);
                return false;
            }
            const qint64 count = chunkSize / static_cast<qint64>(sizeof(float));
            wav.samples.resize(static_cast<size_t>(count));
            for (qint64 i = 0; i < count; ++i) {
                const quint32 raw = u32(d + body + i * 4);
                std::memcpy(&wav.samples[static_cast<size_t>(i)], &raw, sizeof(float));
            }
            return true;
        }
        pos = body + chunkSize + (chunkSize & 1);
    }
    error = QStringLiteral("%1: no data chunk").arg(path);
    return false;
}

} // namespace offline
