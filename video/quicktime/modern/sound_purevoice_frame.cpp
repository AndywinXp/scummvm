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

#include "common/util.h"

#include "video/quicktime/modern/sound_purevoice.h"

namespace QuickTimeModern {

namespace {

// How many pitch subframes and how many gains and pulses of the codebook the frame of a rate has
const int kPitchSubframes[5] = {2, 1, 4, 4, 4};
const int kCodebookParts[5] = {2, 1, 5, 4, 16};

} // End of anonymous namespace

// Read the numbers of the frame from its bytes. A packet that cannot be a frame of its rate makes
// an erased frame.
void PureVoiceDecoder::unpack() {
	const byte *b = _frame.bytes;
	int *lsp = _frame.lsp;
	int *pitchGain = _frame.pitchGain;
	int *pitchLag = _frame.pitchLag;
	int *pitchFraction = _frame.pitchFraction;
	int *gain = _frame.gain;
	int *index = _frame.index;
	int *sign = _frame.sign;
	int &noiseSeed = _frame.noiseSeed;

	_frame.rate = b[0];
	if (_frame.rate == kRateErased)
		return;

	switch (_frame.rate) {
	case kRateBlank:
		break;
	case kRateEighth:
		if (b[3] & 0xf0) {
			_frame.rate = kRateErased;
			return;
		}

		break;
	case kRateQuarter:
		if (b[7] & 0xc0) {
			_frame.rate = kRateErased;
			return;
		}

		break;
	case kRateHalf:
		break;
	case kRateFull:
		if (b[33] & 0xc0) {
			_frame.rate = kRateErased;
			return;
		}

		break;
	default:
		_frame.rate = kRateErased;
		return;
	}

	memset(lsp, 0, sizeof(_frame.lsp));
	memset(pitchGain, 0, sizeof(_frame.pitchGain));
	memset(pitchLag, 0, sizeof(_frame.pitchLag));
	memset(pitchFraction, 0, sizeof(_frame.pitchFraction));
	memset(gain, 0, sizeof(_frame.gain));
	memset(index, 0, sizeof(_frame.index));
	memset(sign, 0, sizeof(_frame.sign));

	switch (_frame.rate) {
	case kRateEighth:
		noiseSeed = (b[1] << 8) | b[2];
		lsp[0] = (b[1] >> 6) & 1;
		lsp[1] = (b[1] >> 5) & 1;
		lsp[2] = (b[1] >> 4) & 1;
		lsp[3] = (b[1] >> 2) & 1;
		lsp[4] = (b[1] >> 1) & 1;
		lsp[5] = b[1] & 1;
		lsp[6] = (b[2] >> 6) & 1;
		lsp[7] = (b[2] >> 5) & 1;
		lsp[8] = (b[2] >> 4) & 1;
		lsp[9] = (b[2] >> 2) & 1;
		gain[0] = b[2] & 3;
		break;
	case kRateQuarter:
		lsp[0] = b[2] & 0x3F;
		lsp[1] = (4 * (b[1] & 0x1F)) | (b[2] >> 6);
		lsp[2] = (b[1] >> 5) | (8 * (b[4] & 0xF));
		lsp[3] = (b[4] >> 4) | (16 * (b[3] & 3));
		lsp[4] = b[3] >> 2;
		gain[0] = b[6] & 0xF;
		gain[1] = b[6] >> 4;
		gain[2] = b[5] & 0xF;
		gain[3] = b[5] >> 4;
		gain[4] = (b[7] >> 2) & 0xF;
		break;
	case kRateHalf:
		lsp[0] = b[2] & 0x3F;
		lsp[1] = (4 * (b[1] & 0x1F)) | (b[2] >> 6);
		lsp[2] = (b[1] >> 5) | (8 * (b[4] & 0xF));
		lsp[3] = (b[4] >> 4) | (16 * (b[3] & 3));
		lsp[4] = b[3] >> 2;
		pitchLag[0] = (b[6] >> 3) | (32 * (b[5] & 3));
		pitchLag[1] = ((b[10] & 1) << 6) | (b[7] >> 2);
		pitchLag[2] = b[12] >> 1;
		pitchLag[3] = b[13] & 0x7F;
		pitchFraction[0] = (b[5] >> 2) & 1;
		pitchFraction[1] = (b[10] >> 1) & 1;
		pitchFraction[2] = b[11] & 1;
		pitchFraction[3] = b[13] >> 7;
		pitchGain[0] = b[6] & 7;
		pitchGain[1] = (2 * (b[7] & 3)) | (b[8] >> 7);
		pitchGain[2] = (4 * (b[12] & 1)) | (b[9] >> 6);
		pitchGain[3] = b[14] >> 5;
		index[0] = b[8] & 0x7F;
		index[1] = (2 * (b[9] & 0x3F)) | (b[10] >> 7);
		index[2] = (b[11] >> 6) | (4 * (b[14] & 0x1F));
		index[3] = b[15] >> 1;
		gain[0] = (b[5] >> 3) & 0xF;
		gain[1] = (b[10] >> 2) & 0xF;
		gain[2] = (b[11] >> 1) & 0xF;
		gain[3] = b[16] >> 4;
		sign[0] = b[5] >> 7;
		sign[1] = (b[10] >> 6) & 1;
		sign[2] = (b[11] >> 5) & 1;
		sign[3] = b[15] & 1;
		break;
	case kRateFull:
		lsp[0] = b[2] & 0x3F;
		lsp[1] = (4 * (b[1] & 0x1F)) | (b[2] >> 6);
		lsp[2] = (b[1] >> 5) | (8 * (b[4] & 0xF));
		lsp[3] = (b[4] >> 4) | (16 * (b[3] & 3));
		lsp[4] = b[3] >> 2;
		pitchLag[0] = (b[6] >> 3) | (32 * (b[5] & 3));
		pitchLag[1] = (b[11] >> 5) | (8 * (b[14] & 0xF));
		pitchLag[2] = (b[20] >> 7) | (2 * (b[19] & 0x3F));
		pitchLag[3] = b[28] >> 1;
		pitchFraction[0] = (b[5] >> 2) & 1;
		pitchFraction[1] = (b[14] >> 4) & 1;
		pitchFraction[2] = (b[19] >> 6) & 1;
		pitchFraction[3] = b[27] & 1;
		pitchGain[0] = b[6] & 7;
		pitchGain[1] = (b[11] >> 2) & 7;
		pitchGain[2] = (b[20] >> 4) & 7;
		pitchGain[3] = (b[25] >> 6) | (4 * (b[28] & 1));
		index[0] = b[8] & 0x7F;
		index[1] = (16 * (b[10] & 7)) | (b[7] >> 4);
		index[2] = b[9] & 0x7F;
		index[3] = (b[12] >> 3) | (32 * (b[11] & 3));
		index[4] = ((b[16] & 1) << 6) | (b[13] >> 2);
		index[5] = (4 * (b[15] & 0x1F)) | (b[16] >> 6);
		index[6] = ((b[17] & 1) << 6) | (b[18] >> 2);
		index[7] = (b[17] >> 5) | (8 * (b[20] & 0xF));
		index[8] = (16 * (b[21] & 7)) | (b[22] >> 4);
		index[9] = b[24] & 0x7F;
		index[10] = (16 * (b[26] & 7)) | (b[23] >> 4);
		index[11] = (2 * (b[25] & 0x3F)) | (b[26] >> 7);
		index[12] = (b[27] >> 6) | (4 * (b[30] & 0x1F));
		index[13] = ((b[32] & 1) << 6) | (b[29] >> 2);
		index[14] = (4 * (b[31] & 0x1F)) | (b[32] >> 6);
		index[15] = (2 * (b[33] & 0x3F)) | (b[34] >> 7);
		gain[0] = (b[5] >> 3) & 0xF;
		gain[1] = (2 * (b[7] & 7)) | (b[8] >> 7);
		gain[2] = (b[10] >> 3) & 0xF;
		gain[3] = (2 * (b[12] & 3)) | (b[9] >> 7);
		gain[4] = (8 * (b[13] & 1)) | (b[14] >> 5);
		gain[5] = (b[16] >> 1) & 0xF;
		gain[6] = (8 * (b[18] & 1)) | (b[15] >> 5);
		gain[7] = (b[17] >> 1) & 7;
		gain[8] = (2 * (b[22] & 7)) | (b[19] >> 7);
		gain[9] = (b[21] >> 3) & 0xF;
		gain[10] = (2 * (b[23] & 7)) | (b[24] >> 7);
		gain[11] = (b[26] >> 3) & 7;
		gain[12] = (b[27] >> 1) & 0xF;
		gain[13] = (8 * (b[29] & 1)) | (b[30] >> 5);
		gain[14] = (b[32] >> 1) & 0xF;
		gain[15] = b[31] >> 5;
		sign[0] = b[5] >> 7;
		sign[1] = (b[7] >> 3) & 1;
		sign[2] = b[10] >> 7;
		sign[3] = (b[12] >> 2) & 1;
		sign[4] = (b[13] >> 1) & 1;
		sign[5] = (b[16] >> 5) & 1;
		sign[6] = (b[18] >> 1) & 1;
		sign[7] = (b[17] >> 4) & 1;
		sign[8] = (b[22] >> 3) & 1;
		sign[9] = b[21] >> 7;
		sign[10] = (b[23] >> 3) & 1;
		sign[11] = (b[26] >> 6) & 1;
		sign[12] = (b[27] >> 5) & 1;
		sign[13] = (b[29] >> 1) & 1;
		sign[14] = (b[32] >> 5) & 1;
		sign[15] = (b[34] >> 6) & 1;
		break;
	default:
		break;
	}
}

void PureVoiceDecoder::getPitch(Pitch &pitch, int subframe) const {
	pitch.gainIndex = _frame.pitchGain[subframe];
	pitch.lagIndex = _frame.pitchLag[subframe];
	pitch.fractionIndex = _frame.pitchFraction[subframe];
}

// The gain, the sign and the place of a pulse of the codebook for a subframe of the frame
void PureVoiceDecoder::getExcitation(int rate, Excitation *excitations, int pitchSubframe, int subframe) const {
	Excitation &excitation = excitations[subframe];
	if (rate == kRateQuarter || rate == kRateEighth) {
		excitation.sign = 0;
		excitation.gainIndex = _frame.gain[subframe + pitchSubframe];
		return;
	}

	const int part = subframe + pitchSubframe * kCodebookParts[rate] / kPitchSubframes[rate];
	excitation.gainIndex = _frame.gain[part];
	excitation.sign = _frame.sign[part];
	excitation.rawIndex = excitation.sign ? (_frame.index[part] + 39) % 128 : _frame.index[part];
}

} // End of namespace QuickTimeModern
