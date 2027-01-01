/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "video/quicktime/legacy/data_handler.h"

#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

enum {
	kBlocksPerCache = 32,
	kReservationsPerCache = 32
};

// The memory of a new cache. The original does not clear it: the end of a block that reaches past
// the end of the file keeps whatever the heap held there, which is not defined, so it is zero here.
const byte kFresh = 0;

} // End of anonymous namespace

DataHandlerSettings::DataHandlerSettings() : maxOpenFiles(64), maxReaders(64), maxCacheBytes(128 << 10), disk(300, 35, 16), network(250, 40, 16),
		cdrom(328, 200, 8), floppy(9, 250, 2) {
}

struct DataReader::CacheBlock {
	CacheBlock *next;    // The blocks by offset in the file.
	CacheBlock *mruNext; // The blocks by use, the most recent first.
	int32 offset;
	int32 remaining;     // The bytes that no read has used yet.
	int32 state;         // 1: read for a caller, 2: read ahead, 4: read ahead by a caller that asked for no data.
	byte *data;          // The block inside the memory of the cache; 0 while the slot is unused.
	int32 bytesRead;     // What the read that filled the block answered.
	uint32 lastAccess;

	CacheBlock() : next(nullptr), mruNext(nullptr), offset(0), remaining(0), state(0), data(nullptr), bytesRead(0), lastAccess(0) {}
};

// A range that a playing movie wants in the cache by a time.
struct DataReader::Reservation {
	Reservation *next;
	int32 offset;
	uint32 due;
	bool used;

	Reservation() : next(nullptr), offset(0), due(0), used(false) {}
};

struct DataReader::Cache {
	DataReader *owner;
	DataReader *previousOwner; // The reader that lost the cache to the owner.
	Common::Array<byte> memory;
	int32 resizedBytes;        // The size that a change of the data rate gave the memory; 0 until then.
	uint32 timeStamp;          // The last use.
	Reservation *reservations; // By time.
	Reservation table[kReservationsPerCache];
	CacheBlock *sorted;
	CacheBlock *mru;
	int32 blockCount;
	CacheBlock blocks[kBlocksPerCache];

	Cache() : owner(nullptr), previousOwner(nullptr), resizedBytes(0), timeStamp(0), reservations(nullptr), sorted(nullptr), mru(nullptr), blockCount(0) {}
};

// What is known of a file, shared by the readers that opened the same name.
struct DataReader::FileRecord {
	Common::String name;
	DriveKind drive;
	int32 refCount;
	int32 fileSize;
	int32 position;     // Where the device is after the last read.
	uint32 lastRead;    // The time of the last read, 0 after one that failed (2.01 and 2.12).
	int32 transferRate; // Bytes per second.
	int32 seekTime;     // Milliseconds.
	uint32 blockTime;   // Milliseconds to transfer one block.
	int32 blockSize;
	int32 cacheSize;    // The bytes that a read may take from the cache.

	FileRecord() : drive(kDriveDisk), refCount(0), fileSize(0), position(0), lastRead(0), transferRate(0), seekTime(0), blockTime(0), blockSize(0),
			cacheSize(0) {}
};

DataReader::DataReader(DataHandlerPool &pool, FileRecord *file, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base, int32 id,
		bool serving)
		: _pool(pool), _file(file), _stream(stream), _dispose(dispose), _base(base), _position(0), _lastPosition(0), _cache(nullptr), _id(id),
		_serving(serving), _open(true) {
}

DataReader::~DataReader() {
	if (_dispose == DisposeAfterUse::YES)
		delete _stream;
}

int32 DataReader::size() const {
	return _file->fileSize;
}

DriveKind DataReader::drive() const {
	return _file->drive;
}

int32 DataReader::blockSize() const {
	return _file->blockSize;
}

int32 DataReader::cacheBlocks() const {
	return _cache ? _cache->blockCount : 0;
}

const byte *DataReader::cachedBlock(int32 offset) const {
	if (!_cache)
		return nullptr;

	for (const CacheBlock *block = _cache->sorted; block; block = block->next) {
		if (block->offset == offset)
			return block->data;
	}

	return nullptr;
}

void DataReader::state(State &out) const {
	out = State();
	out.position = _position;
	out.lastPosition = _lastPosition;
	out.devicePosition = _file->position;
	out.fileSize = _file->fileSize;
	out.blockSize = _file->blockSize;
	out.transferRate = _file->transferRate;
	out.seekTime = _file->seekTime;
	out.cacheSize = _file->cacheSize;
	out.drive = _file->drive;
	if (!_cache)
		return;

	out.hasCache = true;
	out.blockCount = _cache->blockCount;
	for (const CacheBlock *block = _cache->sorted; block; block = block->next)
		out.sorted.push_back(block->offset);

	for (const CacheBlock *block = _cache->mru; block; block = block->mruNext)
		out.use.push_back(block->offset);

	for (const Reservation *reservation = _cache->reservations; reservation; reservation = reservation->next) {
		out.reservedOffsets.push_back(reservation->offset);
		out.reservedTimes.push_back(reservation->due);
	}
}

// The list of blocks in the order of use: a block that is read moves to the head.
void DataReader::moveToUseHead(int32 offset, CacheBlock *block) {
	const int32 size = _file->blockSize;
	CacheBlock *used = _cache->mru;
	CacheBlock *previous = nullptr;

	while (used) {
		if (used->offset <= offset && used->offset + size > offset)
			break;

		previous = used;
		used = used->mruNext;
	}

	const bool later = _pool._version >= QuickTime::kVersion2_01;
	if (used) {
		if (later)
			used->lastAccess = _pool.now();

		if (previous) {
			previous->mruNext = used->mruNext;
			used->mruNext = _cache->mru;
			_cache->mru = used;
		}
	} else if (later && block) {
		// 1.1 puts a new block in the list when it takes the slot
		block->lastAccess = _pool.now();
		block->mruNext = _cache->mru;
		_cache->mru = block;
	}
}

// A block goes after those whose offset is not greater.
void DataReader::insertSorted(CacheBlock *block) {
	CacheBlock *previous = nullptr;
	CacheBlock *following = _cache->sorted;
	if (!following) {
		_cache->sorted = block;
		block->next = nullptr;
		return;
	}

	while (following && following->offset <= block->offset) {
		previous = following;
		following = following->next;
	}

	block->next = following;
	if (previous)
		previous->next = block;
	else
		_cache->sorted = block;
}

void DataReader::removeSorted(CacheBlock *block) {
	if (!block)
		return;

	CacheBlock *entry = _cache->sorted;
	if (block == entry) {
		_cache->sorted = block->next;
		return;
	}

	while (entry && entry->next != block)
		entry = entry->next;

	if (entry)
		entry->next = block->next;
}

// The number of whole blocks that lie between the device and the offset when it is cheaper to read
// through them than to seek: the offset is at least one block ahead, at most one second of
// transfer, and the transfer takes no more than twice the seek time.
int32 DataReader::readAheadBlocks(int32 offset) const {
	const FileRecord &file = *_file;
	const int32 distance = offset - file.position;
	if (file.position >= offset)
		return 0;

	if (distance < file.blockSize)
		return 0;

	if (distance > file.transferRate)
		return 0;

	if ((int32)((uint32)distance * 1000u) / file.transferRate > 2 * file.seekTime)
		return 0;

	return distance / file.blockSize;
}

int32 DataReader::uncachedRead(byte *buffer, int32 offset, int32 count) {
	FileRecord &file = *_file;
	int32 got = 0;

	// A position past the end reads nothing and leaves the device there
	if (offset >= 0 && (int64)offset < _stream->size() && _stream->seek(offset))
		got = (int32)_stream->read(buffer, (uint32)count);

	if (got == count) {
		file.position = offset + count;
		file.lastRead = _pool.now();
	} else {
		file.position = offset + got;
		file.lastRead = 0;
	}

	if (_pool._version == QuickTime::kVersion1_1 && _pool._reservedCaches != 0 && _cache)
		removeReservation(offset);

	return got;
}

// 0 when no block holds the first byte, 1 when the cache holds a part (the blocks that follow
// without a gap), 2 when it holds all of the request.
int16 DataReader::checkCoverage(int32 offset, int32 size, byte *&data, int32 &available, CacheBlock *&first) {
	const int32 blockSize = _file->blockSize;
	int16 result = 0;
	data = nullptr;
	available = 0;
	first = nullptr;

	if (!_cache)
		return 0;

	// 1.1 takes a block that ends at the offset as holding it (with no bytes from there on)
	const bool endIncluded = _pool._version == QuickTime::kVersion1_1;

	for (CacheBlock *block = _cache->sorted; block; block = block->next) {
		if (offset < block->offset)
			continue;

		if (endIncluded ? block->offset + blockSize < offset : block->offset + blockSize <= offset)
			continue;

		available = blockSize - offset + block->offset;
		data = block->data + (offset - block->offset);
		first = block;

		if (available >= size) {
			result = 2;
			break;
		}

		result = 1;
		size -= available;
		offset += available;

		for (block = block->next; block; block = block->next) {
			if (block->offset != offset)
				break;

			if (blockSize >= size) {
				result = 2;
				break;
			}

			size -= blockSize;
			offset += blockSize;
		}

		break;
	}

	if (result == 0) {
		data = nullptr;
		available = 0;
	}

	return result;
}

// The first block gives all it has, then the blocks that follow in the sorted list and start at the
// next offset give up to one block each.
int32 DataReader::copyFromBlocks(byte *buffer, int32 offset, int32 size, byte *data, int32 available, CacheBlock *first) {
	if (size == 1) {
		*buffer = *data;
		first->remaining -= size;
		_position++;
		moveToUseHead(offset, first);
		return size;
	}

	if (!_cache)
		return 0;

	if (available >= size) {
		if (first->bytesRead < 0)
			return first->bytesRead;

		memcpy(buffer, data, (size_t)size);
		first->remaining -= size;
		_position += size;
		moveToUseHead(offset, first);
		return size;
	}

	if (first->bytesRead < 0)
		return first->bytesRead;

	int32 copied = available;
	memcpy(buffer, data, (size_t)available);
	first->remaining -= available;
	moveToUseHead(offset, first);

	byte *destination = buffer + available;
	int32 remaining = size - available;
	int32 next = offset + available;
	const int32 blockSize = _file->blockSize;

	for (CacheBlock *block = _cache->sorted; block && remaining > 0; block = block->next) {
		if (block->offset != next)
			continue;

		const int32 chunk = MIN(remaining, blockSize);
		if (block->bytesRead < 0)
			return block->bytesRead;

		memcpy(destination, block->data, (size_t)chunk);
		block->remaining -= chunk;
		moveToUseHead(next, block);
		copied += chunk;
		destination += chunk;
		remaining -= chunk;
		next += chunk;
	}

	_position += copied;
	return copied;
}

// Read through the cache. A request without a buffer only fills the cache: it answers 0 when the
// block is in it already and 1 when it was read. A block that is not there takes a free slot or
// else the one that was used least recently. A request that lies ahead of the device reads the
// blocks from the device on without copying them, one per round, until the count is used up.
int32 DataReader::cachedRead(byte *buffer, int32 offset, int32 count) {
	FileRecord &file = *_file;
	const bool later = _pool._version >= QuickTime::kVersion2_01;
	const int32 blockSize = file.blockSize;
	int32 totalCopied = 0;
	int32 ahead = 0;

	if (!_cache) {
		if (later && buffer && count != 0)
			return uncachedRead(buffer, offset, count);

		return -1;
	}

	if (buffer)
		ahead = readAheadBlocks(offset);

	while (count > 0) {
		const int32 blockOffset = ahead != 0 ? file.position : offset - offset % blockSize;

		bool found = false;
		for (CacheBlock *block = _cache->sorted; block; block = block->next) {
			if (block->offset != blockOffset)
				continue;

			if (!buffer)
				return 0;

			found = true;
			if (ahead != 0) {
				block->bytesRead = uncachedRead(block->data, blockOffset, blockSize);
				moveToUseHead(blockOffset, block);
				--ahead;
				block->state = 1;
				break;
			}

			if (later && block->bytesRead < 0)
				return block->bytesRead;

			const int32 chunk = MIN(blockOffset - offset + blockSize, count);
			memcpy(buffer, block->data + (offset - blockOffset), (size_t)chunk);
			moveToUseHead(blockOffset, block);
			totalCopied += chunk;
			buffer += chunk;
			count -= chunk;
			offset += chunk;
			block->remaining -= chunk;
		}

		if (found)
			continue;

		int32 slot = 0;
		while (slot < _cache->blockCount && _cache->blocks[slot].data)
			slot++;

		CacheBlock *block;
		if (slot == _cache->blockCount) {
			// every slot is taken: the block that was used last gives its place
			block = _cache->mru;
			while (block->mruNext)
				block = block->mruNext;

			removeSorted(block);
		} else {
			block = &_cache->blocks[slot];
			block->data = _cache->memory.data() + (int32)slot * blockSize;
			block->mruNext = _cache->mru;
			_cache->mru = block;
		}

		block->bytesRead = uncachedRead(block->data, blockOffset, blockSize);
		block->offset = blockOffset;
		block->remaining = blockSize;
		if (later) {
			insertSorted(block);
			moveToUseHead(blockOffset, block);
		} else {
			moveToUseHead(blockOffset, block);
			insertSorted(block);
		}

		if (!buffer)
			return 1;

		if (ahead != 0) {
			block->state = 4;
			--ahead;
			continue;
		}

		const int32 chunk = MIN(blockOffset - offset + blockSize, count);
		if (later && block->bytesRead < 0)
			return block->bytesRead;

		memcpy(buffer, block->data + (offset - blockOffset), (size_t)chunk);
		block->remaining -= chunk;
		block->state = 1;
		totalCopied += chunk;
		buffer += chunk;
		count -= chunk;
		offset += chunk;
	}

	_position += totalCopied;
	return totalCopied;
}

// A request that does not fit in the cache is copied from the part that is covered, read through
// the cache up to the next block boundary, the whole blocks of the middle are read straight into
// the buffer, and the tail goes through the cache.
int32 DataReader::readThroughCache1(byte *buffer, int32 offset, int32 count) {
	FileRecord &file = *_file;
	byte *covered = nullptr;
	int32 coveredBytes = 0;
	CacheBlock *first = nullptr;

	if (file.cacheSize >= count) {
		int32 result = 0;
		const int16 coverage = checkCoverage(offset, count, covered, coveredBytes, first);
		if (coverage == 0) {
			result = cachedRead(buffer, offset, count);
		} else if (coverage == 1) {
			const int32 copied = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
			result = copied + cachedRead(buffer + copied, offset + copied, count - copied);
		} else if (coverage == 2) {
			result = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		}

		_cache->timeStamp = _pool.now();
		return result;
	}

	int32 remaining = count;
	int32 copiedFromCache = 0;
	int32 cachedHead = 0;
	int32 uncachedBody = 0;
	const int16 coverage = checkCoverage(offset, count, covered, coveredBytes, first);

	if (coverage == 2) {
		const int32 result = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		_cache->timeStamp = _pool.now();
		return result;
	}

	if (coverage == 1) {
		copiedFromCache = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		buffer += copiedFromCache;
		offset += copiedFromCache;
		remaining -= copiedFromCache;
	}

	if (copiedFromCache == 0) {
		const int32 head = file.blockSize - offset % file.blockSize;
		cachedHead = cachedRead(buffer, offset, head);
		buffer += cachedHead;
		offset += cachedHead;
		remaining -= cachedHead;
	}

	if (file.blockSize < remaining) {
		uncachedBody = uncachedRead(buffer, offset, remaining - remaining % file.blockSize);
		buffer += uncachedBody;
		offset += uncachedBody;
		remaining -= uncachedBody;
	}

	const int32 tail = cachedRead(buffer, offset, remaining);
	_cache->timeStamp = _pool.now();
	return tail + uncachedBody + cachedHead + copiedFromCache;
}

// The read of 2.01 and 2.12, the selector that reads data: the same plan as above with the offset
// checked first and a failed read answered with the code of the error.
int32 DataReader::directRead(byte *buffer, int32 offset, int32 count) {
	FileRecord &file = *_file;
	_lastPosition = _position;
	if (file.fileSize < offset)
		return count == 0 ? 0 : -1;

	if (count < 1)
		return count == 0 ? 0 : -1;

	if (offset >= 0)
		_position = offset;
	else
		offset = _position;

	offset += _base;

	if (!_cache) {
		const int32 got = uncachedRead(buffer, offset, count);
		if (got == -1)
			return kDataHandlerInvalidMedia;

		_position = file.position - _base;
		return got;
	}

	byte *covered = nullptr;
	int32 coveredBytes = 0;
	CacheBlock *first = nullptr;
	int32 result = 0;

	if (file.cacheSize >= count) {
		const int16 coverage = checkCoverage(offset, count, covered, coveredBytes, first);
		if (coverage == 0) {
			result = cachedRead(buffer, offset, count);
		} else if (coverage == 1) {
			const int32 copied = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
			result = copied + cachedRead(buffer + copied, offset + copied, count - copied);
		} else if (coverage == 2) {
			result = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		}

		if (result < 0)
			return result;

		if (_cache)
			_cache->timeStamp = _pool.now();

		return result;
	}

	int32 remaining = count;
	int32 copiedFromCache = 0;
	int32 cachedHead = 0;
	int32 uncachedBody = 0;
	byte *cursor = buffer;
	const int16 coverage = checkCoverage(offset, count, covered, coveredBytes, first);

	if (coverage == 2) {
		result = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		if (result < 0)
			return result;

		if (_cache)
			_cache->timeStamp = _pool.now();

		return result;
	}

	if (coverage == 1) {
		copiedFromCache = copyFromBlocks(buffer, offset, count, covered, coveredBytes, first);
		cursor = buffer + copiedFromCache;
		offset += copiedFromCache;
		remaining = count - copiedFromCache;
	}

	if (copiedFromCache == 0) {
		cachedHead = cachedRead(cursor, offset, file.blockSize - offset % file.blockSize);
		cursor += cachedHead;
		offset += cachedHead;
		remaining -= cachedHead;
	}

	if (remaining > file.blockSize) {
		uncachedBody = uncachedRead(cursor, offset, remaining - remaining % file.blockSize);
		cursor += uncachedBody;
		offset += uncachedBody;
		remaining -= uncachedBody;
	}

	const int32 tail = cachedRead(cursor, offset, remaining);
	result = cachedHead + (uncachedBody + copiedFromCache + tail);
	if (result < 0)
		return result;

	if (_cache)
		_cache->timeStamp = _pool.now();

	return result;
}

int32 DataReader::read(void *buffer, int32 offset, int32 count) {
	if (!_open) {
		_pool.setError(kDataHandlerInvalidMedia);
		return -1;
	}

	if (_pool._version >= QuickTime::kVersion2_01)
		return directRead(static_cast<byte *>(buffer), offset, count);

	FileRecord &file = *_file;
	byte *destination = static_cast<byte *>(buffer);
	_lastPosition = _position;
	if (offset >= 0)
		_position = offset;
	else
		offset = _position;

	offset += _base;
	if (file.fileSize < offset || count < 1)
		return count == 0 ? 0 : -1;

	if (!_cache) {
		const int32 got = uncachedRead(destination, offset, count);
		_position = file.position - _base;
		return got;
	}

	return readThroughCache1(destination, offset, count);
}

int32 DataReader::seek(int32 offset, uint16 origin) {
	int32 position;
	switch (origin) {
	case 0:
		position = offset;
		break;
	case 1:
		position = _position + offset;
		break;
	case 2:
		position = _file->fileSize + offset;
		break;
	default:
		return -1;
	}

	if (position < 0 || _file->fileSize < position)
		return -1;

	_position = position;
	return position;
}

// The reservations of a cache are a list by time; the entries come from a table of 32.
void DataReader::addReservation(int32 offset, uint32 due) {
	Cache &cache = *_cache;
	if (!cache.reservations) {
		Reservation *first = &cache.table[0];
		cache.reservations = first;
		first->next = nullptr;
		first->offset = offset;
		first->due = due;
		first->used = true;
		_pool._reservedCaches++;
		return;
	}

	int32 slot = 0;
	while (slot < kReservationsPerCache && cache.table[slot].used)
		slot++;

	if (slot == kReservationsPerCache)
		return;

	Reservation *entry = &cache.table[slot];
	Reservation *previous = nullptr;
	Reservation *current = cache.reservations;

	while (current) {
		// the same range for a later time: it is wanted earlier now
		if (current->offset == offset && current->due > due) {
			removeReservation(offset);
			addReservation(offset, due);
			return;
		}

		if (current->due > due)
			break;

		previous = current;
		current = current->next;
	}

	entry->next = current;
	entry->offset = offset;
	entry->due = due;
	entry->used = true;

	if (previous)
		previous->next = entry;
	else
		cache.reservations = entry;
}

void DataReader::removeReservation(int32 offset) {
	if (!_cache || !_cache->reservations)
		return;

	Reservation *previous = nullptr;
	Reservation *current = _cache->reservations;
	while (current && current->offset != offset) {
		previous = current;
		current = current->next;
	}

	if (!current)
		return;

	if (previous)
		previous->next = current->next;
	else
		_cache->reservations = current->next;

	if (!_cache->reservations)
		_pool._reservedCaches--;

	current->used = false;
	current->next = nullptr;
}

bool DataReader::cacheControl(int32 offset, int32 byteCount, uint16 leadTime) {
	if (!_cache)
		return false;

	if (byteCount == 0 && leadTime == 0 && _cache->reservations) {
		_pool._reservedCaches--;
		_cache->reservations = nullptr;
		return false;
	}

	FileRecord &file = *_file;
	if (byteCount < 1)
		return false;

	if (file.blockTime > leadTime)
		return false;

	const uint32 readTime = _pool.now();
	offset += _base;

	byte *covered = nullptr;
	int32 coveredBytes = 0;
	CacheBlock *first = nullptr;
	if (checkCoverage(offset, byteCount, covered, coveredBytes, first) != 0) {
		byteCount -= coveredBytes;
		offset += coveredBytes;
	}

	int32 firstBlock = file.position > offset ? offset - offset % file.blockSize : file.position;
	const int32 blockSize = file.blockSize;
	const int32 end = blockSize + byteCount + offset - 1;
	const int16 blocks = (int16)((end - end % blockSize - firstBlock) / blockSize);

	if (blocks < 1 || blocks > kBlocksPerCache)
		return false;

	// one block at a time, at the pace of the lead time and no faster than a block and a half of
	// transfer
	uint32 step = (uint32)leadTime / (uint32)(int32)blocks;
	const uint16 minimum = (uint16)((uint16)(file.blockTime * 3) >> 1);
	if (step < minimum)
		step = minimum;

	uint32 when = readTime + 20;
	for (uint16 remaining = (uint16)blocks; remaining != 0;) {
		--remaining;
		if (remaining == 0 && when - readTime > leadTime)
			break;

		addReservation(firstBlock, when);
		firstBlock += file.blockSize;
		when += step;
	}

	return true;
}

bool DataReader::prefetch(int32 offset, int32 size) {
	if (!_cache)
		return false;

	offset += _base;

	byte *covered = nullptr;
	int32 coveredBytes = 0;
	CacheBlock *first = nullptr;
	if (checkCoverage(offset, size, covered, coveredBytes, first) != 0) {
		size -= coveredBytes;
		offset += coveredBytes;
	}

	const int32 blockSize = _file->blockSize;
	const int32 end = blockSize + size + offset - 1;
	int32 aligned = offset - offset % blockSize;
	const int16 blocks = (int16)((end - end % blockSize - aligned) / blockSize);

	if (blocks > _cache->blockCount)
		return false;

	for (uint16 remaining = (uint16)blocks; remaining != 0;) {
		--remaining;
		cachedRead(nullptr, aligned, blockSize);
		aligned += blockSize;
	}

	return true;
}

// 1.1, nothing else to do: the cache reads one block ahead when the reads of the reader have run
// forward since the last turn and the device is ahead of them by no more than one block.
bool DataReader::taskIdle1() {
	if (!_cache)
		return false;

	FileRecord &file = *_file;
	if (_position > _lastPosition && file.position > _position && file.fileSize != file.position && file.position - _position <= file.blockSize)
		return cachedRead(nullptr, file.position, file.blockSize) > 0;

	_lastPosition = _position;
	return false;
}

// 1.1, something else is playing: the reservation that is due soonest is served when it is due
// within 10 ms (or overdue).
bool DataReader::taskReserved1() {
	const uint32 readTime = _pool.now();
	if (_pool._reservedCaches == 0)
		return false;

	Cache *cache = _pool.firstReservedCache();
	if (!cache)
		return false;

	const uint32 due = cache->reservations->due;
	if (due >= readTime && due - readTime > 10)
		return false;

	DataReader *owner = cache->owner;
	const int32 offset = owner->_cache->reservations->offset;
	FileRecord &file = *owner->_file;
	const int32 blockSize = file.blockSize;

	if (offset < file.position) {
		owner->removeReservation(offset);
		return false;
	}

	if (owner->cachedRead(nullptr, offset, blockSize) == 0)
		owner->removeReservation(offset);

	return true;
}

// 2.01 and 2.12: read the block at the device when the reader has read forward and the device has
// been idle for a block time. The slot is a free one, the one the device is at, a block that
// no read used, or the oldest block when the newest partly used block is much younger.
bool DataReader::prefetchNext2() {
	FileRecord &file = *_file;
	Cache &cache = *_cache;
	uint32 oldestAccess = 0xFFFFFFFFu;
	CacheBlock *target = nullptr;
	int32 bytesRead = 0;
	CacheBlock *oldestBlock = nullptr;
	CacheBlock *newestPartial = nullptr;
	uint32 newestPartialAccess = 0;

	if (_pool.now() - file.lastRead <= file.blockTime)
		return false;

	CacheBlock *block = cache.sorted;
	for (; block; block = block->next) {
		if (block->offset == file.position)
			target = block;

		const int32 remaining = block->remaining;
		if (remaining != 0) {
			if (block->lastAccess < oldestAccess) {
				oldestAccess = block->lastAccess;
				oldestBlock = block;
			}

			if (file.blockSize > remaining && block->lastAccess > newestPartialAccess) {
				newestPartialAccess = block->lastAccess;
				newestPartial = block;
			}
		} else if (!target) {
			target = block;
		}
	}

	if (target) {
		removeSorted(target);
		if (target->offset != file.position) {
			target->offset = file.position;
			target->remaining = file.blockSize;
		}

		bytesRead = uncachedRead(target->data, file.position, file.blockSize);
		target->bytesRead = bytesRead;
		if (bytesRead == -1) {
			target->remaining = 0;
		} else {
			target->state = 2;
			insertSorted(target);
			moveToUseHead(target->offset, target);
		}

		return bytesRead > 0;
	}

	int32 slot = 0;
	while (slot < cache.blockCount && cache.blocks[slot].data)
		slot++;

	if (slot == cache.blockCount) {
		// every slot is taken and no block is at the device: only the oldest block can be given up
		if (oldestBlock && newestPartial) {
			int32 distance = oldestBlock->offset - newestPartial->offset;
			if (distance < 0)
				distance = -distance;

			if (newestPartialAccess > oldestAccess && newestPartialAccess - oldestAccess > 500 && cache.resizedBytes < 2 * distance)
				block = oldestBlock;
		}

		if (block)
			removeSorted(block);
	} else {
		block = &cache.blocks[slot];
		block->data = cache.memory.data() + slot * file.blockSize;
	}

	if (block) {
		block->offset = file.position;
		block->remaining = file.blockSize;
		bytesRead = uncachedRead(block->data, file.position, file.blockSize);
		block->bytesRead = bytesRead;

		if (bytesRead == -1) {
			block->remaining = 0;
		} else {
			block->state = 2;
			insertSorted(block);
			moveToUseHead(block->offset, block);
		}
	}

	return bytesRead > 0;
}

// The turn of 2.01 and 2.12: nothing is read ahead when the reads have not run forward, or the
// device is at or past them, or it has reached the end of the file.
bool DataReader::task2() {
	if (!_cache)
		return false;

	FileRecord &file = *_file;
	const int32 readPosition = _position;

	if (_lastPosition >= readPosition || (file.position > 0 && _base + readPosition > file.position) || file.fileSize == file.position) {
		_lastPosition = readPosition;
		return false;
	}

	return prefetchNext2();
}

bool DataReader::task(bool idle) {
	if (!_open)
		return false;

	if (_pool._version >= QuickTime::kVersion2_01)
		return task2();

	return idle ? taskIdle1() : taskReserved1();
}

void DataReader::flushCache() {
	if (!_open || !_cache)
		return;

	_cache->mru = nullptr;
	_cache->sorted = nullptr;
	_cache->timeStamp = _pool.now();
	for (int32 i = 0; i < kBlocksPerCache; i++)
		_cache->blocks[i] = CacheBlock();
}

void DataReader::setDataRate(int32 dataRate) {
	if (!_open || !_cache)
		return;

	const int32 limit = dataRate > 0x2A800 ? 0x40000 : 0x20000;
	const int32 blockSize = _file->blockSize;
	int32 newSize = (int32)((uint32)blockSize << 5);
	if (newSize >= limit)
		newSize = limit;

	bool same = _cache->blockCount * blockSize == newSize;
	if (_pool._version == QuickTime::kVersion2_01) {
		// the product of the two words is compared with the new size, whose high word must be 0
		same = (uint16)((uint16)blockSize * (uint16)_cache->blockCount) == (uint16)newSize && (newSize >> 16) == 0;
	}

	if (same)
		return;

	_cache->memory.clear();
	_cache->memory.resize((uint)newSize);
	memset(_cache->memory.data(), kFresh, (size_t)newSize);
	_cache->resizedBytes = newSize;
	_cache->blockCount = newSize / blockSize;
	_cache->mru = nullptr;
	_cache->sorted = nullptr;
	_cache->timeStamp = _pool.now();
	for (int32 i = 0; i < kBlocksPerCache; i++)
		_cache->blocks[i] = CacheBlock();
}

DataHandlerPool::DataHandlerPool(QuickTime::Version version, QuickTime::Clock &clock, const DataHandlerSettings &settings)
		: _version(version), _clock(clock), _settings(settings), _busyCaches(0), _reservedCaches(0), _error(0) {
	for (int32 i = 0; i < kMaxCaches; i++)
		_caches[i] = nullptr;
}

DataHandlerPool::~DataHandlerPool() {
	while (!_readers.empty())
		close(_readers.back());
}

int32 DataHandlerPool::word(int32 value) const {
	return _version < QuickTime::kVersion2_12 ? (int32)(uint16)value : value;
}

// The speed of the device and the size of its blocks come from the configuration, by kind of
// drive. The cache that a read may use is thirty blocks, at most the cache limit, less two blocks.
void DataHandlerPool::describeFile(FileRecord &file, DriveKind drive) const {
	const DriveSettings *settings = &_settings.disk;
	switch (drive) {
	case kDriveNetwork:
		settings = &_settings.network;
		break;
	case kDriveCdrom:
		settings = &_settings.cdrom;
		break;
	case kDriveFloppy:
		settings = &_settings.floppy;
		break;
	default:
		break;
	}

	file.drive = drive;
	file.transferRate = (int32)(settings->transferRate << 10);
	file.seekTime = (int32)settings->seekTime;
	file.blockSize = word((int32)(settings->blockSize << 10));

	int32 window = (int32)((uint32)file.blockSize * 30u);
	if (window > _settings.maxCacheBytes)
		window = _settings.maxCacheBytes;

	// the two blocks are a 16 bit number in the releases before 2.12
	const int32 twoBlocks = _version < QuickTime::kVersion2_12 ? (int32)(uint16)(file.blockSize << 1) : 2 * file.blockSize;
	file.cacheSize = window - twoBlocks;
	if (file.transferRate == 0)
		file.transferRate = 15000;

	file.blockTime = (uint32)word((int32)((uint32)file.blockSize * 1000u) / file.transferRate);
}

DataReader::FileRecord *DataHandlerPool::findFile(const Common::String &name) const {
	for (uint i = 0; i < _files.size(); i++) {
		if (_files[i]->name == name)
			return _files[i];
	}

	return nullptr;
}

DataReader::FileRecord *DataHandlerPool::makeFile(const Common::String &name, Common::SeekableReadStream *stream, DriveKind drive, int32 base) {
	FileRecord *file = new FileRecord();
	file->name = name;
	file->position = 0;
	file->fileSize = (int32)MIN<int64>(stream->size(), 0x7FFFFFFF);
	file->refCount = 0;

	// 1.1 gives the size of a file that the application opened from the base of the movie on
	if (_version == QuickTime::kVersion1_1 && base != 0)
		file->fileSize -= base;

	describeFile(*file, drive);
	_files.push_back(file);
	return file;
}

DataReader *DataHandlerPool::makeReader(FileRecord *file, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base, bool byName) {
	// the reader takes the lowest number that no open reader has
	int32 id = 0;
	for (bool taken = true; taken;) {
		taken = false;
		for (uint i = 0; i < _readers.size() && !taken; i++)
			taken = _readers[i]->_id == id;

		if (taken)
			id++;
	}

	// 1.1 notes the task that opened a file by name; the readers of a file of the application have
	// none, so that the reservations of their caches are never served
	DataReader *reader = new DataReader(*this, file, stream, dispose, base, id, byName);
	file->refCount++;
	_readers.push_back(reader);
	reader->_cache = acquireCache(reader);
	return reader;
}

DataReader *DataHandlerPool::openFile(const Common::String &name, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, DriveKind drive) {
	if ((int32)_files.size() == _settings.maxOpenFiles || (int32)_readers.size() == _settings.maxReaders) {
		_error = kDataHandlerInvalidMedia;
		return nullptr;
	}

	FileRecord *file = findFile(name);
	if (!file)
		file = makeFile(name, stream, drive, 0);

	return makeReader(file, stream, dispose, 0, true);
}

DataReader *DataHandlerPool::openStream(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base, DriveKind drive) {
	if ((int32)_files.size() == _settings.maxOpenFiles || (int32)_readers.size() == _settings.maxReaders) {
		_error = kDataHandlerInvalidMedia;
		return nullptr;
	}

	// 2.12 names such a file "X:\HFILE", which it takes for a file on a CD-ROM; 2.01 and 2.12 read
	// the movie from the start of the file (their loader adds the place of the movie to its
	// offsets)
	if (_version >= QuickTime::kVersion2_12)
		drive = kDriveCdrom;

	if (_version >= QuickTime::kVersion2_01)
		base = 0;

	FileRecord *file = makeFile(Common::String(), stream, drive, base);
	return makeReader(file, stream, dispose, base, false);
}

// Eight caches at most. When all are taken, the one that was used least recently is given to the
// new reader, but only when it has been idle for two seconds (2.01, 2.12) or 131 seconds (1.1).
DataReader::Cache *DataHandlerPool::acquireCache(DataReader *reader) {
	Cache *cache = nullptr;
	int32 slot = 0;

	if (_busyCaches == kMaxCaches) {
		uint32 oldestTime = 0xFFFFFFFFu;
		for (int32 i = 0; i < kMaxCaches; i++) {
			if (_caches[i]->timeStamp < oldestTime) {
				cache = _caches[i];
				oldestTime = cache->timeStamp;
			}
		}

		const uint32 idle = now() - oldestTime;
		if (_version == QuickTime::kVersion1_1 ? (idle >> 16) < 2 : idle < 2000)
			return nullptr;

		if (cache->reservations) {
			_reservedCaches--;
			cache->reservations = nullptr;
		}

		cache->owner->_cache = nullptr;
		cache->previousOwner = cache->owner;
		cache->memory.clear();

		while (slot < kMaxCaches && _caches[slot] != cache)
			slot++;

		_caches[slot] = nullptr;
		_busyCaches--;
	} else {
		while (slot < kMaxCaches && _caches[slot])
			slot++;

		cache = new Cache();
	}

	cache->owner = reader;
	int32 bytes = (int32)((uint32)reader->_file->blockSize << 5);
	if (bytes > _settings.maxCacheBytes)
		bytes = _settings.maxCacheBytes;

	cache->memory.resize((uint)bytes);
	memset(cache->memory.data(), kFresh, (size_t)bytes);

	_caches[slot] = cache;
	cache->blockCount = bytes / reader->_file->blockSize;
	cache->sorted = nullptr;
	cache->mru = nullptr;
	cache->timeStamp = now();
	for (int32 i = 0; i < kBlocksPerCache; i++)
		cache->blocks[i] = DataReader::CacheBlock();

	for (int32 i = 0; i < kReservationsPerCache; i++)
		cache->table[i] = DataReader::Reservation();

	_busyCaches++;
	return cache;
}

// The reader that lost its cache to the one that goes gets another one.
void DataHandlerPool::freeCache(Cache *cache) {
	DataReader *previousOwner = cache->previousOwner;
	if (cache->reservations) {
		_reservedCaches--;
		cache->reservations = nullptr;
	}

	for (int32 i = 0; i < kMaxCaches; i++) {
		if (_caches[i] == cache)
			_caches[i] = nullptr;
	}

	_busyCaches--;
	delete cache;

	if (previousOwner && previousOwner->_open && !previousOwner->_cache)
		previousOwner->_cache = acquireCache(previousOwner);
}

DataReader::Cache *DataHandlerPool::firstReservedCache() const {
	Cache *result = nullptr;
	uint32 soonest = 0xFFFFFFFFu;

	for (int32 i = 0; i < kMaxCaches; i++) {
		Cache *cache = _caches[i];
		if (!cache || !cache->reservations || !cache->owner->_serving)
			continue;

		if (cache->reservations->due < soonest) {
			soonest = cache->reservations->due;
			result = cache;
		}
	}

	return result;
}

void DataHandlerPool::close(DataReader *reader) {
	if (!reader || !reader->_open) {
		_error = kDataHandlerInvalidMedia;
		return;
	}

	FileRecord *file = reader->_file;
	reader->_open = false;

	// 2.01 and 2.12 send the device back to the start for the file that is left
	if (_version >= QuickTime::kVersion2_01)
		file->position = 0;

	if (--file->refCount == 0) {
		for (uint i = 0; i < _files.size(); i++) {
			if (_files[i] == file) {
				_files.remove_at(i);
				break;
			}
		}

		delete file;
	}

	if (reader->_cache) {
		Cache *cache = reader->_cache;
		reader->_cache = nullptr;
		freeCache(cache);
	}

	for (int32 i = 0; i < kMaxCaches; i++) {
		if (_caches[i] && _caches[i]->previousOwner == reader)
			_caches[i]->previousOwner = nullptr;
	}

	for (uint i = 0; i < _readers.size(); i++) {
		if (_readers[i] == reader) {
			_readers.remove_at(i);
			break;
		}
	}

	delete reader;
}

void DataHandlerPool::task() {
	if (_version < QuickTime::kVersion2_01)
		return;

	// the readers are given their turn in the order they were opened
	for (uint i = 0; i < _readers.size(); i++)
		_readers[i]->task(false);
}

} // End of namespace QuickTimeLegacy
