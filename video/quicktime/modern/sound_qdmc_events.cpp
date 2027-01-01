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

#include "common/scummsys.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_qdmc.h"

namespace QuickTimeModern {

// The gain of every band for the 16 rows of a frame. The first row of a band is given as a level,
// and then the levels that the following rows reach as steps: how many rows the step takes and how
// far the level goes, and the rows between get their level in a straight line.
void QdmcDecoder::readBandGains() {
	for (int channel = 0; channel < _channels; channel++) {
		for (int band = 0; band < _bandCount; band++) {
			int level = 0;
			const int first = _huffman[0].readValue(_bits);
			level = (first & 1) ? (first + 1) / 2 : first / -2;
			_bandGains[channel][0][band] = (uint8)(level - 1);

			int row = 0;
			while (row < kRowsPerFrame - 1) {
				const int span = _huffman[1].readExtended(_bits) + 1;
				const int step = _huffman[0].readValue(_bits);
				const int target = (step & 1) ? level + (step + 1) / 2 : level - step / 2;
				const int delta = target - level;

				for (int k = 1; k <= span && row + k < kRowsPerFrame; k++)
					_bandGains[channel][row + k][band] = (uint8)(level + delta * k / span - 1);

				row += span;
				level = target;
			}
		}
	}
}

void QdmcDecoder::readEvents() {
	_events.clear();
	for (int group = 0; group < kGroups; group++) {
		_groupNext[group] = -1;
		_groupEnd[group] = 0;
	}

	for (int group = 0; group < kGroups; group++) {
		const int before = _events.size();
		readEventGroup(group);
		if ((int)_events.size() > before) {
			_groupNext[group] = before;
			_groupEnd[group] = _events.size();
		}
	}
}

// The tones of a group are found by their distance from the one before: a gap counted in the bins
// of the group, which are 1/16 of a bin for the first group and a whole one for the last, row by
// row of a block of the frame as they run out. A tone that two channels share is coded for the
// first, and for the second as the difference.
void QdmcDecoder::readEventGroup(int group) {
	const int shift = 4 - group;
	const int rowLength = 1 << (_frameOrder - group - 1);
	const int rowLimit = rowLength - 1;
	int position = 1;
	int time = 0;
	int start = 0;

	for (;;) {
		int index = _huffman[3].readExtended(_bits) + position;
		while (index >= rowLimit) {
			index += 1 - rowLimit;
			time += rowLength;
			start += 1 << shift;
		}

		if (time >= _frameSamples)
			return;

		const int select = _channels > 1 ? _bits.read(2) : 0;
		const int16 amplitude = (int16)_huffman[2].readValue(_bits);
		const int phase = _bits.read(3);
		int secondPhase = 0;
		int16 secondAmplitude = 0;
		if (select > 1) {
			const int16 other = (int16)_huffman[4].readValue(_bits);
			secondPhase = phase - _huffman[5].readValue(_bits);
			secondAmplitude = (int16)(amplitude - other);
			if (secondPhase < 0)
				secondPhase += 8;
		}

		// With a stream that went back to the last good packet only the first two groups are kept
		if (((index >> shift) + 1) <= _maxBin && (!_savedUsed || group < 2) && (int)_events.size() + 2 <= kMaxEvents) {
			Event event;
			event.start = (int16)start;
			event.index = (int16)index;
			event.amplitude = amplitude;
			event.channel = (uint8)(select & 1);
			event.phase = (uint8)phase;
			_events.push_back(event);

			if (select > 1) {
				event.channel = (uint8)(1 - (select & 1));
				event.amplitude = secondAmplitude;
				event.phase = (uint8)secondPhase;
				_events.push_back(event);
			}
		}

		position = index + 1;
	}
}

// Add the tones that start by this block. The first four groups are tones that last over several
// blocks, the last one is a tone of a single bin.
void QdmcDecoder::applyEvents(int block) {
	for (int group = 0; group < kGroups; group++) {
		int next = _groupNext[group];
		if (next < 0)
			continue;

		while (next < _groupEnd[group] && _events[next].start <= block) {
			if (group < 4)
				addTone(_events[next], group);
			else
				addSingleTone(_events[next]);

			next++;
		}

		_groupNext[group] = next;
	}
}

} // End of namespace QuickTimeModern
