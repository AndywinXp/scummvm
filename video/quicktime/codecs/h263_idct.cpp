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

#include "video/quicktime/codecs/h263_idct.h"

namespace QuickTime {

namespace {

// A product with a factor of ten fractional bits. The product wraps at 32 bits, as the code of the
// module does.
inline int32 times(int32 factor, int32 value) {
	return (int32)((uint32)factor * (uint32)value) >> 10;
}

} // End of anonymous namespace

void H263Transform::inverse8(const int32 in[8], int32 out[8]) {
	// the odd inputs
	const int32 sum37 = in[7] + in[3];
	const int32 oddBase = in[1] + in[5] - sum37;
	const int32 doubled7 = 2 * in[7];
	const int32 rotation = 2 * (sum37 - in[5]) - doubled7;
	const int32 scaled7 = times(1448, doubled7);
	const int32 rotated1 = times(946, scaled7 + rotation);
	const int32 rotated2 = times(-392, rotation - scaled7);
	const int32 diff57 = times(1448, in[5] - in[7]);
	const int32 oddLow = oddBase - diff57;
	const int32 oddHigh = oddBase + diff57;
	const int32 odd0 = times(1004, rotated1 + oddHigh);
	const int32 odd1 = times(200, rotated1 - oddHigh);
	const int32 odd2 = times(569, rotated2 + oddLow);
	const int32 odd3 = times(851, rotated2 - oddLow);

	// the even inputs
	const int32 diff26 = in[2] - in[6];
	const int32 scaled6 = times(1448, in[6]);
	const int32 evenRotated1 = times(946, scaled6 + diff26);
	const int32 evenRotated2 = times(-392, diff26 - scaled6);
	const int32 scaled4 = times(724, in[4]);
	const int32 evenLow = in[0] - scaled4;
	const int32 evenHigh = in[0] + scaled4;
	const int32 even0 = evenHigh + evenRotated1;
	const int32 even3 = evenHigh - evenRotated1;
	const int32 even1 = evenLow + evenRotated2;
	const int32 even2 = evenLow - evenRotated2;

	out[0] = odd0 + even0;
	out[1] = even2 - odd3;
	out[2] = odd2 + even1;
	out[3] = even3 - odd1;
	out[4] = even3 + odd1;
	out[5] = even1 - odd2;
	out[6] = even2 + odd3;
	out[7] = even0 - odd0;
}

void H263Transform::inverse(const H263Tables &tables, const int16 *levels, int quantizer, bool intra, int32 *samples, bool columnsFirst) {
	int32 middle[64];

	// The first pass runs over the rows or over the columns. Its first line is the lowest frequency
	// of the other pass, so its coefficients but the first one are scaled; in the other lines only
	// the first coefficient is. The first coefficient of a block that is not predicted is its DC
	// level, which needs no table.
	for (int line = 0; line < 8; line++) {
		const int step = columnsFirst ? 8 : 1;
		const int16 *first = columnsFirst ? levels + line : levels + 8 * line;
		int32 taps[8];

		if (line == 0) {
			taps[0] = intra ? (int32)((uint32)(int32)first[0] << 10) : tables.fullLevel(quantizer, first[0]) >> 1;
			for (int k = 1; k < 8; k++)
				taps[k] = tables.halfLevel(quantizer, first[k * step]);
		} else {
			taps[0] = tables.halfLevel(quantizer, first[0]);
			for (int k = 1; k < 8; k++)
				taps[k] = tables.fullLevel(quantizer, first[k * step]);
		}

		int32 values[8];
		inverse8(taps, values);
		for (int k = 0; k < 8; k++) {
			if (columnsFirst)
				middle[8 * k + line] = values[k];
			else
				middle[8 * line + k] = values[k];
		}
	}

	// the second pass: over the columns of what the rows gave, or over the rows of what the columns
	// gave
	for (int line = 0; line < 8; line++) {
		int32 taps[8];
		int32 values[8];

		for (int k = 0; k < 8; k++)
			taps[k] = columnsFirst ? middle[8 * line + k] : middle[8 * k + line];

		inverse8(taps, values);
		for (int k = 0; k < 8; k++) {
			if (columnsFirst)
				samples[8 * line + k] = (values[k] + 512) >> 10;
			else
				samples[8 * k + line] = (values[k] + 512) >> 10;
		}
	}
}

void H263Transform::dcOnly(int level, int quantizer, bool intra, int32 *samples) {
	int32 value = level;

	// the value is rounded on the size of the level, not on its sign
	if (!intra && level) {
		const int32 magnitude = level < 0 ? -level : level;
		value = (quantizer * (2 * magnitude + 1) - ((quantizer & 1) ? 0 : 1) + 4) >> 3;
		if (level < 0)
			value = -value;
	}

	for (int i = 0; i < 64; i++)
		samples[i] = value;
}

} // End of namespace QuickTime
