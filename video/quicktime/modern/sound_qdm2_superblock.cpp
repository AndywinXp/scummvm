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

#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/util.h"

namespace QuickTimeModern {

Qdm2SubPacketNode *qdm2FindSubPacketByType(Qdm2Decoder *decoder, Qdm2SubPacketNode *list, int32 type) {
	Qdm2SubPacketNode *node;

	node = list;
	do {
		if (!node->packet)
			break;

		if (node->packet->type == type)
			return node;

		node = node->next;
	} while (node);

	return nullptr;
}

int32 qdm2SortChunksAndDecodeFftPackets(Qdm2Decoder *decoder) {
	Qdm2SubPacketNode sorted[kQdm2SubPacketCapacity];
	Qdm2SubPacket *first;
	int32 count;
	int32 limit;
	int32 sortedCount;
	int32 best;
	int32 bestType;
	int32 index;
	int32 type;

	first = decoder->fftPackets[0].packet;
	if (first) {
		count = decoder->fftPacketCount;
		limit = 256;
		sortedCount = 0;

		while (sortedCount < count) {
			best = -1;
			bestType = 0;

			for (index = 0; index < count; ++index) {
				type = decoder->fftPackets[index].packet->type;
				if (type > bestType && type < limit) {
					bestType = type;
					best = index;
				}
			}

			limit = bestType;
			if (best < 0)
				break;

			if (sortedCount > 0)
				sorted[sortedCount - 1].next = &sorted[sortedCount];

			sorted[sortedCount].packet = decoder->fftPackets[best].packet;
			sorted[sortedCount].next = nullptr;
			++sortedCount;
		}

		return qdm2DecodeFftPackets(decoder, sorted);
	}

	return 0;
}

int32 qdm2AverageToneLevelsAcrossChannels(Qdm2Decoder *decoder) {
	int32 channel;
	int32 band;
	int32 block;
	int32 blocks;
	int32 sum;
	int32 average;

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (band = 0; band < kQdm2BandCount[decoder->bandLayout]; ++band) {
			blocks = decoder->bandBlocks;
			sum = 0;
			for (block = 0; block < blocks; ++block)
				sum += decoder->bandLevels[channel][block][band];

			average = sum / blocks;
			if (average > 0)
				average = (int32)(uint8)(average - 1);

			for (block = 0; block < decoder->bandBlocks; ++block)
				decoder->bandLevels[channel][block][band] = (uint8)average;
		}
	}

	return decoder->codedChannels > 0 ? decoder->codedChannels : 0;
}

int32 qdm2ReadToneLevels(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	Qdm2BitReader reader;
	int32 channel;
	int32 band;
	int32 bands;
	int32 code;
	int32 level;
	int32 position;
	int32 run;
	int32 next;
	int32 slope;
	int32 block;
	int32 start;
	int32 step;

	bands = kQdm2BandCount[decoder->bandLayout];
	reader.data = list->packet->data;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (band = 0; band < bands; ++band) {
			code = qdm2GetVlc(decoder->vlcTables[3], 0, &reader);
			if (code & 1)
				level = (code + 1) / 2;
			else
				level = code / -2;

			start = level;
			decoder->bandLevels[channel][0][band] = (uint8)(level - 1);

			if (decoder->bandBlocks != 1) {
				position = 0;

				for (;;) {
					run = qdm2GetVlc(decoder->vlcTables[4], 0, &reader) + 1;

					// A damaged packet can decode a run that passes the last block: it is cut to the
					// blocks that are left
					if (position + run > decoder->bandBlocks - 1)
						run = decoder->bandBlocks - 1 - position;

					code = qdm2GetVlc(decoder->vlcTables[3], 0, &reader);
					if (code & 1)
						next = level + (code + 1) / 2;
					else
						next = level - code / 2;

					if (position + 1 <= position + run) {
						slope = next - level;
						step = (position + 1) * slope;

						for (block = position + 1; block <= position + run; ++block) {
							decoder->bandLevels[channel][block][band] = (uint8)(start + (step - position * slope) / run - 1);
							step += slope;
						}
					}

					position += run;
					start = next;
					if (position == decoder->bandBlocks - 1)
						break;

					level = next;
				}
			}

			bands = kQdm2BandCount[decoder->bandLayout];
		}
	}

	return bands;
}

int32 qdm2ProcessToneLevelChunks(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	if (list->next)
		return -5;

	if (list->packet->type == 8)
		return qdm2ReadToneLevels(decoder, list);

	return -4;
}

int32 qdm2ProcessSubPacket10(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount) {
	Qdm2BitReader reader;

	reader.data = node ? node->packet->data : nullptr;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	if (!bitCount)
		return qdm2FillToneLevelArray(decoder, 0);

	qdm2InitToneLevelDequantization(decoder, &reader, bitCount);
	return qdm2FillToneLevelArray(decoder, 1);
}

void qdm2ProcessSubPacket12(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount) {
	Qdm2BitReader reader;
	int32 lastGroup;

	reader.data = node ? node->packet->data : nullptr;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	lastGroup = 8 << decoder->subSampling;
	if (lastGroup > 30)
		lastGroup = 30;

	qdm2SynthfiltBuildSubbandSamples(decoder, &reader, bitCount, 8, lastGroup);
}

int32 qdm2ProcessSynthesisSubPackets(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	Qdm2SubPacketNode *type9;
	Qdm2SubPacketNode *type10;
	Qdm2SubPacketNode *type11;
	Qdm2SubPacketNode *type12;

	type9 = qdm2FindSubPacketByType(decoder, list, 9);
	if (type9)
		qdm2ProcessSubPacket9(decoder, type9);

	type10 = qdm2FindSubPacketByType(decoder, list, 10);
	if (type10)
		qdm2ProcessSubPacket10(decoder, type10, 8 * type10->packet->size);

	type11 = qdm2FindSubPacketByType(decoder, list, 11);
	if (type11 && type9 && type10)
		qdm2ProcessSubPacket11(decoder, type11, 8 * type11->packet->size);

	type12 = qdm2FindSubPacketByType(decoder, list, 12);
	if (type12 && type9 && type10)
		qdm2ProcessSubPacket12(decoder, type12, 8 * type12->packet->size);

	return 0;
}

uint32 qdm2ReadFftLevelExponents(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	Qdm2BitReader reader;
	uint32 result;
	int32 index;

	if (list->next)
		return (uint32)-5;

	reader.data = list->packet->data;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;
	result = (uint32)list->packet->type;

	if (result == 14) {
		for (index = 0; index < 6; ++index) {
			result = (uint32)qdm2GetVlc(decoder->vlcTables[6], 0, &reader);
			decoder->fftLevelExp[index] = (int32)result;
		}
	} else if (result == 13) {
		for (index = 0; index < 6; ++index) {
			result = (uint32)qdm2BitsGetBits(&reader, 6);
			decoder->fftLevelExp[index] = (int32)result;
		}
	}

	return result;
}

int32 qdm2DecodeFftPackets(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	int32 type;

	type = list->packet->type;
	if ((type >= 16 && type <= 23) || (type >= 31 && type <= 39) || type == 46 || type == 47) {
		qdm2DecodeFftPacketList(decoder, list);
		return 0;
	}

	return -4;
}

int32 qdm2DecodeHarmonicPacket(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	if (list->next)
		return -5;

	if (list->packet->type == 15)
		return qdm2ReadHarmonicParameters(decoder, list);

	return -4;
}

void qdm2DecodeSuperBlock(Qdm2Decoder *decoder) {
	Qdm2BitReader reader;
	Qdm2SubPacket header;
	Qdm2SubPacket *packet;
	Qdm2SubPacketNode toneNodes[kQdm2SubPacketCapacity];
	Qdm2SubPacketNode fftLevelNodes[kQdm2SubPacketCapacity];
	Qdm2SubPacketNode *nodeCursor;
	int16 sum;
	uint32 stored;
	uint32 computed;
	int32 hasChecksum;
	int32 remaining;
	int32 packetCount;
	int32 finished;
	int32 chunkEnd;
	int32 extraSize;
	int32 chunkBytes;
	int32 canTruncate;
	int32 index;
	int32 toneCount;
	int32 fftLevelCount;
	int32 harmonicCount;
	int32 synthesisCount;
	int32 seen9;
	int32 seen10;
	int32 seen11;
	int32 seen12;
	int32 count;

	sum = 0;
	hasChecksum = 0;
	decoder->fftPacketCount = 0;
	memset(decoder->work.decode.levels.levelHi1, 0, sizeof(decoder->work.decode.levels.levelHi1));
	memset(decoder->work.decode.levels.levelMid, 0, sizeof(decoder->work.decode.levels.levelMid));
	toneCount = 0;
	harmonicCount = 0;
	synthesisCount = 0;
	fftLevelCount = 0;
	memset(decoder->work.decode.levels.levelHi2, 0, sizeof(decoder->work.decode.levels.levelHi2));
	qdm2AverageQuantizedCoeffs(decoder);
	decoder->hasNoise = 0;
	seen12 = 0;
	seen11 = 0;
	seen10 = 0;
	seen9 = 0;
	reader.data = decoder->inputData;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;
	decoder->hasErrors = 0;
	qdm2ReadChunkHeader(&reader, &header);
	decoder->codingFlag = 0;

	switch (header.type - 2) {
	case 0:
		hasChecksum = 1;
		decoder->codingFlag = 1;
		break;
	case 1:
		hasChecksum = 0;
		decoder->codingFlag = 1;
		break;
	case 2:
	case 3:
		hasChecksum = 1;
		break;
	case 4:
	case 5:
		hasChecksum = 0;
		break;
	default:
		decoder->hasErrors = 1;
		break;
	}

	remaining = decoder->inputSize - qdm2BitsGetBytePosition(&reader);
	reader.data = header.data;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	if (hasChecksum) {
		remaining -= 2;

		for (index = 0; index < decoder->frameBytes; ++index)
			sum = (int16)(sum + decoder->inputData[index]);

		computed = (uint16)(sum - header.data[0] - header.data[1]);
		stored = (uint32)qdm2BitsGetBits(&reader, 8) << 8;
		if (computed != stored + (uint32)qdm2BitsGetBits(&reader, 8))
			decoder->hasErrors = 1;
	}

	if (decoder->hasErrors)
		return;

	finished = 0;
	packetCount = 0;
	decoder->allPackets[0].next = nullptr;
	nodeCursor = &decoder->allPackets[0];
	packet = &decoder->subPackets[0];

	do {
				if (packetCount >= kQdm2SubPacketCapacity)
			break;

		qdm2ReadChunkHeader(&reader, packet);
		chunkEnd = packet->size + qdm2BitsGetBytePosition(&reader);
		extraSize = packet->size > 255;
		chunkBytes = extraSize + packet->size + 2;
		canTruncate = (packet->type == 10 || packet->type == 11 || packet->type == 12);

		if (chunkEnd >= header.size)
			finished = 1;

		if (!packet->type)
			break;

		if (chunkBytes > remaining) {
			if (!canTruncate)
				break;

			packet->size = remaining - extraSize - 2;
		}

		remaining -= chunkBytes;
		nodeCursor->packet = packet;
		++packet;
		++packetCount;

		if (remaining <= 0)
			break;

		nodeCursor->next = nodeCursor + 1;
		reader.bytePosition = chunkEnd;
		++nodeCursor;
		nodeCursor->next = nullptr;
		reader.data = header.data;
		reader.bitBuffer = 0;
		reader.bitCount = 0;
		reader.end = decoder->inputEnd;
	} while (!finished);

	decoder->harmonicPackets[0].packet = nullptr;
	toneNodes[0].packet = nullptr;
	decoder->synthesisPackets[0].packet = nullptr;
	decoder->fftPackets[0].packet = nullptr;
	fftLevelNodes[0].packet = nullptr;

	for (index = 0; index < packetCount; ++index) {
		packet = &decoder->subPackets[index];

		switch (packet->type) {
		case 8:
			decoder->hasNoise = 1;
			if (toneCount > 0)
				toneNodes[toneCount - 1].next = &toneNodes[toneCount];

			toneNodes[toneCount].packet = packet;
			toneNodes[toneCount].next = nullptr;
			++toneCount;
			break;
		case 9:
		case 10:
		case 11:
		case 12:
			if (packet->type == 9)
				seen9 = 1;
			else if (packet->type == 10)
				seen10 = 1;
			else if (packet->type == 11)
				seen11 = 1;
			else
				seen12 = 1;

			if (synthesisCount > 0)
				decoder->synthesisPackets[synthesisCount - 1].next = &decoder->synthesisPackets[synthesisCount];

			decoder->synthesisPackets[synthesisCount].packet = packet;
			decoder->synthesisPackets[synthesisCount].next = nullptr;
			++synthesisCount;
			break;
		case 13:
		case 14:
			if (fftLevelCount > 0)
				fftLevelNodes[fftLevelCount - 1].next = &fftLevelNodes[fftLevelCount];

			fftLevelNodes[fftLevelCount].packet = packet;
			fftLevelNodes[fftLevelCount].next = nullptr;
			++fftLevelCount;
			break;
		case 15:
			if (harmonicCount > 0)
				decoder->harmonicPackets[harmonicCount - 1].next = &decoder->harmonicPackets[harmonicCount];

			decoder->harmonicPackets[harmonicCount].packet = packet;
			decoder->harmonicPackets[harmonicCount].next = nullptr;
			++harmonicCount;
			break;
		case 16:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 22:
		case 23:
		case 31:
		case 32:
		case 33:
		case 34:
		case 35:
		case 36:
		case 37:
		case 38:
		case 39:
		case 46:
		case 47:
			count = decoder->fftPacketCount;
			if (count > 0)
				decoder->fftPackets[count - 1].next = &decoder->fftPackets[count];

			decoder->fftPackets[decoder->fftPacketCount].packet = packet;
			decoder->fftPackets[decoder->fftPacketCount].next = nullptr;
			++decoder->fftPacketCount;
			break;
		default:
			break;
		}
	}

	for (index = 0; index < 6; ++index) {
		--decoder->fftLevelExp[index];
		if (decoder->fftLevelExp[index] < 0)
			decoder->fftLevelExp[index] = 0;
	}

	if (decoder->harmonicPackets[0].packet)
		qdm2DecodeHarmonicPacket(decoder, &decoder->harmonicPackets[0]);

	if (toneNodes[0].packet) {
		qdm2ProcessToneLevelChunks(decoder, toneNodes);
		decoder->hasToneLevels = 1;
	} else if (decoder->hasToneLevels) {
		qdm2AverageToneLevelsAcrossChannels(decoder);
	}

	if (fftLevelNodes[0].packet)
		qdm2ReadFftLevelExponents(decoder, fftLevelNodes);

	if (decoder->synthesisPackets[0].packet) {
		qdm2ProcessSynthesisSubPackets(decoder, &decoder->synthesisPackets[0]);

		if (!seen10)
			qdm2ProcessSubPacket10(decoder, nullptr, 0);

		if (!seen11 || !seen9 || !seen10)
			qdm2ProcessSubPacket11(decoder, nullptr, 0);

		if (!seen12 || !seen9 || !seen10)
			qdm2ProcessSubPacket12(decoder, nullptr, 0);

		decoder->hasSynthesis = 1;
	} else if (decoder->hasSynthesis) {
		qdm2ProcessSubPacket10(decoder, nullptr, 0);
		qdm2ProcessSubPacket11(decoder, nullptr, 0);
		qdm2ProcessSubPacket12(decoder, nullptr, 0);
	}
}

} // End of namespace QuickTimeModern
