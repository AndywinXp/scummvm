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

#include "test/video/quicktime/modern_tween_support.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/tween.h"

// The tween handler on a track of known samples: the tracks that it modifies and the inputs that it
// finds in their input maps, the values that it hands them as the time goes, what it does where the
// media ends, a sample that is compressed, the steps of the controller, and the tween track of the
// corpus.

class QuickTimeModernTweenHandlerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::TweenMediaHandler TweenMediaHandler;
	typedef QuickTimeModernTweenTest::AtomBuilder AtomBuilder;
	typedef QuickTimeModernTweenTest::Bytes Bytes;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	// The track that takes the values: it records them
	class Target : public QuickTimeModern::MediaHandler {
	public:
		struct Call {
			int32 input;
			bool hasData;
			Common::Array<byte> bytes;
		};

		QuickTime::OSType mediaType() const override { return MKTAG('t', 'e', 's', 't'); }
		QuickTime::ComponentResult initialize(QuickTimeModern::MediaHost &host, const QuickTimeModern::MediaInit &init) override { return QuickTime::kNoErr; }
		QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override { return QuickTime::kNoErr; }

		QuickTime::ComponentResult setInputData(int32 inputIndex, const byte *data, uint32 size) override {
			Call call;
			call.input = inputIndex;
			call.hasData = data != nullptr;
			for (uint32 i = 0; data && i < size; i++)
				call.bytes.push_back(data[i]);

			_calls.push_back(call);
			return QuickTime::kNoErr;
		}

		int16 shortAt(uint call) const { return (int16)READ_UINT16(_calls[call].bytes.data()); }

		Common::Array<Call> _calls;
	};

	static Common::Array<byte> shortTweenSample(int from, int to) {
		Common::Array<AtomBuilder> atoms;
		AtomBuilder twen("twen", 1);
		twen.child(AtomBuilder("twnt", 1).data(Bytes().u32(1))).child(AtomBuilder("data", 1).data(Bytes().u16(from).u16(to)));
		atoms.push_back(twen);
		return QuickTimeModernTweenTest::makeContainer(atoms);
	}

	// The description of the media: a version, and the compressor when the samples have one
	static Common::Array<byte> description(uint32 compressor) {
		Bytes bytes;
		bytes.u32(0);
		if (compressor)
			bytes.u32(compressor);

		return bytes.bytes();
	}

	// The track that is modified: it refers to the tween track, and its input map has one input
	static void addTarget(QuickTimeModernTweenTest::Host &host, int32 tweenId, bool matchingInput) {
		host._track.id = 1;
		QuickTime::TrackInfo tweenTrack = host._track;
		host._movieInfo.tracks.clear();
		host._movieInfo.tracks.push_back(tweenTrack);

		QuickTime::TrackInfo target;
		target.id = 2;
		QuickTime::TrackReference reference;
		reference.type = MKTAG('s', 's', 'r', 'c');
		reference.trackIds.push_back(1);
		target.references.push_back(reference);

		// The input map: input 1 of the type of a balance, with the tween that makes it
		Common::Array<AtomBuilder> inputs;
		AtomBuilder input(0x0000696Eu, matchingInput ? 1 : -3);
		input.child(AtomBuilder(0x00007479u, 1).data(Bytes().u32(QuickTimeModern::kInputBalance)));
		input.child(AtomBuilder("subi", 1).data(Bytes().u32((uint32)tweenId)));
		inputs.push_back(input);
		target.media.inputMap = QuickTimeModernTweenTest::makeContainer(inputs);
		host._movieInfo.tracks.push_back(target);
	}

	static QuickTime::ComponentResult startHandler(TweenMediaHandler &handler, QuickTimeModernTweenTest::Host &host) {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = host.movieTimeScale();
		init.mediaTimeScale = 600;
		init.movieDuration = host.movieDuration();
		init.trackDuration = host.movieDuration();
		init.mediaDuration = host.movieDuration();
		init.effectiveRate = 0x10000;
		return handler.initialize(host, init);
	}

	// A host with a tween track of the samples, a target for the inputs and the handler started and
	// active
	struct Rig {
		QuickTimeModernTweenTest::Host host;
		Target target;
		TweenMediaHandler handler;

		explicit Rig(QuickTime::Version version = QuickTime::kVersion3_0) : host(version) {}
	};

	void make(Rig &rig, const Common::Array<Common::Array<byte> > &samples, const Common::Array<uint32> &durations, uint32 compressor = 0) {
		rig.host.makeSamples(samples, durations, QuickTimeModern::kTweenMediaType, description(compressor));
		addTarget(rig.host, 1, true);
		rig.host._target = &rig.target;
		rig.host._targetId = 2;
		TS_ASSERT_EQUALS(startHandler(rig.handler, rig.host), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.handler.setActive(true), QuickTime::kNoErr);
	}

	static uint32 task(Rig &rig, QuickTime::TimeValue time, uint32 flags = 0) {
		rig.host._timeBase->setValue(time, 600);
		uint32 result = 0;
		TS_ASSERT_EQUALS(rig.handler.task(flags, time, result), QuickTime::kNoErr);
		return result;
	}

public:
	// The track is told which tracks it modifies: the references 'ssrc' of the other tracks that
	// name it, and the input of each, with the tween that the input map names (the first tween
	// without a sub input); a track that nobody modifies is not marked as one that changes matrices
	void testInputsOfTheTrack() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(shortTweenSample(0, 600));
		durations.push_back(3600);
		make(rig, samples, durations);

		TS_ASSERT_EQUALS(rig.handler.sourceCount(), 1u);
		TS_ASSERT_EQUALS(rig.handler.source(0).trackId, 2u);
		TS_ASSERT_EQUALS(rig.handler.source(0).inputIndex, 1);
		TS_ASSERT_EQUALS(rig.handler.source(0).tweenId, 1);
		TS_ASSERT(rig.host._matrixDirty);

		// An input map whose inputs have other numbers than the references: the inputs with a
		// negative id are the ones
		QuickTimeModernTweenTest::Host other;
		other.makeSample(shortTweenSample(0, 600), 3600, QuickTimeModern::kTweenMediaType, description(0));
		addTarget(other, 5, false);
		TweenMediaHandler second;
		TS_ASSERT_EQUALS(startHandler(second, other), QuickTime::kNoErr);
		second.rebuildInputMap();
		TS_ASSERT_EQUALS(second.sourceCount(), 1u);
		TS_ASSERT_EQUALS(second.source(0).inputIndex, -3);
		TS_ASSERT_EQUALS(second.source(0).tweenId, 5);

		// A track that nobody refers to
		QuickTimeModernTweenTest::Host alone;
		alone.makeSample(shortTweenSample(0, 600), 3600, QuickTimeModern::kTweenMediaType, description(0));
		TweenMediaHandler third;
		TS_ASSERT_EQUALS(startHandler(third, alone), QuickTime::kNoErr);
		third.setActive(true);
		TS_ASSERT_EQUALS(third.sourceCount(), 0u);
		TS_ASSERT(!alone._matrixDirty);
	}

	// The value goes to the track as the time goes: the percent of the sample's time, and nothing
	// again for a time that has been served
	void testValuesAsTimeGoes() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(shortTweenSample(0, 600));
		durations.push_back(3600);
		make(rig, samples, durations);

		task(rig, 0);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 1u);
		TS_ASSERT_EQUALS(rig.target._calls[0].input, 1);
		TS_ASSERT_EQUALS(rig.target.shortAt(0), 0);

		task(rig, 1800);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 2u);
		TS_ASSERT_EQUALS(rig.target.shortAt(1), 300);

		// The same time again: the value is the same and it is not given again
		task(rig, 1800);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 2u);

		task(rig, 2700);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 3u);
		TS_ASSERT_EQUALS(rig.target.shortAt(2), 450);

		// Nothing is served for a task that only asks whether a frame is due
		task(rig, 2000, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 3u);
	}

	// Where the media ends the tracks are told that there is no value, once; the tween goes on when
	// the media comes back
	void testNoMediaClearsTheInputs() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(shortTweenSample(0, 600));
		durations.push_back(3600);
		make(rig, samples, durations);
		rig.host.setMovieDuration(7200);

		task(rig, 100);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 1u);

		task(rig, 4000);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 2u);
		TS_ASSERT(!rig.target._calls[1].hasData);

		task(rig, 5000);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 2u);

		task(rig, 200);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 3u);
		TS_ASSERT(rig.target._calls[2].hasData);
	}

	// At the end of the segment the last tick of the media is the time
	void testEndOfTheSegment() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(shortTweenSample(0, 600));
		durations.push_back(3600);
		make(rig, samples, durations);
		rig.handler.setActiveSegment(0, 3600);

		task(rig, 3599);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 1u);

		// The time of the task is the end of the movie, which the media does not reach: the value
		// is the one of the last tick
		task(rig, 3600, QuickTimeModern::kTaskAtEnd);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 1u);
	}

	// Each sample has its own tweens: a time in the second sample is served from its atoms
	void testSecondSample() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(shortTweenSample(0, 100));
		durations.push_back(1000);
		samples.push_back(shortTweenSample(1000, 2000));
		durations.push_back(1000);
		make(rig, samples, durations);

		task(rig, 500);
		TS_ASSERT_EQUALS(rig.target.shortAt(0), 50);
		task(rig, 1500);
		TS_ASSERT_EQUALS(rig.target.shortAt(1), 1500);
		task(rig, 500);
		TS_ASSERT_EQUALS(rig.target.shortAt(2), 50);
	}

	// A sample that is compressed: the size that it has expanded and a zlib stream
	void testCompressedSample() {
		Common::Array<byte> plain = shortTweenSample(0, 600);

		// The zlib stream of a stored block: the header, the block with its length, and the Adler
		// checksum of the bytes
		Bytes compressed;
		compressed.u32(plain.size());
		compressed.u8(0x78).u8(0x01).u8(0x01).u8(plain.size() & 0xFF).u8(plain.size() >> 8).u8(~plain.size() & 0xFF).u8((~plain.size() >> 8) & 0xFF);
		uint32 a = 1, b = 0;
		for (uint i = 0; i < plain.size(); i++) {
			compressed.u8(plain[i]);
			a = (a + plain[i]) % 65521;
			b = (b + a) % 65521;
		}

		compressed.u32((b << 16) | a);

		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(compressed.bytes());
		durations.push_back(3600);
		make(rig, samples, durations, MKTAG('z', 'l', 'i', 'b'));

		task(rig, 1800);
		TS_ASSERT_EQUALS(rig.target._calls.size(), 1u);
		TS_ASSERT_EQUALS(rig.target.shortAt(0), 300);

		// A compressor that is not known: the sample cannot be read
		Rig other;
		samples[0] = plain;
		make(other, samples, durations, MKTAG('m', 'l', 'z', ' '));
		other.host._timeBase->setValue(1800, 600);
		uint32 result = 0;
		TS_ASSERT_EQUALS(other.handler.task(0, 1800, result), QuickTimeModern::kCantFindHandler);
		TS_ASSERT_EQUALS(other.target._calls.size(), 0u);
	}

	// The steps of the controller: a tween track has them from 4.1.2, at multiples of thirty units
	// of the media
	void testSteps() {
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Rig rig(versions[v]);
			Common::Array<Common::Array<byte> > samples;
			Common::Array<uint32> durations;
			samples.push_back(shortTweenSample(0, 600));
			durations.push_back(3600);
			make(rig, samples, durations);

			const bool steps = versions[v] != QuickTime::kVersion3_0;
			TS_ASSERT_EQUALS(rig.handler.hasCharacteristic(MKTAG('s', 't', 'e', 'p')), steps);
			if (!steps)
				continue;

			// A step is a twentieth of the 600 units of the second, and the time is first brought
			// to a multiple of 30
			QuickTime::TimeValue duration = 0;
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep, 100, 0x10000, &duration), 100 / 30 * 30 + 2 * 20);
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep, 90, 0x10000, &duration), 90 + 20);
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep | QuickTime::kNextTimeEdgeOK, 90, 0x10000, &duration), 90);
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep, 100, -0x10000, &duration), 90 - 20);
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep, 5, -0x10000, &duration), 0);
			TS_ASSERT_EQUALS(rig.handler.nextInterestingTime(QuickTime::kNextTimeStep, 3590, 0x10000, &duration), 3600);
		}
	}

	// The steps against what QuickTime answered for a grid of flags, rates and times, on the media
	// of the corpus tween track (600 units a second, 3600 long); QuickTime has them from 4.1.2
	void testStepsAgainstQuickTime() {
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (folder.empty())
			return;

		static const struct {
			QuickTime::Version version;
			const char *file;
		} releases[] = {{QuickTime::kVersion4_12, "tweensteps_4.txt"}, {QuickTime::kVersion5_02, "tweensteps_5.txt"}};

		for (uint v = 0; v < ARRAYSIZE(releases); v++) {
			Rig rig(releases[v].version);
			Common::Array<Common::Array<byte> > samples;
			Common::Array<uint32> durations;
			samples.push_back(shortTweenSample(0, 600));
			durations.push_back(3600);
			make(rig, samples, durations);

			const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(folder + "/" + releases[v].file);
			TS_ASSERT(lines.size() > 500);
			uint failures = 0;
			for (uint i = 0; i < lines.size(); i++) {
				const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
				if (fields.size() < 5)
					continue;

				// QuickTime answers the step of the media for any flags; the media only asks it for
				// a step
				const int32 flags = atoi(fields[0].c_str());
				if (!(flags & QuickTime::kNextTimeStep))
					continue;

				QuickTime::TimeValue duration = 0;
				const QuickTime::TimeValue answer = rig.handler.nextInterestingTime(flags, atoi(fields[2].c_str()), atoi(fields[1].c_str()), &duration);
				if (answer != atoi(fields[4].c_str()) && failures++ < 6)
					TS_FAIL(Common::String::format("release %d: %s gave %d", (int)releases[v].version, lines[i].c_str(), (int)answer).c_str());
			}

			TS_ASSERT_EQUALS(failures, 0u);
		}
	}

	// The tween track of the corpus: the input map of the audio track that it modifies has its
	// input atom where the root atom of the container should be, so that QuickTime finds no input
	// in it, and neither does this: the track modifies nothing, in all the releases
	void testCorpusMovie() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		if (movies.empty())
			return;

		Common::Array<byte> file;
		TS_ASSERT(QuickTimeModernTweenTest::readFile(movies + "/handlers/tween_volume_fade_in.mov", file));
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			QuickTimeModernMediaTest::ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(versions[v], options));
			QuickTimeModern::ModernMovie *movie = static_cast<QuickTimeModern::ModernMovie *>(
				runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			TweenMediaHandler *handler = nullptr;
			for (uint i = 0; i < movie->trackCount() && !handler; i++) {
				QuickTimeModern::MediaHandler *candidate = movie->trackAt(i)->handler();
				if (candidate && candidate->mediaType() == QuickTimeModern::kTweenMediaType)
					handler = static_cast<TweenMediaHandler *>(candidate);
			}

			TS_ASSERT(handler != nullptr);
			if (handler) {
				movie->setActive(true);
				TS_ASSERT_EQUALS(handler->sourceCount(), 0u);
			}

			runtime->closeMovie(movie);
		}
	}
};
