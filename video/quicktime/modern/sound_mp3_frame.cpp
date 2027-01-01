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

#include "video/quicktime/modern/sound_mp3_frame.h"

namespace QuickTimeModern {

namespace {

// The bit rates of a Layer III frame, in kilobits per second, by the bitrate index: MPEG-1 first,
// then MPEG-2 and MPEG-2.5
const int kBitrateKbps[2][15] = {
	{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},
	{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}
};

// The sampling rates by the version class and the sampling frequency index
const int kSampleRates[3][4] = {
	{44100, 48000, 32000, 0},
	{22050, 24000, 16000, 0},
	{11025, 12000, 8000, 0}
};

// The header bits that every frame of a stream repeats: the private bit and the mode bits are left out
const uint32 kHeaderPatternMask = 0xFFFE0C00u;

// The length of the header, which the length of a frame includes
const int kHeaderBits = 32;

} // End of anonymous namespace

void Mp3FrameHeader::clear() {
	layer = 0;
	crcPresent = false;
	bitrateIndex = 0;
	samplingFrequencyIndex = 0;
	padding = false;
	channelMode = 0;
	modeExtension = 0;
	versionClass = 0;
	channelCount = 0;
	sampleRate = 0;
	frameBits = 0;
}

bool Mp3FrameHeader::parse(uint32 headerWord) {
	const int syncWord = (int)(headerWord >> 21);
	const int versionIdHigh = (int)((headerWord >> 20) & 1);
	const int versionIdLow = (int)((headerWord >> 19) & 1);
	const int newLayer = 4 - (int)((headerWord >> 17) & 3);
	const int newBitrateIndex = (int)((uint16)headerWord >> 12);
	const int newSamplingIndex = (int)((headerWord >> 10) & 3);

	if (syncWord == 2047 && newLayer == 3 && newBitrateIndex != 15 && newBitrateIndex != 0 && newSamplingIndex != 3 &&
			(versionIdHigh || versionIdLow != 1)) {
		layer = newLayer;
		crcPresent = ((~headerWord >> 16) & 1) != 0;
		bitrateIndex = newBitrateIndex;
		samplingFrequencyIndex = newSamplingIndex;
		padding = ((headerWord >> 9) & 1) != 0;
		channelMode = (int)((uint8)headerWord >> 6);
		modeExtension = (int)((headerWord >> 4) & 3);
		computeFrameBits(versionIdLow, versionIdHigh);
		return true;
	}

	clear();
	return false;
}

void Mp3FrameHeader::computeFrameBits(int versionIdLow, int versionIdHigh) {
	if (versionIdLow == 1)
		versionClass = 0;
	else
		versionClass = (versionIdHigh != 1) + 1;

	channelCount = (channelMode != 3) + 1;
	sampleRate = kSampleRates[versionClass][samplingFrequencyIndex];
	const int bitRate = 1000 * kBitrateKbps[versionClass != 0][bitrateIndex];
	const int slotBits = 8;
	frameBits = slotBits * ((padding ? 1 : 0) + samplesPerFrame() * (bitRate / slotBits) / sampleRate);
}

int Mp3FrameHeader::samplesPerFrame() const {
	return versionClass == 0 ? 1152 : 576;
}

void Mp3FrameSync::resetSync() {
	Mp3BitRing::reset();
	_state = kMp3Searching;
	_headerPattern = 0;
	_recheckCount = 0;
}

uint32 Mp3FrameSync::findNextFrame() {
	const uint32 state = _state;
	if (bitsAvailable() < kHeaderBits) {
		if (state == kMp3FrameFound || state == kMp3WaitingForFrame)
			_state = kMp3WaitingForFrame;
		else
			_state = kMp3Searching;
	} else if (state == kMp3FrameFound || state == kMp3WaitingForFrame) {
		_state = checkExpectedHeader();
	} else {
		_state = searchFirstHeader();
	}

	return _state;
}

uint32 Mp3FrameSync::searchFirstHeader() {
	clearBitsRead();
	while (bitsAvailable() >= kHeaderBits) {
		const uint32 headerWord = (uint32)readBits32();
		if (_header.parse(headerWord)) {
			const int frameBits = _header.frameBits;
			if (bitsAvailable() < frameBits) {
				if (bitsRead() > 0)
					skipBits(-bitsRead());

				return kMp3Searching;
			}

			const int skip = frameBits - kHeaderBits;
			if (skip > 0)
				skipBits(skip);

			const uint32 nextWord = (uint32)readBits32();
			if (!((nextWord ^ headerWord) & kHeaderPatternMask)) {
				_headerPattern = headerWord & kHeaderPatternMask;
				_recheckCount = 10;
				if (bitsRead() > 0)
					skipBits(-bitsRead());

				return kMp3FrameFound;
			}
		}

		// Not a frame here: go on from the next bit
		if (bitsRead() - 1 > 0)
			skipBits(-(bitsRead() - 1));

		clearBitsRead();
	}

	return kMp3Searching;
}

// On success the bits are given back as well, the decoder reads the frame itself
uint32 Mp3FrameSync::checkExpectedHeader() {
	clearBitsRead();
	const uint32 headerWord = (uint32)readBits32();
	if ((headerWord & kHeaderPatternMask) == _headerPattern && _header.parse(headerWord)) {
		const int available = bitsAvailable();
		const int frameBits = _header.frameBits;
		if (available + kHeaderBits < frameBits) {
			if (bitsRead() > 0)
				skipBits(-bitsRead());

			return kMp3WaitingForFrame;
		}

		if (_recheckCount > 0 && available >= frameBits) {
			const int skip = frameBits - kHeaderBits;
			if (skip > 0)
				skipBits(skip);

			const uint32 nextWord = (uint32)readBits32();
			if ((nextWord & kHeaderPatternMask) != _headerPattern) {
				if (bitsRead() > 0)
					skipBits(-bitsRead());

				return kMp3LostSync;
			}
		}

		if (_recheckCount > 0)
			_recheckCount--;

		if (bitsRead() > 0)
			skipBits(-bitsRead());

		return kMp3FrameFound;
	}

	if (bitsRead() > 0)
		skipBits(-bitsRead());

	return kMp3LostSync;
}

} // End of namespace QuickTimeModern
