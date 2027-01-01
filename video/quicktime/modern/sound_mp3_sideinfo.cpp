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

#include "video/quicktime/modern/sound_mp3_layer.h"

namespace QuickTimeModern {

namespace {

// The borders of the groups of scale factor bands that share a flag of reuse (long blocks), and of the
// two groups of the scale factors of short blocks (MPEG-1)
const int kLongGroupBorders[5] = {0, 6, 11, 16, 21};
const int kShortGroupBorders[3] = {0, 6, 12};

// The lengths in bits of the two kinds of scale factors by the compression field (MPEG-1)
const int kScaleFactorLengths[2][16] = {
	{0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4},
	{0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3}
};

// The number of scale factor bands of the four partitions of the scale factors of MPEG-2, by the set
// of partitions and the kind of block (long, short, mixed)
const int kMpeg2PartitionBandCounts[6][3][4] = {
	{{6, 5, 5, 5}, {9, 9, 9, 9}, {6, 9, 9, 9}},
	{{6, 5, 7, 3}, {9, 9, 12, 6}, {6, 9, 12, 6}},
	{{11, 10, 0, 0}, {18, 18, 0, 0}, {15, 18, 0, 0}},
	{{7, 7, 7, 0}, {12, 12, 12, 0}, {6, 15, 12, 0}},
	{{6, 6, 6, 3}, {12, 9, 9, 6}, {6, 12, 9, 6}},
	{{8, 8, 5, 0}, {15, 12, 9, 0}, {6, 18, 9, 0}}
};

// The value that marks an illegal intensity position for a scale factor of that many bits
const int kIllegalPosition[6] = {1, 1, 3, 7, 15, 31};

} // End of anonymous namespace

// 17 (mono) or 32 (stereo) bytes for MPEG-1, 9 or 17 for MPEG-2 and MPEG-2.5
int Mp3LayerDecoder::sideInformationBytes() const {
	if (_params.channelCount == 1)
		return _params.isMpeg1 ? 17 : 9;

	return _params.isMpeg1 ? 32 : 17;
}

uint Mp3LayerDecoder::computeCrc16(Mp3BitRing &bits, int bitCount, uint crc) {
	int remainingBits = bitCount & 7;
	for (int byteCount = bitCount / 8; byteCount > 0; byteCount--) {
		const uint data = (byte)bits.readBits(8);
		crc = ((crc & 0xFF) << 8) ^ kMp3Crc16Table[((crc >> 8) & 0xFF) ^ data];
	}

	while (remainingBits > 0) {
		const uint mix = ((crc >> 15) & 1) ^ (uint)bits.readBits(1);
		crc = 2 * (crc & 0x7FFF);
		if (mix)
			crc ^= 0x8005;

		remainingBits--;
	}

	return crc;
}

// The side information of the frame; it is not valid when the check value that the header says is
// there does not match
bool Mp3LayerDecoder::readSideInformation(Mp3BitRing &frame) {
	const int granuleCount = _params.isMpeg1 ? 2 : 1;

	for (int granuleIndex = 0; granuleIndex < granuleCount; granuleIndex++) {
		for (int channelIndex = 0; channelIndex < _params.channelCount; channelIndex++) {
			Mp3GranuleInfo &granule = _sideInfo.channel[channelIndex].granule[granuleIndex];
			granule.intensityScale = 0;
			granule.nonzeroLineCount = 0;
			granule.longBandsOnly = 0;
			granule.longBandCount = 0;
			granule.shortBandCount = 0;
			granule.shortWindowBandCount[0] = 0;
			granule.shortWindowBandCount[1] = 0;
			granule.shortWindowBandCount[2] = 0;
			granule.subbandCount = 0;
		}
	}

	if (_params.crcPresent) {
		const int checkedBits = 8 * sideInformationBytes();

		// The 32 bits of the header are given back, so that the check runs over the last 16 bits of it
		frame.skipBits(-32);
		const uint headerCrc = computeCrc16(frame, 16, 0xFFFF);
		const int storedCrc = frame.readBits(16);

		if ((uint16)computeCrc16(frame, checkedBits, (uint16)headerCrc) == (uint16)storedCrc) {
			if (checkedBits > 0)
				frame.skipBits(-checkedBits);
		} else {
			_sideInfo.mainDataBegin = 0;
			for (int channelIndex = 0; channelIndex < _params.channelCount; channelIndex++) {
				for (int i = 0; i < 4; i++)
					_sideInfo.channel[channelIndex].scfsi[i] = 0;
			}

			// The global gain is not cleared
			for (int granuleIndex = 0; granuleIndex < granuleCount; granuleIndex++) {
				for (int channelIndex = 0; channelIndex < _params.channelCount; channelIndex++) {
					Mp3GranuleInfo &granule = _sideInfo.channel[channelIndex].granule[granuleIndex];
					granule.part23Length = 0;
					granule.bigValues = 0;
					granule.scalefacCompress = 0;
					granule.windowSwitching = 0;
					granule.blockType = 0;
					granule.mixedBlock = 0;
					for (int i = 0; i < 3; i++) {
						granule.tableSelect[i] = 0;
						granule.subblockGain[i] = 0;
					}

					granule.region0Count = 0;
					granule.region1Count = 0;
					granule.preflag = 0;
					granule.scalefacScale = 0;
					granule.count1TableSelect = 0;
				}
			}

			return false;
		}
	}

	if (_params.isMpeg1) {
		_sideInfo.mainDataBegin = frame.readBits(9);
		_sideInfo.privateBits = frame.readBits(_params.channelCount == 1 ? 5 : 3);
		for (int channelIndex = 0; channelIndex < _params.channelCount; channelIndex++) {
			for (int band = 0; band < 4; band++)
				_sideInfo.channel[channelIndex].scfsi[band] = frame.readBits(1);
		}
	} else {
		_sideInfo.mainDataBegin = frame.readBits(8);
		_sideInfo.privateBits = frame.readBits(_params.channelCount == 1 ? 1 : 2);
	}

	for (int granuleIndex = 0; granuleIndex < granuleCount; granuleIndex++) {
		for (int channelIndex = 0; channelIndex < _params.channelCount; channelIndex++) {
			Mp3GranuleInfo &granule = _sideInfo.channel[channelIndex].granule[granuleIndex];
			granule.part23Length = frame.readBits(12);
			granule.bigValues = frame.readBits(9);
			granule.globalGain = frame.readBits(8);
			granule.scalefacCompress = frame.readBits(_params.isMpeg1 ? 4 : 9);
			granule.windowSwitching = frame.readBits(1);

			if (granule.bigValues > 288) {
				granule.bigValues = 0;
				granule.part23Length = 0;
				granule.scalefacCompress = 0;
			}

			if (granule.windowSwitching) {
				granule.blockType = frame.readBits(2);
				granule.mixedBlock = frame.readBits(1);
				for (int i = 0; i < 2; i++)
					granule.tableSelect[i] = frame.readBits(5);

				granule.tableSelect[2] = 0;
				for (int i = 0; i < 3; i++)
					granule.subblockGain[i] = frame.readBits(3);

				if (granule.blockType == 0) {
					// A granule that switches windows to the normal block is invalid: it is made empty,
					// with the first region count that the granule before it had
					granule.bigValues = 0;
					granule.part23Length = 0;
					granule.scalefacCompress = 0;
					granule.region1Count = 20 - granule.region0Count;
				} else if (granule.blockType != 2 || granule.mixedBlock) {
					granule.region0Count = 7;
					granule.region1Count = 20 - granule.region0Count;
				} else {
					granule.region0Count = 8;
					granule.region1Count = 20 - granule.region0Count;
				}
			} else {
				for (int i = 0; i < 3; i++)
					granule.tableSelect[i] = frame.readBits(5);

				granule.region0Count = frame.readBits(4);
				granule.region1Count = frame.readBits(3);
				granule.blockType = 0;
			}

			if (_params.isMpeg1)
				granule.preflag = frame.readBits(1);

			granule.scalefacScale = frame.readBits(1);
			granule.count1TableSelect = frame.readBits(1);
		}
	}

	return true;
}

// Move the bytes of the frame after its side information into the reservoir, and put the read position
// at the first byte of the main data of this frame, which can be in the bytes before them.
// There is no main data to decode when the frame is not all there or the reservoir has not the
// bytes that the side information says come before.
bool Mp3LayerDecoder::fillBitReservoir(Mp3BitRing &frame) {
	const int mainDataBytes = (_params.frameBits - _params.headerBits) / 8 - sideInformationBytes();
	const int oldBytes = _reservoir.bitsAvailable() >> 3;

	if (_reservoir.freeBytes() < mainDataBytes) {
		const int skipBits = 8 * (mainDataBytes - _reservoir.freeBytes());
		if (skipBits > 0)
			_reservoir.skipBits(skipBits);
	}

	if (_reservoir.moveBytesFrom(frame, mainDataBytes) != mainDataBytes || oldBytes < _sideInfo.mainDataBegin)
		return false;

	if (_reservoir.bitsAvailable() > 0)
		_reservoir.skipBits(_reservoir.bitsAvailable());

	const int skipBits = 8 * (_sideInfo.mainDataBegin + mainDataBytes);
	if (skipBits > 0)
		_reservoir.skipBits(-skipBits);

	return true;
}

// The bit counter of the reservoir is cleared first: it counts the bits of the parts 2 and 3 of the
// granule, which the Huffman decoding of the lines compares with the length that the granule says
void Mp3LayerDecoder::readScaleFactors(Mp3GranuleInfo &granule, Mp3ScaleFactors &factors, int granuleIndex, int channelIndex) {
	const int *scfsi = _sideInfo.channel[channelIndex].scfsi;
	_reservoir.clearBitsRead();

	if (_params.isMpeg1) {
		const int *lengths0 = kScaleFactorLengths[0];
		const int *lengths1 = kScaleFactorLengths[1];
		if (granule.windowSwitching && granule.blockType == 2) {
			if (granule.mixedBlock) {
				for (int index = 0; index < 8; index++)
					factors.longBand[index] = _reservoir.readBits((uint)lengths0[granule.scalefacCompress]);

				for (int band = 3; band < 6; band++) {
					for (int window = 0; window < 3; window++)
						factors.shortBand[window][band] = _reservoir.readBits((uint)lengths0[granule.scalefacCompress]);
				}

				for (int band = 6; band < 12; band++) {
					for (int window = 0; window < 3; window++)
						factors.shortBand[window][band] = _reservoir.readBits((uint)lengths1[granule.scalefacCompress]);
				}

				for (int window = 0; window < 3; window++)
					factors.shortBand[window][12] = 0;

				for (int index = 0; index < 23; index++)
					factors.longBandMax[index] = 7;

				for (int index = 0; index < 13; index++)
					factors.shortBandMax[index] = 7;
			} else {
				for (int group = 0; group < 2; group++) {
					for (int band = kShortGroupBorders[group]; band < kShortGroupBorders[group + 1]; band++) {
						for (int window = 0; window < 3; window++)
							factors.shortBand[window][band] = _reservoir.readBits((uint)kScaleFactorLengths[group][granule.scalefacCompress]);
					}
				}

				for (int window = 0; window < 3; window++)
					factors.shortBand[window][12] = 0;

				for (int index = 0; index < 13; index++)
					factors.shortBandMax[index] = 7;
			}
		} else {
			for (int group = 0; group < 4; group++) {
				// The second granule can keep the scale factors of the first
				if (!granuleIndex || !scfsi[group]) {
					for (int band = kLongGroupBorders[group]; band < kLongGroupBorders[group + 1]; band++)
						factors.longBand[band] = _reservoir.readBits((uint)kScaleFactorLengths[group >= 2][granule.scalefacCompress]);
				}
			}

			factors.longBand[21] = 0;
			factors.longBand[22] = 0;
			for (int index = 0; index < 23; index++)
				factors.longBandMax[index] = 7;
		}

		return;
	}

	const int compress = granule.scalefacCompress;
	int partitionSet = 0;
	int lengths[4] = {0, 0, 0, 0};

	granule.preflag = 0;
	if ((_params.modeExtension & 1) && channelIndex == 1) {
		const int half = compress >> 1;
		granule.intensityScale = compress & 1;
		if (half >= 180) {
			if (half >= 244) {
				if (half <= 255) {
					partitionSet = 5;
					lengths[0] = (half - 244) / 3;
					lengths[1] = (half - 244) % 3;
				}
			} else {
				const int rest = half - 180;
				partitionSet = 4;
				lengths[0] = (rest >> 4) & 3;
				lengths[1] = (rest >> 2) & 3;
				lengths[2] = rest & 3;
			}
		} else {
			partitionSet = 3;
			lengths[0] = half / 36;
			lengths[1] = half % 36 / 6;
			lengths[2] = half % 36 % 6;
		}
	} else {
		granule.intensityScale = 0;
		if (compress >= 400) {
			if (compress >= 500) {
				if (compress < 512) {
					partitionSet = 2;
					lengths[0] = (compress - 500) / 3;
					granule.preflag = 1;
					lengths[1] = (compress - 500) % 3;
				}
			} else {
				const int rest = compress - 400;
				lengths[0] = (rest >> 2) / 5;
				lengths[2] = rest & 3;
				partitionSet = 1;
				lengths[1] = (rest >> 2) % 5;
			}
		} else {
			lengths[0] = (compress >> 4) / 5;
			lengths[1] = (compress >> 4) % 5;
			lengths[2] = (compress >> 2) & 3;
			lengths[3] = compress & 3;
			partitionSet = 0;
		}
	}

	int blockKind = 0;
	if (granule.blockType == 2)
		blockKind = (granule.mixedBlock != 0) + 1;

	const int *bandCounts = kMpeg2PartitionBandCounts[partitionSet][blockKind];
	if (granule.blockType == 2) {
		int shortBand = 0;
		if (granule.mixedBlock) {
			for (int index = 0; index < 6; index++) {
				factors.longBand[index] = _reservoir.readBits((uint)lengths[0]);
				factors.longBandMax[index] = kIllegalPosition[lengths[0]];
			}

			shortBand = 3;
			const int count = (bandCounts[0] - 6) / 3;
			for (int index = 0; index < count; index++) {
				for (int window = 0; window < 3; window++)
					factors.shortBand[window][shortBand] = _reservoir.readBits((uint)lengths[0]);

				factors.shortBandMax[shortBand] = kIllegalPosition[lengths[0]];
				shortBand++;
			}
		}

		for (int group = granule.mixedBlock ? 1 : 0; group < 4; group++) {
			const int count = bandCounts[group] / 3;
			for (int index = 0; index < count; index++) {
				for (int window = 0; window < 3; window++)
					factors.shortBand[window][shortBand] = _reservoir.readBits((uint)lengths[group]);

				factors.shortBandMax[shortBand] = kIllegalPosition[lengths[group]];
				shortBand++;
			}
		}

		for (int window = 0; window < 3; window++)
			factors.shortBand[window][12] = 0;

		factors.shortBandMax[12] = 1;
	} else {
		int longBand = 0;
		for (int group = 0; group < 4; group++) {
			for (int index = 0; index < bandCounts[group]; index++) {
				factors.longBand[longBand] = _reservoir.readBits((uint)lengths[group]);
				factors.longBandMax[longBand] = kIllegalPosition[lengths[group]];
				longBand++;
			}
		}

		factors.longBand[21] = 0;
		factors.longBandMax[21] = 1;
		factors.longBand[22] = 0;
		factors.longBandMax[22] = 1;
	}
}

} // End of namespace QuickTimeModern
