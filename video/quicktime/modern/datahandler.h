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

#ifndef VIDEO_QUICKTIME_MODERN_DATAHANDLER_H
#define VIDEO_QUICKTIME_MODERN_DATAHANDLER_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/component.h"
#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

/**
 * The type of the data reference that names a stream the runtime holds: the
 * stream that a movie was opened from. The path of the reference is the
 * number of the stream in the StreamTable.
 */
static const QuickTime::OSType kStreamDataRefType = MKTAG('s', 't', 'r', 'm');

/**
 * The streams that data references of the type kStreamDataRefType name.
 *
 * Runtime::openMovie puts the stream of a movie here so that every track reads
 * it through a data handler component like any other reference. The table
 * owns the streams that it was told to dispose of.
 */
class StreamTable {
public:
	StreamTable();
	~StreamTable();

	/**
	 * Add a stream.
	 *
	 * @param dispose  Whether the table deletes it when the entry goes.
	 * @return the number that names it in a data reference
	 */
	uint32 add(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose);

	/** The stream of an entry, 0 for a number that is not there. */
	Common::SeekableReadStream *get(uint32 id) const;

	/** Drop an entry; the stream is deleted when it was added for disposal. */
	void remove(uint32 id);

	static QuickTime::DataRef referenceTo(uint32 id);

	/**
	 * The entry that a data reference of the type kStreamDataRefType names, 0
	 * for any other.
	 */
	static uint32 idOf(const QuickTime::DataRef &reference);

private:
	struct Entry {
		uint32 id;
		Common::SeekableReadStream *stream;
		bool dispose;
	};

	Common::Array<Entry> _entries;
	uint32 _nextId;
};

/**
 * The built-in data handler of the streams, {'dhlr', 'strm', 'appl'}: reads
 * the stream that the reference names. Every instance has its own stream
 * reference but the stream is shared and every read seeks first.
 */
class StreamDataHandler : public QuickTime::DataHandlerComponent {
public:
	explicit StreamDataHandler(StreamTable &streams) : _streams(streams) {}

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	void close(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult setDataRef(QuickTime::ComponentInstance *instance, const QuickTime::DataRef &ref) override;
	QuickTime::ComponentResult openForRead(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult closeForRead(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult getFileSize(QuickTime::ComponentInstance *instance, int32 &size) override;
	QuickTime::ComponentResult getData(QuickTime::ComponentInstance *instance, void *buffer, int32 offset, int32 size) override;
	bool canUseDataRef(const QuickTime::DataRef &ref) override;

private:
	StreamTable &_streams;
};

/**
 * The built-in data handler of the references that name another file or an
 * address, {'dhlr', 'alis'}, {'dhlr', 'url '} and {'dhlr', 'rsrc'}: asks the
 * DataRefResolver of the options for a stream and reads it. Without a
 * resolver the reference cannot be used and the handler is not offered.
 */
class ResolverDataHandler : public QuickTime::DataHandlerComponent {
public:
	/**
	 * @param resolver  The resolver of the options; 0 when the host gave none.
	 */
	explicit ResolverDataHandler(QuickTime::DataRefResolver *resolver) : _resolver(resolver) {}

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	void close(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult setDataRef(QuickTime::ComponentInstance *instance, const QuickTime::DataRef &ref) override;
	QuickTime::ComponentResult openForRead(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult closeForRead(QuickTime::ComponentInstance *instance) override;
	QuickTime::ComponentResult getFileSize(QuickTime::ComponentInstance *instance, int32 &size) override;
	QuickTime::ComponentResult getData(QuickTime::ComponentInstance *instance, void *buffer, int32 offset, int32 size) override;
	bool canUseDataRef(const QuickTime::DataRef &ref) override;

private:
	QuickTime::DataRefResolver *_resolver;
};

/**
 * Register the built-in data handlers: {'dhlr', 'strm'} for the streams of
 * the table and {'dhlr', 'alis'}, {'dhlr', 'url '} and {'dhlr', 'rsrc'} for the
 * references that the resolver of the host answers.
 *
 * @param manager   The manager; it owns the components.
 * @param streams   The table of the runtime's streams; it must outlive the
 *                  manager.
 * @param resolver  The resolver of the options, 0 when the host gave none.
 * @return how many components were registered
 */
uint registerDataHandlers(QuickTime::ComponentManager &manager, StreamTable &streams, QuickTime::DataRefResolver *resolver);

/**
 * An open data reference as a media reads it.
 *
 * It holds an instance of a data handler component that was bound to the
 * reference and opened for reading, and reads through the typed protocol, so
 * a handler that a game registered is used the same way as the built-in ones.
 * Reads are synchronous: QuickTime scheduled them and finished them later;
 * here a read is complete when the call returns, which is what the media
 * handlers see once the data is in memory.
 */
class DataSource {
public:
	/**
	 * Take an instance that is open.
	 *
	 * @param manager  The manager that opened it; it must outlive the source.
	 * @param handler  The instance, bound to its reference and open for reading;
	 *                 the source closes it.
	 */
	DataSource(QuickTime::ComponentManager &manager, QuickTime::ComponentInstance *handler);
	~DataSource();

	/**
	 * Find, open and bind the data handler of a reference.
	 *
	 * The components {'dhlr', ref.type} are tried in registry order and the first
	 * that can use the reference, is given it and opens for reading wins; a
	 * reference without a type has no handler.
	 *
	 * @param error    Receives kNoDataHandler when no component takes the
	 *                 reference, or the error of the one that failed.
	 * @return the source, or 0 on an error
	 */
	static DataSource *open(QuickTime::ComponentManager &manager, const QuickTime::DataRef &ref, QuickTime::ComponentResult &error);

	/**
	 * Read bytes (DataHGetData). The read is complete when the call returns.
	 *
	 * @return kNoErr, kEndOfDataReached when fewer bytes are there, kParamErr for
	 *         a negative offset or size, or the error of the handler
	 */
	QuickTime::ComponentResult read(void *buffer, int32 offset, int32 size);

	/**
	 * The size of the data in bytes (DataHGetFileSize); 0 when unknown, and at
	 * most 2147483647: the data handlers name offsets and sizes with 32 bit
	 * numbers, and the built-in handlers warn when they open more than that.
	 */
	int32 size();

private:
	QuickTime::ComponentManager &_manager;
	QuickTime::ComponentInstance *_handler;
};

} // End of namespace QuickTimeModern

#endif
