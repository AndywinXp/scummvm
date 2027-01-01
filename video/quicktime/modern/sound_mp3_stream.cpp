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

#include "video/quicktime/modern/sound_mp3_stream.h"

#include "common/endian.h"

namespace QuickTimeModern {

namespace {

const uint32 kAtomEnda = MKTAG('e', 'n', 'd', 'a');
const uint32 kAtomFrma = MKTAG('f', 'r', 'm', 'a');

// The Windows format tag of MPEG audio, in the atom of the format
const uint16 kWaveFormatTagMpeg = 0x0055;

} // End of anonymous namespace

bool mp3PacketInfo(const Mp3WaveFormat &wave, Mp3PacketInfo &info) {
	if (wave.sampleRate == 0)
		return false;

	uint32 frameSamples = wave.samplesPerFrame();
	int32 blockBytes = wave.blockSize;
	if (wave.blockSize <= 1) {
		const double average = (double)(uint32)(wave.avgBytesPerSecond * 8) / (double)wave.sampleRate * (wave.sampleRate > 24000 ? 144.0 : 72.0);
		blockBytes = (int32)(int64)average;
		if (wave.framesPerBlock > 1)
			blockBytes = (int32)((uint32)wave.framesPerBlock * (uint32)blockBytes);
	}

	info.variable = (wave.flags & 0x100) != 0;
	if (info.variable) {
		info.samplesPerPacket = (uint16)frameSamples;
	} else {
		if (wave.framesPerBlock > 1)
			frameSamples *= wave.framesPerBlock;

		info.samplesPerPacket = (uint16)((uint32)wave.channels * frameSamples);
	}

	info.bytesPerPacket = (uint16)blockBytes;
	info.bytesPerFrame = (uint16)((uint32)blockBytes * wave.channels);
	return true;
}

bool mp3WaveFormatFromExtension(const byte *data, uint32 size, uint32 format, Mp3WaveFormat &wave) {
	bool failed = false;
	bool endianFlag = false;

	// The atoms end with one of no type; one that is shorter than its header ends the search too,
	// and the sound is not played
	for (uint32 position = 0; position + 8 <= size;) {
		const uint32 atomSize = READ_BE_UINT32(data + position);
		if (atomSize < 8)
			return false;

		const uint32 atomType = READ_BE_UINT32(data + position + 4);
		if (atomType == 0)
			break;

		if (atomType == kAtomEnda) {
			if (position + 10 > size)
				return false;

			endianFlag = READ_BE_UINT16(data + position + 8) != 0;
		} else if (atomType == kAtomFrma) {
			if (position + 12 > size || READ_BE_UINT32(data + position + 8) != format)
				return false;
		} else if (atomType == format) {
			// The 18 bytes of the Windows format, then the 12 of the MPEG audio ones
			if (atomSize < 8 + 30 || position + 8 + 30 > size)
				return false;

			const byte *wf = data + position + 8;
			if (READ_LE_UINT16(wf) == kWaveFormatTagMpeg) {
				wave.channels = READ_LE_UINT16(wf + 2);
				wave.sampleRate = READ_LE_UINT32(wf + 4);
				wave.avgBytesPerSecond = READ_LE_UINT32(wf + 8);
				wave.flags = READ_LE_UINT32(wf + 20);
				wave.blockSize = READ_LE_UINT16(wf + 24);
				wave.framesPerBlock = READ_LE_UINT16(wf + 26);
			} else {
				failed = true;
			}
		}

		position += atomSize;
	}

	return !failed && !endianFlag && wave.sampleRate != 0;
}

} // End of namespace QuickTimeModern
