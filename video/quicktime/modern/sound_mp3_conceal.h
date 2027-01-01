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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_CONCEAL_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_CONCEAL_H

#include "video/quicktime/modern/sound_mp3_tables.h"

namespace QuickTimeModern {

/**
 * Makes up the lines of a granule that cannot be decoded, from the last good
 * ones.
 *
 * Every channel keeps its last four granules that are not short blocks. A made
 * up granule has, band by band, the energy of the average of the magnitudes of
 * the three newest: the first band takes the magnitudes of the average with
 * signs that a shift register gives, the others take uniform noise from a
 * lagged Fibonacci generator.
 */
class Mp3Concealment {
public:
	Mp3Concealment();

	void reset();

	/**
	 * @param synthesize  The granule is bad and its lines are made up; else it is good and
	 *                    its lines are kept.
	 */
	void processGranule(bool synthesize, const Mp3FrameParameters &params, Mp3SideInfo &sideInfo, float *spectrum, int granuleIndex, int channelIndex);

private:
	struct Entry {
		Mp3GranuleInfo granule;
		float spectrum[576];
		float bandEnergy[22];
		bool bandEnergyValid;
	};

	struct Channel {
		int writeIndex;
		Entry history[4];
		Entry average;
	};

	Channel _channel[2];
	int _randomNext;
	int _randomLagged;
	int _randomTable[56];
	bool _randomInitialized;
	int _randomSeed;
	int _signState;

	static void clearEntry(Entry &entry);
	void storeGranule(Mp3SideInfo &sideInfo, const float *spectrum, int granuleIndex, int channelIndex);
	void synthesizeGranule(const Mp3FrameParameters &params, Mp3SideInfo &sideInfo, float *spectrum, int granuleIndex, int channelIndex);
	static void computeBandEnergies(const Mp3FrameParameters &params, Entry &entry);
	static void averageHistory(const Mp3FrameParameters &params, Channel &channel);
	double nextRandom(int &seed);
};

} // End of namespace QuickTimeModern

#endif
