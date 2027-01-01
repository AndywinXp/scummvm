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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_SOUND_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_SOUND_SUPPORT_H

// What the tests of the sound handler share: movies of sound that are built from samples in memory,
// a runtime that a manual clock drives, and the reading of what a movie plays.

#include "common/array.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"

#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/sound.h"

namespace QuickTimeModernSoundTest {

typedef QuickTimeTestAtoms::Bytes Bytes;

/**
 * The bytes of a generator that the vectors were made with: x = x *
 * 1103515245 + 12345, the 8 bits above the 16th.
 */
inline Bytes lcgBytes(uint count, uint32 seed) {
	Bytes bytes;
	uint32 x = seed;
	for (uint i = 0; i < count; i++) {
		x = (x * 1103515245u + 12345u) & 0x7FFFFFFFu;
		bytes.push_back((byte)((x >> 16) & 0xFF));
	}

	return bytes;
}

/** The MD5 of numbers as 16 bit little endian words. */
inline Common::String md5OfSamples(const int16 *samples, uint count) {
	Bytes bytes;
	for (uint i = 0; i < count; i++) {
		bytes.push_back((byte)(samples[i] & 0xFF));
		bytes.push_back((byte)((samples[i] >> 8) & 0xFF));
	}

	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

inline Common::String md5OfBytes(const Bytes &bytes) {
	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

/** One track of sound for a movie of 600 ticks to the second. */
struct SoundSpec {
	const char *format;
	uint32 channels;
	uint32 bits;
	uint32 rate;              // Frames per second of the media.
	uint32 version;           // Of the sound description.
	Bytes data;               // All the chunks one after the other.
	uint32 frames;
	uint32 framesPerChunk;
	uint32 chunkBytes;        // The bytes of a chunk that is full.
	uint32 trackVolume;       // 8.8.
	uint32 movieVolume;       // 8.8, in the header of the movie.
	Bytes description;        // The whole entry of the sample description when `format` cannot say it (a format that has no four characters).
	QuickTimeTestAtoms::TrackSpec track;

	SoundSpec() : format("twos"), channels(1), bits(16), rate(22050), version(0), frames(0), framesPerChunk(0), chunkBytes(0), trackVolume(255),
		movieVolume(255) {}
};

/**
 * A track of 16 bit (or 8 bit) signed or unsigned samples in chunks.
 *
 * @param spec            Receives the track; spec.data must hold the bytes of all the chunks.
 */
inline void describeTrack(SoundSpec &spec, const Common::Array<QuickTimeTestAtoms::EditSpec> &edits) {
	using namespace QuickTimeTestAtoms;

	TrackSpec &t = spec.track;
	t = TrackSpec();
	t.id = 2;
	t.mediaType = "soun";
	t.mediaTimeScale = spec.rate;
	t.mediaDuration = spec.frames;
	t.volume = (int)spec.trackVolume;
	t.duration = (uint32)((uint64)spec.frames * 600 / spec.rate);
	t.descriptions.push_back(spec.description.empty() ? soundDescription(spec.format, spec.channels, spec.bits, spec.rate, spec.version) :
		spec.description);
	t.times.push_back(RunSpec(spec.frames, 1));
	t.chunks.push_back(ChunkSpec(1, spec.framesPerChunk, 1));

	if (spec.version == 1)
		t.constantSize = 1;
	else
		t.constantSize = spec.channels * spec.bits / 8;

	const uint32 chunks = (spec.frames + spec.framesPerChunk - 1) / spec.framesPerChunk;
	for (uint32 i = 0; i < chunks; i++)
		t.offsets.push_back(8 + i * spec.chunkBytes);

	if (!edits.empty()) {
		t.hasEdits = true;
		t.edits = edits;
		uint32 total = 0;
		for (uint i = 0; i < edits.size(); i++)
			total += edits[i].duration;

		t.duration = total;
	}
}

/**
 * The sample description of a format with packets of its own: version 1 with the numbers of the
 * packets. The format is a number so that the Windows formats, whose second and third characters
 * are not text, can be given.
 */
inline Bytes packetDescription(uint32 format, uint32 channels, uint32 rate, uint32 samplesPerPacket, uint32 bytesPerFrame) {
	using namespace QuickTimeTestAtoms;

	Writer w;
	w.u32(52).u32(format).zeros(6).u16(1);
	w.u16(1).u16(0).tag("test");
	w.u16(channels).u16(16).u16(0).u16(0).u32(rate << 16);
	w.u32(samplesPerPacket).u32(bytesPerFrame / channels).u32(bytesPerFrame).u32(2);
	return w.data();
}

/**
 * The 'trak' atom of a track of sound: the builder of the atoms writes no sample count for a track
 * whose samples all have one size, and the sound tracks of the files have it.
 */
inline Bytes soundTrak(const SoundSpec &spec) {
	using namespace QuickTimeTestAtoms;

	const TrackSpec &t = spec.track;
	Writer stsd;
	stsd.u32(0).u32(t.descriptions.size());
	for (uint i = 0; i < t.descriptions.size(); i++)
		stsd.bytes(t.descriptions[i]);

	Writer stts;
	stts.u32(0).u32(t.times.size());
	for (uint i = 0; i < t.times.size(); i++)
		stts.u32(t.times[i].count).u32(t.times[i].duration);

	Writer stsc;
	stsc.u32(0).u32(t.chunks.size());
	for (uint i = 0; i < t.chunks.size(); i++)
		stsc.u32(t.chunks[i].firstChunk).u32(t.chunks[i].samplesPerChunk).u32(t.chunks[i].descriptionId);

	Writer stsz;
	stsz.u32(0).u32(t.constantSize).u32(spec.frames);

	Writer stco;
	stco.u32(0).u32(t.offsets.size());
	for (uint i = 0; i < t.offsets.size(); i++)
		stco.u32(t.offsets[i]);

	Bytes table = join(atom("stsd", stsd.data()), atom("stts", stts.data()), atom("stsc", stsc.data()), atom("stsz", stsz.data()));
	table = join(table, atom("stco", stco.data()));

	Bytes body = tkhd(t);
	if (t.hasEdits)
		body = join(body, atom("edts", elst(t.edits)));

	Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
	// the sound media header comes first, as in the files of the original: a movie without it does
	// not open there
	Bytes smhd = atom("smhd", Writer().u32(0).u16(0).u16(0).data());
	Bytes minf = join(smhd, hdlr("dhlr", "alis", "Handler"), atom("dinf", dref), atom("stbl", table));
	Bytes mdia = atom("mdia", join(mdhd(t), hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
	return atom("trak", join(body, mdia));
}

inline Bytes soundMovie(SoundSpec &spec, const Common::Array<QuickTimeTestAtoms::EditSpec> &edits = Common::Array<QuickTimeTestAtoms::EditSpec>()) {
	using namespace QuickTimeTestAtoms;

	describeTrack(spec, edits);
	// the header of the rig has no current time, so that the movie starts at 0
	Bytes body = join(QuickTimeModernMovieTest::Rig::header(spec.track.duration, 0x10000, spec.movieVolume), soundTrak(spec));
	return join(atom("mdat", spec.data), atom("moov", body));
}

/**
 * A track of 16 bit samples (big endian, 'twos') whose value is the number of
 * the frame (the channels are 2n and 2n + 1 for stereo).
 */
inline SoundSpec countingSound(uint32 frames, uint32 channels, uint32 rate, uint32 framesPerChunk = 5512, bool littleEndian = false) {
	SoundSpec spec;
	spec.format = littleEndian ? "sowt" : "twos";
	spec.channels = channels;
	spec.bits = 16;
	spec.rate = rate;
	spec.frames = frames;
	spec.framesPerChunk = framesPerChunk;
	spec.chunkBytes = framesPerChunk * channels * 2;
	for (uint32 i = 0; i < frames; i++) {
		for (uint32 c = 0; c < channels; c++) {
			// the values stay below 32768 and are all different inside a run of 4000 frames
			const int16 value = (int16)((i * 2 + c) % 30000);
			if (littleEndian) {
				spec.data.push_back((byte)(value & 0xFF));
				spec.data.push_back((byte)((value >> 8) & 0xFF));
			} else {
				spec.data.push_back((byte)((value >> 8) & 0xFF));
				spec.data.push_back((byte)(value & 0xFF));
			}
		}
	}

	return spec;
}

class Player {
public:
	explicit Player(QuickTime::Version version) : rig(version), movie(nullptr), stream(nullptr) {}

	bool open(const Bytes &file) {
		movie = rig.openFile(file);
		if (!movie)
			return false;

		stream = movie->audioStream();
		return true;
	}

	/**
	 * Make the movie active and play it at a rate from its time.
	 *
	 * @param prepares  How many times the movie is prepared before it starts;
	 *                  4.1.2 drops the sound that the first one made.
	 */
	void start(QuickTime::Fixed rate = 0x10000, int prepares = 1) {
		const QuickTime::TimeValue time = movie->getCurrentTime();
		movie->setActive(true);
		movie->setCurrentTime(time);
		for (int i = 0; i < prepares; i++)
			movie->preroll(time, rate);

		movie->setRate(rate);
	}

	int deviceRate() { return stream ? stream->getRate() : 0; }

	Common::Array<int16> pull(uint frames) {
		Common::Array<int16> samples;
		samples.resize(frames * 2);
		const int got = stream->readBuffer(samples.data(), (int)(frames * 2));
		samples.resize((uint)got);
		return samples;
	}

	void tick(uint32 ms) {
		rig.clock.advance(ms);
		rig.runtime().taskMovie(movie);
	}

	Common::Array<int16> run(uint ms, uint32 firstDelayMs = 0) {
		Common::Array<int16> all;
		const uint framesPerStep = (uint)deviceRate() * 20 / 1000;

		if (firstDelayMs)
			tick(firstDelayMs);
		else
			rig.runtime().taskMovie(movie);

		for (uint done = 0; done < ms; done += 20) {
			const Common::Array<int16> step = pull(framesPerStep);
			for (uint i = 0; i < step.size(); i++)
				all.push_back(step[i]);

			tick(20);
		}

		return all;
	}

	QuickTimeModernMovieTest::Rig rig;
	QuickTimeModern::ModernMovie *movie;
	Audio::AudioStream *stream;
};

} // End of namespace QuickTimeModernSoundTest

#endif
