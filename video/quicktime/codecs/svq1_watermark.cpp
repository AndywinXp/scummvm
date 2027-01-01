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

#include "video/quicktime/codecs/svq1_watermark.h"

#include "common/endian.h"

namespace QuickTime {

namespace {

const uint32 kPayloadHeaderSize = 24;

// The checksum of the payload: the CRC of the polynomial 0x1021 that the frames use too, with the
// table made on the fly.
uint16 payloadChecksum(const byte *data, uint32 size) {
	uint16 crc = 0;
	for (uint32 i = 0; i < size; i++) {
		uint32 entry = (uint32)(data[i] ^ (crc >> 8)) << 8;
		for (int bit = 0; bit < 8; bit++)
			entry = (entry & 0x8000) ? (entry << 1) ^ 0x1021 : entry << 1;

		crc = (uint16)(((crc & 0xFF) << 8) ^ (entry & 0xFFFF));
	}

	return crc;
}

} // End of anonymous namespace

Svq1Watermark::Svq1Watermark() : _loaded(false), _checksum(0) {
}

bool Svq1Watermark::load(const byte *payload, uint32 size, int planeWidth, int planeHeight) {
	_loaded = false;
	if (!payload || size < kPayloadHeaderSize)
		return false;

	const int32 opacity = (int32)READ_LE_UINT32(payload);
	const uint32 transparent = READ_LE_UINT32(payload + 4);
	const uint32 width = READ_LE_UINT32(payload + 8);
	const uint32 height = READ_LE_UINT32(payload + 12);
	const int32 x = (int32)READ_LE_UINT32(payload + 16);
	const int32 y = (int32)READ_LE_UINT32(payload + 20);
	if (opacity < 0 || opacity > 100 || transparent > 255 || width == 0 || height == 0 || width > 4096 || height > 4096)
		return false;

	if ((uint64)width * height > size - kPayloadHeaderSize)
		return false;

	// the original draws an even number of columns: the extra one is transparent
	const int evenWidth = (int)((width + 1) & ~1u);
	if (x < 0 || y < 0 || x + evenWidth > planeWidth || y + (int)height > planeHeight)
		return false;

	_checksum = payloadChecksum(payload, width * height + kPayloadHeaderSize);
	_loaded = true;
	return true;
}

} // End of namespace QuickTime
