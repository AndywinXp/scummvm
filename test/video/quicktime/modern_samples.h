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

// The sample tables of a media as the modern engine reads them: lookups on tables built by hand,
// and the whole structure/ corpus read through the data handlers. QUICKTIME_TEST_MOVIES names the
// folder of the corpus; without it the corpus test passes at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "common/ptr.h"
#include "common/util.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/samples.h"

namespace QuickTimeModernSamplesTest {

/**
 * The resolver of a host that keeps its movies in a folder: the last part of a
 * path names a file there.
 */
class FolderResolver : public QuickTime::DataRefResolver {
public:
	explicit FolderResolver(const Common::String &folder) : _folder(folder), _opened(0) {}

	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
		_opened++;
		uint start = 0;
		for (uint i = 0; i < ref.path.size(); i++) {
			if (ref.path[i] == ':' || ref.path[i] == '/' || ref.path[i] == '\\')
				start = i + 1;
		}

		Common::Path path(_folder + "/" + Common::String(ref.path.c_str() + start));
		return Common::FSNode(path).createReadStream();
	}

	Common::String _folder;
	int _opened;
};

struct Rig {
	QuickTime::Version version;
	QuickTimeModern::StreamTable streams;
	QuickTimeModern::ComponentManager manager;
	Common::Array<byte> file;
	Common::ScopedPtr<QuickTimeModern::DataSource> data;
	QuickTime::MediaInfo media;

	Rig() : version(QuickTime::kVersion3_0), manager(version) {
		QuickTimeModern::registerDataHandlers(manager, streams, nullptr);
	}

	/**
	 * The bytes of the file are (position * seed + 3), so that every slice
	 * differs from its neighbours.
	 */
	void makeFile(uint size, byte seed) {
		file.resize(size);
		for (uint i = 0; i < size; i++)
			file[i] = (byte)(i * seed + 3);
	}

	QuickTimeModern::DataSource *open(const Common::Array<byte> &bytes) {
		QuickTime::ComponentResult error = 0;
		const uint32 id = streams.add(new Common::MemoryReadStream(bytes.data(), bytes.size()), DisposeAfterUse::NO);
		return QuickTimeModern::DataSource::open(manager, QuickTimeModern::StreamTable::referenceTo(id), error);
	}

	void useFile() {
		data.reset(open(file));
	}

	void describe(uint32 count, QuickTime::OSType format, uint16 dataRefIndex = 1) {
		media.samples.hasStsd = true;
		for (uint32 i = 0; i < count; i++) {
			QuickTime::SampleDescription description;
			description.kind = QuickTime::kMediaVideo;
			description.format = format;
			description.dataRefIndex = dataRefIndex;
			media.samples.descriptions.push_back(description);
		}
	}

	void addRun(uint32 count, uint32 duration) {
		QuickTime::TimeToSampleEntry entry;
		entry.count = count;
		entry.duration = duration;
		media.samples.timeToSample.push_back(entry);
		media.samples.hasStts = true;
	}

	void addChunks(uint32 firstChunk, uint32 samplesPerChunk, uint32 descriptionId) {
		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = firstChunk;
		entry.samplesPerChunk = samplesPerChunk;
		entry.descriptionId = descriptionId;
		media.samples.sampleToChunk.push_back(entry);
		media.samples.hasStsc = true;
	}

	void setSizes(const uint32 *sizes, uint32 count) {
		for (uint32 i = 0; i < count; i++)
			media.samples.sizes.push_back(sizes[i]);

		media.samples.declaredSamples = count;
		media.samples.hasStsz = true;
	}

	void setOffsets(const uint64 *offsets, uint32 count) {
		for (uint32 i = 0; i < count; i++)
			media.samples.chunkOffsets.push_back(offsets[i]);

		media.samples.hasStco = true;
	}

	/**
	 * Eight samples of 10, 20 ... 80 bytes with the durations 20 (five times) and 40 (three times),
	 * three chunks of three, three and two samples at 16, 300 and 700, two descriptions, key frames
	 * at the samples 0 and 4.
	 */
	void makeTableA(bool withKeyFrames = true) {
		media.timeScale = 600;
		describe(2, MKTAG('r', 'a', 'w', ' '));
		addRun(5, 20);
		addRun(3, 40);
		const uint32 sizes[8] = {10, 20, 30, 40, 50, 60, 70, 80};
		setSizes(sizes, 8);
		addChunks(0, 3, 1);
		addChunks(2, 2, 2);
		const uint64 offsets[3] = {16, 300, 700};
		setOffsets(offsets, 3);
		if (withKeyFrames) {
			media.samples.syncSamples.push_back(0);
			media.samples.syncSamples.push_back(4);
			media.samples.hasStss = true;
		}

		media.samples.finish();
		media.duration = 220;
		makeFile(1024, 7);
		useFile();
	}
};

} // End of namespace QuickTimeModernSamplesTest

class QuickTimeModernSamplesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSamplesTest::Rig Rig;

	bool _systemInstalled;

	static bool same(const Common::Array<byte> &bytes, const Common::Array<byte> &file, uint offset, uint size) {
		if (bytes.size() != size || offset + size > file.size())
			return false;

		return size == 0 || memcmp(bytes.data(), file.data() + offset, size) == 0;
	}

public:
	QuickTimeModernSamplesTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		// the corpus is found through the file system of the host
		if (!QuickTimeAtomsFiles::corpusFolder().empty()) {
			Common::install_null_g_system();
			_systemInstalled = true;
		}
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	void test_the_sample_of_a_media_time_with_its_start_and_duration() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		TS_ASSERT_EQUALS(samples.sampleCount(), 8u);
		TS_ASSERT_EQUALS(samples.timeScale(), 600);

		struct Expected {
			QuickTime::TimeValue time;
			bool found;
			uint32 sample;
			QuickTime::TimeValue start;
			QuickTime::TimeValue duration;
		};
		const Expected table[] = {
			{-1, false, 0, 0, 0},
			{0, true, 0, 0, 20},
			{19, true, 0, 0, 20},
			{20, true, 1, 20, 20},
			{99, true, 4, 80, 20},
			{100, true, 5, 100, 40},
			{139, true, 5, 100, 40},
			{140, true, 6, 140, 40},
			{179, true, 6, 140, 40},
			{180, true, 7, 180, 40},
			{219, true, 7, 180, 40},
			{220, false, 0, 0, 0},
			{100000, false, 0, 0, 0}
		};
		for (uint i = 0; i < ARRAYSIZE(table); i++) {
			uint32 sample = 0xDEADBEEF;
			QuickTime::TimeValue start = -5, duration = -5;
			const bool found = samples.sampleAtTime(table[i].time, sample, &start, &duration);
			TS_ASSERT_EQUALS(found, table[i].found);
			if (table[i].found) {
				TS_ASSERT_EQUALS(sample, table[i].sample);
				TS_ASSERT_EQUALS(start, table[i].start);
				TS_ASSERT_EQUALS(duration, table[i].duration);
			}
		}

		// the start and the duration are optional
		uint32 sample = 0;
		TS_ASSERT(samples.sampleAtTime(150, sample));
		TS_ASSERT_EQUALS(sample, 6u);
	}

	void test_the_timing_of_every_sample() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		const QuickTime::TimeValue starts[8] = {0, 20, 40, 60, 80, 100, 140, 180};
		const QuickTime::TimeValue durations[8] = {20, 20, 20, 20, 20, 40, 40, 40};
		for (uint32 i = 0; i < 8; i++) {
			QuickTime::TimeValue start = -1, duration = -1;
			TS_ASSERT(samples.sampleTiming(i, start, duration));
			TS_ASSERT_EQUALS(start, starts[i]);
			TS_ASSERT_EQUALS(duration, durations[i]);
		}

		QuickTime::TimeValue start = 0, duration = 0;
		TS_ASSERT(!samples.sampleTiming(8, start, duration));
	}

	void test_the_key_frames_and_the_neighbours_that_a_seek_looks_for() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		const bool sync[8] = {true, false, false, false, true, false, false, false};
		for (uint32 i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(samples.isSync(i), sync[i]);

		uint32 found = 99;
		TS_ASSERT(samples.syncAtOrBefore(0, found));
		TS_ASSERT_EQUALS(found, 0u);
		TS_ASSERT(samples.syncAtOrBefore(3, found));
		TS_ASSERT_EQUALS(found, 0u);
		TS_ASSERT(samples.syncAtOrBefore(4, found));
		TS_ASSERT_EQUALS(found, 4u);
		TS_ASSERT(samples.syncAtOrBefore(7, found));
		TS_ASSERT_EQUALS(found, 4u);
		TS_ASSERT(!samples.syncAtOrBefore(8, found));

		TS_ASSERT(samples.syncAfter(0, found));
		TS_ASSERT_EQUALS(found, 4u);
		TS_ASSERT(samples.syncAfter(3, found));
		TS_ASSERT_EQUALS(found, 4u);
		TS_ASSERT(!samples.syncAfter(4, found));
		TS_ASSERT(!samples.syncAfter(7, found));
	}

	void test_without_a_sync_sample_table_every_sample_is_a_key_frame() {
		Rig rig;
		rig.makeTableA(false);
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		uint32 found = 99;
		for (uint32 i = 0; i < 8; i++)
			TS_ASSERT(samples.isSync(i));

		TS_ASSERT(samples.syncAtOrBefore(5, found));
		TS_ASSERT_EQUALS(found, 5u);
		TS_ASSERT(samples.syncAfter(5, found));
		TS_ASSERT_EQUALS(found, 6u);
		TS_ASSERT(!samples.syncAfter(7, found));
	}

	void test_where_a_sample_is_and_which_chunk_and_description_it_has() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		struct Expected {
			uint64 offset;
			uint32 size;
			uint32 chunk;
			uint32 description;
		};
		const Expected table[8] = {
			{16, 10, 0, 1}, {26, 20, 0, 1}, {46, 30, 0, 1}, {300, 40, 1, 1}, {340, 50, 1, 1}, {390, 60, 1, 1}, {700, 70, 2, 2}, {770, 80, 2, 2}
		};
		for (uint32 i = 0; i < 8; i++) {
			QuickTime::SampleLocation where;
			TS_ASSERT(samples.location(i, where));
			TS_ASSERT_EQUALS(where.offset, table[i].offset);
			TS_ASSERT_EQUALS(where.size, table[i].size);
			TS_ASSERT_EQUALS(where.chunk, table[i].chunk);
			TS_ASSERT_EQUALS(where.descriptionId, table[i].description);
			TS_ASSERT_EQUALS(samples.sampleSize(i), table[i].size);
			TS_ASSERT_EQUALS(samples.descriptionId(i), table[i].description);
			TS_ASSERT(samples.description(i) == &rig.media.samples.descriptions[table[i].description - 1]);
		}

		QuickTime::SampleLocation where;
		TS_ASSERT(!samples.location(8, where));
		TS_ASSERT_EQUALS(samples.sampleSize(8), 0u);
		TS_ASSERT_EQUALS(samples.descriptionId(8), 0u);
		TS_ASSERT(samples.description(8) == nullptr);
	}

	void test_the_chunks_of_a_media() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		TS_ASSERT_EQUALS(samples.chunkCount(), 3u);

		const uint32 firstSamples[3] = {0, 3, 6};
		const uint32 counts[3] = {3, 3, 2};
		const uint64 offsets[3] = {16, 300, 700};
		for (uint32 i = 0; i < 3; i++) {
			QuickTime::ChunkInfo chunk;
			TS_ASSERT(samples.chunk(i, chunk));
			TS_ASSERT_EQUALS(chunk.index, i);
			TS_ASSERT_EQUALS(chunk.firstSample, firstSamples[i]);
			TS_ASSERT_EQUALS(chunk.sampleCount, counts[i]);
			TS_ASSERT_EQUALS(chunk.offset, offsets[i]);
		}

		QuickTime::ChunkInfo chunk;
		TS_ASSERT(!samples.chunk(3, chunk));
		TS_ASSERT(samples.chunkOfSample(7, chunk));
		TS_ASSERT_EQUALS(chunk.index, 2u);
		TS_ASSERT_EQUALS(chunk.descriptionId, 2u);
		TS_ASSERT(!samples.chunkOfSample(8, chunk));
	}

	void test_a_sample_is_read_through_the_data_source() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		Common::Array<byte> bytes;
		const uint offsets[8] = {16, 26, 46, 300, 340, 390, 700, 770};
		const uint sizes[8] = {10, 20, 30, 40, 50, 60, 70, 80};
		for (uint32 i = 0; i < 8; i++) {
			TS_ASSERT_EQUALS(samples.read(i, bytes), QuickTime::kNoErr);
			TS_ASSERT(same(bytes, rig.file, offsets[i], sizes[i]));
		}

		TS_ASSERT_EQUALS(samples.read(8, bytes), QuickTimeModern::kInvalidSampleNum);
		TS_ASSERT(bytes.empty());
	}

	void test_a_run_of_samples_stops_at_the_end_of_its_chunk() {
		Rig rig;
		rig.makeTableA();
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		Common::Array<byte> bytes;
		uint32 read = 99;

		// samples 1 and 2 are what is left of the first chunk
		TS_ASSERT_EQUALS(samples.readRun(1, 10, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 2u);
		TS_ASSERT(same(bytes, rig.file, 26, 50));

		TS_ASSERT_EQUALS(samples.readRun(3, 2, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 2u);
		TS_ASSERT(same(bytes, rig.file, 300, 90));

		TS_ASSERT_EQUALS(samples.readRun(3, 3, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 3u);
		TS_ASSERT(same(bytes, rig.file, 300, 150));

		// the last chunk has two samples and the media has no more
		TS_ASSERT_EQUALS(samples.readRun(6, 5, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 2u);
		TS_ASSERT(same(bytes, rig.file, 700, 150));

		TS_ASSERT_EQUALS(samples.readRun(2, 0, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 0u);
		TS_ASSERT(bytes.empty());

		TS_ASSERT_EQUALS(samples.readRun(8, 1, bytes, read), QuickTimeModern::kInvalidSampleNum);
		TS_ASSERT_EQUALS(read, 0u);
	}

	void test_a_media_with_a_constant_sample_size() {
		Rig rig;
		rig.media.timeScale = 100;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(6, 10);
		rig.media.samples.constantSize = 4;
		rig.media.samples.declaredSamples = 6;
		rig.media.samples.hasStsz = true;
		rig.addChunks(0, 3, 1);
		const uint64 offsets[2] = {100, 200};
		rig.setOffsets(offsets, 2);
		rig.media.samples.finish();
		rig.makeFile(400, 5);
		rig.useFile();

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		TS_ASSERT_EQUALS(samples.sampleCount(), 6u);
		QuickTime::SampleLocation where;
		TS_ASSERT(samples.location(4, where));
		TS_ASSERT_EQUALS(where.chunk, 1u);
		TS_ASSERT_EQUALS(where.offset, 204u);
		TS_ASSERT_EQUALS(where.size, 4u);
		TS_ASSERT_EQUALS(samples.sampleSize(5), 4u);

		Common::Array<byte> bytes;
		uint32 read = 0;
		TS_ASSERT_EQUALS(samples.readRun(3, 99, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 3u);
		TS_ASSERT(same(bytes, rig.file, 200, 12));

		// every sample is a key frame without a table of them
		uint32 found = 0;
		TS_ASSERT(samples.syncAfter(2, found));
		TS_ASSERT_EQUALS(found, 3u);
	}

	void test_a_sample_the_data_cannot_hold_is_refused_before_anything_is_allocated() {
		Rig rig;
		rig.media.timeScale = 100;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(4, 10);
		const uint32 sizes[4] = {8, 0x7FFFFFF0u, 0xFFFFFFFFu, 600};
		rig.setSizes(sizes, 4);
		rig.addChunks(0, 4, 1);
		const uint64 offsets[1] = {10};
		rig.setOffsets(offsets, 1);
		rig.media.samples.finish();
		rig.makeFile(500, 3);
		rig.useFile();

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(samples.read(0, bytes), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(bytes.size(), 8u);
		TS_ASSERT_EQUALS(samples.read(1, bytes), QuickTimeModern::kEndOfDataReached);
		TS_ASSERT(bytes.empty());
		TS_ASSERT_EQUALS(samples.read(2, bytes), QuickTimeModern::kEndOfDataReached);
		// the last one starts inside the file and ends after it
		TS_ASSERT_EQUALS(samples.read(3, bytes), QuickTimeModern::kEndOfDataReached);

		uint32 read = 7;
		TS_ASSERT_EQUALS(samples.readRun(0, 4, bytes, read), QuickTimeModern::kEndOfDataReached);
		TS_ASSERT_EQUALS(read, 0u);
	}

	void test_samples_without_a_time_are_not_found_by_time_but_can_be_read() {
		Rig rig;
		rig.media.timeScale = 10;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(3, 10);
		const uint32 sizes[5] = {4, 4, 4, 4, 4};
		rig.setSizes(sizes, 5);
		rig.addChunks(0, 5, 1);
		const uint64 offsets[1] = {0};
		rig.setOffsets(offsets, 1);
		rig.media.samples.finish();
		rig.makeFile(64, 9);
		rig.useFile();

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		uint32 sample = 0;
		TS_ASSERT(samples.sampleAtTime(29, sample));
		TS_ASSERT_EQUALS(sample, 2u);
		TS_ASSERT(!samples.sampleAtTime(30, sample));
		QuickTime::TimeValue start = 0, duration = 0;
		TS_ASSERT(!samples.sampleTiming(3, start, duration));

		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(samples.read(4, bytes), QuickTime::kNoErr);
		TS_ASSERT(same(bytes, rig.file, 16, 4));
	}

	void test_a_sample_of_no_bytes_is_refused_and_a_range_that_has_bytes_is_not() {
		Rig rig;
		rig.media.timeScale = 10;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(4, 10);
		const uint32 sizes[4] = {4, 0, 0, 4};
		rig.setSizes(sizes, 4);
		rig.addChunks(0, 4, 1);
		const uint64 offsets[1] = {8};
		rig.setOffsets(offsets, 1);
		rig.media.samples.finish();
		rig.makeFile(64, 9);
		rig.useFile();

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(samples.read(0, bytes), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(bytes.size(), 4u);
		TS_ASSERT_EQUALS(samples.read(1, bytes), QuickTimeModern::kBadPublicMovieAtom);
		TS_ASSERT(bytes.empty());
		TS_ASSERT_EQUALS(samples.read(2, bytes), QuickTimeModern::kBadPublicMovieAtom);
		TS_ASSERT_EQUALS(samples.read(3, bytes), QuickTime::kNoErr);

		// a run is asked for as a whole: its sizes are added, so empty samples inside a run that
		// has bytes are fine
		uint32 read = 99;
		TS_ASSERT_EQUALS(samples.readRun(0, 4, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 4u);
		TS_ASSERT_EQUALS(bytes.size(), 8u);
		TS_ASSERT_EQUALS(samples.readRun(1, 2, bytes, read), QuickTimeModern::kBadPublicMovieAtom);
		TS_ASSERT_EQUALS(read, 0u);
		TS_ASSERT(bytes.empty());

		// the tables still know the empty samples: their place and their time are there
		QuickTime::SampleLocation where;
		TS_ASSERT(samples.location(1, where));
		TS_ASSERT_EQUALS(where.size, 0u);
		QuickTime::TimeValue start = 0, duration = 0;
		TS_ASSERT(samples.sampleTiming(1, start, duration));
		TS_ASSERT_EQUALS(start, 10);
	}

	void test_a_table_of_sizes_that_stops_before_the_table_of_times_leaves_samples_with_no_data() {
		Rig rig;
		rig.media.timeScale = 10;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(5, 10);
		const uint32 sizes[3] = {4, 4, 4};
		rig.setSizes(sizes, 3);
		rig.addChunks(0, 3, 1);
		const uint64 offsets[1] = {0};
		rig.setOffsets(offsets, 1);
		rig.media.samples.finish();
		rig.makeFile(64, 9);
		rig.useFile();

		// the times are found in the table of times alone, so the fourth sample is found at 35, but
		// it has no size and no place
		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		uint32 sample = 0;
		QuickTime::TimeValue start = 0, duration = 0;
		TS_ASSERT(samples.sampleAtTime(35, sample, &start, &duration));
		TS_ASSERT_EQUALS(sample, 3u);
		TS_ASSERT_EQUALS(start, 30);
		TS_ASSERT_EQUALS(duration, 10);
		TS_ASSERT(!samples.sampleAtTime(50, sample));
		TS_ASSERT(!samples.sampleTiming(3, start, duration));
		QuickTime::SampleLocation where;
		TS_ASSERT(!samples.location(3, where));
		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(samples.read(3, bytes), QuickTimeModern::kInvalidSampleNum);
	}

	void test_a_duration_of_zero_in_the_table_of_times_counts_as_one_tick() {
		Rig rig;
		rig.media.timeScale = 10;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '));
		rig.addRun(2, 0);
		rig.addRun(2, 5);
		rig.addRun(0, 7);
		rig.addRun(1, 0xFFFFFFFFu);
		const uint32 sizes[5] = {4, 4, 4, 4, 4};
		rig.setSizes(sizes, 5);
		rig.addChunks(0, 5, 1);
		const uint64 offsets[1] = {0};
		rig.setOffsets(offsets, 1);
		rig.media.samples.finish();
		rig.makeFile(64, 9);
		rig.useFile();

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		const QuickTime::TimeValue starts[5] = {0, 1, 2, 7, 12};
		const QuickTime::TimeValue durations[5] = {1, 1, 5, 5, 1};
		for (uint32 i = 0; i < 5; i++) {
			QuickTime::TimeValue start = -1, duration = -1;
			TS_ASSERT(samples.sampleTiming(i, start, duration));
			TS_ASSERT_EQUALS(start, starts[i]);
			TS_ASSERT_EQUALS(duration, durations[i]);
			uint32 found = 99;
			TS_ASSERT(samples.sampleAtTime(start, found));
			TS_ASSERT_EQUALS(found, i);
		}

		uint32 found = 0;
		TS_ASSERT(samples.sampleAtTime(11, found));
		TS_ASSERT_EQUALS(found, 3u);
		TS_ASSERT(samples.sampleAtTime(12, found));
		TS_ASSERT_EQUALS(found, 4u);
		// the last sample ends at 13
		TS_ASSERT(!samples.sampleAtTime(13, found));
		TS_ASSERT(!samples.sampleAtTime(0x7FFFFFFF, found));
	}

	void test_the_samples_of_a_description_can_come_from_another_data_reference() {
		Rig rig;
		rig.media.timeScale = 10;
		rig.describe(1, MKTAG('r', 'a', 'w', ' '), 1);
		rig.describe(1, MKTAG('r', 'a', 'w', ' '), 2);
		rig.addRun(4, 10);
		const uint32 sizes[4] = {5, 5, 5, 5};
		rig.setSizes(sizes, 4);
		rig.addChunks(0, 2, 1);
		rig.addChunks(1, 2, 2);
		const uint64 offsets[2] = {20, 40};
		rig.setOffsets(offsets, 2);
		rig.media.samples.finish();
		rig.makeFile(128, 3);
		rig.useFile();

		Common::Array<byte> other;
		other.resize(128);
		for (uint i = 0; i < other.size(); i++)
			other[i] = (byte)(i * 11 + 100);

		Common::ScopedPtr<QuickTimeModern::DataSource> second(rig.open(other));
		TS_ASSERT(second.get() != nullptr);
		if (!second)
			return;

		QuickTimeModern::SampleSource samples(rig.media, *rig.data);
		samples.addDataSource(2, *second);
		Common::Array<byte> bytes;
		TS_ASSERT_EQUALS(samples.read(1, bytes), QuickTime::kNoErr);
		TS_ASSERT(same(bytes, rig.file, 25, 5));
		TS_ASSERT_EQUALS(samples.read(2, bytes), QuickTime::kNoErr);
		TS_ASSERT(same(bytes, other, 40, 5));
		uint32 read = 0;
		TS_ASSERT_EQUALS(samples.readRun(2, 2, bytes, read), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(read, 2u);
		TS_ASSERT(same(bytes, other, 40, 10));
	}

	void test_every_structure_movie_reads_back_the_bytes_that_its_tables_name() {
		const Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		Common::Array<Common::String> paths;
		QuickTimeAtomsFiles::collect(Common::FSNode(Common::Path(folder + "/structure")), paths);
		uint tracks = 0;
		for (uint p = 0; p < paths.size(); p++) {
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(paths[p], file))
				continue;

			QuickTime::Version version = QuickTime::kVersion3_0;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			if (!QuickTime::parse(&parseStream, version, info))
				continue;

			QuickTimeModern::StreamTable streams;
			QuickTimeModern::ComponentManager manager(version);
			QuickTimeModern::registerDataHandlers(manager, streams, nullptr);
			const uint32 id = streams.add(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
			QuickTime::ComponentResult error = 0;
			Common::ScopedPtr<QuickTimeModern::DataSource> source(
				QuickTimeModern::DataSource::open(manager, QuickTimeModern::StreamTable::referenceTo(id), error));
			TS_ASSERT(source.get() != nullptr);
			if (!source)
				continue;

			for (uint t = 0; t < info.tracks.size(); t++) {
				const QuickTime::MediaInfo &media = info.tracks[t].media;
				// the media whose data is in another file are not the business of this test
				if (!media.dataRefs.empty() && !media.dataRefs[0].selfContained())
					continue;

				QuickTimeModern::SampleSource samples(media, *source);
				tracks++;
				QuickTime::TimeValue expectedStart = 0;
				for (uint32 i = 0; i < samples.sampleCount(); i++) {
					QuickTime::SampleLocation where;
					if (!samples.location(i, where))
						continue;

					Common::Array<byte> bytes;
					const QuickTime::ComponentResult result = samples.read(i, bytes);
					if (where.offset + where.size > file.size()) {
						TS_ASSERT_EQUALS(result, QuickTimeModern::kEndOfDataReached);
						continue;
					}

					TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
					TS_ASSERT(same(bytes, file, (uint)where.offset, where.size));

					QuickTime::TimeValue start = 0, duration = 0;
					if (samples.sampleTiming(i, start, duration)) {
						TS_ASSERT_EQUALS(start, expectedStart);
						expectedStart = start + duration;
						uint32 found = 0;
						if (duration > 0) {
							TS_ASSERT(samples.sampleAtTime(start, found));
							TS_ASSERT_EQUALS(found, i);
							TS_ASSERT(samples.sampleAtTime(start + duration - 1, found));
							TS_ASSERT_EQUALS(found, i);
						}
					}
				}
			}
		}

		TS_ASSERT(tracks > 0);
	}

	void test_the_samples_that_live_in_another_file_are_read_through_the_resolver_of_the_host() {
		const Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		const char *names[] = {"ext_dataref_alias.mov", "ext_dataref_url.mov"};
		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/structure/" + names[n], file))
				continue;

			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			TS_ASSERT(QuickTime::parse(&parseStream, version, info));

			QuickTimeModernSamplesTest::FolderResolver resolver(folder + "/structure");
			QuickTimeModern::StreamTable streams;
			QuickTimeModern::ComponentManager manager(version);
			QuickTimeModern::registerDataHandlers(manager, streams, &resolver);

			uint external = 0;
			for (uint t = 0; t < info.tracks.size(); t++) {
				const QuickTime::MediaInfo &media = info.tracks[t].media;
				if (media.dataRefs.empty() || media.dataRefs[0].selfContained())
					continue;

				external++;
				QuickTime::DataRef reference;
				reference.type = media.dataRefs[0].type;
				reference.path = QuickTime::dataRefPath(media.dataRefs[0]);
				QuickTime::ComponentResult error = 99;
				Common::ScopedPtr<QuickTimeModern::DataSource> source(QuickTimeModern::DataSource::open(manager, reference, error));
				TS_ASSERT(source.get() != nullptr);
				TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
				if (!source)
					continue;

				// the same bytes come from the file of the resolver read on its own
				Common::ScopedPtr<Common::SeekableReadStream> direct(resolver.open(reference));
				TS_ASSERT(direct.get() != nullptr);
				if (!direct)
					continue;

				TS_ASSERT_EQUALS(source->size(), (int32)direct->size());
				QuickTimeModern::SampleSource samples(media, *source);
				TS_ASSERT(samples.sampleCount() > 0);
				for (uint32 i = 0; i < samples.sampleCount() && i < 20; i++) {
					QuickTime::SampleLocation where;
					TS_ASSERT(samples.location(i, where));
					Common::Array<byte> bytes;
					TS_ASSERT_EQUALS(samples.read(i, bytes), QuickTime::kNoErr);
					Common::Array<byte> expected;
					expected.resize(where.size);
					direct->seek((int32)where.offset);
					TS_ASSERT_EQUALS(direct->read(expected.data(), where.size), where.size);
					TS_ASSERT(bytes.size() == expected.size() && memcmp(bytes.data(), expected.data(), bytes.size()) == 0);
				}
			}

			TS_ASSERT(external > 0);
		}

		// a reference to a file that is not there is an error of the reference
		Common::Array<byte> file;
		if (QuickTimeAtomsFiles::readWholeFile(folder + "/structure/ext_dataref_missing_file.mov", file)) {
			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			QuickTimeModernSamplesTest::FolderResolver resolver(folder + "/structure");
			QuickTimeModern::StreamTable streams;
			QuickTimeModern::ComponentManager manager(version);
			QuickTimeModern::registerDataHandlers(manager, streams, &resolver);
			if (QuickTime::parse(&parseStream, version, info)) {
				for (uint t = 0; t < info.tracks.size(); t++) {
					const QuickTime::MediaInfo &media = info.tracks[t].media;
					if (media.dataRefs.empty() || media.dataRefs[0].selfContained())
						continue;

					QuickTime::DataRef reference;
					reference.type = media.dataRefs[0].type;
					reference.path = QuickTime::dataRefPath(media.dataRefs[0]);
					QuickTime::ComponentResult error = 0;
					TS_ASSERT(QuickTimeModern::DataSource::open(manager, reference, error) == nullptr);
					TS_ASSERT_EQUALS(error, QuickTimeModern::kCouldNotResolveDataRef);
				}
			}
		}
	}

	void test_the_structure_movies_that_the_corpus_describes_have_the_tables_that_it_names() {
		const Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		// What the description of each movie says of its video track: how many samples and
		// descriptions, how the samples are chunked
		const struct {
			const char *name;
			uint32 samples;
			uint32 descriptions;
			uint32 chunks;      // 0 when the movie does not fix it
			bool constantSize;
			bool allKeyFrames;
		} movies[] = {
			{"many_samples_2000.mov", 2000, 1, 0, false, false},
			{"stsz_constant.mov", 30, 1, 0, true, false},
			{"co64_offsets.mov", 30, 1, 0, false, false},
			{"no_stss_all_keyframes.mov", 30, 1, 0, false, true},
			{"single_sample_still.mov", 1, 1, 1, false, true},
			{"stsd_multiple_descriptions.mov", 30, 3, 0, false, false},
			{"stsd_alternating_every_sample.mov", 30, 2, 30, false, false},
			{"chunk_per_sample.mov", 30, 1, 30, false, false},
			{"chunk_all_in_one.mov", 30, 1, 1, false, false}
		};
		for (uint m = 0; m < ARRAYSIZE(movies); m++) {
			Common::Array<byte> file;
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(folder + "/structure/" + movies[m].name, file));
			if (file.empty())
				continue;

			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			TS_ASSERT(QuickTime::parse(&parseStream, version, info));
			bool found = false;
			for (uint t = 0; t < info.tracks.size(); t++) {
				const QuickTime::SampleTable &table = info.tracks[t].media.samples;
				if (info.tracks[t].media.kind != QuickTime::kMediaVideo)
					continue;

				found = true;
				TS_ASSERT_EQUALS(table.sampleCount(), movies[m].samples);
				TS_ASSERT_EQUALS(table.descriptions.size(), movies[m].descriptions);
				TS_ASSERT_EQUALS(table.constantSize != 0, movies[m].constantSize);
				if (movies[m].chunks) {
					TS_ASSERT_EQUALS(table.chunkCount(), movies[m].chunks);
				} else {
					TS_ASSERT(table.chunkCount() > 0);
				}

				for (uint32 i = 0; i < table.sampleCount(); i++) {
					if (movies[m].allKeyFrames)
						TS_ASSERT(table.isSyncSample(i));

					QuickTime::SampleLocation where;
					TS_ASSERT(table.sampleLocation(i, where));
				}
			}

			TS_ASSERT(found);
		}

		// three descriptions that change every ten samples, and two that alternate
		Common::Array<byte> file;
		if (QuickTimeAtomsFiles::readWholeFile(folder + "/structure/stsd_multiple_descriptions.mov", file)) {
			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			TS_ASSERT(QuickTime::parse(&parseStream, version, info));
			TS_ASSERT(!info.tracks.empty());
			if (!info.tracks.empty()) {
				const QuickTime::MediaInfo &media = info.tracks[0].media;
				QuickTimeModern::StreamTable streams;
				QuickTimeModern::ComponentManager manager(version);
				QuickTimeModern::registerDataHandlers(manager, streams, nullptr);
				const uint32 id = streams.add(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
				QuickTime::ComponentResult error = 0;
				Common::ScopedPtr<QuickTimeModern::DataSource> source(
					QuickTimeModern::DataSource::open(manager, QuickTimeModern::StreamTable::referenceTo(id), error));
				TS_ASSERT(source.get() != nullptr);
				if (source) {
					QuickTimeModern::SampleSource samples(media, *source);
					for (uint32 i = 0; i < samples.sampleCount(); i++) {
						TS_ASSERT_EQUALS(samples.descriptionId(i), 1 + i / 10);
						TS_ASSERT(samples.description(i) != nullptr);
					}
				}
			}
		}
	}

	void test_damaged_movies_are_read_without_going_outside_what_they_hold() {
		const Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		Common::Array<Common::String> paths;
		QuickTimeAtomsFiles::collect(Common::FSNode(Common::Path(folder + "/robustness")), paths);
		uint read = 0;
		for (uint p = 0; p < paths.size(); p++) {
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(paths[p], file))
				continue;

			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::MemoryReadStream parseStream(file.data(), file.size());
			QuickTime::MovieInfo info;
			if (!QuickTime::parse(&parseStream, version, info))
				continue;

			QuickTimeModern::StreamTable streams;
			QuickTimeModern::ComponentManager manager(version);
			QuickTimeModern::registerDataHandlers(manager, streams, nullptr);
			const uint32 id = streams.add(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
			QuickTime::ComponentResult error = 0;
			Common::ScopedPtr<QuickTimeModern::DataSource> source(
				QuickTimeModern::DataSource::open(manager, QuickTimeModern::StreamTable::referenceTo(id), error));
			if (!source)
				continue;

			for (uint t = 0; t < info.tracks.size(); t++) {
				QuickTimeModern::SampleSource samples(info.tracks[t].media, *source);
				const uint32 count = MIN<uint32>(samples.sampleCount(), 4000);
				Common::Array<byte> bytes;
				for (uint32 i = 0; i < count; i++) {
					// whatever the tables say, a read answers with an error or with exactly the
					// bytes of the sample
					const QuickTime::ComponentResult result = samples.read(i, bytes);
					if (result == QuickTime::kNoErr) {
						TS_ASSERT_EQUALS(bytes.size(), samples.sampleSize(i));
					} else {
						TS_ASSERT(bytes.empty());
					}

					read++;
				}

				uint32 run = 0;
				samples.readRun(0, 1000000, bytes, run);
				QuickTime::TimeValue start = 0, length = 0;
				uint32 sample = 0;
				samples.sampleAtTime(0, sample, &start, &length);
				samples.sampleAtTime(0x7FFFFFFF, sample, &start, &length);
				uint32 other = 0;
				samples.syncAtOrBefore(count, other);
				samples.syncAfter(count, other);
			}
		}

		TS_ASSERT(read > 0);
	}
};
