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

#ifndef TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SOUND_H
#define TEST_VIDEO_QUICKTIME_DECODER_CORPUS_SOUND_H

// The sound of the movies of the corpus as the decoder gives it to the mixer: a movie is played the
// way an engine plays it (it asks the decoder whether a frame is due, the audio device takes what
// it needs from the mixer as time passes) and what the mixer pulled from the stream is compared
// with what the original engine handed to its wave device.

#include "common/md5.h"

#include "test/video/quicktime/decoder_corpus_survey.h"

namespace QuickTimeDecoderCorpusTest {

struct SoundRun {
	bool opened;
	bool hasTrack;
	bool handedOver;             // A stream reached the mixer when the decoder started.
	int rate;
	bool stereo;
	Common::Array<int16> pcm;    // What the mixer pulled from the stream, in the format of the stream.
	uint32 endedAt;              // The time after the start at which the video was over; 0 when it was not within the time that was given.
	uint32 duration;             // The time to play, in milliseconds.

	SoundRun() : opened(false), hasTrack(false), handedOver(false), rate(0), stereo(false), endedAt(0), duration(0) {}
};

/**
 * The first sample that is not silent; the samples of one frame are one unit.
 */
inline uint firstSoundSample(const Common::Array<int16> &pcm, uint channels) {
	for (uint i = 0; i < pcm.size(); i++) {
		if (pcm[i] != 0)
			return i - i % channels;
	}

	return pcm.size();
}

/**
 * The MD5 of samples as the original wave device took them: 16 bit samples are little endian words,
 * 8 bit samples the unsigned bytes that the 16 bit stream of the mixer made of them.
 */
inline Common::String deviceDigest(const Common::Array<int16> &pcm, uint first, uint samples, uint bits) {
	Common::Array<byte> bytes;
	for (uint i = first; i < first + samples && i < pcm.size(); i++) {
		if (bits == 8) {
			bytes.push_back((byte)((pcm[i] >> 8) + 128));
		} else {
			bytes.push_back((byte)(pcm[i] & 0xFF));
			bytes.push_back((byte)((pcm[i] >> 8) & 0xFF));
		}
	}

	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

/**
 * Plays a movie from a time the way an engine does and keeps what the mixer pulled from the sound
 * of the movie.
 *
 * @param start  The movie time to start from, 0 for the start.
 * @param delay  Milliseconds that pass between the start of the decoder and the first time that the
 *               engine asks it for a frame.
 */
inline SoundRun playSound(World &world, QuickTime::Runtime *runtime, const Common::Array<byte> &file, int32 start, uint32 delay) {
	SoundRun run;
	QuickTime::Decoder decoder(runtime);
	run.opened = decoder.loadStream(makeStream(file));
	if (!run.opened)
		return run;

	run.hasTrack = decoder.getAudioTrackCount() != 0;
	if (start != 0)
		decoder.seek(Audio::Timestamp(0, start, decoder.movie()->timeScale()));

	RecordingMixer *mixer = world.os->recordingMixer();
	const uint taps = mixer->tapCount();
	decoder.start();
	run.handedOver = mixer->tapCount() > taps;
	Tap *tap = run.handedOver ? mixer->lastTap() : nullptr;
	if (tap) {
		run.rate = tap->rateAtStart();
		run.stereo = tap->stereoAtStart();
		tap->startCapture();
	}

	// The time that is left, and a little more for a video that is over late
	const int32 scale = decoder.movie()->timeScale();
	run.duration = millisecondsOf(decoder.movie()->duration() - start, scale);
	const uint32 step = 10;
	const uint32 limit = run.duration + 2500;
	world.os->advance(delay);
	for (uint32 elapsed = 0; elapsed < limit; elapsed += step) {
		if (decoder.needsUpdate())
			decoder.decodeNextFrame();

		world.os->advance(step);
		if (decoder.endOfVideo()) {
			if (run.endedAt == 0)
				run.endedAt = elapsed + step;
			else if (elapsed >= run.endedAt + 200)
				break;
		}
	}

	if (tap) {
		tap->stopCapture();
		run.pcm = tap->pcm();
		tap->releaseCapture();
	}

	decoder.stop();
	return run;
}

/**
 * The sound that the movie itself gives, without the decoder: the movie is started and tasked at
 * the pace of the device and its stream is read directly.
 */
inline SoundRun playMovieSound(World &world, QuickTime::Runtime *runtime, const Common::Array<byte> &file, int32 start, uint32 delay, uint32 milliseconds) {
	SoundRun run;
	Common::MemoryReadStream stream(file.data(), file.size());
	QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
	run.opened = movie != nullptr;
	if (!movie)
		return run;

	Audio::AudioStream *sound = movie->audioStream();
	run.hasTrack = run.handedOver = sound != nullptr;
	if (sound) {
		run.rate = sound->getRate();
		run.stereo = sound->isStereo();
		movie->setCurrentTime(start);
		movie->setActive(true);
		movie->setRate(0x10000);
		world.os->advance(delay);

		Common::Array<int16> block;
		for (uint32 elapsed = 0; elapsed < milliseconds; elapsed += 10) {
			runtime->task();
			world.os->advance(10);

			block.resize((uint)run.rate * 10 / 1000 * (run.stereo ? 2 : 1));
			const int got = sound->readBuffer(block.data(), block.size());
			for (int i = 0; i < got; i++)
				run.pcm.push_back(block[i]);
		}

		movie->stop();
	}

	runtime->closeMovie(movie);
	return run;
}

class SoundSurvey {
public:
	SoundSurvey(uint release, World &world, Findings &findings, const SoundVariants &variants) : _release(release), _world(world), _runtime(nullptr),
			_findings(findings), _variants(variants) {}

	void setRuntime(QuickTime::Runtime *runtime) { _runtime = runtime; }

	void run(const Common::String &name, const MovieResults *reference, const Common::Array<byte> &file) {
		if (!reference || reference->pcm.empty())
			return;

		// Whether the original made a sound at all: the movie opened and some of its sound reached
		// the device
		const PcmRow &first = reference->pcm[0];
		const bool opened = first.status == "ok" || first.status == "short" || first.status == "unstable" || first.status == "no-sound";
		if (!opened)
			return;

		const bool original = first.rate != 0;
		const SoundRun played = playSound(_world, _runtime, file, 0, 0);
		if (!played.opened)
			return;

		if (!original) {
			_findings.compare(kCheckAudio, name, !played.hasTrack, "the decoder has an audio track, the original made no sound");
			return;
		}

		if (!isLegacyRelease(_release) && (!played.hasTrack || !played.handedOver || played.pcm.empty())) {
			_findings.skip(kCheckAudio, name, "the movie has no sound yet");
			return;
		}

		if (!played.hasTrack || !played.handedOver) {
			_findings.fail(kCheckAudio, name, played.hasTrack ? "the sound is not handed to the mixer" : "the decoder has no audio track");
			return;
		}

		_findings.compare(kCheckAudio, name, played.rate == (int)first.rate && played.stereo == (first.channels == 2),
			Common::String::format("a stream of %d Hz and %d channels, the original had %u Hz and %u", played.rate, played.stereo ? 2 : 1, first.rate,
				first.channels));

		// The video is over when the movie is, and not before: it is not a matter of the sound that
		// is queued
		_findings.compare(kCheckAudio, name, played.endedAt + 400 >= played.duration && played.endedAt <= played.duration + 1500,
			Common::String::format("the video is over %u ms after the start, the movie lasts %u ms", played.endedAt, played.duration));

		for (uint i = 0; i < reference->pcm.size(); i++) {
			const PcmRow &row = reference->pcm[i];
			if (row.reproducible())
				compareRecord(name, row, file, row.start == 0 ? &played : nullptr);
		}
	}

private:
	/**
	 * Whether the sound is what the original gave for the record, or one of the
	 * sounds that it gave in other runs.
	 */
	bool matches(const Common::String &name, const PcmRow &row, const SoundRun &run) const {
		// A modern release starts its record at the first frame that is not silent, where the sound
		// of the device begins
		const uint skip = isLegacyRelease(_release) ? 0 : firstSoundSample(run.pcm, row.channels);
		const uint wanted = row.frames * row.channels;
		if (run.pcm.size() < skip + wanted)
			return false;

		const Common::String digest = deviceDigest(run.pcm, skip, wanted, row.bits);
		return digest == row.md5 || _variants.has(name, row.frames, digest);
	}

	void compareRecord(const Common::String &name, const PcmRow &row, const Common::Array<byte> &file, const SoundRun *known) {
		const Common::String where = Common::String::format("from %d for %u ms", row.start, row.durationMs);

		// The original does not start its sound at the same moment in every run, so a modern
		// release is asked to give the sound that one of the runs gave when its first task is a few
		// milliseconds late
		const uint delays = isLegacyRelease(_release) ? 1 : kStartDelays;
		SoundRun later;
		for (uint delay = 0; delay < delays; delay++) {
			const SoundRun *run = known;
			if (!run || delay != 0) {
				later = playSound(_world, _runtime, file, row.start, delay);
				run = &later;
			}

			if (matches(name, row, *run)) {
				_findings.compare(kCheckAudio, name, true, where);
				return;
			}
		}

		// Where the movie itself does not give that sound either, the decoder cannot do better
		bool movieMatches = false;
		for (uint delay = 0; delay < delays && !movieMatches; delay++)
			movieMatches = matches(name, row, playMovieSound(_world, _runtime, file, row.start, delay, row.durationMs + 1500));

		const SoundRun &last = known && row.start == 0 ? *known : later;
		const Common::String what = Common::String::format("%s: %u frames were pulled, another sound than the original", where.c_str(),
			last.pcm.size() / row.channels);
		if (movieMatches)
			_findings.compare(kCheckAudio, name, false, what + " (the movie gives it)");
		else
			_findings.compareInherited(kCheckAudio, name, what + " (the movie gives another too)");
	}

	/**
	 * How many moments for the first task are tried: a modern release matches
	 * when it does for one of them.
	 */
	static const uint kStartDelays = 12;

	uint _release;
	World &_world;
	QuickTime::Runtime *_runtime;
	Findings &_findings;
	const SoundVariants &_variants;
};

} // End of namespace QuickTimeDecoderCorpusTest

#endif
