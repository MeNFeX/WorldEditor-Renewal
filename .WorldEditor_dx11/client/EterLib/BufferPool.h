#ifndef __INC_ETERLIB_BUFFERPOOL_H__
#define __INC_ETERLIB_BUFFERPOOL_H__

#include <vector>
#include <mutex>
#include <cstdint>

// Thread-safe buffer pool for file I/O operations.
// Reuses std::vector<uint8_t> allocations to eliminate repeated malloc/free
// during pack file reads. Best-fit allocation strategy.
// Ported from m2dev-client-src-main.

class CBufferPool
{
public:
	CBufferPool();
	~CBufferPool();

	// Get buffer with minimum capacity (returned empty but with reserved capacity)
	std::vector<uint8_t> Acquire(size_t minSize);

	// Return buffer to pool for reuse
	void Release(std::vector<uint8_t>&& buffer);

	// Get statistics
	size_t GetPoolSize() const;
	size_t GetTotalAllocated() const;
	size_t GetTotalMemoryPooled() const;

	// Clear all pooled buffers
	void Clear();

private:
	struct TPooledBuffer
	{
		std::vector<uint8_t> buffer;
		size_t capacity;

		TPooledBuffer(std::vector<uint8_t>&& buf)
			: buffer(std::move(buf))
			, capacity(buffer.capacity())
		{
		}
	};

	std::vector<TPooledBuffer> m_pool;
	mutable std::mutex m_mutex;
	size_t m_totalAllocated;

	static const size_t MAX_POOL_SIZE = 64;       // Max buffers in pool
	static const size_t MAX_BUFFER_SIZE = 64 * 1024 * 1024; // 64MB max per buffer
};

#endif // __INC_ETERLIB_BUFFERPOOL_H__
