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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_SPECTRUM_H
#define VIDEO_QUICKTIME_MODERN_SOUND_SPECTRUM_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

extern const int16 kSpectrumSineTable[769];
extern const int16 kSpectrumSplitTable[127];

/**
 * The analysis of the spectrum of a sound channel in 4.1.2 and 5.02: the level of the sound in a few bands of
 * frequency, for programs that draw a spectrum.
 *
 * The channel keeps the last 512 frames that the sound chain handed to the rate conversion. When the levels are
 * asked for, and only then, the frames are windowed, turned into a power spectrum with a 256 point transform in 16 bit
 * fixed point, and the power of the bins of each band is summed and turned into a level from 0 to 255. Until 512
 * frames have come the levels are those of the last analysis, zero at the start. A stop of the sound and the end of
 * the sound clear the levels.
 *
 * The analysis is off until it is switched on. A release takes 8 bands (4.1.2) or 64 (5.02) of frequencies in 16.16
 * Hz; a switch-on starts with eight bands from 200 Hz up.
 */
class SoundSpectrum {
public:
	SoundSpectrum();

	void setVersion(QuickTime::Version version);

	bool isOn() const { return _on; }

	/** Switch the analysis on, with the bands that it starts with, or off. */
	void setOn(bool on);

	/**
	 * Set the bands.
	 *
	 * @return 0, or -50 when there are more bands than the release takes or the analysis is off
	 */
	int32 setBands(int16 count, const uint32 *frequencies);

	/**
	 * The frequencies of the bands, 16.16 Hz.
	 *
	 * @return 0, or -50 when the analysis is off
	 */
	int32 bands(Common::Array<uint32> &frequencies) const;

	/**
	 * A sound starts: the bins of the bands are worked out again for its frame rate (16.16), at the next block.
	 */
	void startSound(uint32 rate16);

	/**
	 * A block of a sound goes by unfiltered: its first frames are kept for the analysis.
	 *
	 * @param block        The frames, interleaved; unsigned bytes in the elements for 8 bit.
	 * @param bits         8 or 16.
	 * @param channels     1 or 2.
	 * @param remaining    The frames of the sound that were not given to the chain yet, this block included.
	 * @param maxFrames    The frames of a block for the rate of the sound.
	 */
	void store(const int16 *block, uint8 bits, uint16 channels, uint32 remaining, uint32 maxFrames);

	/** A block went through the tone filter: the filtered frames, at 16 bits, are kept. */
	void append(const int16 *filtered, uint32 frames, uint16 channels);

	/** The sound stopped or ended: the levels are zero and the frames are forgotten. */
	void clear();

	/**
	 * Analyse the frames that are kept and give the level of each band.
	 *
	 * @return 0, or -50 when the analysis is off
	 */
	int32 levels(Common::Array<uint8> &levels);

private:
	static const int kMaxBands = 64;
	static const int kPoints = 512;
	static const int kHistorySamples = 1024;

	QuickTime::Version _version;
	bool _on;
	bool _changed;                      // The bins must be worked out again before the next block.
	uint32 _rate16;
	uint16 _channels;
	int32 _bandCount;
	uint32 _frequency[kMaxBands];
	int32 _bin[kMaxBands];              // The last bin of the power spectrum of each band.
	int32 _cachedBandCount;
	uint32 _cachedRate16;
	int16 _frames;                      // How many frames the history holds.
	int16 _transform[kPoints];
	int16 _window[kPoints / 2 + 1];
	int16 _history[kHistorySamples];
	int32 _power[kPoints / 2];
	uint8 _levels[kMaxBands];

	int maxBands() const;
	void updateBins();
	void analyze();
	void applyWindow();
	void powerSpectrum();
	void bandLevels();
	void fft(int32 complexCount);
};

} // End of namespace QuickTimeModern

#endif
