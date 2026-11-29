#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

struct WebMDecodedFrame
{
	std::vector<uint8_t> tgaData;
	int width;
	int height;
};

struct WebMDecodeResult
{
	std::vector<WebMDecodedFrame> frames;
	double fps;
};

bool DecodeWebMFromMemory(const uint8_t* data, size_t size, WebMDecodeResult& outResult, bool forceOpaque = true);

// True for long/high-fps cinematics that must NOT be fully cached into VRAM.
bool WebMPathShouldStream(const char* path);

// Streaming decoder with background ring-buffer (main thread never VP8-decodes).
class CWebMStream
{
public:
	struct SFrame
	{
		std::vector<uint8_t> bgra;
		int width = 0;
		int height = 0;
	};

	CWebMStream();
	~CWebMStream();

	bool OpenFromMemory(const uint8_t* data, size_t size, bool forceOpaque = true);
	void Close();

	// Start background decode after Open. Blocks briefly until first frame (or timeoutMs).
	bool Start(int timeoutMs = 500);

	// Pop next decoded frame for GPU upload. Returns false if queue empty (no hitch).
	bool TryPopFrame(SFrame& out);

	double GetFps() const { return m_fps; }
	int GetWidth() const { return m_width; }
	int GetHeight() const { return m_height; }
	bool IsOpen() const { return m_open; }
	bool PreferStream() const { return m_preferStream; }
	bool IsRunning() const { return m_running.load(); }

private:
	bool InitParser();
	bool InitCodec();
	void DestroyCodec();
	void ResetIterators();
	bool DecodeOneFrame(SFrame& out);
	void DecoderLoop();
	void StopDecoderThread();

	std::vector<uint8_t> m_fileData;
	bool m_forceOpaque;
	bool m_open;
	bool m_preferStream;
	bool m_loop;

	double m_fps;
	int m_width;
	int m_height;
	long m_colorTrackNumber;

	void* m_reader;
	void* m_segment;
	void* m_codec;
	const void* m_cluster;
	const void* m_blockEntry;
	const char* m_codecId;

	std::mutex m_queueMutex;
	std::condition_variable m_queueCv;
	std::deque<SFrame> m_queue;
	std::atomic<bool> m_running;
	std::thread m_thread;

	static const size_t kQueueTarget = 8;
	static const size_t kQueueMax = 16;
};
