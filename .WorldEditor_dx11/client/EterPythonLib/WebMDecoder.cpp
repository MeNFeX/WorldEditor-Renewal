#include "StdAfx.h"
#include "WebMDecoder.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <vector>
#include <string>
#include <thread>
#include <chrono>
#include <deque>
#include <mutex>
#include <condition_variable>

#include <vpx/vpx_decoder.h>
#include <vpx/vp8dx.h>

#include <mkvparser/mkvparser.h>

namespace
{
	class MkvMemoryReader : public mkvparser::IMkvReader
	{
	public:
		MkvMemoryReader(const uint8_t* data, size_t size)
			: m_data(data), m_size(size)
		{
		}

		int Read(long long offset, long length, unsigned char* buffer) override
		{
			if (!buffer || offset < 0 || length < 0)
				return -1;

			if (static_cast<size_t>(offset) >= m_size)
				return -1;

			if (static_cast<size_t>(offset + length) > m_size)
				length = static_cast<long>(m_size - static_cast<size_t>(offset));

			memcpy(buffer, m_data + offset, length);
			return 0;
		}

		int Length(long long* total, long long* available) override
		{
			if (total)
				*total = static_cast<long long>(m_size);
			if (available)
				*available = static_cast<long long>(m_size);
			return 0;
		}

	private:
		const uint8_t* m_data;
		size_t m_size;
	};

	bool IsAlphaTrackName(const char* name)
	{
		if (!name || !*name)
			return false;

		const char* found = strstr(name, "alpha");
		if (!found)
			found = strstr(name, "Alpha");
		if (!found)
			found = strstr(name, "ALPHA");
		return found != nullptr;
	}

	bool IsNeutralBackdropPixel(int R, int G, int B)
	{
		return abs(R - G) <= 2 && abs(R - B) <= 2 && abs(G - B) <= 2;
	}

	bool IsOpaqueDiceContent(int R, int G, int B)
	{
		const int maxC = (std::max)(R, (std::max)(G, B));
		const int minC = (std::min)(R, (std::min)(G, B));
		const int delta = maxC - minC;

		// Pips, outlines and dark shading on dice.
		if (maxC < 132)
			return true;

		// Pink dice faces (backdrop export is neutral grey/white, not pink).
		if (R >= G + 5 && R >= B + 5)
			return true;

		// Mid-tone dice surface, not light backdrop spill.
		if (maxC < 198 && delta >= 2)
			return true;

		return false;
	}

	bool IsBackdropSpillPixel(int R, int G, int B)
	{
		const int maxC = (std::max)(R, (std::max)(G, B));
		const int minC = (std::min)(R, (std::min)(G, B));
		const int delta = maxC - minC;

		if (minC < 196 || delta > 30)
			return false;

		// Keep pink dice tones.
		if (R >= G + 5 && R >= B + 5)
			return false;

		// Near-neutral white/grey fringe around keyed edges.
		if (abs(R - G) <= 6 && abs(R - B) <= 6 && abs(G - B) <= 6)
			return true;

		// Very light desaturated spill.
		if (minC >= 218 && delta <= 24)
			return true;

		return false;
	}

	uint8_t ComputeBackgroundKeyAlpha(int R, int G, int B)
	{
		if (IsOpaqueDiceContent(R, G, B))
			return 255;

		if (IsBackdropSpillPixel(R, G, B))
			return 0;

		const int maxC = (std::max)(R, (std::max)(G, B));
		const int minC = (std::min)(R, (std::min)(G, B));
		const int delta = maxC - minC;

		// Neutral white backdrop.
		if (minC >= 232 && delta <= 16)
			return 0;

		// Neutral grey rectangle behind dice (R ~= G ~= B).
		if (IsNeutralBackdropPixel(R, G, B) && delta <= 12 && minC >= 146)
			return 0;

		return 255;
	}

	uint8_t FinalizeWebMAlpha(uint8_t alpha, int R, int G, int B, bool usedChromaKey)
	{
		if (IsOpaqueDiceContent(R, G, B))
			return 255;

		if (!usedChromaKey)
		{
			// Binarize soft alpha from exported webm tracks.
			if (alpha <= 128)
				return 0;
			if (alpha >= 250)
				return 255;
		}

		if (alpha == 0)
			return 0;

		if (usedChromaKey)
			return alpha;

		// Remove only neutral grey/white backdrop from soft alpha tracks.
		if (ComputeBackgroundKeyAlpha(R, G, B) == 0)
			return 0;

		return alpha;
	}

	void VpxImageToTGA(
		const vpx_image_t* image,
		std::vector<uint8_t>& outData,
		const uint8_t* externalAlphaPlane = nullptr,
		int externalAlphaStride = 0,
		bool forceOpaque = true)
	{
		if (!image)
			return;

		const int width = static_cast<int>(image->d_w);
		const int height = static_cast<int>(image->d_h);
		if (width <= 0 || height <= 0)
			return;

		const bool hasEmbeddedAlpha =
			(image->fmt & VPX_IMG_FMT_HAS_ALPHA) &&
			image->planes[VPX_PLANE_ALPHA] != nullptr;

		const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
		const size_t dataSize = 18 + pixelCount * 4;

		outData.resize(dataSize);

		outData[2] = 2;
		outData[12] = static_cast<uint8_t>(width & 0xFF);
		outData[13] = static_cast<uint8_t>((width >> 8) & 0xFF);
		outData[14] = static_cast<uint8_t>(height & 0xFF);
		outData[15] = static_cast<uint8_t>((height >> 8) & 0xFF);
		outData[16] = 32;

		uint8_t* dst = outData.data() + 18;

		uint8_t* yPlane = image->planes[VPX_PLANE_Y];
		uint8_t* uPlane = image->planes[VPX_PLANE_U];
		uint8_t* vPlane = image->planes[VPX_PLANE_V];
		const int yStride = image->stride[VPX_PLANE_Y];
		const int uStride = image->stride[VPX_PLANE_U];
		const int vStride = image->stride[VPX_PLANE_V];
		const int alphaStride = hasEmbeddedAlpha ? image->stride[VPX_PLANE_ALPHA] : externalAlphaStride;
		const uint8_t* embeddedAlphaPlane = hasEmbeddedAlpha ? image->planes[VPX_PLANE_ALPHA] : nullptr;

		for (int row = height - 1; row >= 0; --row)
		{
			const int yRow = row * yStride;
			const int uvRow = (row / 2) * uStride;
			const int alphaRow = row * alphaStride;

			for (int col = 0; col < width; ++col)
			{
				const int Y = yPlane[yRow + col];
				const int U = uPlane[uvRow + (col / 2)] - 128;
				const int V = vPlane[(row / 2) * vStride + (col / 2)] - 128;

				int R = Y + ((1436 * V) >> 10);
				int G = Y - ((352 * U) >> 10) - ((731 * V) >> 10);
				int B = Y + ((1814 * U) >> 10);

				R = (std::max)(0, (std::min)(255, R));
				G = (std::max)(0, (std::min)(255, G));
				B = (std::max)(0, (std::min)(255, B));

				uint8_t alpha = 255;
				bool usedChromaKey = false;

				// Login/cinematic WebM: never chroma-key (was punching holes in white hair/armor).
				// Minigame overlays can still use white-backdrop keying via forceOpaque=false.
				if (forceOpaque)
				{
					alpha = 255;
				}
				else if (embeddedAlphaPlane)
					alpha = embeddedAlphaPlane[alphaRow + col];
				else if (externalAlphaPlane)
					alpha = externalAlphaPlane[alphaRow + col];
				else
				{
					alpha = ComputeBackgroundKeyAlpha(R, G, B);
					usedChromaKey = true;
				}

				if (!forceOpaque)
					alpha = FinalizeWebMAlpha(alpha, R, G, B, usedChromaKey);

				if (alpha == 0)
				{
					dst[0] = 0;
					dst[1] = 0;
					dst[2] = 0;
					dst[3] = 0;
				}
				else
				{
					dst[0] = static_cast<uint8_t>(B);
					dst[1] = static_cast<uint8_t>(G);
					dst[2] = static_cast<uint8_t>(R);
					dst[3] = alpha;
				}
				dst += 4;
			}
		}
	}

	bool DecodeVideoBlockToFrame(
		const mkvparser::Block* block,
		mkvparser::IMkvReader* reader,
		vpx_codec_ctx_t& codec,
		WebMDecodedFrame& outFrame,
		bool alphaTrackOnly,
		bool forceOpaque = true)
	{
		if (!block || !reader)
			return false;

		const int frameCount = block->GetFrameCount();
		bool decodedAny = false;

		for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
		{
			const mkvparser::Block::Frame& frame = block->GetFrame(frameIndex);
			if (frame.len <= 0)
				continue;

			std::vector<unsigned char> frameBuffer(static_cast<size_t>(frame.len));
			if (frame.Read(reader, frameBuffer.data()) < 0)
				continue;

			if (vpx_codec_decode(&codec, frameBuffer.data(), frame.len, nullptr, 0))
				continue;

			vpx_codec_iter_t iter = nullptr;
			vpx_image_t* image = nullptr;
			while ((image = vpx_codec_get_frame(&codec, &iter)) != nullptr)
			{
				if (alphaTrackOnly)
				{
					const int width = static_cast<int>(image->d_w);
					const int height = static_cast<int>(image->d_h);
					if (width <= 0 || height <= 0 || !image->planes[VPX_PLANE_Y])
						continue;

					outFrame.width = width;
					outFrame.height = height;
					outFrame.tgaData.resize(static_cast<size_t>(width * height));

					const int yStride = image->stride[VPX_PLANE_Y];
					uint8_t* dst = outFrame.tgaData.data();
					for (int row = 0; row < height; ++row)
					{
						memcpy(dst + row * width, image->planes[VPX_PLANE_Y] + row * yStride, width);
					}
				}
				else
				{
					VpxImageToTGA(image, outFrame.tgaData, nullptr, 0, forceOpaque);
					if (outFrame.tgaData.empty())
						continue;

					outFrame.width = static_cast<int>(image->d_w);
					outFrame.height = static_cast<int>(image->d_h);
				}

				decodedAny = true;
			}
		}

		return decodedAny;
	}

	void ApplyExternalAlphaPlane(WebMDecodedFrame& colorFrame, const WebMDecodedFrame& alphaFrame)
	{
		if (colorFrame.tgaData.size() < 18 || alphaFrame.tgaData.empty())
			return;

		if (colorFrame.width <= 0 || colorFrame.height <= 0)
			return;
		if (alphaFrame.width != colorFrame.width || alphaFrame.height != colorFrame.height)
			return;

		const int width = colorFrame.width;
		const int height = colorFrame.height;
		const size_t expectedAlphaSize = static_cast<size_t>(width) * static_cast<size_t>(height);
		if (alphaFrame.tgaData.size() < expectedAlphaSize)
			return;

		uint8_t* dst = colorFrame.tgaData.data() + 18;
		const uint8_t* alphaSrc = alphaFrame.tgaData.data();

		for (int row = height - 1; row >= 0; --row)
		{
			const uint8_t* rowAlpha = alphaSrc + row * width;
			for (int col = 0; col < width; ++col)
			{
				uint8_t alpha = rowAlpha[col];
				if (alpha <= 160)
					alpha = 0;
				else if (alpha >= 245)
					alpha = 255;

				if (alpha == 0)
				{
					dst[0] = 0;
					dst[1] = 0;
					dst[2] = 0;
					dst[3] = 0;
				}
				else
				{
					dst[3] = alpha;
				}
				dst += 4;
			}
		}
	}

	struct SVideoTrackInfo
	{
		long trackNumber = -1;
		bool isAlpha = false;
		const char* codecId = nullptr;
	};

	bool InitCodecForTrack(const char* codecId, vpx_codec_ctx_t& codec, vpx_codec_iface_t** outIface)
	{
		if (!codecId || !outIface)
			return false;

		vpx_codec_iface_t* decoderIface = nullptr;
		if (strcmp(codecId, "V_VP8") == 0)
			decoderIface = vpx_codec_vp8_dx();
		else if (strcmp(codecId, "V_VP9") == 0)
			decoderIface = vpx_codec_vp9_dx();
		else
			return false;

		memset(&codec, 0, sizeof(codec));

		vpx_codec_dec_cfg_t cfg;
		memset(&cfg, 0, sizeof(cfg));

		if (vpx_codec_dec_init(&codec, decoderIface, &cfg, 0))
			return false;

		*outIface = decoderIface;
		return true;
	}
}

bool DecodeWebMFromMemory(const uint8_t* data, size_t size, WebMDecodeResult& outResult, bool forceOpaque)
{
	outResult.frames.clear();
	outResult.fps = 60.0;

	if (!data || size == 0)
		return false;

	MkvMemoryReader reader(data, size);
	long long pos = 0;

	mkvparser::EBMLHeader ebmlHeader;
	if (ebmlHeader.Parse(&reader, pos) < 0)
		return false;

	mkvparser::Segment* segment = nullptr;
	if (mkvparser::Segment::CreateInstance(&reader, pos, segment))
		return false;

	if (segment->ParseHeaders() < 0)
	{
		delete segment;
		return false;
	}

	long long loadPos = 0;
	long available = 0;
	if (segment->LoadCluster(loadPos, available) < 0)
	{
		delete segment;
		return false;
	}

	const mkvparser::Tracks* tracks = segment->GetTracks();
	if (!tracks)
	{
		delete segment;
		return false;
	}

	std::vector<SVideoTrackInfo> videoTracks;
	for (unsigned long i = 0; i < tracks->GetTracksCount(); ++i)
	{
		const mkvparser::Track* track = tracks->GetTrackByIndex(i);
		if (!track || track->GetType() != mkvparser::Track::kVideo)
			continue;

		const mkvparser::VideoTrack* videoTrack = static_cast<const mkvparser::VideoTrack*>(track);
		const char* codecId = videoTrack->GetCodecId();
		if (!codecId)
			continue;

		if (strcmp(codecId, "V_VP8") != 0 && strcmp(codecId, "V_VP9") != 0)
			continue;

		SVideoTrackInfo info;
		info.trackNumber = track->GetNumber();
		info.codecId = codecId;
		info.isAlpha = IsAlphaTrackName(track->GetNameAsUTF8());
		videoTracks.push_back(info);

		if (!info.isAlpha)
		{
			if (videoTrack->GetFrameRate() > 0.0)
				outResult.fps = videoTrack->GetFrameRate();
			else
			{
				const unsigned long long defaultDuration = track->GetDefaultDuration();
				if (defaultDuration > 0)
				{
					const double fromDefault = 1000000000.0 / static_cast<double>(defaultDuration);
					if (fromDefault >= 1.0 && fromDefault <= 120.0)
						outResult.fps = fromDefault;
				}
			}
		}
	}

	if (videoTracks.empty())
	{
		delete segment;
		return false;
	}

	long colorTrackNumber = -1;
	long alphaTrackNumber = -1;

	for (const SVideoTrackInfo& info : videoTracks)
	{
		if (info.isAlpha)
			alphaTrackNumber = info.trackNumber;
		else if (colorTrackNumber < 0)
			colorTrackNumber = info.trackNumber;
	}

	if (colorTrackNumber < 0)
		colorTrackNumber = videoTracks.front().trackNumber;

	if (alphaTrackNumber < 0 && videoTracks.size() >= 2)
	{
		for (const SVideoTrackInfo& info : videoTracks)
		{
			if (info.trackNumber != colorTrackNumber)
			{
				alphaTrackNumber = info.trackNumber;
				break;
			}
		}
	}

	const bool hasSeparateAlphaTrack = alphaTrackNumber >= 0;

	vpx_codec_ctx_t colorCodec;
	vpx_codec_ctx_t alphaCodec;
	vpx_codec_iface_t* colorIface = nullptr;
	vpx_codec_iface_t* alphaIface = nullptr;

	const char* colorCodecId = nullptr;
	const char* alphaCodecId = nullptr;
	for (const SVideoTrackInfo& info : videoTracks)
	{
		if (info.trackNumber == colorTrackNumber)
			colorCodecId = info.codecId;
		if (info.trackNumber == alphaTrackNumber)
			alphaCodecId = info.codecId;
	}

	if (!colorCodecId || !InitCodecForTrack(colorCodecId, colorCodec, &colorIface))
	{
		delete segment;
		return false;
	}

	const bool alphaCodecReady = hasSeparateAlphaTrack && alphaCodecId &&
		InitCodecForTrack(alphaCodecId, alphaCodec, &alphaIface);

	std::map<long long, WebMDecodedFrame> colorFrames;
	std::map<long long, WebMDecodedFrame> alphaFrames;

	for (const mkvparser::Cluster* cluster = segment->GetFirst(); cluster != nullptr && !cluster->EOS(); cluster = segment->GetNext(cluster))
	{
		const mkvparser::BlockEntry* blockEntry = nullptr;
		long status = cluster->GetFirst(blockEntry);
		if (status < 0)
			continue;

		while (blockEntry != nullptr && !blockEntry->EOS())
		{
			const mkvparser::Block* block = blockEntry->GetBlock();
			if (block)
			{
				const long trackNumber = block->GetTrackNumber();
				const long long timestamp = block->GetTime(cluster);

				if (trackNumber == colorTrackNumber)
				{
					WebMDecodedFrame decoded;
					if (DecodeVideoBlockToFrame(block, &reader, colorCodec, decoded, false, forceOpaque))
						colorFrames[timestamp] = std::move(decoded);
				}
				else if (alphaCodecReady && trackNumber == alphaTrackNumber)
				{
					WebMDecodedFrame decoded;
					if (DecodeVideoBlockToFrame(block, &reader, alphaCodec, decoded, true, forceOpaque))
						alphaFrames[timestamp] = std::move(decoded);
				}
			}

			status = cluster->GetNext(blockEntry, blockEntry);
			if (status < 0)
				break;
		}
	}

	for (std::map<long long, WebMDecodedFrame>::iterator it = colorFrames.begin(); it != colorFrames.end(); ++it)
	{
		std::map<long long, WebMDecodedFrame>::iterator alphaIt = alphaFrames.find(it->first);
		if (alphaIt != alphaFrames.end())
			ApplyExternalAlphaPlane(it->second, alphaIt->second);

		if (!it->second.tgaData.empty())
			outResult.frames.push_back(std::move(it->second));
	}

	// Prefer timestamp-derived FPS (GetFrameRate is often 0 or wrong on VP8/VP9).
	if (colorFrames.size() >= 2)
	{
		const long long tFirst = colorFrames.begin()->first;
		const long long tLast = colorFrames.rbegin()->first;
		const double durationSec = static_cast<double>(tLast - tFirst) * 1e-9;
		if (durationSec > 0.001)
		{
			const double derivedFps = static_cast<double>(colorFrames.size() - 1) / durationSec;
			if (derivedFps >= 1.0 && derivedFps <= 120.0)
				outResult.fps = derivedFps;
		}
	}
	if (outResult.fps <= 0.5)
		outResult.fps = 60.0;

	vpx_codec_destroy(&colorCodec);
	if (alphaCodecReady)
		vpx_codec_destroy(&alphaCodec);
	delete segment;

	return !outResult.frames.empty();
}


// -----------------------------------------------------------------------------
// Path helper + async CWebMStream
// -----------------------------------------------------------------------------

bool WebMPathShouldStream(const char* path)
{
	if (!path || !*path)
		return false;

	std::string key(path);
	std::transform(key.begin(), key.end(), key.begin(),
		[](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

	if (key.find("aetherum") != std::string::npos)
		return true;
	if (key.find("background.webm") != std::string::npos)
		return true;
	if (key.find("/login/") != std::string::npos || key.find("\\login\\") != std::string::npos)
		return true;
	// Long cinematics / intros
	if (key.find("cinematic") != std::string::npos || key.find("intro") != std::string::npos)
		return true;
	return false;
}

namespace
{
	void VpxImageToBGRATopDown(const vpx_image_t* image, std::vector<uint8_t>& outBGRA)
	{
		if (!image)
			return;

		const int width = static_cast<int>(image->d_w);
		const int height = static_cast<int>(image->d_h);
		if (width <= 0 || height <= 0)
			return;

		outBGRA.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

		uint8_t* yPlane = image->planes[VPX_PLANE_Y];
		uint8_t* uPlane = image->planes[VPX_PLANE_U];
		uint8_t* vPlane = image->planes[VPX_PLANE_V];
		const int yStride = image->stride[VPX_PLANE_Y];
		const int uStride = image->stride[VPX_PLANE_U];
		const int vStride = image->stride[VPX_PLANE_V];

		uint8_t* dst = outBGRA.data();
		for (int row = 0; row < height; ++row)
		{
			const int yRow = row * yStride;
			const int uvRow = (row / 2) * uStride;
			for (int col = 0; col < width; ++col)
			{
				const int Y = yPlane[yRow + col];
				const int U = uPlane[uvRow + (col / 2)] - 128;
				const int V = vPlane[(row / 2) * vStride + (col / 2)] - 128;

				int R = Y + ((1436 * V) >> 10);
				int G = Y - ((352 * U) >> 10) - ((731 * V) >> 10);
				int B = Y + ((1814 * U) >> 10);

				R = (std::max)(0, (std::min)(255, R));
				G = (std::max)(0, (std::min)(255, G));
				B = (std::max)(0, (std::min)(255, B));

				dst[0] = static_cast<uint8_t>(B);
				dst[1] = static_cast<uint8_t>(G);
				dst[2] = static_cast<uint8_t>(R);
				dst[3] = 255;
				dst += 4;
			}
		}
	}
}

CWebMStream::CWebMStream()
	: m_forceOpaque(true)
	, m_open(false)
	, m_preferStream(false)
	, m_loop(true)
	, m_fps(60.0)
	, m_width(0)
	, m_height(0)
	, m_colorTrackNumber(-1)
	, m_reader(nullptr)
	, m_segment(nullptr)
	, m_codec(nullptr)
	, m_cluster(nullptr)
	, m_blockEntry(nullptr)
	, m_codecId(nullptr)
	, m_running(false)
{
}

CWebMStream::~CWebMStream()
{
	Close();
}

void CWebMStream::StopDecoderThread()
{
	m_running.store(false);
	m_queueCv.notify_all();
	if (m_thread.joinable())
		m_thread.join();
}

void CWebMStream::DestroyCodec()
{
	if (m_codec)
	{
		vpx_codec_destroy(static_cast<vpx_codec_ctx_t*>(m_codec));
		delete static_cast<vpx_codec_ctx_t*>(m_codec);
		m_codec = nullptr;
	}
}

void CWebMStream::Close()
{
	StopDecoderThread();

	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_queue.clear();
	}

	DestroyCodec();

	if (m_segment)
	{
		delete static_cast<mkvparser::Segment*>(m_segment);
		m_segment = nullptr;
	}
	if (m_reader)
	{
		delete static_cast<MkvMemoryReader*>(m_reader);
		m_reader = nullptr;
	}

	m_cluster = nullptr;
	m_blockEntry = nullptr;
	m_codecId = nullptr;
	m_fileData.clear();
	m_fileData.shrink_to_fit();
	m_open = false;
	m_preferStream = false;
	m_width = 0;
	m_height = 0;
	m_colorTrackNumber = -1;
	m_fps = 60.0;
}

void CWebMStream::ResetIterators()
{
	m_cluster = nullptr;
	m_blockEntry = nullptr;

	mkvparser::Segment* segment = static_cast<mkvparser::Segment*>(m_segment);
	if (!segment)
		return;

	m_cluster = segment->GetFirst();
	if (m_cluster && !static_cast<const mkvparser::Cluster*>(m_cluster)->EOS())
	{
		const mkvparser::BlockEntry* blockEntry = nullptr;
		if (static_cast<const mkvparser::Cluster*>(m_cluster)->GetFirst(blockEntry) >= 0)
			m_blockEntry = blockEntry;
	}
}

bool CWebMStream::InitCodec()
{
	DestroyCodec();
	if (!m_codecId)
		return false;

	vpx_codec_iface_t* iface = nullptr;
	vpx_codec_ctx_t* codec = new vpx_codec_ctx_t();
	if (!InitCodecForTrack(m_codecId, *codec, &iface))
	{
		delete codec;
		return false;
	}
	m_codec = codec;
	return true;
}

bool CWebMStream::InitParser()
{
	MkvMemoryReader* reader = new MkvMemoryReader(m_fileData.data(), m_fileData.size());
	long long pos = 0;

	mkvparser::EBMLHeader ebmlHeader;
	if (ebmlHeader.Parse(reader, pos) < 0)
	{
		delete reader;
		return false;
	}

	mkvparser::Segment* segment = nullptr;
	if (mkvparser::Segment::CreateInstance(reader, pos, segment))
	{
		delete reader;
		return false;
	}

	if (segment->ParseHeaders() < 0)
	{
		delete segment;
		delete reader;
		return false;
	}

	long long loadPos = 0;
	long available = 0;
	segment->LoadCluster(loadPos, available);

	const mkvparser::Tracks* tracks = segment->GetTracks();
	if (!tracks)
	{
		delete segment;
		delete reader;
		return false;
	}

	long colorTrackNumber = -1;
	const char* colorCodecId = nullptr;
	double fps = 60.0;
	int width = 0;
	int height = 0;

	for (unsigned long i = 0; i < tracks->GetTracksCount(); ++i)
	{
		const mkvparser::Track* track = tracks->GetTrackByIndex(i);
		if (!track || track->GetType() != mkvparser::Track::kVideo)
			continue;

		const mkvparser::VideoTrack* videoTrack = static_cast<const mkvparser::VideoTrack*>(track);
		const char* codecId = videoTrack->GetCodecId();
		if (!codecId)
			continue;
		if (strcmp(codecId, "V_VP8") != 0 && strcmp(codecId, "V_VP9") != 0)
			continue;
		if (IsAlphaTrackName(track->GetNameAsUTF8()))
			continue;

		colorTrackNumber = track->GetNumber();
		colorCodecId = codecId;
		width = static_cast<int>(videoTrack->GetWidth());
		height = static_cast<int>(videoTrack->GetHeight());

		if (videoTrack->GetFrameRate() > 0.0)
			fps = videoTrack->GetFrameRate();
		else
		{
			const unsigned long long defaultDuration = track->GetDefaultDuration();
			if (defaultDuration > 0)
			{
				const double fromDefault = 1000000000.0 / static_cast<double>(defaultDuration);
				if (fromDefault >= 1.0 && fromDefault <= 120.0)
					fps = fromDefault;
			}
		}
		break;
	}

	if (colorTrackNumber < 0 || !colorCodecId)
	{
		delete segment;
		delete reader;
		return false;
	}

	const long long durationNs = segment->GetDuration();
	double estimatedFrames = 0.0;
	if (durationNs > 0 && fps > 0.5)
		estimatedFrames = (static_cast<double>(durationNs) * 1e-9) * fps;

	m_reader = reader;
	m_segment = segment;
	m_codecId = colorCodecId;
	m_colorTrackNumber = colorTrackNumber;
	m_fps = (fps > 0.5) ? fps : 60.0;
	m_width = width;
	m_height = height;
	m_preferStream = (m_fps >= 48.0) || (estimatedFrames > 120.0);

	if (!InitCodec())
	{
		Close();
		return false;
	}

	ResetIterators();
	m_open = true;
	return true;
}

bool CWebMStream::OpenFromMemory(const uint8_t* data, size_t size, bool forceOpaque)
{
	Close();
	if (!data || size == 0)
		return false;

	m_fileData.assign(data, data + size);
	m_forceOpaque = forceOpaque;
	m_loop = true;

	if (!InitParser())
	{
		Close();
		return false;
	}
	return true;
}

bool CWebMStream::DecodeOneFrame(SFrame& out)
{
	out.bgra.clear();
	out.width = 0;
	out.height = 0;

	mkvparser::Segment* segment = static_cast<mkvparser::Segment*>(m_segment);
	vpx_codec_ctx_t* codec = static_cast<vpx_codec_ctx_t*>(m_codec);
	MkvMemoryReader* reader = static_cast<MkvMemoryReader*>(m_reader);
	if (!segment || !codec || !reader)
		return false;

	for (int guard = 0; guard < 100000; ++guard)
	{
		const mkvparser::Cluster* cluster = static_cast<const mkvparser::Cluster*>(m_cluster);
		const mkvparser::BlockEntry* blockEntry = static_cast<const mkvparser::BlockEntry*>(m_blockEntry);

		if (!cluster || cluster->EOS())
			return false;

		if (!blockEntry || blockEntry->EOS())
		{
			cluster = segment->GetNext(cluster);
			m_cluster = cluster;
			m_blockEntry = nullptr;
			if (!cluster || cluster->EOS())
				return false;
			const mkvparser::BlockEntry* first = nullptr;
			if (cluster->GetFirst(first) >= 0)
				m_blockEntry = first;
			continue;
		}

		const mkvparser::Block* block = blockEntry->GetBlock();

		// advance iterator first
		{
			const mkvparser::BlockEntry* next = nullptr;
			long status = cluster->GetNext(blockEntry, next);
			if (status < 0 || !next || next->EOS())
			{
				const mkvparser::Cluster* nextCluster = segment->GetNext(cluster);
				m_cluster = nextCluster;
				m_blockEntry = nullptr;
				if (nextCluster && !nextCluster->EOS())
				{
					const mkvparser::BlockEntry* first = nullptr;
					if (nextCluster->GetFirst(first) >= 0)
						m_blockEntry = first;
				}
			}
			else
			{
				m_blockEntry = next;
			}
		}

		if (!block || block->GetTrackNumber() != m_colorTrackNumber)
			continue;

		bool got = false;
		const int frameCount = block->GetFrameCount();
		for (int fi = 0; fi < frameCount; ++fi)
		{
			const mkvparser::Block::Frame& frame = block->GetFrame(fi);
			if (frame.len <= 0)
				continue;

			std::vector<unsigned char> frameBuffer(static_cast<size_t>(frame.len));
			if (frame.Read(reader, frameBuffer.data()) < 0)
				continue;
			if (vpx_codec_decode(codec, frameBuffer.data(), frame.len, nullptr, 0))
				continue;

			vpx_codec_iter_t iter = nullptr;
			vpx_image_t* image = nullptr;
			while ((image = vpx_codec_get_frame(codec, &iter)) != nullptr)
			{
				VpxImageToBGRATopDown(image, out.bgra);
				if (out.bgra.empty())
					continue;
				out.width = static_cast<int>(image->d_w);
				out.height = static_cast<int>(image->d_h);
				m_width = out.width;
				m_height = out.height;
				got = true;
			}
		}
		if (got)
			return true;
	}
	return false;
}

void CWebMStream::DecoderLoop()
{
	while (m_running.load())
	{
		size_t qsize = 0;
		{
			std::lock_guard<std::mutex> lock(m_queueMutex);
			qsize = m_queue.size();
		}

		if (qsize >= kQueueTarget)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
			continue;
		}

		SFrame frame;
		if (!DecodeOneFrame(frame))
		{
			if (!m_loop || !m_running.load())
				break;

			// rewind for loop
			if (!InitCodec())
				break;
			ResetIterators();
			continue;
		}

		{
			std::lock_guard<std::mutex> lock(m_queueMutex);
			if (m_queue.size() >= kQueueMax)
				m_queue.pop_front();
			m_queue.push_back(std::move(frame));
		}
		m_queueCv.notify_all();
	}
}

bool CWebMStream::Start(int timeoutMs)
{
	if (!m_open || m_running.load())
		return m_running.load();

	// Prime one frame on this thread so UI has something immediately.
	{
		SFrame first;
		if (!DecodeOneFrame(first))
			return false;
		std::lock_guard<std::mutex> lock(m_queueMutex);
		m_queue.clear();
		m_queue.push_back(std::move(first));
	}

	m_running.store(true);
	m_thread = std::thread([this]() { DecoderLoop(); });

	// Wait until queue has at least 1 (already does) — optionally a couple more.
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
	while (std::chrono::steady_clock::now() < deadline)
	{
		std::lock_guard<std::mutex> lock(m_queueMutex);
		if (m_queue.size() >= 2)
			break;
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	return true;
}

bool CWebMStream::TryPopFrame(SFrame& out)
{
	std::lock_guard<std::mutex> lock(m_queueMutex);
	if (m_queue.empty())
		return false;
	out = std::move(m_queue.front());
	m_queue.pop_front();
	m_queueCv.notify_all();
	return true;
}
