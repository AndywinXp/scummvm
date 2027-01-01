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

#include "common/util.h"

namespace QuickTimeModern {

namespace {

// The rows of the band tables by the version class: MPEG-1, MPEG-2, MPEG-2.5
const int kBandTableGroupByVersionClass[3] = {1, 0, 2};

bool isSuccess(uint32 status) {
	const uint32 severity = status & kMp3SeverityMask;
	return severity == 0 || severity == kMp3SeverityWarning;
}

} // End of anonymous namespace

Mp3LayerDecoder::Mp3LayerDecoder() {
	memset(&_params, 0, sizeof(_params));
	memset(&_sideInfo, 0, sizeof(_sideInfo));
	memset(_scaleFactors, 0, sizeof(_scaleFactors));
	memset(_reservoirData, 0, sizeof(_reservoirData));
	_huffmanTable = 0;
	_linbits = 0;
	_hybrid.setFrameParameters(&_params);
	_synthesis.setFrameParameters(&_params);
	_reservoir.setup(_reservoirData, sizeof(_reservoirData));
	reset();
}

void Mp3LayerDecoder::reset() {
	_reservoir.reset();
	_hybrid.reset();
	_synthesis.reset();
	_concealment.reset();
	memset(_quantized, 0, sizeof(_quantized));
	memset(_spectrum, 0, sizeof(_spectrum));
	memset(_synthesisInput, 0, sizeof(_synthesisInput));
}

const int *Mp3LayerDecoder::bandBoundaries() const {
	return kMp3BandBoundaries[_params.samplingFrequencyIndex + 3 * _params.bandTableGroup];
}

uint32 Mp3LayerDecoder::decodeFrame(Mp3FrameSync &sync, int16 *out, int capacity, int &produced) {
	const Mp3FrameHeader &header = sync.header();
	const int channelCount = header.channelCount;
	if (header.layer != 3)
		return kMp3NotLayerIII;

	const int frameBytes = (header.samplesPerFrame() << channelCount);
	if (capacity < frameBytes)
		return kMp3FrameBufferTooSmall;

	sync.skipBits(header.crcPresent ? 48 : 32);
	loadFrameParameters(header);
	const bool sideInfoValid = readSideInformation(sync);

	uint32 status;
	if (fillBitReservoir(sync)) {
		decodeGranules(out, sideInfoValid);
		status = 0;
	} else {
		concealGranules(out);
		status = kMp3FrameConcealed;
	}

	// Whatever the frame has left is skipped
	sync.skipBits(header.frameBits - sync.bitsRead());

	if (isSuccess(status))
		produced = frameBytes;

	if (!sideInfoValid) {
		_reservoir.reset();
		if (isSuccess(status))
			status = kMp3SideInfoCrcError;
	}

	return status;
}

void Mp3LayerDecoder::loadFrameParameters(const Mp3FrameHeader &header) {
	_params.channelCount = header.channelCount;
	_params.samplingFrequencyIndex = header.samplingFrequencyIndex;
	_params.frameBits = header.frameBits;
	_params.channelMode = header.channelMode;
	_params.modeExtension = header.modeExtension;
	_params.headerBits = header.crcPresent ? 48 : 32;
	_params.isMpeg1 = header.versionClass == 0;
	_params.bandTableGroup = kBandTableGroupByVersionClass[header.versionClass];
	_params.crcPresent = header.crcPresent;
}

// The 576 lines of a channel are 32 subbands of 18 values; the synthesis takes 18 time slots of
// 32 subband samples
void Mp3LayerDecoder::prepareSynthesisInput(int channelCount) {
	for (int channel = 0; channel < channelCount; channel++) {
		for (int slot = 0; slot < 18; slot++) {
			for (int subband = 0; subband < 32; subband++)
				_synthesisInput[channel][32 * slot + subband] = _spectrum[channel][slot + 18 * subband];
		}
	}
}

void Mp3LayerDecoder::decodeGranules(int16 *out, bool sideInfoValid) {
	const int channelCount = _params.channelCount;
	const int granuleCount = _params.isMpeg1 ? 2 : 1;

	for (int granule = 0; granule < granuleCount; granule++) {
		for (int channel = 0; channel < channelCount; channel++) {
			Mp3GranuleInfo &info = _sideInfo.channel[channel].granule[granule];
			readScaleFactors(info, _scaleFactors[channel], granule, channel);
			decodeHuffmanSpectrum(_quantized[channel], info);
			requantizeSpectrum(_quantized[channel], _spectrum[channel], info, _scaleFactors[channel]);
		}

		applyStereoProcessing(_spectrum[0], _spectrum[1], _sideInfo.channel[0].granule[granule], _sideInfo.channel[1].granule[granule], _scaleFactors[1]);

		for (int channel = 0; channel < channelCount; channel++) {
			Mp3GranuleInfo &info = _sideInfo.channel[channel].granule[granule];
			reorderShortBlockSpectrum(_spectrum[channel], info);
			applyAliasReduction(_spectrum[channel], info);
			_concealment.processGranule(!sideInfoValid, _params, _sideInfo, _spectrum[channel], granule, channel);
			_hybrid.synthesizeGranule(channel, info, _spectrum[channel]);
		}

		prepareSynthesisInput(channelCount);
		out = _synthesis.synthesizeGranule(&_synthesisInput[0][0], out);
	}
}

// A frame whose bytes are missing: both granules are made up
void Mp3LayerDecoder::concealGranules(int16 *out) {
	const int channelCount = _params.channelCount;
	const int granuleCount = _params.isMpeg1 ? 2 : 1;

	for (int granule = 0; granule < granuleCount; granule++) {
		memset(_spectrum, 0, sizeof(_spectrum));

		for (int channel = 0; channel < channelCount; channel++) {
			Mp3GranuleInfo &info = _sideInfo.channel[channel].granule[granule];
			info.subbandCount = 0;
			info.windowSwitching = 0;
			info.mixedBlock = 0;
			info.blockType = 0;
			_concealment.processGranule(true, _params, _sideInfo, _spectrum[channel], granule, channel);
			_hybrid.synthesizeGranule(channel, info, _spectrum[channel]);
		}

		prepareSynthesisInput(channelCount);
		out = _synthesis.synthesizeGranule(&_synthesisInput[0][0], out);
	}
}

} // End of namespace QuickTimeModern
