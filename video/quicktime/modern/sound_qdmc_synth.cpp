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

#include "common/scummsys.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_qdmc.h"

namespace QuickTimeModern {

namespace {

inline double d(float value) {
	return (double)value;
}

} // End of anonymous namespace

// Add the window of a band, as loud as its gain says, to the loudness of the bins
void QdmcDecoder::addBandEnvelope(float gain, int first, int last, int band) {
	const float half = (float)(d(gain) * 0.5);
	const int end = MIN(last, _maxBin + 1);
	const float *window = &_bandWindows[band * kQdmcMaxBlockBins];

	for (int bin = first; bin < end; bin++)
		_envelope[bin] = (float)(d(window[bin - first]) * d(half) + d(_envelope[bin]));
}

// Fill the block with noise as loud as the bands say. The noise of a bin is taken off the next bin
// again, which leaves the sum of the bins as it was.
void QdmcDecoder::synthesizeNoise(int channel, int block) {
	memset(_envelope.data(), 0, _blockSamples * sizeof(float));

	const uint8 *gains = _bandGains[channel][block >> 1];
	for (int band = 0; band < _bandCount; band++) {
		if (kQdmcBandEdges[_layout][band] > _maxBin)
			break;

		if (gains[band])
			addBandEnvelope(qdmcGain(gains[band]), kQdmcBandEdges[_layout][band], kQdmcBandEdges[_layout][band + 2], band);
	}

	const int row = _spectrumOffset + _blockSamples * block;
	float *real = &_real[channel][row];
	float *imag = &_imag[channel][row];

	for (int bin = 2; bin < _maxBin; bin++) {
		_noiseSeed = (int32)((uint32)_noiseSeed * 214013u + 2531011u);
		const double noiseImag = (d((float)((_noiseSeed >> 16) & 0x7fff)) - 16384.0) * 3.0517578125e-05 * d(_envelope[bin]);
		_noiseSeed = (int32)((uint32)_noiseSeed * 214013u + 2531011u);
		const float noiseReal = (float)((d((float)((_noiseSeed >> 16) & 0x7fff)) - 16384.0) * 3.0517578125e-05 * d(_envelope[bin]));

		imag[bin] = (float)(noiseImag + d(imag[bin]));
		real[bin] = (float)(d(noiseReal) + d(real[bin]));
		imag[bin + 1] = (float)(d(imag[bin + 1]) - noiseImag);
		real[bin + 1] = (float)(d(real[bin + 1]) - d(noiseReal));
	}
}

// A tone of one of the first four groups lasts for the blocks of its window, from the block that it
// starts in, and goes over the end of the frame into the rows of the next one. Its frequency is
// between two bins, as far as the group can say.
void QdmcDecoder::addTone(const Event &event, int group) {
	if (!event.amplitude)
		return;

	const int channel = _channels == 1 ? 0 : event.channel;
	const int shift = 4 - group;
	const int bin = event.index >> shift;
	const double gain = event.amplitude >= 0 ? (double)qdmcGain(event.amplitude) : 0.0;
	const int rows = 2 * kBlocksPerFrame;
	const int steps = (1 << (shift + 1)) - 1;
	const int angleStep = (2 * event.index + 1) << (7 - shift);
	const int firstAngle = (event.phase << 6) - (bin << 8);

	int row = _spectrumOffset / _blockSamples + event.start;
	for (int step = 0; step < steps; step++) {
		const double scale = gain * d(_toneWindows[group][step]);
		const int turns = (step + 1) * angleStep;
		const double realPart = d(_sines[(firstAngle + turns) & 0x1ff]) * scale;
		const double imagPart = d(_sines[(firstAngle - 128 + turns) & 0x1ff]) * scale;
		const int at = row * _blockSamples + bin;
		float *real = &_real[channel][at];
		float *imag = &_imag[channel][at];

		const double nextImag = d(imag[1]);
		const double nextReal = d(real[1]) - realPart;
		imag[0] = (float)(d(imag[0]) + imagPart);
		imag[1] = (float)(nextImag - imagPart);
		real[0] = (float)(d(real[0]) + realPart);
		real[1] = (float)nextReal;

		if (++row >= rows)
			row = 0;
	}
}

// A tone of the last group is one bin of a single block
void QdmcDecoder::addSingleTone(const Event &event) {
	if (!event.amplitude)
		return;

	const int channel = _channels == 1 ? 0 : event.channel;
	const int angle = (int16)(event.phase << 6);
	const double gain = event.amplitude >= 0 ? (double)qdmcGain(event.amplitude) : 0.0;
	const float imagPart = (float)(d(_sines[angle & 0x1ff]) * gain);
	const double realPart = gain * d(_sines[(angle + 128) & 0x1ff]);
	const int at = event.index + _spectrumOffset + event.start * _blockSamples;
	float *real = &_real[channel][at];
	float *imag = &_imag[channel][at];

	imag[0] = (float)(d(imagPart) + d(imag[0]));
	imag[1] = (float)(d(imag[1]) - d(imagPart));
	real[0] = (float)(realPart + d(real[0]));
	real[1] = (float)(d(real[1]) - realPart);
}

// Turn the spectrum of the block into samples and add them to the ring: they cover this block and
// the next one
void QdmcDecoder::transformBlock(int channel, int block) {
	const int row = _spectrumOffset + _blockSamples * block;
	const float *real = &_real[channel][row];
	const float *imag = &_imag[channel][row];
	float *data = _transformed.data();

	for (int bin = 0; bin < _blockSamples; bin++) {
		data[2 * bin] = (float)(d(real[bin]) * 0.5);
		data[2 * bin + 1] = (float)(d(imag[bin]) * 0.5);
	}

	data[0] = data[0] + data[0];
	data[2 * _blockSamples] = 0.0f;
	data[2 * _blockSamples + 1] = 0.0f;
	_transform.inverse(data);

	float *out = &_ring[_cursor + channel + _channels * block * _blockSamples];
	for (int i = 0; i < 2 * _blockSamples; i++)
		out[_channels * i] = (float)(d(data[i]) + d(out[_channels * i]));
}

} // End of namespace QuickTimeModern
