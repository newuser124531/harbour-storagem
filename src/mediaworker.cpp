#include "mediaworkerprotocol.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>

namespace {

void send(const void* data, size_t size)
{
    const auto* bytes = static_cast<const char*>(data);
    while (size) {
        const auto count = ::write(STDOUT_FILENO, bytes, size);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) std::_Exit(1);
        bytes += count;
        size -= size_t(count);
    }
}

void message(mfmedia::Message type, quint32 a, quint32 b = 0, quint32 c = 0, quint32 d = 0)
{
    uchar header[mfmedia::HeaderSize];
    mfmedia::put(header, mfmedia::Magic);
    mfmedia::put(header + 4, type);
    mfmedia::put(header + 8, a);
    mfmedia::put(header + 12, b);
    mfmedia::put(header + 16, c);
    mfmedia::put(header + 20, d);
    send(header, sizeof(header));
}

[[noreturn]] void fail(mfmedia::Error error)
{
    message(mfmedia::Failure, error);
    std::_Exit(2);
}

bool allowed(const QUrl& source)
{
    if (!source.isValid() || !source.userInfo().isEmpty() || source.hasQuery() || source.hasFragment())
        return false;
    if (source.isLocalFile()) {
        const QFileInfo file(source.toLocalFile());
        return source.host().isEmpty() && file.isAbsolute() && file.isFile() && !file.isSymLink();
    }
    return source.scheme() == QLatin1String("http") && source.host() == QLatin1String("127.0.0.1")
        && source.port() > 0 && source.port() <= 65535 && source.path().size() > 1;
}

struct Player {
    GstElement* pipeline = nullptr;
    GstElement* sink = nullptr;
    GstBus* bus = nullptr;
    bool wantPlay = true;
    bool buffering = false;
    bool ended = false;
    bool rendered = false;
    bool seekable = false;
    quint32 duration = 0;

    void open(const QByteArray& command)
    {
        const bool video = command.startsWith("VIDEO ");
        const bool software = command.startsWith("VIDEO SW ");
        const int prefix = software ? 9 : 11;
        if (!software && !command.startsWith("VIDEO AUTO ") && !command.startsWith("AUDIO AUTO "))
            fail(mfmedia::InvalidSource);
        const auto source = QUrl::fromEncoded(command.mid(prefix), QUrl::StrictMode);
        if (!allowed(source)) fail(mfmedia::InvalidSource);
        if (!gst_init_check(nullptr, nullptr, nullptr)) fail(mfmedia::MissingBackend);
        pipeline = gst_element_factory_make("playbin", nullptr);
        if (!pipeline) fail(mfmedia::MissingBackend);

        // GstPlayFlags from playbin. Keep subtitles and on-disk download buffering off.
        constexpr guint PlayVideo = 0x1, PlayText = 0x4, PlayDownload = 0x80, ForceSoftware = 0x1000;
        guint flags = 0;
        g_object_get(pipeline, "flags", &flags, nullptr);
        flags &= ~(PlayText | PlayDownload);
        if (software) flags |= ForceSoftware;
        if (!video) flags &= ~PlayVideo;
        if (video) {
            // Negotiate the source size upstream of the bounded frame transport.
            // High-resolution portrait and landscape videos both need a scaler.
            auto* output = gst_parse_bin_from_description("videoconvert ! videoscale ! appsink name=frames",
                                                         TRUE, nullptr);
            if (!output) fail(mfmedia::MissingBackend);
            sink = gst_bin_get_by_name(GST_BIN(output), "frames");
            if (!sink) fail(mfmedia::MissingBackend);
            auto* caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "BGRx",
                                             "width", GST_TYPE_INT_RANGE, 1, mfmedia::MaxEdge,
                                             "height", GST_TYPE_INT_RANGE, 1, mfmedia::MaxEdge, nullptr);
            g_object_set(sink, "caps", caps, "max-buffers", 1u, "drop", TRUE,
                         "enable-last-sample", FALSE, "wait-on-eos", FALSE, nullptr);
            gst_caps_unref(caps);
            g_object_set(pipeline, "video-sink", output, nullptr);
        }
        g_signal_connect(pipeline, "source-setup", G_CALLBACK(+[](GstElement*, GstElement* http, gpointer) {
            if (g_object_class_find_property(G_OBJECT_GET_CLASS(http), "automatic-redirect"))
                g_object_set(http, "automatic-redirect", FALSE, nullptr);
        }), nullptr);
        const auto uri = source.toEncoded();
        g_object_set(pipeline, "uri", uri.constData(), "flags", flags, nullptr);
        bus = gst_element_get_bus(pipeline);
        change(GST_STATE_PLAYING);
    }

    void change(GstState state)
    {
        if (gst_element_set_state(pipeline, state) == GST_STATE_CHANGE_FAILURE)
            fail(mfmedia::PipelineError);
    }

    void seek(quint32 position)
    {
        if (seekable && gst_element_seek_simple(pipeline, GST_FORMAT_TIME,
                GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT),
                qint64(qMin(position, duration)) * GST_MSECOND))
            ended = false;
    }

    void command(const QByteArray& line)
    {
        if (!pipeline) {
            open(line);
        } else if (line == "PLAY") {
            if (ended) seek(0);
            wantPlay = true;
            if (!buffering) change(GST_STATE_PLAYING);
        } else if (line == "PAUSE") {
            wantPlay = false;
            change(GST_STATE_PAUSED);
        } else if (line.startsWith("SEEK ")) {
            bool ok = false;
            const auto position = line.mid(5).toUInt(&ok);
            if (ok) seek(position);
        }
    }

    void render(GstSample* sample)
    {
        if (!sample) return;
        GstVideoInfo info;
        GstVideoFrame frame;
        auto* caps = gst_sample_get_caps(sample);
        auto* buffer = gst_sample_get_buffer(sample);
        if (caps && buffer && gst_video_info_from_caps(&info, caps) &&
            gst_video_frame_map(&frame, &info, buffer, GST_MAP_READ)) {
            const int w = GST_VIDEO_FRAME_WIDTH(&frame), h = GST_VIDEO_FRAME_HEIGHT(&frame);
            const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
            const auto* pixels = static_cast<const uchar*>(GST_VIDEO_FRAME_PLANE_DATA(&frame, 0));
            const auto& map = frame.map[0];
            const quintptr offset = quintptr(pixels) - quintptr(map.data);
            if (w > 0 && w <= mfmedia::MaxEdge && h > 0 && h <= mfmedia::MaxEdge &&
                stride >= w * 4 && GST_VIDEO_FRAME_FORMAT(&frame) == GST_VIDEO_FORMAT_BGRx &&
                offset <= map.size && quint64(stride) * (h - 1) + w * 4 <= map.size - offset) {
                const auto denominator = GST_VIDEO_INFO_PAR_D(&info);
                const auto width = denominator > 0 ? qBound(qint64(1),
                    qint64(w) * GST_VIDEO_INFO_PAR_N(&info) / denominator,
                    qint64(mfmedia::MaxDisplayWidth)) : w;
                message(mfmedia::Frame, w, h, quint32(width), quint32(w * h * 4));
                if (stride == w * 4) send(pixels, size_t(w * h * 4));
                else for (int row = 0; row < h; ++row) send(pixels + qint64(row) * stride, size_t(w * 4));
                rendered = true;
            }
            gst_video_frame_unmap(&frame);
        }
        gst_sample_unref(sample);
    }

    void poll()
    {
        if (!pipeline) return;
        while (auto* event = gst_bus_pop(bus)) {
            switch (GST_MESSAGE_TYPE(event)) {
            case GST_MESSAGE_ERROR:
                fail(mfmedia::PipelineError);
            case GST_MESSAGE_EOS:
                if (sink && !rendered) {
                    render(gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 0));
                    if (!rendered) fail(mfmedia::NoVideoFrame);
                }
                ended = true;
                wantPlay = false;
                change(GST_STATE_PAUSED);
                break;
            case GST_MESSAGE_BUFFERING: {
                gint progress = 0;
                gst_message_parse_buffering(event, &progress);
                const bool waiting = progress < 100;
                if (buffering != waiting && wantPlay)
                    change(waiting ? GST_STATE_PAUSED : GST_STATE_PLAYING);
                buffering = waiting;
                break;
            }
            default:
                break;
            }
            gst_message_unref(event);
        }
        GstState state = GST_STATE_NULL;
        gst_element_get_state(pipeline, &state, nullptr, 0);
        const bool playing = state == GST_STATE_PLAYING && !ended && !buffering;
        const bool loading = wantPlay && (state < GST_STATE_PAUSED || buffering || (sink && !rendered));
        if (sink) render(playing ? gst_app_sink_try_pull_sample(GST_APP_SINK(sink), 0) :
                                   gst_app_sink_try_pull_preroll(GST_APP_SINK(sink), 0));

        gint64 time = 0;
        if (gst_element_query_duration(pipeline, GST_FORMAT_TIME, &time) && time > 0)
            duration = quint32(qMin(time / GST_MSECOND, gint64(UINT32_MAX)));
        quint32 position = 0;
        if (gst_element_query_position(pipeline, GST_FORMAT_TIME, &time) && time >= 0)
            position = quint32(qMin(time / GST_MSECOND, gint64(duration ? duration : UINT32_MAX)));
        auto* query = gst_query_new_seeking(GST_FORMAT_TIME);
        gboolean canSeek = FALSE;
        if (gst_element_query(pipeline, query)) gst_query_parse_seeking(query, nullptr, &canSeek, nullptr, nullptr);
        gst_query_unref(query);
        seekable = canSeek && duration > 0;
        quint32 flags = 0;
        if (playing) flags |= mfmedia::Playing;
        if (loading) flags |= mfmedia::Loading;
        if (seekable) flags |= mfmedia::Seekable;
        if (ended) flags |= mfmedia::Ended;
        message(mfmedia::Status, flags, position, duration);
    }
};

}

int main(int argc, char** argv)
{
    const rlimit noCore{0, 0};
    setrlimit(RLIMIT_CORE, &noCore);
    prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
    const auto parent = getppid();
    if (parent == 1 || prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != parent) return 2;
    const int flags = fcntl(STDIN_FILENO, F_GETFL);
    if (flags < 0 || fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) < 0) return 2;

    QCoreApplication app(argc, argv);
    Player player;
    QByteArray input;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &app, [&] {
        char buffer[1024];
        for (;;) {
            const auto count = ::read(STDIN_FILENO, buffer, sizeof(buffer));
            if (count == 0) std::_Exit(0);
            if (count < 0 && errno == EINTR) continue;
            if (count < 0 && errno == EAGAIN) break;
            if (count < 0) std::_Exit(1);
            input.append(buffer, int(count));
            if (input.size() > 16384) fail(mfmedia::InvalidSource);
            int end = 0;
            while ((end = input.indexOf('\n')) >= 0) {
                const auto command = input.left(end);
                input.remove(0, end + 1);
                player.command(command);
            }
        }
        player.poll();
    });
    timer.start(20);
    return app.exec();
}
