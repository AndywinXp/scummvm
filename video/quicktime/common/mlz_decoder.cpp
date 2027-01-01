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

#include "video/quicktime/common/mlz_decoder.h"

namespace QuickTime {

namespace {

const byte kLiteralFlag = 0x80;
const byte kLongCopyFlag = 0x40;

} // End of anonymous namespace

bool MlzDecoder::decompress(const byte *source, uint32 sourceSize, byte *destination, uint32 destinationSize) {
	uint32 in = 0;
	uint32 out = 0;

	while (out < destinationSize) {
		if (in >= sourceSize)
			return false;

		const byte control = source[in++];

		if (control & kLiteralFlag) {
			const uint32 length = (control & 0x7F) + 1u;
			if (length > sourceSize - in || length > destinationSize - out)
				return false;

			for (uint32 i = 0; i < length; i++)
				destination[out + i] = source[in + i];

			in += length;
			out += length;
			continue;
		}

		uint32 length;
		uint32 distance;
		if (control & kLongCopyFlag) {
			if (sourceSize - in < 2)
				return false;

			length = (control & 0x3F) + 4u;
			distance = (source[in] << 8) | source[in + 1];
			in += 2;
		} else {
			if (sourceSize - in < 1)
				return false;

			length = (control >> 2) + 3u;
			distance = ((control & 3) << 8) | source[in];
			in += 1;
		}

		distance++;
		if (distance > out || length > destinationSize - out)
			return false;

		// byte by byte: a distance shorter than the length repeats the bytes
		for (uint32 i = 0; i < length; i++)
			destination[out + i] = destination[out + i - distance];

		out += length;
	}

	return true;
}

} // End of namespace QuickTime
