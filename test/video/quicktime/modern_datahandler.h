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

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "common/ptr.h"
#include "common/util.h"

#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModernDataHandlerTest {

class WatchedStream : public Common::MemoryReadStream {
public:
	WatchedStream(const char *text, int *deleted) : Common::MemoryReadStream((const byte *)text, strlen(text)), _deleted(deleted) {}
	~WatchedStream() override {
		if (_deleted)
			(*_deleted)++;
	}

private:
	int *_deleted;
};

/** A stream of 3 GB whose bytes are the low byte of their offset. */
class HugeStream : public Common::SeekableReadStream {
public:
	HugeStream() : _pos(0) {}

	int64 size() const override { return (int64)3 << 30; }
	int64 pos() const override { return _pos; }
	bool eos() const override { return _pos >= size(); }
	bool err() const override { return false; }
	void clearErr() override {}
	bool seek(int64 offset, int whence = SEEK_SET) override {
		_pos = offset;
		return true;
	}
	uint32 read(void *dataPtr, uint32 dataSize) override {
		byte *bytes = static_cast<byte *>(dataPtr);
		for (uint32 i = 0; i < dataSize; i++)
			bytes[i] = (byte)(_pos + i);

		_pos += dataSize;
		return dataSize;
	}

private:
	int64 _pos;
};

/** The resolver of a host: one file, named by the path of the reference. */
class FakeResolver : public QuickTime::DataRefResolver {
public:
	FakeResolver() : _opened(0), _deleted(0) {}

	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
		_opened++;
		_last = ref;
		if (ref.path != "other.bin")
			return nullptr;

		return new WatchedStream("ABCDEFGHIJ", &_deleted);
	}

	int _opened;
	int _deleted;
	QuickTime::DataRef _last;
};

/**
 * A data handler that a game registered: the bytes are the number of the
 * offset.
 */
class GameHandler : public QuickTime::DataHandlerComponent {
public:
	GameHandler() : _reads(0) {}

	QuickTime::ComponentResult setDataRef(QuickTime::ComponentInstance *instance, const QuickTime::DataRef &ref) override { return QuickTime::kNoErr; }
	QuickTime::ComponentResult openForRead(QuickTime::ComponentInstance *instance) override { return QuickTime::kNoErr; }
	QuickTime::ComponentResult closeForRead(QuickTime::ComponentInstance *instance) override { return QuickTime::kNoErr; }
	QuickTime::ComponentResult getFileSize(QuickTime::ComponentInstance *instance, int32 &size) override {
		size = 100;
		return QuickTime::kNoErr;
	}
	QuickTime::ComponentResult getData(QuickTime::ComponentInstance *instance, void *buffer, int32 offset, int32 size) override {
		_reads++;
		byte *bytes = static_cast<byte *>(buffer);
		for (int32 i = 0; i < size; i++)
			bytes[i] = (byte)(offset + i);

		return QuickTime::kNoErr;
	}

	int _reads;
};

} // End of namespace QuickTimeModernDataHandlerTest

class QuickTimeModernDataHandlerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernDataHandlerTest::WatchedStream WatchedStream;

	struct Rig {
		QuickTime::Version version;
		QuickTimeModern::StreamTable streams;
		QuickTimeModern::ComponentManager manager;

		explicit Rig(QuickTime::DataRefResolver *resolver = nullptr) : version(QuickTime::kVersion3_0),
			manager(version) {
			QuickTimeModern::registerDataHandlers(manager, streams, resolver);
		}

		QuickTimeModern::DataSource *open(uint32 id, QuickTime::ComponentResult &error) {
			return QuickTimeModern::DataSource::open(manager, QuickTimeModern::StreamTable::referenceTo(id), error);
		}
	};

	static QuickTime::DataRef reference(QuickTime::OSType type, const char *path) {
		QuickTime::DataRef ref;
		ref.type = type;
		ref.path = path;
		return ref;
	}

public:
	void test_the_stream_table_hands_out_numbers_and_gives_streams_back() {
		int deleted = 0;
		QuickTimeModern::StreamTable table;
		Common::SeekableReadStream *first = new WatchedStream("one", &deleted);
		Common::SeekableReadStream *second = new WatchedStream("two", &deleted);
		const uint32 a = table.add(first, DisposeAfterUse::YES);
		const uint32 b = table.add(second, DisposeAfterUse::NO);
		TS_ASSERT(a != 0 && b != 0 && a != b);
		TS_ASSERT(table.get(a) == first);
		TS_ASSERT(table.get(b) == second);
		TS_ASSERT(table.get(b + 100) == nullptr);

		table.remove(a);
		TS_ASSERT_EQUALS(deleted, 1);
		TS_ASSERT(table.get(a) == nullptr);

		// a stream added without disposal is not deleted by the table, in any way
		table.remove(b);
		TS_ASSERT_EQUALS(deleted, 1);
		delete second;
		TS_ASSERT_EQUALS(deleted, 2);
	}

	void test_the_stream_table_deletes_what_it_still_owns_when_it_goes() {
		int deleted = 0;
		{
			QuickTimeModern::StreamTable table;
			table.add(new WatchedStream("one", &deleted), DisposeAfterUse::YES);
			table.add(new WatchedStream("two", &deleted), DisposeAfterUse::YES);
		}
		TS_ASSERT_EQUALS(deleted, 2);
	}

	void test_the_four_built_in_data_handlers_are_registered() {
		Rig rig;
		const QuickTime::OSType types[] = {MKTAG('s', 't', 'r', 'm'), MKTAG('a', 'l', 'i', 's'), MKTAG('u', 'r', 'l', ' '), MKTAG('r', 's', 'r', 'c')};
		for (uint i = 0; i < ARRAYSIZE(types); i++)
			TS_ASSERT_EQUALS(rig.manager.count(QuickTime::ComponentDescription(QuickTime::kDataHandlerComponentType, types[i], 0)), 1u);

		TS_ASSERT_EQUALS(rig.manager.count(QuickTime::ComponentDescription(QuickTime::kDataHandlerComponentType, 0, 0)), 4u);
	}

	void test_a_source_reads_the_stream_that_the_reference_names() {
		Rig rig;
		const uint32 id = rig.streams.add(new WatchedStream("0123456789", nullptr), DisposeAfterUse::YES);
		QuickTime::ComponentResult error = 99;
		Common::ScopedPtr<QuickTimeModern::DataSource> source(rig.open(id, error));
		TS_ASSERT(source.get() != nullptr);
		TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
		if (!source)
			return;

		TS_ASSERT_EQUALS(source->size(), 10);
		byte buffer[16];
		memset(buffer, 0, sizeof(buffer));
		TS_ASSERT_EQUALS(source->read(buffer, 3, 4), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(memcmp(buffer, "3456", 4), 0);
		TS_ASSERT_EQUALS(source->read(buffer, 0, 10), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(memcmp(buffer, "0123456789", 10), 0);
		TS_ASSERT_EQUALS(source->read(buffer, 4, 0), QuickTime::kNoErr);
	}

	void test_a_read_that_goes_past_the_end_or_makes_no_sense_is_an_error() {
		Rig rig;
		const uint32 id = rig.streams.add(new WatchedStream("0123456789", nullptr), DisposeAfterUse::YES);
		QuickTime::ComponentResult error = 0;
		Common::ScopedPtr<QuickTimeModern::DataSource> source(rig.open(id, error));
		TS_ASSERT(source.get() != nullptr);
		if (!source)
			return;

		byte buffer[16];
		TS_ASSERT_EQUALS(source->read(buffer, 8, 4), QuickTimeModern::kEndOfDataReached);
		TS_ASSERT_EQUALS(source->read(buffer, 10, 1), QuickTimeModern::kEndOfDataReached);
		TS_ASSERT_EQUALS(source->read(buffer, 100, 1), QuickTimeModern::kEndOfDataReached);
		TS_ASSERT_EQUALS(source->read(buffer, -1, 1), QuickTimeModern::kParamErr);
		TS_ASSERT_EQUALS(source->read(buffer, 0, -1), QuickTimeModern::kParamErr);
		// the source is still good after its errors
		TS_ASSERT_EQUALS(source->read(buffer, 0, 2), QuickTime::kNoErr);
	}

	void test_two_sources_share_a_stream_and_each_read_finds_its_place() {
		Rig rig;
		const uint32 id = rig.streams.add(new WatchedStream("abcdefghij", nullptr), DisposeAfterUse::YES);
		QuickTime::ComponentResult error = 0;
		Common::ScopedPtr<QuickTimeModern::DataSource> first(rig.open(id, error));
		Common::ScopedPtr<QuickTimeModern::DataSource> second(rig.open(id, error));
		TS_ASSERT(first.get() != nullptr && second.get() != nullptr);
		if (!first || !second)
			return;

		char a[4] = {0, 0, 0, 0}, b[4] = {0, 0, 0, 0};
		first->read(a, 0, 3);
		second->read(b, 5, 3);
		char c[4] = {0, 0, 0, 0};
		first->read(c, 3, 3);
		TS_ASSERT_EQUALS(Common::String(a), "abc");
		TS_ASSERT_EQUALS(Common::String(b), "fgh");
		TS_ASSERT_EQUALS(Common::String(c), "def");
	}

	void test_a_reference_that_no_component_takes_is_no_data_handler() {
		Rig rig;
		QuickTime::ComponentResult error = 0;
		// a stream that is not in the table
		TS_ASSERT(QuickTimeModern::DataSource::open(rig.manager, QuickTimeModern::StreamTable::referenceTo(77), error) == nullptr);
		TS_ASSERT_EQUALS(error, QuickTimeModern::kNoDataHandler);
		// a type that has no component
		TS_ASSERT(QuickTimeModern::DataSource::open(rig.manager, reference(MKTAG('z', 'z', 'z', 'z'), "x"), error) == nullptr);
		TS_ASSERT_EQUALS(error, QuickTimeModern::kNoDataHandler);
		// a reference without a type is no wildcard
		TS_ASSERT(QuickTimeModern::DataSource::open(rig.manager, reference(0, "x"), error) == nullptr);
		TS_ASSERT_EQUALS(error, QuickTimeModern::kNoDataHandler);
	}

	void test_a_reference_to_another_file_goes_through_the_resolver_of_the_host() {
		QuickTimeModernDataHandlerTest::FakeResolver resolver;
		Rig rig(&resolver);
		QuickTime::ComponentResult error = 99;
		const QuickTime::OSType types[] = {MKTAG('a', 'l', 'i', 's'), MKTAG('u', 'r', 'l', ' '), MKTAG('r', 's', 'r', 'c')};
		for (uint i = 0; i < ARRAYSIZE(types); i++) {
			Common::ScopedPtr<QuickTimeModern::DataSource> source(QuickTimeModern::DataSource::open(rig.manager, reference(types[i], "other.bin"), error));
			TS_ASSERT(source.get() != nullptr);
			TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
			if (!source)
				continue;

			TS_ASSERT_EQUALS(source->size(), 10);
			char buffer[4] = {0, 0, 0, 0};
			TS_ASSERT_EQUALS(source->read(buffer, 2, 3), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(Common::String(buffer), "CDE");
			TS_ASSERT_EQUALS(resolver._last.type, types[i]);
			TS_ASSERT_EQUALS(resolver._last.path, "other.bin");
		}

		// the stream of the resolver goes with the source
		TS_ASSERT_EQUALS(resolver._opened, 3);
		TS_ASSERT_EQUALS(resolver._deleted, 3);
	}

	void test_a_file_that_the_resolver_cannot_find_is_an_error_of_the_reference() {
		QuickTimeModernDataHandlerTest::FakeResolver resolver;
		Rig rig(&resolver);
		QuickTime::ComponentResult error = 0;
		TS_ASSERT(QuickTimeModern::DataSource::open(rig.manager, reference(MKTAG('a', 'l', 'i', 's'), "missing.bin"), error) == nullptr);
		TS_ASSERT_EQUALS(error, QuickTimeModern::kCouldNotResolveDataRef);
		TS_ASSERT_EQUALS(resolver._opened, 1);
	}

	void test_without_a_resolver_the_references_to_other_files_find_no_handler() {
		Rig rig;
		QuickTime::ComponentResult error = 0;
		TS_ASSERT(QuickTimeModern::DataSource::open(rig.manager, reference(MKTAG('a', 'l', 'i', 's'), "other.bin"), error) == nullptr);
		TS_ASSERT_EQUALS(error, QuickTimeModern::kNoDataHandler);
	}

	void test_a_data_handler_of_a_game_is_used_like_the_built_in_ones() {
		Rig rig;
		QuickTimeModernDataHandlerTest::GameHandler *game = new QuickTimeModernDataHandlerTest::GameHandler();
		QuickTime::ComponentInfo info;
		info.name = "Game Data Handler";
		TS_ASSERT(rig.manager.registerComponent(QuickTime::ComponentDescription(QuickTime::kDataHandlerComponentType, MKTAG('g', 'a', 'm', 'e'), 0), info, game,
			QuickTime::kRegisterOwned) != 0);

		QuickTime::ComponentResult error = 99;
		Common::ScopedPtr<QuickTimeModern::DataSource> source(QuickTimeModern::DataSource::open(rig.manager, reference(MKTAG('g', 'a', 'm', 'e'), "x"), error));
		TS_ASSERT(source.get() != nullptr);
		TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
		if (!source)
			return;

		byte buffer[4];
		TS_ASSERT_EQUALS(source->size(), 100);
		TS_ASSERT_EQUALS(source->read(buffer, 250, 3), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(buffer[0], 250);
		TS_ASSERT_EQUALS(buffer[2], 252);
		TS_ASSERT_EQUALS(game->_reads, 1);
	}

	void test_the_data_of_more_than_2_gb_reports_the_largest_size_that_a_32_bit_offset_names() {
		Rig rig;
		const uint32 id = rig.streams.add(new QuickTimeModernDataHandlerTest::HugeStream(), DisposeAfterUse::YES);
		QuickTime::ComponentResult error = 0;
		Common::ScopedPtr<QuickTimeModern::DataSource> source(rig.open(id, error));
		TS_ASSERT(source.get() != nullptr);
		if (!source)
			return;

		TS_ASSERT_EQUALS(source->size(), 0x7FFFFFFF);
		byte buffer[4];
		TS_ASSERT_EQUALS(source->read(buffer, 0x7FFFFFF0, 4), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(buffer[0], 0xF0);
		TS_ASSERT_EQUALS(buffer[3], 0xF3);
	}
};
