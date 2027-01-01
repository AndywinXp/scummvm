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

#include "video/quicktime/common/importer.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/runtime.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/avi_support.h"

namespace QuickTimeImporterTest {

class FixedClock : public QuickTime::Clock {
public:
	uint32 millis() override { return 0; }
};

// An importer that reads the files that start with a byte, counts how often it is asked and gives
// the answer that it was made with
class FakeImporter : public QuickTime::MovieImporter {
public:
	FakeImporter(byte first, QuickTime::ComponentResult answer, int *deleted, int *imported) : _first(first), _answer(answer), _deleted(deleted),
		_imported(imported) {}

	~FakeImporter() override {
		if (_deleted)
			++*_deleted;
	}

	const char *name() const override { return "fake"; }

	bool recognizes(Common::SeekableReadStream *stream) override {
		stream->seek(0);
		return stream->readByte() == _first;
	}

	QuickTime::ComponentResult import(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info) override {
		if (_imported)
			++*_imported;

		return _answer;
	}

private:
	byte _first;
	QuickTime::ComponentResult _answer;
	int *_deleted;
	int *_imported;
};

} // End of namespace QuickTimeImporterTest

// The plug that hands a file that is not a QuickTime movie to the importer of its format: the
// registry of importers and the way the runtimes of the releases use it
class QuickTimeImporterTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeAviTest::Bytes Bytes;
	typedef QuickTimeImporterTest::FakeImporter FakeImporter;

	static Bytes aviFile() {
		Common::Array<QuickTimeAviTest::StreamSpec> streams;
		streams.push_back(QuickTimeAviTest::StreamSpec::videoStream("cvid", 160, 120, 24));
		streams[0].length = 3;

		Common::Array<QuickTimeAviTest::DataChunk> chunks;
		for (uint i = 0; i < 3; i++) {
			QuickTimeAviTest::DataChunk c;
			c.stream = 0;
			c.kind = "dc";
			c.data = QuickTimeAviTest::filled(100, 0x11);
			c.key = i == 0;
			chunks.push_back(c);
		}

		QuickTimeAviTest::Layout layout;
		layout.totalFrames = 3;
		return QuickTimeAviTest::buildFile(streams, chunks, layout);
	}

	static Common::SeekableReadStream *streamOf(const Bytes &bytes) {
		return new Common::MemoryReadStream(bytes.data(), bytes.size());
	}

	// Open a file with the runtime of a release: whether a movie comes out and the error that is
	// left
	static bool opens(QuickTime::Version version, const Bytes &file, int32 &error) {
		QuickTimeImporterTest::FixedClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;

		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		QuickTime::Movie *movie = runtime->openMovie(streamOf(file), DisposeAfterUse::YES);
		error = runtime->getMoviesError();
		if (movie)
			runtime->closeMovie(movie);

		return movie != nullptr;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_importers_are_asked_in_the_order_they_were_added() {
		int imported = 0;
		QuickTime::ImporterRegistry registry;
		registry.add(new FakeImporter('A', 0, nullptr, &imported));
		registry.add(new FakeImporter('B', 0, nullptr, &imported));
		registry.add(new FakeImporter('B', 0, nullptr, &imported));
		TS_ASSERT_EQUALS(registry.count(), 3u);

		const Bytes b = QuickTimeAviTest::filled(16, 'B');
		Common::ScopedPtr<Common::SeekableReadStream> stream(streamOf(b));
		TS_ASSERT_EQUALS(registry.find(stream.get()), registry.at(1));
		TS_ASSERT(registry.at(1) != registry.at(2));

		const Bytes a = QuickTimeAviTest::filled(16, 'A');
		Common::ScopedPtr<Common::SeekableReadStream> first(streamOf(a));
		TS_ASSERT_EQUALS(registry.find(first.get()), registry.at(0));
		TS_ASSERT_EQUALS(imported, 0);
	}

	void test_a_file_that_no_importer_reads_finds_none() {
		QuickTime::ImporterRegistry registry;
		const Bytes other = QuickTimeAviTest::filled(16, 'C');
		Common::ScopedPtr<Common::SeekableReadStream> stream(streamOf(other));
		TS_ASSERT(registry.find(stream.get()) == nullptr);

		registry.add(new FakeImporter('A', 0, nullptr, nullptr));
		TS_ASSERT(registry.find(stream.get()) == nullptr);
	}

	void test_an_importer_that_is_not_there_is_not_added() {
		QuickTime::ImporterRegistry registry;
		registry.add(nullptr);
		TS_ASSERT_EQUALS(registry.count(), 0u);
	}

	void test_the_registry_deletes_its_importers() {
		int deleted = 0;
		{
			QuickTime::ImporterRegistry registry;
			registry.add(new FakeImporter('A', 0, &deleted, nullptr));
			registry.add(new FakeImporter('B', 0, &deleted, nullptr));
			TS_ASSERT_EQUALS(deleted, 0);
		}

		TS_ASSERT_EQUALS(deleted, 2);
	}

	void test_the_releases_that_open_an_avi_file_are_the_ones_that_have_the_importer() {
		const Bytes file = aviFile();
		int32 error = 0;

		TS_ASSERT(!opens(QuickTime::kVersion1_1, file, error));
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kNoMovieInDataFork);
		TS_ASSERT(opens(QuickTime::kVersion2_01, file, error));
		TS_ASSERT_EQUALS(error, 0);
		TS_ASSERT(opens(QuickTime::kVersion2_12, file, error));
		TS_ASSERT_EQUALS(error, 0);

		TS_ASSERT(!opens(QuickTime::kVersion3_0, file, error));
		TS_ASSERT_EQUALS(error, QuickTimeModern::kNoMovieFound);
		TS_ASSERT(opens(QuickTime::kVersion4_12, file, error));
		TS_ASSERT_EQUALS(error, 0);
		TS_ASSERT(opens(QuickTime::kVersion5_02, file, error));
		TS_ASSERT_EQUALS(error, 0);
	}

	void test_a_file_that_is_too_short_for_any_format_is_an_invalid_movie() {
		const Bytes tiny = QuickTimeAviTest::filled(4, 'R');
		int32 error = 0;

		TS_ASSERT(!opens(QuickTime::kVersion2_12, tiny, error));
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidMovie);
		TS_ASSERT(!opens(QuickTime::kVersion4_12, tiny, error));
		TS_ASSERT_EQUALS(error, QuickTimeModern::kInvalidMovie);
	}

	void test_the_importer_of_a_runtime_is_asked_and_its_error_is_the_error_of_the_open() {
		QuickTimeImporterTest::FixedClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		const Bytes file = QuickTimeAviTest::filled(64, 'Z');

		QuickTimeLegacy::LegacyRuntime *legacy = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		int imported = 0;
		legacy->importers().add(new FakeImporter('Z', -77, nullptr, &imported));
		TS_ASSERT(legacy->openMovie(streamOf(file), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(legacy->getMoviesError(), -77);
		TS_ASSERT_EQUALS(imported, 1);
		delete legacy;

		QuickTimeModern::ModernRuntime *modern = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion4_12, options));
		modern->importers().add(new FakeImporter('Z', -77, nullptr, &imported));
		TS_ASSERT(modern->openMovie(streamOf(file), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(modern->getMoviesError(), -77);
		TS_ASSERT_EQUALS(imported, 2);
		delete modern;
	}

	void test_the_stream_is_deleted_when_the_importer_refuses_the_file_and_the_flag_says_so() {
		QuickTimeImporterTest::FixedClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		const Bytes file = QuickTimeAviTest::filled(64, 'Z');

		int deleted = 0;
		class Counted : public Common::MemoryReadStream {
		public:
			Counted(const byte *data, uint32 size, int *deleted) : Common::MemoryReadStream(data, size), _deleted(deleted) {}
			~Counted() override { ++*_deleted; }

		private:
			int *_deleted;
		};

		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(QuickTime::kVersion4_12, options));
		static_cast<QuickTimeModern::ModernRuntime *>(runtime.get())->importers().add(new FakeImporter('Z', -77, nullptr, nullptr));
		TS_ASSERT(runtime->openMovie(new Counted(file.data(), file.size(), &deleted), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(deleted, 1);

		Counted kept(file.data(), file.size(), &deleted);
		TS_ASSERT(runtime->openMovie(&kept, DisposeAfterUse::NO) == nullptr);
		TS_ASSERT_EQUALS(deleted, 1);
	}
};
