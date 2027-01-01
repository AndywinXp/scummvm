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

#ifndef TEST_VIDEO_QUICKTIME_DECODER_CORPUS_MOVIE_H
#define TEST_VIDEO_QUICKTIME_DECODER_CORPUS_MOVIE_H

// What is compared for one movie of the corpus in one release, apart from the sound.

#include "test/video/quicktime/decoder_corpus_sound.h"

namespace QuickTimeDecoderCorpusTest {

/** The frames of a movie that are decoded and compared in a test. */
static const uint kMaxFrames = 600;

/** The frames that are compared after a seek. */
static const uint kSeekFrames = 8;

/** The frames of a movie in order, as the decoder gave them. */
struct FrameRun {
	Common::Array<uint64> hashes;
	Common::Array<int32> movieTimes; // The time of the movie after each picture.
	Common::String problem;          // The first thing that was wrong with a picture; empty when nothing was.
	uint total;                      // The frames that the movie has, of which the first kMaxFrames are in the run.

	FrameRun() : total(0) {}

	bool complete() const { return total <= kMaxFrames; }
};

/**
 * The times at which the movie says that its picture changes: every answer that the search for the
 * next sample gives from any time of the movie (from the times of a long movie that are a multiple
 * of a step, which finds the same answers where the search is exact). With the search that does not
 * stop at the end of the active segment, it is the whole table of the original.
 *
 * @param movesForward  Set to false when a search answers with a time that is not after the time
 *                      that it started from.
 */
inline void listTimes(QuickTime::Movie *movie, bool ignoreActiveSegment, Common::Array<int32> &times, bool &movesForward) {
	uint32 flags = QuickTime::kNextTimeMediaSample;
	if (ignoreActiveSegment)
		flags |= QuickTime::kNextTimeIgnoreActiveSegment;

	movesForward = true;
	const int32 duration = movie->duration();
	const int32 step = duration > 400000 ? duration / 400000 + 1 : 1;
	QuickTime::TimeValue length = 0;

	// What the search from each time answers, up to the last answer. From time 0 there are two: the
	// picture at 0 and the one after it
	const int32 atStart = movie->nextInterestingTime(flags | QuickTime::kNextTimeEdgeOK, 0, 0x10000, &length);
	if (atStart >= 0)
		times.push_back(atStart);

	for (int32 from = 0; from <= duration || (!times.empty() && from <= times.back()); from += step) {
		const int32 answer = movie->nextInterestingTime(flags, from, 0x10000, &length);
		if (answer >= 0 && (times.empty() || answer > times.back()))
			times.push_back(answer);
	}

	// What a walk that goes from one answer to the next finds
	int32 time = 0;
	uint32 walkFlags = flags | QuickTime::kNextTimeEdgeOK;
	for (uint count = 0; count < times.size() + 2; count++) {
		const int32 next = movie->nextInterestingTime(walkFlags, time, 0x10000, &length);
		if (next < 0)
			break;

		if (count != 0 && next <= time)
			movesForward = false;

		time = MAX(next, time + (count != 0 ? 1 : 0));
		walkFlags &= ~QuickTime::kNextTimeEdgeOK;
	}
}

/**
 * The index of the frame that is on screen at a time: the last that starts at
 * or before it.
 */
inline uint frameAt(const Common::Array<int32> &starts, int32 time) {
	uint found = 0;
	for (uint i = 0; i < starts.size(); i++) {
		if (starts[i] <= time)
			found = i;
	}

	return found;
}

class MovieSurvey {
public:
	MovieSurvey(uint release, World &world, Findings &findings, const Results &results, const FrameTimes &times, const SoundVariants &variants) :
			_world(world), _runtime(nullptr), _findings(findings), _results(results), _times(times), _sound(release, world, findings, variants), _opened(0),
			_earliest(0), _latest(0), _earliestSound(0), _latestSound(0) {}

	uint opened() const { return _opened; }

	/**
	 * How far from their time the frames of the movies were shown when they
	 * played, in milliseconds.
	 */
	Common::String timing() const {
		return Common::String::format("  frames are shown %d to %d ms from their time without sound, %d to %d with sound\n", _earliest, _latest, _earliestSound,
			_latestSound);
	}

	/**
	 * Plays the movie of a file through decoders over a runtime and compares what comes out with
	 * what the original made of it. Every movie has a runtime of its own, so that what one movie
	 * leaves in a runtime is not what the next one is played over.
	 */
	void run(QuickTime::Runtime *runtime, const Common::String &name, const Common::Array<byte> &file) {
		_runtime = runtime;
		_sound.setRuntime(runtime);
		const MovieResults *reference = _results.find(name);
		const Common::String status = reference && !reference->frames.empty() ? reference->frames[0].status : Common::String();
		const bool originalOpens = status == "ok" || status == "sound-only" || status == "decode-failed";

		QuickTime::Decoder decoder(_runtime);
		const bool opened = decoder.loadStream(makeStream(file));
		if (originalOpens || status == "open-failed") {
			_findings.compare(kCheckOpen, name, opened == originalOpens, Common::String::format("the original %s the movie, the decoder %s it",
				originalOpens ? "opens" : "refuses", opened ? "opens" : "refuses"));
		}

		if (!opened)
			return;

		_opened++;
		Common::Array<int32> walked;
		bool movesForward = true;
		listTimes(decoder.movie(), false, walked, movesForward);
		_findings.compare(kCheckInfo, name, movesForward, "a search for the next time of a picture answers with the time that it started from");
		checkInformation(name, decoder, reference, walked);

		FrameRun run;
		checkFrames(name, decoder, walked, run);
		checkPictures(name, reference, file);
		checkSeeks(name, decoder, run);
		checkPlaying(name, decoder, run);
		decoder.close();
		_sound.run(name, reference, file);
	}

private:
	void checkInformation(const Common::String &name, QuickTime::Decoder &decoder, const MovieResults *reference, const Common::Array<int32> &walked) {
		QuickTime::Movie *movie = decoder.movie();
		const Common::Rect box = movie->box();
		const bool hasVideo = decoder.getFrameCount() != 0;

		const int wantedWidth = hasVideo ? box.width() : 0;
		const int wantedHeight = hasVideo ? box.height() : 0;
		_findings.compare(kCheckInfo, name, decoder.getWidth() == wantedWidth && decoder.getHeight() == wantedHeight,
			Common::String::format("the decoder says %dx%d, the movie box is %dx%d", decoder.getWidth(), decoder.getHeight(), wantedWidth, wantedHeight));

		const int wantedMs = Audio::Timestamp(0, movie->duration(), movie->timeScale()).msecs();
		_findings.compare(kCheckInfo, name, decoder.getDuration().msecs() == wantedMs, Common::String::format("the decoder says %d ms, the movie lasts %d ms",
			decoder.getDuration().msecs(), wantedMs));

		_findings.compare(kCheckInfo, name, decoder.getFrameCount() == walked.size(),
			Common::String::format("the decoder counts %u frames, the movie has %u times", decoder.getFrameCount(), walked.size()));

		// The rate of the pictures that the decoder reports follows from the same numbers
		if (hasVideo && wantedMs > 0) {
			const uint rate = (uint)((uint64)decoder.getFrameCount() * 1000000 / wantedMs);
			const uint wantedRate = (uint)((uint64)walked.size() * 1000000 / wantedMs);
			_findings.compare(kCheckInfo, name, rate == wantedRate,
				Common::String::format("a rate of %u frames in 1000 seconds, the movie has %u", rate, wantedRate));
		}

		const Common::Array<int32> *listed = _times.find(name);
		if (listed) {
			Common::Array<int32> table;
			bool ignored = true;
			listTimes(movie, true, table, ignored);
			_findings.compare(kCheckInfo, name, *listed == table, Common::String::format("the movie has %u frame times, the original lists %u", table.size(),
				listed->size()));
		}

		if (!reference)
			return;

		for (uint i = 0; i < reference->frames.size(); i++) {
			const FrameRow &row = reference->frames[i];
			if (row.timeScale == 0)
				continue;

			_findings.compare(kCheckInfo, name, movie->timeScale() == row.timeScale && movie->duration() == row.duration,
				Common::String::format("time scale %d duration %d, the original has %d and %d", movie->timeScale(), (int)movie->duration(), row.timeScale,
					row.duration));

			if (row.hasPicture() && hasVideo)
				_findings.compare(kCheckInfo, name, box.width() == row.width && box.height() == row.height,
					Common::String::format("a picture of %dx%d, the original has %dx%d", box.width(), box.height(), row.width, row.height));

			break;
		}
	}

	void checkFrames(const Common::String &name, QuickTime::Decoder &decoder, const Common::Array<int32> &walked, FrameRun &run) {
		QuickTime::Movie *movie = decoder.movie();
		const Graphics::PixelFormat format = decoder.getPixelFormat();

		_findings.compare(kCheckFrames, name, decoder.getCurFrame() == -1 && !decoder.isPlaying() && decoder.isSeekable() && decoder.isRewindable(),
			"a decoder that was just loaded is not at a frame, not playing, and seekable");

		while (!decoder.endOfVideo() && run.hashes.size() < kMaxFrames) {
			const int index = (int)run.hashes.size();
			const Graphics::Surface *frame = decoder.decodeNextFrame();
			if (!frame) {
				run.problem = Common::String::format("no picture as frame %d", index);
				break;
			}

			if (run.problem.empty() && (frame->w != decoder.getWidth() || frame->h != decoder.getHeight()))
				run.problem = Common::String::format("frame %d is %dx%d, the decoder says %dx%d", index, frame->w, frame->h, decoder.getWidth(),
					decoder.getHeight());
			else if (run.problem.empty() && frame->format != format)
				run.problem = Common::String::format("frame %d has another pixel format than the decoder says", index);
			else if (run.problem.empty() && decoder.getCurFrame() != index)
				run.problem = Common::String::format("after frame %d the decoder says that it is at frame %d", index, decoder.getCurFrame());

			run.hashes.push_back(hashPicture(*frame));
			run.movieTimes.push_back(movie->getCurrentTime());
		}

		run.total = walked.size();
		const uint expected = MIN<uint>(walked.size(), kMaxFrames);
		_findings.compare(kCheckFrames, name, run.hashes.size() == expected,
			Common::String::format("%u frames decoded, the movie has %u", run.hashes.size(), expected));
		_findings.compare(kCheckFrames, name, run.problem.empty(), run.problem);

		bool increasing = true;
		bool atTheTimes = true;
		for (uint i = 0; i < run.movieTimes.size(); i++) {
			increasing = increasing && (i == 0 || run.movieTimes[i] > run.movieTimes[i - 1]);
			atTheTimes = atTheTimes && i < walked.size() && run.movieTimes[i] == walked[i];
		}

		_findings.compare(kCheckFrames, name, increasing && atTheTimes, increasing ? "the frames are not at the times that the movie lists" :
			"the times of the frames do not increase");

		if (walked.size() <= kMaxFrames && !walked.empty()) {
			const bool done = decoder.endOfVideo();
			_findings.compare(kCheckFrames, name, done && decoder.decodeNextFrame() == nullptr,
				done ? "a frame after the last one" : "the video does not end after its last frame");
		}
	}

	/**
	 * The picture that the movie itself draws at a time, as the original's tool
	 * put it on a surface; empty when there is none.
	 */
	Common::String pictureOfMovie(const Common::Array<byte> &file, const FrameRow &row) {
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::Movie *movie = _runtime->openMovie(&stream, DisposeAfterUse::NO);
		_runtime->getMoviesError();
		if (!movie)
			return Common::String();

		// The original puts a box that does not start at the origin there
		if (movie->box().left != 0 || movie->box().top != 0)
			movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

		movie->setCurrentTime(row.movieTime);
		const Graphics::Surface *surface = movie->render();
		const Common::String digest = surface && surface->w == row.width && surface->h == row.height ? ppmDigest(*surface) : Common::String();
		_runtime->closeMovie(movie);
		return digest;
	}

	// The picture at the times of the original lists, each from a decoder that has just been
	// loaded, as the original made them. Where the movie draws another picture than the original,
	// the decoder cannot do better: the difference is the movie's
	void checkPictures(const Common::String &name, const MovieResults *reference, const Common::Array<byte> &file) {
		if (!reference)
			return;

		for (uint i = 0; i < reference->frames.size(); i++) {
			const FrameRow &row = reference->frames[i];
			if (row.depth != 32 || !row.hasPicture())
				continue;

			QuickTime::Decoder decoder(_runtime);
			if (!decoder.loadStream(makeStream(file))) {
				_findings.fail(kCheckPicture, name, Common::String::format("the decoder does not open the movie again for time %d", row.movieTime));
				continue;
			}

			if (row.movieTime != 0)
				decoder.seek(Audio::Timestamp(0, row.movieTime, row.timeScale));

			const Graphics::Surface *frame = decoder.decodeNextFrame();
			Common::String what;
			Common::String digest;
			if (!frame) {
				what = Common::String::format("time %d: no picture", row.movieTime);
			} else if (frame->w != row.width || frame->h != row.height) {
				what = Common::String::format("time %d: a picture of %dx%d, the original has %dx%d", row.movieTime, frame->w, frame->h, row.width, row.height);
			} else {
				digest = ppmDigest(*frame);
				what = Common::String::format("time %d: another picture", row.movieTime);
			}

			if (digest == row.md5) {
				_findings.compare(kCheckPicture, name, true, what);
				continue;
			}

			const Common::String own = pictureOfMovie(file, row);
			if (own != row.md5 && own == digest && !own.empty())
				_findings.compareInherited(kCheckPicture, name, what + " (the movie draws it too)");
			else
				_findings.compare(kCheckPicture, name, false, what + (own == row.md5 ? " (the movie draws the right one)" : " (and not the one of the movie)"));
		}
	}

	// Decodes the frames that follow a seek and compares them with the same frames of the first run
	static bool sameFramesFrom(QuickTime::Decoder &decoder, const FrameRun &run, uint first, uint count, Common::String &what) {
		for (uint i = 0; i < count && first + i < run.hashes.size(); i++) {
			const Graphics::Surface *frame = decoder.decodeNextFrame();
			if (!frame) {
				what = Common::String::format("no picture as frame %u", first + i);
				return false;
			}

			if (decoder.getCurFrame() != (int)(first + i)) {
				what = Common::String::format("the decoder is at frame %d, not %u", decoder.getCurFrame(), first + i);
				return false;
			}

			if (hashPicture(*frame) != run.hashes[first + i]) {
				what = Common::String::format("frame %u is another picture than in the first run", first + i);
				return false;
			}
		}

		return true;
	}

	/**
	 * A seek, and the frames after it against the same frames of the first run.
	 */
	void compareSeek(const Common::String &name, QuickTime::Decoder &decoder, const FrameRun &run, const char *where, bool seeked, uint first, uint count) {
		Common::String what;
		bool same = seeked;

		if (!seeked)
			what = "fails";
		else if (decoder.endOfVideo())
			what = "leaves a video that is over";
		else
			same = sameFramesFrom(decoder, run, first, count, what);

		_findings.compare(kCheckSeek, name, same, "seeking to " + Common::String(where) + (what.empty() ? "" : ": " + what));
	}

	void checkSeeks(const Common::String &name, QuickTime::Decoder &decoder, const FrameRun &run) {
		const uint count = run.hashes.size();
		if (count == 0)
			return;

		QuickTime::Movie *movie = decoder.movie();
		const int32 scale = movie->timeScale();
		const int32 duration = movie->duration();

		// To the start, to the middle (and from there to the end of the video, which must be the
		// same frames as in the first run) and to the last frame; a time that the first run did not
		// reach cannot be compared
		const int32 times[3] = {0, duration / 2, duration > 0 ? duration - 1 : 0};
		const char *labels[3] = {"the start", "the middle", "the end"};
		for (uint t = 0; t < 3; t++) {
			if (!run.complete() && times[t] > run.movieTimes.back())
				continue;

			const uint first = frameAt(run.movieTimes, times[t]);
			const bool seeked = decoder.seek(Audio::Timestamp(0, times[t], scale));
			compareSeek(name, decoder, run, labels[t], seeked, first, t == 1 ? count : kSeekFrames);
		}

		const uint wanted = count / 3;
		compareSeek(name, decoder, run, Common::String::format("frame %u", wanted).c_str(), decoder.seekToFrame(wanted), wanted, kSeekFrames);

		// Rewinding goes back to before the first frame
		const bool rewound = decoder.rewind() && decoder.getCurFrame() == -1;
		compareSeek(name, decoder, run, "the start by rewinding", rewound, 0, kSeekFrames);
	}

	// Playing the video on the clock of the system: every frame comes once, in order, when its time
	// has come. A movie with sound is on the time of its sound, which the system clock follows
	// closely but not exactly
	void checkPlaying(const Common::String &name, QuickTime::Decoder &decoder, const FrameRun &run) {
		const uint count = run.hashes.size();
		if (count == 0 || !decoder.rewind())
			return;

		const uint32 step = 5;
		const bool sound = decoder.getAudioTrackCount() != 0;
		const int32 scale = decoder.movie()->timeScale();
		const uint32 limit = (uint32)decoder.getDuration().msecs() + 1000;
		Common::Array<uint32> shownAt;
		Common::Array<int> shownFrame;
		Common::Array<uint64> shownHash;
		Common::Array<int32> shownMovieTime;
		Common::Array<uint32> shownDecoderTime;

		decoder.start();
		for (uint32 elapsed = 0; elapsed <= limit && shownAt.size() < count; elapsed += step) {
			if (decoder.needsUpdate()) {
				const Graphics::Surface *frame = decoder.decodeNextFrame();
				if (frame) {
					shownAt.push_back(elapsed);
					shownFrame.push_back(decoder.getCurFrame());
					shownHash.push_back(hashPicture(*frame));
					shownMovieTime.push_back(decoder.movie()->getCurrentTime());
					shownDecoderTime.push_back(decoder.getTime());
				}
			}

			_world.os->advance(step);
		}

		decoder.stop();

		bool inOrder = shownAt.size() == count;
		bool onTime = true;
		bool equal = true;
		Common::String what = Common::String::format("%u of %u frames were shown in %u ms", shownAt.size(), count, limit);
		int32 &earliest = sound ? _earliestSound : _earliest;
		int32 &latest = sound ? _latestSound : _latest;
		for (uint i = 0; i < shownAt.size() && i < count; i++) {
			if (shownFrame[i] != (int)i) {
				inOrder = false;
				what = Common::String::format("the %u-th picture is frame %d", i, shownFrame[i]);
				break;
			}

			const int32 off = (int32)shownAt[i] - (int32)millisecondsOf(run.movieTimes[i], scale);
			earliest = MIN(earliest, off);
			latest = MAX(latest, off);
			if (onTime && (off < -(int32)kSoundSlack || off >= (int32)(step + kSoundSlack))) {
				onTime = false;
				what = Common::String::format("frame %u is due at %u ms and shown at %u (the time of the movie is %d, the time of the decoder %u ms)", i,
					millisecondsOf(run.movieTimes[i], scale), shownAt[i], shownMovieTime[i], shownDecoderTime[i]);
			}

			if (equal && shownHash[i] != run.hashes[i]) {
				equal = false;
				what = Common::String::format("frame %u is another picture than in the first run", i);
			}
		}

		_findings.compare(kCheckPlay, name, inOrder && onTime && equal, what);
	}

	// How far from its time a frame may come when the movie runs on the clock of its sound, in
	// milliseconds
	static const uint32 kSoundSlack = 30;

	World &_world;
	QuickTime::Runtime *_runtime;
	Findings &_findings;
	const Results &_results;
	const FrameTimes &_times;
	SoundSurvey _sound;
	uint _opened;
	int32 _earliest;
	int32 _latest;
	int32 _earliestSound;
	int32 _latestSound;
};

} // End of namespace QuickTimeDecoderCorpusTest

#endif
