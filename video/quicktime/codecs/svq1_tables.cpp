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

#include "video/quicktime/codecs/svq1_tables.h"

#include "common/util.h"

// The codebooks and the prefix codes of the format, as the SVQ1 decoder of the image library has
// them.
#include "image/codecs/svq1_cb.h"
#include "image/codecs/svq1_vlc.h"

namespace QuickTime {

void Svq1CodeTable::build(uint count, const uint32 *codes, const byte *lengths) {
	_nodes.clear();
	_nodes.push_back(0);
	_nodes.push_back(0);

	for (uint symbol = 0; symbol < count; symbol++) {
		uint node = 0;
		for (int bit = (int)lengths[symbol] - 1; bit >= 0; bit--) {
			const uint slot = node * 2 + ((codes[symbol] >> bit) & 1);
			if (bit == 0) {
				_nodes[slot] = -(int32)(symbol + 1);
				break;
			}

			if (_nodes[slot] <= 0) {
				_nodes[slot] = (int32)(_nodes.size() / 2);
				_nodes.push_back(0);
				_nodes.push_back(0);
			}

			node = (uint)_nodes[slot];
		}
	}
}

int Svq1CodeTable::decode(Svq1BitReader &bits) const {
	const uint32 window = bits.peek32();
	uint node = 0;
	for (uint used = 0; used < 32; used++) {
		const int32 entry = _nodes[node * 2 + ((window >> (31 - used)) & 1)];
		if (entry < 0) {
			bits.skip(used + 1);
			return -entry - 1;
		}

		if (entry == 0)
			break;

		node = (uint)entry;
	}

	return -1;
}

namespace {

// The codes of the mean of a predicted block, as the tables of the image library have them.
void buildMean(Svq1CodeTable &table) {
	uint32 codes[512];
	byte lengths[512];
	for (uint i = 0; i < 512; i++) {
		codes[i] = Image::s_svq1InterMeanCodes[i];
		lengths[i] = Image::s_svq1InterMeanLengths[i];
	}

	table.build(512, codes, lengths);
}

// The codes of a motion vector component: the magnitude and, for a vector that is not 0, a sign bit
// that is set for a negative one. The table has the 64 values from -32 to 31 each with their code
// and sign.
void buildMotion(Svq1CodeTable &table) {
	uint32 codes[64];
	byte lengths[64];
	for (uint magnitude = 0; magnitude <= 32; magnitude++) {
		const uint32 code = Image::s_svq1MotionComponentCodes[magnitude];
		const byte length = Image::s_svq1MotionComponentLengths[magnitude];
		if (magnitude == 0) {
			codes[32] = code;
			lengths[32] = length;
			continue;
		}

		// +32 and -32 are the same number, which the table lists once, as -32
		if (magnitude < 32) {
			codes[32 + magnitude] = code << 1;
			lengths[32 + magnitude] = length + 1;
		}

		codes[32 - magnitude] = (code << 1) | 1;
		lengths[32 - magnitude] = length + 1;
	}

	table.build(64, codes, lengths);
}

} // End of anonymous namespace

Svq1Tables::Svq1Tables() {
	_blockTypes.build(4, Image::s_svq1BlockTypeCodes, Image::s_svq1BlockTypeLengths);
	for (int level = 0; level < kLevels; level++) {
		_intraStages[level].build(8, Image::s_svq1IntraMultistageCodes[level], Image::s_svq1IntraMultistageLengths[level]);
		_interStages[level].build(8, Image::s_svq1InterMultistageCodes[level], Image::s_svq1InterMultistageLengths[level]);
	}

	_intraMean.build(256, Image::s_svq1IntraMeanCodes, Image::s_svq1IntraMeanLengths);
	buildMean(_interMean);
	buildMotion(_motion);
}

const int8 *Svq1Tables::codebook(bool intra, int level) {
	assert(level >= 0 && level < kCodebookLevels);
	return intra ? Image::s_svq1IntraCodebooks[level] : Image::s_svq1InterCodebooks[level];
}

} // End of namespace QuickTime
