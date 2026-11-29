// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <PCM.hpp>

#include <Packet.hpp>
#include <Reader.hpp>

/**/

constexpr quint8 bytes[PCM::FORMAT_COUNT] =
{
    1, 1, 2, 3, 4, 4
};

/**/

PCM::PCM(Module &module)
{
    SetModule(module);
}

bool PCM::set()
{
    FORMAT format = (FORMAT)sets().getInt("PCM/format");
    int channels = sets().getInt("PCM/chn");
    int samplerate = sets().getInt("PCM/srate");
    int fileoffset = sets().getInt("PCM/offset");

    if (reader && (fmt != format || chn != channels || srate != samplerate || offset != fileoffset))
        return false;

    bigEndian = sets().getBool("PCM/BE");
    if (!reader)
    {
        fmt = format;
        chn = channels;
        srate = samplerate;
        offset = fileoffset;
    }

    return sets().getBool("PCM");
}

QString PCM::name() const
{
    return PCMName;
}
QString PCM::title() const
{
    return QString();
}
double PCM::length() const
{
    return len;
}
int PCM::bitrate() const
{
    return 8 * (srate * chn * bytes[fmt]) / 1000;
}

bool PCM::seek(double s, bool)
{
    const int64_t filePos = offset + qRound64(s * srate * chn) * bytes[fmt];
    return reader->seek(filePos);
}
bool PCM::read(Packet &decoded, int &idx)
{
    if (reader.isAborted())
        return false;

    decoded.setTS((reader->pos() - offset) / (double)bytes[fmt] / chn / srate);

    const QByteArray dataBA = reader->read(chn * bytes[fmt] * 256);
    const int samples_with_channels = dataBA.size() / bytes[fmt];
    decoded.resize(samples_with_channels * sizeof(float));
    float *decoded_data = (float *)decoded.data();
    const auto *src = reinterpret_cast<const quint8 *>(dataBA.constData());
    const auto getU32 = [src, be = bigEndian](int i) -> quint32 {
        const auto *p = src + 4 * i;
        return be
            ? qFromBigEndian<quint32>(p)
            : qFromLittleEndian<quint32>(p)
        ;
    };
    switch (fmt)
    {
        case PCM_U8:
            for (int i = 0; i < samples_with_channels; i++)
                decoded_data[i] = (src[i] - 0x7F) / 128.0f;
            break;
        case PCM_S8:
            for (int i = 0; i < samples_with_channels; i++)
                decoded_data[i] = static_cast<qint8>(src[i]) / 128.0f;
            break;
        case PCM_S16:
            for (int i = 0; i < samples_with_channels; i++)
            {
                const auto *p = src + 2 * i;
                const quint16 v = bigEndian
                    ? qFromBigEndian<quint16>(p)
                    : qFromLittleEndian<quint16>(p)
                ;
                decoded_data[i] = static_cast<qint16>(v) / 32768.0f;
            }
            break;
        case PCM_S24:
            for (int i = 0; i < samples_with_channels; i++)
            {
                const auto *p = src + 3 * i;
                const quint32 v = bigEndian
                    ? (static_cast<quint32>(p[0]) << 24) | (static_cast<quint32>(p[1]) << 16) | (static_cast<quint32>(p[2]) << 8)
                    : (static_cast<quint32>(p[0]) << 8) | (static_cast<quint32>(p[1]) << 16) | (static_cast<quint32>(p[2]) << 24)
                ;
                decoded_data[i] = static_cast<qint32>(v) / 2147483648.0f;
            }
            break;
        case PCM_S32:
            for (int i = 0; i < samples_with_channels; i++)
                decoded_data[i] = static_cast<qint32>(getU32(i)) / 2147483648.0f;
            break;
        case PCM_FLT:
            for (int i = 0; i < samples_with_channels; i++)
            {
                union
                {
                    quint32 u32;
                    float flt;
                } v;
                v.u32 = getU32(i);
                decoded_data[i] = v.flt;
            }
            break;
        default:
            break;
    }

    idx = 0;
    decoded.setDuration(decoded.size() / chn / sizeof(float) / (double)srate);

    return decoded.size();
}
void PCM::abort()
{
    reader.abort();
}

bool PCM::open(const QString &url)
{
    if (Reader::create(url, reader) && (!offset || reader->seek(offset)))
    {
        if (reader->size() >= 0)
            len = (double)reader->size() / srate / chn / bytes[fmt];
        else
            len = -1.0;

        streams_info += new StreamInfo(srate, chn);
        return true;
    }
    return false;
}
