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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_SOUND_WHOLE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_LEGACY_SOUND_WHOLE_SUPPORT_H

// A whole movie played through the runtime of the legacy releases, and the bytes that its sound
// track handed to its output over the whole run. The run is what a program that has the movie to
// itself does: the movie is set to a time, made active, prerolled and started, and then a task runs
// every 20 ms of a clock that only the test moves while the output takes what it plays in that
// time, until the movie is over and nothing more comes for a while.

#include "common/memstream.h"
#include "common/md5.h"
#include "common/str.h"

#include "test/video/quicktime/decoder_corpus_support.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/sound.h"

namespace QuickTimeLegacySoundWholeTest {

typedef Common::Array<byte> Bytes;

struct Played {
	bool opened;
	bool hasSound;       // The movie has a sound track that the release plays.
	uint32 rate;         // Frames a second of the output.
	uint32 channels;
	uint32 bits;
	uint32 frames;       // Frames the track appended to its output.
	Common::String md5;  // Of those bytes.
	QuickTime::TimeValue preload;

	Played() : opened(false), hasSound(false), rate(0), channels(0), bits(0), frames(0), preload(0) {}
};

class StepClock : public QuickTime::Clock {
public:
	StepClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

class Capture : public Common::WriteStream {
public:
	Capture() : _bytes(DisposeAfterUse::NO) {}
	uint32 write(const void *data, uint32 size) override { return _bytes.write(data, size); }
	int64 pos() const override { return _bytes.pos(); }
	uint32 size() const { return _bytes.size(); }
	const byte *data() { return _bytes.getData(); }

private:
	Common::MemoryWriteStreamDynamic _bytes;
};

/**
 * Plays a movie from a movie time to its end and returns what its sound track
 * wrote to the output.
 *
 * The original engine of 2.12 reads the position of its output device when it
 * starts the movie, which takes 2 ms, so its first task comes that long after
 * the start; the other releases have no such call. The cadence of the tasks is
 * what decides whether the pieces at the end of the track are prepared before
 * the track runs out of data to prepare, so the run takes it from the release.
 *
 * The caller holds a QuickTimeDecoderCorpusTest::World: the codecs ask the
 * system for the format of the screen.
 *
 * @param start   The movie time to start from.
 * @param limitMs The milliseconds of the movie clock after which the run ends
 *                whatever the movie does, 0 for four times the movie.
 */
inline Played play(QuickTime::Version version, const Bytes &file, QuickTime::TimeValue start, uint32 limitMs = 0) {
	Played played;
	StepClock clock;
	QuickTime::Options options;
	options.timeSource = &clock;
	options.display = QuickTime::DisplayModel::forDepth(32);
	options.ini.soundDisableAutoRateAdjust = version != QuickTime::kVersion2_01;

	Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
	Common::MemoryReadStream stream(file.data(), file.size());
	QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
	if (!movie)
		return played;

	played.opened = true;
	QuickTimeLegacy::LegacyMovie *legacy = static_cast<QuickTimeLegacy::LegacyMovie *>(movie);
	QuickTimeLegacy::SoundMedia *sound = nullptr;
	for (uint i = 0; i < legacy->trackCount() && !sound; i++) {
		QuickTimeLegacy::LegacyTrack *track = static_cast<QuickTimeLegacy::LegacyTrack *>(legacy->track(i));
		if (track->sound() && track->enabled())
			sound = track->sound();
	}

	// QuickTime 1.1 draws a frame only into a window and fails before it reads the sample when the
	// movie has none. The reference runs had no window, so their video tracks never read through
	// the block cache that the sound shares with them, and what that cache holds past the end of
	// the file depends on those reads.
	if (version == QuickTime::kVersion1_1) {
		for (uint i = 0; i < legacy->trackCount(); i++) {
			if (legacy->track(i)->mediaType() == MKTAG('v', 'i', 'd', 'e'))
				legacy->track(i)->setEnabled(false);
		}
	}

	if (!sound) {
		runtime->closeMovie(movie);
		return played;
	}

	Capture capture;
	sound->setCapture(&capture);
	played.hasSound = true;
	played.preload = sound->preloadTime();

	if (start != 0)
		movie->setCurrentTime(start);
	movie->setActive(true);
	movie->preroll(start, 0x10000);
	movie->start();

	const QuickTimeLegacy::SoundOutputFormat format = sound->outputFormat();
	const uint frameBytes = format.channels * (format.bits / 8);
	const uint32 step = 20;
	const uint32 end = limitMs ? limitMs : (uint32)((uint64)movie->duration() * 1000 / movie->timeScale()) * 4 + 10000;
	const uint32 quiet = 900;

	if (version == QuickTime::kVersion2_12)
		clock._now += 2;

	uint32 credit = 0;
	bool leadPending = true;
	uint32 doneAt = 0;
	uint32 grewAt = 0;
	uint32 last = 0;
	for (uint32 elapsed = 0; elapsed < end; elapsed += step) {
		runtime->task();

		// the output takes the frames that it plays in the time of a step, and a piece is finished
		// when 5 ms of it are left: an output that takes data after it ran dry takes that much more
		credit += step * format.rate;
		uint32 wanted = (credit / 1000) * frameBytes;
		credit %= 1000;
		if (leadPending && sound->queuedBytes() != 0) {
			wanted += (5 * format.rate / 1000) * frameBytes;
			leadPending = false;
		}

		byte buffer[4096];
		while (wanted > 0) {
			const uint32 count = sound->readOutput(buffer, MIN<uint32>(wanted, sizeof(buffer)));
			if (count == 0)
				break;
			wanted -= count;
		}

		if (sound->queuedBytes() == 0)
			leadPending = true;

		if (capture.size() != last) {
			last = capture.size();
			grewAt = elapsed;
		}

		if (doneAt == 0 && movie->isDone())
			doneAt = elapsed;

		if (doneAt != 0 && elapsed - MAX(doneAt, grewAt) > quiet)
			break;

		clock._now += step;
	}

	played.rate = format.rate;
	played.channels = format.channels;
	played.bits = format.bits;
	played.frames = capture.size() / frameBytes;
	Common::MemoryReadStream bytes(capture.data(), capture.size());
	played.md5 = Common::computeStreamMD5AsString(bytes);
	runtime->closeMovie(movie);
	return played;
}

/**
 * Opens a movie and returns how far ahead its first sound track prepares its
 * pieces, in movie time; -1 when it has no sound track that the release plays.
 * The caller holds a QuickTimeDecoderCorpusTest::World.
 */
inline QuickTime::TimeValue readAhead(QuickTime::Version version, const Bytes &file) {
	StepClock clock;
	QuickTime::Options options;
	options.timeSource = &clock;
	options.display = QuickTime::DisplayModel::forDepth(32);

	Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
	Common::MemoryReadStream stream(file.data(), file.size());
	QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
	if (!movie)
		return -1;

	QuickTime::TimeValue amount = -1;
	QuickTimeLegacy::LegacyMovie *legacy = static_cast<QuickTimeLegacy::LegacyMovie *>(movie);
	for (uint i = 0; i < legacy->trackCount() && amount < 0; i++) {
		QuickTimeLegacy::LegacyTrack *track = static_cast<QuickTimeLegacy::LegacyTrack *>(legacy->track(i));
		if (track->sound() && track->enabled())
			amount = track->sound()->preloadTime();
	}

	runtime->closeMovie(movie);
	return amount;
}

} // End of namespace QuickTimeLegacySoundWholeTest

#endif
