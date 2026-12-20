#pragma once

#include <QtEndian>

namespace mfmedia {

constexpr quint32 Magic = 0x4d465031;
constexpr int HeaderSize = 24;
constexpr int MaxEdge = 1920;
constexpr int MaxDisplayWidth = 7680;

enum Message : quint32 { Frame = 1, Status, Failure };
enum State : quint32 { Loading = 1, Playing = 2, Seekable = 4, Ended = 8 };
enum Error : quint32 { InvalidSource = 1, MissingBackend, PipelineError, NoVideoFrame };

inline void put(uchar* data, quint32 value)
{
    qToBigEndian(value, data);
}

inline quint32 get(const char* data)
{
    return qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(data));
}

}
