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

#include "video/quicktime/common/atoms.h"
#include "test/video/quicktime/atoms_builder.h"

namespace QuickTimeAtomsSamples {

// What the tables say, expanded sample by sample the slow way.
struct Expansion {
	Common::Array<uint64> start;
	Common::Array<uint32> duration;
	Common::Array<bool> located;
	Common::Array<uint64> offset;
	Common::Array<uint32> chunk;
	Common::Array<uint32> description;
	Common::Array<uint32> firstSampleOfChunk;
};

inline uint32 sizeOf(const QuickTime::SampleTable &t, uint32 sample) {
	return t.constantSize ? t.constantSize : t.sizes[sample];
}

// The chunk walk of the original: a run lasts to the chunk before the next entry's; a run that goes
// backwards is skipped.
inline void expand(const QuickTime::SampleTable &t, uint32 sampleCount, Expansion &e) {
	e.start.resize(sampleCount);
	e.duration.resize(sampleCount);
	e.located.resize(sampleCount);
	e.offset.resize(sampleCount);
	e.chunk.resize(sampleCount);
	e.description.resize(sampleCount);
	e.firstSampleOfChunk.resize(sampleCount);
	for (uint32 i = 0; i < sampleCount; i++) {
		e.start[i] = 0;
		e.duration[i] = 0;
		e.located[i] = false;
		e.offset[i] = 0;
		e.chunk[i] = 0;
		e.description[i] = 0;
		e.firstSampleOfChunk[i] = 0;
	}

	uint32 index = 0;
	uint64 time = 0;
	for (uint i = 0; i < t.timeToSample.size(); i++) {
		for (uint32 k = 0; k < t.timeToSample[i].count && index < sampleCount; k++) {
			e.start[index] = time;
			e.duration[index] = t.timeToSample[i].duration;
			time += t.timeToSample[i].duration;
			index++;
		}
	}

	int64 chunksDone = 0;
	uint32 next = 0;
	for (uint r = 0; r < t.sampleToChunk.size(); r++) {
		int64 last = (r + 1 < t.sampleToChunk.size()) ? (int64)(int32)t.sampleToChunk[r + 1].firstChunk : (int64)t.chunkOffsets.size();
		if (last > (int64)t.chunkOffsets.size())
			last = t.chunkOffsets.size();
		if (last <= chunksDone)
			continue;

		for (int64 c = chunksDone; c < last; c++) {
			uint64 offset = t.chunkOffsets[(uint)c];
			uint32 firstOfChunk = next;
			for (uint32 k = 0; k < t.sampleToChunk[r].samplesPerChunk; k++) {
				if (next < sampleCount) {
					e.located[next] = true;
					e.offset[next] = offset;
					e.chunk[next] = (uint32)c;
					e.description[next] = t.sampleToChunk[r].descriptionId;
					e.firstSampleOfChunk[next] = firstOfChunk;
					offset += sizeOf(t, next);
				}
				next++;
			}
		}
		chunksDone = last;
	}
}

} // End of namespace QuickTimeAtomsSamples

class QuickTimeAtomsSampleTableTestSuite : public CxxTest::TestSuite {
public:
	static QuickTime::SampleTable makeTable(QuickTimeTestAtoms::Random &rng, uint32 &sampleCount) {
		QuickTime::SampleTable t;
		sampleCount = 1 + rng.below(60);

		t.hasStsz = true;
		t.declaredSamples = sampleCount;
		if (rng.below(3) == 0) {
			t.constantSize = 1 + rng.below(40);
		} else {
			for (uint32 i = 0; i < sampleCount; i++)
				t.sizes.push_back(rng.below(5) == 0 ? 0 : 1 + rng.below(300));
		}

		// time runs; sometimes a run of zero durations, sometimes less samples than 'stsz' has
		t.hasStts = true;
		uint32 remaining = sampleCount;
		if (rng.below(8) == 0 && remaining > 1)
			remaining -= 1 + rng.below(remaining - 1);
		while (remaining) {
			uint32 count = MIN<uint32>(remaining, 1 + rng.below(12));
			QuickTime::TimeToSampleEntry entry;
			entry.count = count;
			entry.duration = rng.below(4) == 0 ? 0 : 1 + rng.below(50);
			t.timeToSample.push_back(entry);
			remaining -= count;
		}
		if (rng.below(6) == 0) {
			QuickTime::TimeToSampleEntry empty;
			empty.count = 0;
			empty.duration = 7;
			t.timeToSample.insert_at(rng.below(t.timeToSample.size() + 1), empty);
		}

		// chunks: runs of a few chunk sizes, the file's 1-based numbers made 0-based
		t.hasStsc = true;
		t.hasStco = true;
		uint32 chunkCount = 1 + rng.below(30);
		for (uint32 i = 0; i < chunkCount; i++)
			t.chunkOffsets.push_back(1000 + i * 5000 + rng.below(100));

		uint32 first = 0;
		uint32 runs = 1 + rng.below(5);
		for (uint32 r = 0; r < runs && first < chunkCount + 3; r++) {
			QuickTime::SampleToChunkEntry run;
			run.firstChunk = first;
			run.samplesPerChunk = rng.below(8) == 0 ? 0 : 1 + rng.below(9);
			run.descriptionId = 1 + rng.below(3);
			t.sampleToChunk.push_back(run);
			first += 1 + rng.below(10);
		}
		if (rng.below(10) == 0 && !t.sampleToChunk.empty())
			t.sampleToChunk[t.sampleToChunk.size() - 1].firstChunk = 0xFFFFFFFFu;  // a 0 in the file

		if (rng.below(2)) {
			t.hasStss = true;
			uint32 n = rng.below(sampleCount + 2);
			for (uint32 i = 0; i < n; i++)
				t.syncSamples.push_back(rng.below(5) == 0 ? 0xFFFFFFFFu : rng.below(sampleCount + 5));
		}

		t.finish();
		return t;
	}

	void test_lookups_agree_with_the_expanded_tables() {
		QuickTimeTestAtoms::Random rng(12345);

		for (int round = 0; round < 3000; round++) {
			uint32 sampleCount;
			QuickTime::SampleTable t = makeTable(rng, sampleCount);
			QuickTimeAtomsSamples::Expansion e;
			QuickTimeAtomsSamples::expand(t, sampleCount, e);

			TS_ASSERT_EQUALS(t.sampleCount(), sampleCount);

			uint64 timed = 0;
			uint64 duration = 0;
			for (uint i = 0; i < t.timeToSample.size(); i++) {
				timed += t.timeToSample[i].count;
				duration += (uint64)t.timeToSample[i].count * t.timeToSample[i].duration;
			}
			TS_ASSERT_EQUALS(t.timedSampleCount(), timed);
			TS_ASSERT_EQUALS(t.totalDuration(), duration);
			TS_ASSERT_EQUALS(t.timingCoversAllSamples(), timed >= sampleCount);

			uint32 covered = 0;
			for (uint32 i = 0; i < sampleCount; i++) {
				uint64 start = 0;
				uint32 length = 0;
				bool timedSample = t.sampleTiming(i, start, length);
				TS_ASSERT_EQUALS(timedSample, i < timed);
				if (timedSample) {
					TS_ASSERT_EQUALS(start, e.start[i]);
					TS_ASSERT_EQUALS(length, e.duration[i]);
				}

				QuickTime::SampleLocation location;
				bool located = t.sampleLocation(i, location);
				TS_ASSERT_EQUALS(located, (bool)e.located[i]);
				if (e.located[i]) {
					covered++;
					TS_ASSERT_EQUALS(location.offset, e.offset[i]);
					TS_ASSERT_EQUALS(location.chunk, e.chunk[i]);
					TS_ASSERT_EQUALS(location.descriptionId, e.description[i]);
					TS_ASSERT_EQUALS(location.size, QuickTimeAtomsSamples::sizeOf(t, i));

					QuickTime::ChunkInfo chunk;
					TS_ASSERT(t.chunkOfSample(i, chunk));
					TS_ASSERT_EQUALS(chunk.index, e.chunk[i]);
					TS_ASSERT_EQUALS(chunk.firstSample, e.firstSampleOfChunk[i]);
					TS_ASSERT_EQUALS(chunk.offset, t.chunkOffsets[e.chunk[i]]);
				}
				TS_ASSERT_EQUALS(t.sampleSize(i), QuickTimeAtomsSamples::sizeOf(t, i));
			}
			TS_ASSERT_EQUALS(t.chunksCoverAllSamples(), covered == sampleCount);
			TS_ASSERT_EQUALS(t.sampleSize(sampleCount), 0u);

			// the last sample that starts at or before a time
			uint32 usable = (uint32)MIN<uint64>(sampleCount, timed);
			uint64 horizon = duration + 20;
			for (uint64 time = 0; time < horizon; time += 1 + rng.below(7)) {
				uint32 expected = 0;
				for (uint32 i = 0; i < usable; i++) {
					if (e.start[i] <= time)
						expected = i;
				}
				TS_ASSERT_EQUALS(t.sampleAtTime((int64)time), usable ? expected : 0u);
			}
			TS_ASSERT_EQUALS(t.sampleAtTime(-1), 0u);
			TS_ASSERT_EQUALS(t.sampleAtTime(-100000), 0u);

			uint32 chunkTotal = t.chunkCount();
			TS_ASSERT_EQUALS(chunkTotal, t.chunkOffsets.size());
			for (uint32 c = 0; c < chunkTotal; c++) {
				QuickTime::ChunkInfo info;
				if (!t.chunk(c, info))
					continue;
				TS_ASSERT_EQUALS(info.index, c);
				TS_ASSERT_EQUALS(info.offset, t.chunkOffsets[c]);
			}
			QuickTime::ChunkInfo beyond;
			TS_ASSERT(!t.chunk(chunkTotal, beyond));

			for (uint32 i = 0; i < sampleCount + 3; i++) {
				bool expected;
				if (i >= sampleCount) {
					expected = false;
				} else if (t.syncSamples.empty()) {
					expected = true;
				} else {
					expected = false;
					for (uint k = 0; k < t.syncSamples.size(); k++)
						expected = expected || t.syncSamples[k] == i;
				}
				TS_ASSERT_EQUALS(t.isSyncSample(i), expected);

				uint32 before = 0;
				bool haveBefore = false;
				uint32 after = 0;
				bool haveAfter = false;
				if (i < sampleCount) {
					for (uint32 s = 0; s < sampleCount; s++) {
						if (!t.isSyncSample(s))
							continue;
						if (s <= i) {
							before = s;
							haveBefore = true;
						} else if (!haveAfter) {
							after = s;
							haveAfter = true;
						}
					}
				}

				uint32 found = 12345;
				TS_ASSERT_EQUALS(t.syncSampleAtOrBefore(i, found), haveBefore);
				if (haveBefore)
					TS_ASSERT_EQUALS(found, before);
				found = 12345;
				TS_ASSERT_EQUALS(t.syncSampleAfter(i, found), haveAfter);
				if (haveAfter)
					TS_ASSERT_EQUALS(found, after);
			}
		}
	}

	void test_the_chunks_of_a_regular_table_are_those_of_the_sound_loader() {
		// the sound code of the original gives every chunk the samples of the entry in force and
		// moves to the next entry after the chunk before the one where it starts
		QuickTimeTestAtoms::Random rng(4711);

		for (int round = 0; round < 2000; round++) {
			QuickTime::SampleTable t;
			t.hasStsz = true;
			t.hasStsc = true;
			t.hasStco = true;
			t.constantSize = 1;

			uint32 chunkCount = 1 + rng.below(40);
			for (uint32 i = 0; i < chunkCount; i++)
				t.chunkOffsets.push_back(100 + i * 1000);

			uint32 first = 0;
			uint32 runs = 1 + rng.below(6);
			for (uint32 r = 0; r < runs; r++) {
				QuickTime::SampleToChunkEntry entry;
				entry.firstChunk = first;
				entry.samplesPerChunk = 1 + rng.below(5000);
				entry.descriptionId = 1;
				t.sampleToChunk.push_back(entry);
				first += 1 + rng.below(12);
			}
			t.declaredSamples = 1;
			t.finish();

			uint32 entryIndex = 0;
			uint32 firstSample = 0;
			for (uint32 i = 0; i < chunkCount; i++) {
				uint32 samplesPerChunk = t.sampleToChunk[entryIndex].samplesPerChunk;

				QuickTime::ChunkInfo chunk;
				TS_ASSERT(t.chunk(i, chunk));
				TS_ASSERT_EQUALS(chunk.firstSample, firstSample);
				TS_ASSERT_EQUALS(chunk.sampleCount, samplesPerChunk);
				TS_ASSERT_EQUALS(chunk.offset, t.chunkOffsets[i]);

				firstSample += samplesPerChunk;
				// the file numbers chunks from 1
				if (entryIndex + 1 < t.sampleToChunk.size() && t.sampleToChunk[entryIndex + 1].firstChunk + 1 <= i + 2)
					entryIndex++;
			}
		}
	}

	void test_the_example_of_a_video_track() {
		// three samples per chunk, then two: samples 0 to 5 in chunks 0 and 1, 6 to 9 in chunks 2
		// and 3; sample i is 10 + i bytes
		QuickTime::SampleTable t;
		t.hasStsz = true;
		t.hasStts = true;
		t.hasStsc = true;
		t.hasStco = true;
		t.declaredSamples = 10;
		for (uint32 i = 0; i < 10; i++)
			t.sizes.push_back(10 + i);
		QuickTime::TimeToSampleEntry run;
		run.count = 10;
		run.duration = 40;
		t.timeToSample.push_back(run);

		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = 0;
		entry.samplesPerChunk = 3;
		entry.descriptionId = 1;
		t.sampleToChunk.push_back(entry);
		entry.firstChunk = 2;
		entry.samplesPerChunk = 2;
		entry.descriptionId = 2;
		t.sampleToChunk.push_back(entry);
		t.chunkOffsets.push_back(100);
		t.chunkOffsets.push_back(200);
		t.chunkOffsets.push_back(300);
		t.chunkOffsets.push_back(400);
		t.finish();

		QuickTime::SampleLocation location;
		TS_ASSERT(t.sampleLocation(0, location));
		TS_ASSERT_EQUALS(location.offset, 100u);
		TS_ASSERT(t.sampleLocation(2, location));
		TS_ASSERT_EQUALS(location.offset, 100u + 10 + 11);
		TS_ASSERT_EQUALS(location.size, 12u);
		TS_ASSERT(t.sampleLocation(3, location));
		TS_ASSERT_EQUALS(location.offset, 200u);
		TS_ASSERT_EQUALS(location.chunk, 1u);
		TS_ASSERT_EQUALS(location.descriptionId, 1u);
		TS_ASSERT(t.sampleLocation(7, location));
		TS_ASSERT_EQUALS(location.offset, 300u + 16);
		TS_ASSERT_EQUALS(location.chunk, 2u);
		TS_ASSERT_EQUALS(location.descriptionId, 2u);
		TS_ASSERT(t.sampleLocation(9, location));
		TS_ASSERT_EQUALS(location.offset, 400u + 18);
		TS_ASSERT(!t.sampleLocation(10, location));

		TS_ASSERT_EQUALS(t.sampleAtTime(0), 0u);
		TS_ASSERT_EQUALS(t.sampleAtTime(39), 0u);
		TS_ASSERT_EQUALS(t.sampleAtTime(40), 1u);
		TS_ASSERT_EQUALS(t.sampleAtTime(399), 9u);
		TS_ASSERT_EQUALS(t.sampleAtTime(5000), 9u);
		TS_ASSERT(t.isSyncSample(4));
	}

	void test_constant_sizes_need_no_table_for_huge_tracks() {
		// 20 hours of 44.1 kHz mono sound: one sample per frame
		QuickTime::SampleTable t;
		t.hasStsz = true;
		t.hasStts = true;
		t.hasStsc = true;
		t.hasStco = true;
		t.constantSize = 2;
		t.declaredSamples = 20u * 3600 * 44100;
		QuickTime::TimeToSampleEntry run;
		run.count = t.declaredSamples;
		run.duration = 1;
		t.timeToSample.push_back(run);
		QuickTime::SampleToChunkEntry entry;
		entry.firstChunk = 0;
		entry.samplesPerChunk = 4410;
		entry.descriptionId = 1;
		t.sampleToChunk.push_back(entry);
		for (uint32 i = 0; i < 20u * 3600 * 10; i++)
			t.chunkOffsets.push_back(1000 + (uint64)i * 8820);
		t.finish();

		TS_ASSERT_EQUALS(t.sampleCount(), 3175200000u);
		TS_ASSERT(t.chunksCoverAllSamples());

		QuickTime::SampleLocation location;
		TS_ASSERT(t.sampleLocation(3175199999u, location));
		TS_ASSERT_EQUALS(location.chunk, 719999u);
		TS_ASSERT_EQUALS(location.offset, 1000u + (uint64)719999 * 8820 + 4409 * 2);
		TS_ASSERT_EQUALS(t.sampleAtTime(1234567890), 1234567890u);
	}

	void test_sample_table_of_a_parsed_movie() {
		Common::Array<QuickTimeTestAtoms::TrackSpec> tracks;
		QuickTimeTestAtoms::TrackSpec v = QuickTimeTestAtoms::videoTrack(12, 40, 600, 5);
		v.chunks.clear();
		v.chunks.push_back(QuickTimeTestAtoms::ChunkSpec(1, 1, 1));
		tracks.push_back(v);

		QuickTimeTestAtoms::MovieStream movie(QuickTimeTestAtoms::movieFile(600, 480, tracks));
		QuickTime::MovieInfo info;
		TS_ASSERT(QuickTime::parse(movie.stream(), QuickTime::kVersion2_12, info));

		const QuickTime::SampleTable &t = info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(t.sampleCount(), 12u);
		TS_ASSERT(t.isSyncSample(0));
		TS_ASSERT(!t.isSyncSample(4));
		TS_ASSERT(t.isSyncSample(5));
		TS_ASSERT(t.isSyncSample(10));
		TS_ASSERT_EQUALS(t.sampleAtTime(1 * 40 + 3), 1u);

		QuickTime::SampleLocation location;
		TS_ASSERT(t.sampleLocation(3, location));
		TS_ASSERT_EQUALS(location.offset, 1000u + 3 * 200);
		TS_ASSERT_EQUALS(location.size, 103u);
		uint32 sync;
		TS_ASSERT(t.syncSampleAtOrBefore(9, sync));
		TS_ASSERT_EQUALS(sync, 5u);
		TS_ASSERT(t.syncSampleAfter(5, sync));
		TS_ASSERT_EQUALS(sync, 10u);
		TS_ASSERT(!t.syncSampleAfter(10, sync));
	}
};
