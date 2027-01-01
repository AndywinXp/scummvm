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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_WAVE_H
#define VIDEO_QUICKTIME_MODERN_DLS_WAVE_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/modern/dls_riff.h"

namespace QuickTimeModern {

/**
 * How a wave is played: its unity note, its tuning, its gain and its loop (the
 * 'wsmp' chunk). A region has one of its own, and so does a wave.
 */
struct DLSWaveSample {
	uint16 unityNote;   // The MIDI note at which the wave plays at its own rate.
	int16 fineTune;     // Cents.
	int32 attenuation;  // Decibels in 16.16 units.
	uint32 options;
	uint32 loopType;    // 0 forward, other types are for the release.
	uint32 loopStart;   // Sample frames; only the first loop of the chunk is kept.
	uint32 loopLength;  // Sample frames; 0 when the wave does not loop.

	DLSWaveSample() : unityNote(0), fineTune(0), attenuation(0), options(0), loopType(0), loopStart(0), loopLength(0) {}

	/** Read the chunk that follows (a 'wsmp' chunk). */
	void read(Common::SeekableReadStream *stream);
};

/**
 * A wave of the wave pool: its format and its samples, which are floats that
 * were made from the bytes of the file when the wave was loaded (8 bit samples
 * are unsigned: the value minus 128; 16 bit samples: the value divided by 256).
 * The samples of the channels are interleaved.
 */
class DLSWave {
public:
	DLSWave();

	/**
	 * Read the wave that is the LIST chunk at the position of the stream. A wave
	 * that does not have all of its 'fmt ', 'data' and 'wsmp' chunks is not valid
	 * and has no samples; neither has a wave whose samples are not 8 or 16 bit.
	 */
	void read(Common::SeekableReadStream *stream);

	/** Whether the wave has its format, its data and its 'wsmp' chunk. */
	bool isValid() const { return _isValid; }

	uint16 formatTag() const { return _formatTag; }
	uint16 channels() const { return _channels; }
	uint32 samplesPerSecond() const { return _samplesPerSecond; }
	uint32 averageBytesPerSecond() const { return _averageBytesPerSecond; }
	uint16 blockAlign() const { return _blockAlign; }
	uint16 bitsPerSample() const { return _bitsPerSample; }

	/** The size of the data chunk in bytes, as the file has it. */
	uint32 byteCount() const { return _byteCount; }

	/** The number of values in samples(). */
	uint32 sampleCount() const { return _samples.size(); }

	/** The number of frames: values divided by the number of channels. */
	uint32 frameCount() const;

	const float *samples() const { return _samples.empty() ? nullptr : _samples.data(); }

	bool hasWaveSample() const { return _hasWaveSample; }

	/** The 'wsmp' chunk of the wave. */
	const DLSWaveSample &waveSample() const { return _waveSample; }

private:
	void readFormat(Common::SeekableReadStream *stream);
	void readSamples(Common::SeekableReadStream *stream, const DLSChunk &chunk);

	bool _isValid;
	uint16 _formatTag;
	uint16 _channels;
	uint32 _samplesPerSecond;
	uint32 _averageBytesPerSecond;
	uint16 _blockAlign;
	uint16 _bitsPerSample;
	uint32 _byteCount;
	Common::Array<float> _samples;
	bool _hasWaveSample;
	DLSWaveSample _waveSample;
};

} // End of namespace QuickTimeModern

#endif
