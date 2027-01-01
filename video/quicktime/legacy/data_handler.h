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

#ifndef VIDEO_QUICKTIME_LEGACY_DATA_HANDLER_H
#define VIDEO_QUICKTIME_LEGACY_DATA_HANDLER_H

#include "common/array.h"
#include "common/stream.h"
#include "common/str.h"

#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

class DataHandlerPool;

/**
 * The kinds of device that a data handler tells apart.
 *
 * The kind decides the transfer rate, the seek time and the block size that
 * the cache works with.
 */
enum DriveKind {
	kDriveDisk,
	kDriveNetwork,
	kDriveCdrom,
	kDriveFloppy
};

/**
 * What the configuration says about one kind of drive.
 */
struct DriveSettings {
	uint32 transferRate; // KB per second.
	uint32 seekTime;     // Milliseconds.
	uint32 blockSize;    // KB.

	DriveSettings() : transferRate(0), seekTime(0), blockSize(0) {}
	DriveSettings(uint32 rate, uint32 seek, uint32 block) : transferRate(rate), seekTime(seek), blockSize(block) {}
};

/**
 * The limits and the drive settings of the data handler, with the defaults of the
 * original configuration file.
 */
struct DataHandlerSettings {
	int32 maxOpenFiles;
	int32 maxReaders;
	int32 maxCacheBytes;
	DriveSettings disk;
	DriveSettings network;
	DriveSettings cdrom;
	DriveSettings floppy;

	DataHandlerSettings();
};

/**
 * The answer of a read that failed, as the original reports it to the application.
 */
enum {
	kDataHandlerInvalidMedia = -2008
};

/**
 * A reader of a file for the data handler of QuickTime 1.1, 2.01 and 2.12.
 *
 * Every read goes through a cache of blocks of the file; a reader that reads
 * forward has the block that follows read ahead by task(). The reader works
 * on a stream that the host gave it, and shares what it knows about the file
 * (its size, where the device is, its speed) with the other readers of the
 * same name.
 *
 * Offsets and sizes are 32 bit numbers, as in the original.
 */
class DataReader {
public:
	~DataReader();

	/**
	 * Read bytes.
	 *
	 * @param buffer  Receives the bytes.
	 * @param offset  The first byte, relative to the base of the reader; a negative
	 *                offset reads at the position that follows the last read.
	 * @param count   How many bytes to read.
	 * @return the number of bytes, 0 for a request of 0 bytes, -1 for an offset past
	 *         the end of the file or a request of less than 0 bytes
	 */
	int32 read(void *buffer, int32 offset, int32 count);

	/**
	 * Move the position that a read without an offset starts at (1.1 only).
	 *
	 * @param origin  0: from the start, 1: from the position, 2: from the end.
	 * @return the new position, or -1 for another origin or a place outside the file
	 */
	int32 seek(int32 offset, uint16 origin);

	/** The size of the file less the base of the reader. */
	int32 size() const;

	/**
	 * Tell the cache that the data of the range will be wanted within a number of
	 * milliseconds (1.1). A request with no bytes and no milliseconds cancels what was
	 * told before.
	 *
	 * @return whether the cache will read it ahead
	 */
	bool cacheControl(int32 offset, int32 byteCount, uint16 leadTime);

	/**
	 * Read the blocks of a range into the cache now (1.1).
	 *
	 * @return whether the cache holds the range
	 */
	bool prefetch(int32 offset, int32 size);

	/**
	 * Give the data handler a turn: the cache of the reader reads ahead one block when
	 * the reads of the movie run forward.
	 *
	 * 1.1 asks for the turn at every task of the movie and does not update the sound of
	 * the task when the answer is true; 2.01 and 2.12 give the turn to every reader of
	 * the pool.
	 *
	 * @param idle  Whether nothing else is playing (1.1).
	 * @return whether the turn read a block
	 */
	bool task(bool idle);

	/** Forget the blocks of the cache (the preroll of 2.01 and 2.12). */
	void flushCache();

	/**
	 * Tell the reader the data rate of the movie (2.01 and 2.12): the cache is made as
	 * large as the rate wants it.
	 */
	void setDataRate(int32 dataRate);

	/**
	 * The time in milliseconds that the reads should be started ahead of their use by
	 * (2.01 and 2.12).
	 */
	int32 optimalBlockSize() const { return 500; }

	/**
	 * The number of the reader in the table of the pool: the lowest that no
	 * open reader has.
	 */
	int32 id() const { return _id; }
	/** The device kind of the file. */
	DriveKind drive() const;
	/** The block size of the cache in bytes. */
	int32 blockSize() const;
	/** How many blocks the cache holds, 0 when the reader has none. */
	int32 cacheBlocks() const;

	/**
	 * The bytes of the block at an offset of the file when the cache holds it,
	 * else 0.
	 */
	const byte *cachedBlock(int32 offset) const;

	/**
	 * What the reader and its cache hold, for the tests: the places in the file and the
	 * order of the blocks.
	 */
	struct State {
		int32 position;               // Where a read without an offset starts.
		int32 lastPosition;           // The position before the last read.
		int32 devicePosition;         // Where the device is after the last read.
		bool hasCache;
		int32 blockCount;
		Common::Array<int32> sorted;  // The offsets of the blocks, by offset.
		Common::Array<int32> use;     // The offsets of the blocks, the most recently used first.
		Common::Array<int32> reservedOffsets;
		Common::Array<uint32> reservedTimes;
		int32 fileSize;
		int32 blockSize;
		int32 transferRate;
		int32 seekTime;
		int32 cacheSize;
		DriveKind drive;

		State() : position(0), lastPosition(0), devicePosition(0), hasCache(false), blockCount(0), fileSize(0), blockSize(0), transferRate(0),
				seekTime(0), cacheSize(0), drive(kDriveDisk) {}
	};
	void state(State &state) const;

private:
	friend class DataHandlerPool;

	struct FileRecord;
	struct CacheBlock;
	struct Reservation;
	struct Cache;

	DataReader(DataHandlerPool &pool, FileRecord *file, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base, int32 id,
			bool serving);

	// The reads of the cache
	int32 uncachedRead(byte *buffer, int32 offset, int32 count);
	int16 checkCoverage(int32 offset, int32 size, byte *&data, int32 &available, CacheBlock *&first);
	int32 copyFromBlocks(byte *buffer, int32 offset, int32 size, byte *data, int32 available, CacheBlock *first);
	int32 cachedRead(byte *buffer, int32 offset, int32 count);
	int32 readAheadBlocks(int32 offset) const;
	int32 directRead(byte *buffer, int32 offset, int32 count);
	int32 readThroughCache1(byte *buffer, int32 offset, int32 count);

	// The block lists of the cache
	void moveToUseHead(int32 offset, CacheBlock *block);
	void insertSorted(CacheBlock *block);
	void removeSorted(CacheBlock *block);

	// The turns
	bool taskIdle1();
	bool taskReserved1();
	bool prefetchNext2();
	bool task2();

	// The reservations of the cache (1.1)
	void addReservation(int32 offset, uint32 time);
	void removeReservation(int32 offset);

	DataHandlerPool &_pool;
	FileRecord *_file;
	Common::SeekableReadStream *_stream;
	DisposeAfterUse::Flag _dispose;
	int32 _base;          // Added to every offset: where the movie starts in the file.
	int32 _position;      // Where a read without an offset starts.
	int32 _lastPosition;  // The position before the last read.
	Cache *_cache;        // 0 when the reader has none.
	int32 _id;
	bool _serving;        // 1.1: the reservations of its cache are served by the turns (only for a file that it opened by name).
	bool _open;
};

/**
 * The data handler of a runtime: the readers that are open, the files they share and
 * the caches.
 *
 * The pool is the shared state of the data handler of the original: its table of
 * readers, its list of open files and its eight caches. A cache that nobody has used for
 * two seconds (131 seconds in 1.1) goes to the next reader that wants one when all eight
 * are taken.
 */
class DataHandlerPool {
public:
	/**
	 * @param version   The release whose data handler this is.
	 * @param clock     The clock that the reads are timed with; it must outlive the pool.
	 * @param settings  The limits and the drive settings.
	 */
	DataHandlerPool(QuickTime::Version version, QuickTime::Clock &clock, const DataHandlerSettings &settings);
	~DataHandlerPool();

	/**
	 * Open a reader on a file by its name, the entry for a file that the data handler opens
	 * itself. Readers of the same name share what is known of the file.
	 *
	 * @param name     The name of the file.
	 * @param stream   The file.
	 * @param dispose  Whether the reader deletes the stream when it is closed.
	 * @param drive    The device that the file lies on.
	 * @return the reader, 0 when the pool is full
	 */
	DataReader *openFile(const Common::String &name, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, DriveKind drive = kDriveDisk);

	/**
	 * Open a reader on a file that the application opened, the entry for a movie that the
	 * application gives to QuickTime as a file and a place in it.
	 *
	 * Every such reader has a file record of its own. 2.12 takes the device of such a file
	 * for a CD-ROM drive whatever it is.
	 *
	 * @param stream   The file.
	 * @param dispose  Whether the reader deletes the stream when it is closed.
	 * @param base     Where the movie starts in the file.
	 * @param drive    The device that the file lies on.
	 * @return the reader, 0 when the pool is full
	 */
	DataReader *openStream(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base = 0, DriveKind drive = kDriveDisk);

	/** Close a reader; the file goes when its last reader does. */
	void close(DataReader *reader);

	/**
	 * Give every reader of the pool a turn (2.01 and 2.12 at every task of a movie).
	 */
	void task();

	/** The release of the data handler. */
	QuickTime::Version version() const { return _version; }
	/** The clock in milliseconds. */
	uint32 now() { return _clock.millis(); }
	const DataHandlerSettings &settings() const { return _settings; }

	/**
	 * The last error: kDataHandlerInvalidMedia after a call that failed, 0
	 * before.
	 */
	int32 error() const { return _error; }
	void setError(int32 error) { _error = error; }

	int32 readerCount() const { return (int32)_readers.size(); }
	int32 fileCount() const { return (int32)_files.size(); }
	int32 cacheCount() const { return _busyCaches; }

private:
	friend class DataReader;

	typedef DataReader::FileRecord FileRecord;
	typedef DataReader::Cache Cache;
	enum {
		kMaxCaches = 8
	};

	DataReader *makeReader(FileRecord *file, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose, int32 base, bool byName);
	FileRecord *findFile(const Common::String &name) const;
	FileRecord *makeFile(const Common::String &name, Common::SeekableReadStream *stream, DriveKind drive, int32 base);
	void describeFile(FileRecord &file, DriveKind drive) const;

	Cache *acquireCache(DataReader *reader);
	void freeCache(Cache *cache);
	Cache *firstReservedCache() const;

	int32 word(int32 value) const;

	QuickTime::Version _version;
	QuickTime::Clock &_clock;
	DataHandlerSettings _settings;
	Common::Array<DataReader *> _readers;
	Common::Array<FileRecord *> _files;
	Cache *_caches[kMaxCaches];
	int32 _busyCaches;
	int32 _reservedCaches; // The caches that hold reservations (1.1).
	int32 _error;
};

} // End of namespace QuickTimeLegacy

#endif
