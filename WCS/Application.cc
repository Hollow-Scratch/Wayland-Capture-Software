#include "Application.hpp"
#include <algorithm>
#include <format>
#include <random>
#include <string>
#include <system_error>
#include <systemd/sd-bus-protocol.h>

#include <chrono>
#include <csignal>
#include <experimental/scope>
#include <fcntl.h>
#include <pipewire/pipewire.h>
#include <spa/param/video/format-utils.h>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#define PORTAL "org.freedesktop.portal.Desktop"
#define ROOT "/org/freedesktop/portal/desktop"
#define CAST "org.freedesktop.portal.ScreenCast"

static int response(sd_bus_message *m, void *data, sd_bus_error *)
{

	auto **result = static_cast<sd_bus_message **>(data);

	if (!*result) {
		*result = sd_bus_message_ref(m);
	}

	return 1;
}

static std::string GenerateToken()
{
	static std::random_device random;

	return std::format("wcs_{:08x}{:08x}", random(), random());
}

namespace WCS
{

static volatile std::sig_atomic_t stopped = 0;

static void Check(int result)
{
	if (result < 0)
		throw std::system_error(-result, std::generic_category());
}

static void Require(int result)
{
	Check(result);
	if (!result)
		throw std::runtime_error("Invalid portal response");
}

Application::MessagePtr Application::Request(const char *method)
{
	const auto token = GenerateToken();
	const auto requestPath = std::format("{}/request/{}/{}", ROOT, m_Sender, token);
	sd_bus_message *signal = nullptr;
	sd_bus_slot *slot = nullptr;
	auto *bus = m_Bus.get();
	Check(sd_bus_match_signal(bus, &slot, PORTAL, requestPath.c_str(),
				  "org.freedesktop.portal.Request", "Response", response, &signal));
	SlotPtr subscription(slot, sd_bus_slot_unref);

	sd_bus_message *reply = nullptr;
	const std::string_view name(method);
	if (name == "CreateSession") {
		const auto sessionToken = GenerateToken();
		Check(sd_bus_call_method(bus, PORTAL, ROOT, CAST, method, nullptr, &reply, "a{sv}",
					 2, "handle_token", "s", token.c_str(),
					 "session_handle_token", "s", sessionToken.c_str()));
	} else if (name == "SelectSources") {
		Check(sd_bus_call_method(bus, PORTAL, ROOT, CAST, method, nullptr, &reply, "oa{sv}",
					 m_Session.c_str(), 2, "handle_token", "s", token.c_str(),
					 "types", "u", 1U));
	} else {
		Check(sd_bus_call_method(bus, PORTAL, ROOT, CAST, method, nullptr, &reply,
					 "osa{sv}", m_Session.c_str(), "", 1, "handle_token", "s",
					 token.c_str()));
	}
	MessagePtr message(reply, sd_bus_message_unref);
	const char *path = nullptr;
	Require(sd_bus_message_read(reply, "o", &path));
	if (requestPath != path)
		throw std::runtime_error("Unexpected portal request path");

	while (!signal) {
		if (stopped)
			throw std::runtime_error("Portal request interrupted");
		const int result = sd_bus_process(bus, nullptr);
		Check(result);
		if (!result)
			Check(sd_bus_wait(bus, 100000));
	}
	MessagePtr result(signal, sd_bus_message_unref);
	uint32_t status = 0;
	Require(sd_bus_message_read(signal, "u", &status));
	if (status)
		throw std::runtime_error(status == 1 ? "Selection cancelled"
						     : "Portal request failed");
	Require(sd_bus_message_enter_container(signal, 'a', "{sv}"));
	return result;
}

static void Find(sd_bus_message *message, std::string_view key, const char *type)
{
	for (;;) {
		Require(sd_bus_message_enter_container(message, 'e', "sv"));
		const char *name = nullptr;
		Require(sd_bus_message_read(message, "s", &name));
		if (key == name) {
			Require(sd_bus_message_enter_container(message, 'v', type));
			return;
		}
		Require(sd_bus_message_skip(message, "v"));
		Check(sd_bus_message_exit_container(message));
	}
}

void Application::CreateSession()
{
	auto result = Request("CreateSession");
	Find(result.get(), "session_handle", "s");
	const char *path = nullptr;
	Require(sd_bus_message_read(result.get(), "s", &path));
	m_Session = path;
}

void Application::SelectSources()
{
	Request("SelectSources");
}

void Application::Start()
{
	auto result = Request("Start");
	Find(result.get(), "streams", "a(ua{sv})");
	Require(sd_bus_message_enter_container(result.get(), 'a', "(ua{sv})"));
	Require(sd_bus_message_enter_container(result.get(), 'r', "ua{sv}"));
	Require(sd_bus_message_read(result.get(), "u", &m_Node));
}

int Application::OpenPipeWireRemote()
{
	sd_bus_message *reply = nullptr;
	Check(sd_bus_call_method(m_Bus.get(), PORTAL, ROOT, CAST, "OpenPipeWireRemote", nullptr,
				 &reply, "oa{sv}", m_Session.c_str(), 0));
	MessagePtr message(reply, sd_bus_message_unref);
	int fd = -1;
	Require(sd_bus_message_read(reply, "h", &fd));
	const int remote = fcntl(fd, F_DUPFD_CLOEXEC, 0);
	if (remote < 0)
		throw std::system_error(errno, std::generic_category());
	return remote;
}

void Application::initialize()
{
	sd_bus *bus = nullptr;
	Check(sd_bus_open_user(&bus));
	m_Bus.reset(bus);
	const char *unique = nullptr;
	Check(sd_bus_get_unique_name(bus, &unique));
	m_Sender = unique + 1;
	std::ranges::replace(m_Sender, '.', '_');
	CreateSession();
	SelectSources();
	Start();
}

static void CheckAV(int result)
{
	if (result < 0) {
		char error[AV_ERROR_MAX_STRING_SIZE];
		av_strerror(result, error, sizeof(error));
		throw std::runtime_error(error);
	}
}

static constexpr struct {
	spa_video_format spa;
	AVPixelFormat av;
} formats[] = {
	{SPA_VIDEO_FORMAT_BGRx, AV_PIX_FMT_BGR0},
	{SPA_VIDEO_FORMAT_BGRA, AV_PIX_FMT_BGRA},
	{SPA_VIDEO_FORMAT_RGBx, AV_PIX_FMT_RGB0},
	{SPA_VIDEO_FORMAT_RGBA, AV_PIX_FMT_RGBA},
};

struct Encoder {
	AVFormatContext *output = nullptr;
	AVCodecContext *codec = nullptr;
	AVStream *track = nullptr;
	AVFrame *frame = nullptr;
	AVPacket *packet = nullptr;
	SwsContext *scale = nullptr;
	bool writing = false;
	int64_t origin = AV_NOPTS_VALUE;
	int64_t last = -1;
	int64_t previousTime = 0;

	Encoder() = default;
	Encoder(const Encoder &) = delete;
	Encoder &operator=(const Encoder &) = delete;

	~Encoder()
	{
		if (output) {
			if (writing)
				av_write_trailer(output);
			avio_closep(&output->pb);
			avformat_free_context(output);
		}
		sws_freeContext(scale);
		av_frame_free(&frame);
		av_packet_free(&packet);
		avcodec_free_context(&codec);
	}

	void Open(int width, int height, AVPixelFormat format)
	{
		const auto *encoder = avcodec_find_encoder_by_name("libx264");
		if (!encoder)
			throw std::runtime_error("FFmpeg needs libx264");
		CheckAV(avformat_alloc_output_context2(&output, nullptr, nullptr, "recording.mkv"));
		track = avformat_new_stream(output, nullptr);
		codec = avcodec_alloc_context3(encoder);
		frame = av_frame_alloc();
		packet = av_packet_alloc();
		if (!track || !codec || !frame || !packet)
			throw std::bad_alloc();

		codec->width = width;
		codec->height = height;
		codec->time_base = {1, 1000};
		codec->pix_fmt =
			(width % 2 || height % 2) ? AV_PIX_FMT_YUV444P : AV_PIX_FMT_YUV420P;
		codec->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
		CheckAV(av_opt_set(codec->priv_data, "preset", "veryfast", 0));
		CheckAV(avcodec_open2(codec, encoder, nullptr));
		track->time_base = codec->time_base;
		CheckAV(avcodec_parameters_from_context(track->codecpar, codec));

		frame->width = width;
		frame->height = height;
		frame->format = codec->pix_fmt;
		CheckAV(av_frame_get_buffer(frame, 0));
		scale = sws_getContext(width, height, format, width, height, codec->pix_fmt,
				       SWS_BILINEAR, nullptr, nullptr, nullptr);
		if (!scale)
			throw std::runtime_error("Cannot convert video format");
		CheckAV(avio_open(&output->pb, "recording.mkv", AVIO_FLAG_WRITE));
		CheckAV(avformat_write_header(output, nullptr));
		writing = true;
	}

	void Encode(AVFrame *input)
	{
		CheckAV(avcodec_send_frame(codec, input));
		for (;;) {
			int result = avcodec_receive_packet(codec, packet);
			if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
				return;
			CheckAV(result);
			av_packet_rescale_ts(packet, codec->time_base, track->time_base);
			packet->stream_index = track->index;
			CheckAV(av_interleaved_write_frame(output, packet));
		}
	}

	void Finish()
	{
		if (!writing)
			return;
		Encode(nullptr);
		writing = false;
		CheckAV(av_write_trailer(output));
		CheckAV(avio_closep(&output->pb));
	}

	void Write(const spa_video_info_raw &info, spa_buffer *buffer)
	{
		if (!buffer->n_datas)
			return;
		const auto &data = buffer->datas[0];
		const auto &chunk = *data.chunk;
		const auto *header = static_cast<spa_meta_header *>(spa_buffer_find_meta_data(
			buffer, SPA_META_Header, sizeof(spa_meta_header)));
		if (!chunk.size ||
		    (static_cast<unsigned>(chunk.flags) &
		     (SPA_CHUNK_FLAG_CORRUPTED | SPA_CHUNK_FLAG_EMPTY)) ||
		    (header &&
		     (header->flags & (SPA_META_HEADER_FLAG_CORRUPTED | SPA_META_HEADER_FLAG_GAP))))
			return;

		const auto [width, height] = info.size;
		if (!data.data || !data.maxsize || !width || !height || width > INT_MAX / 4 ||
		    height > INT_MAX)
			throw std::runtime_error("Invalid PipeWire video buffer");
		const int row = static_cast<int>(width * 4);
		const int stride = chunk.stride ? chunk.stride : row;
		const int64_t pitch = std::abs(int64_t{stride});
		const int64_t span = pitch * (height - 1);
		const auto offset = chunk.offset % data.maxsize;
		if (pitch < row || span + row > chunk.size || span + row > data.maxsize - offset)
			throw std::runtime_error("Short PipeWire video buffer");

		if (!writing) {
			for (auto format : formats)
				if (format.spa == info.format)
					Open(static_cast<int>(width), static_cast<int>(height),
					     format.av);
			if (!writing)
				throw std::runtime_error("Unsupported pixel format");
		}

		const uint8_t *src[] = {static_cast<uint8_t *>(data.data) + offset +
					(stride < 0 ? span : 0)};
		CheckAV(av_frame_make_writable(frame));
		CheckAV(sws_scale(scale, src, &stride, 0, frame->height, frame->data,
				  frame->linesize));

		using namespace std::chrono;
		const auto now =
			duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
		int64_t pts = last < 0 ? 0 : last + (now - previousTime) / 1000000;
		if (header && header->pts != SPA_TIME_INVALID) {
			if (origin == AV_NOPTS_VALUE || header->pts < origin)
				origin = header->pts - pts * 1000000;
			pts = (header->pts - origin) / 1000000;
		}
		previousTime = now;
		frame->pts = last = std::max(last + 1, pts);
		Encode(frame);
	}
};

void Application::ProgramLoop()
{
	using std::experimental::scope_exit;
	struct Capture {
		Encoder encoder;
		spa_video_info_raw info{};
		pw_stream *stream = nullptr;
		std::exception_ptr failure;
		const char *error = nullptr;
		bool done = false;
	} capture;

	pw_init(nullptr, nullptr);
	scope_exit deinit([] { pw_deinit(); });
	auto *loop = pw_loop_new(nullptr);
	if (!loop)
		throw std::runtime_error("Cannot create PipeWire loop");
	scope_exit destroyLoop([&] { pw_loop_destroy(loop); });
	pw_loop_enter(loop);
	scope_exit leave([&] { pw_loop_leave(loop); });
	auto *context = pw_context_new(loop, nullptr, 0);
	if (!context)
		throw std::runtime_error("Cannot create PipeWire context");
	scope_exit destroyContext([&] { pw_context_destroy(context); });
	auto *core = pw_context_connect_fd(context, OpenPipeWireRemote(), nullptr, 0);
	if (!core)
		throw std::runtime_error("Cannot connect to PipeWire");
	scope_exit disconnect([&] { pw_core_disconnect(core); });

	spa_hook coreHook{};
	pw_core_events coreEvents{};
	coreEvents.version = PW_VERSION_CORE_EVENTS;
	coreEvents.error = [](void *data, uint32_t id, int, int, const char *) {
		if (id == PW_ID_CORE)
			static_cast<Capture *>(data)->error = "PipeWire connection lost";
	};
	Check(pw_core_add_listener(core, &coreHook, &coreEvents, &capture));
	scope_exit removeHook([&] { spa_hook_remove(&coreHook); });

	spa_hook hook{};
	pw_stream_events events{};
	events.version = PW_VERSION_STREAM_EVENTS;
	events.state_changed = [](void *data, pw_stream_state, pw_stream_state state,
				  const char *) {
		auto &c = *static_cast<Capture *>(data);
		if (state == PW_STREAM_STATE_ERROR)
			c.error = "PipeWire stream failed";
		if (state == PW_STREAM_STATE_UNCONNECTED)
			c.done = true;
	};
	events.param_changed = [](void *data, uint32_t id, const spa_pod *param) {
		if (id != SPA_PARAM_Format || !param)
			return;
		auto &c = *static_cast<Capture *>(data);
		spa_video_info_raw info{};
		if (spa_format_video_raw_parse(param, &info) < 0 ||
		    (c.encoder.writing &&
		     (info.format != c.info.format || info.size.width != c.info.size.width ||
		      info.size.height != c.info.size.height))) {
			c.error = "Invalid or changed video format";
			return;
		}
		c.info = info;
	};
	events.process = [](void *data) {
		auto &c = *static_cast<Capture *>(data);
		auto *buffer = pw_stream_dequeue_buffer(c.stream);
		if (!buffer)
			return;
		try {
			if (!c.error && !c.failure)
				c.encoder.Write(c.info, buffer->buffer);
		} catch (...) {
			c.failure = std::current_exception();
		}
		if (pw_stream_queue_buffer(c.stream, buffer) < 0)
			c.error = "Cannot return PipeWire buffer";
	};

	capture.stream = pw_stream_new(core, "WCS", nullptr);
	if (!capture.stream)
		throw std::runtime_error("Cannot create PipeWire stream");
	scope_exit destroyStream([&] { pw_stream_destroy(capture.stream); });
	pw_stream_add_listener(capture.stream, &hook, &events, &capture);

	alignas(8) uint8_t storage[1024];
	spa_pod_builder builder = SPA_POD_BUILDER_INIT(storage, sizeof(storage));
	const spa_pod *params[std::size(formats) + 1];
	unsigned count = 0;
	for (auto format : formats) {
		spa_video_info_raw info{};
		info.format = format.spa;
		params[count++] = spa_format_video_raw_build(&builder, SPA_PARAM_EnumFormat, &info);
	}
	params[count++] = static_cast<spa_pod *>(spa_pod_builder_add_object(
		&builder, SPA_TYPE_OBJECT_ParamMeta, SPA_PARAM_Meta, SPA_PARAM_META_type,
		SPA_POD_Id(SPA_META_Header), SPA_PARAM_META_size,
		SPA_POD_Int(sizeof(spa_meta_header))));
	Check(pw_stream_connect(capture.stream, PW_DIRECTION_INPUT, m_Node,
				static_cast<pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT |
							     PW_STREAM_FLAG_MAP_BUFFERS),
				params, count));

	while (!stopped && !capture.done && !capture.failure && !capture.error) {
		const int result = pw_loop_iterate(loop, 100);
		if (result < 0 && result != -EINTR)
			capture.error = "PipeWire loop failed";
	}
	if (capture.failure)
		std::rethrow_exception(capture.failure);
	capture.encoder.Finish();
	if (capture.error)
		throw std::runtime_error(capture.error);
}

void Application::Run()
{
	std::signal(SIGINT, [](int) { stopped = 1; });
	initialize();
	ProgramLoop();
}
} // namespace WCS
