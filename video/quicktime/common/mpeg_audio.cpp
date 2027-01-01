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

#include "video/quicktime/common/mpeg_audio.h"

#include "common/scummsys.h"

#ifdef USE_MAD
#include <mad.h>
#endif

namespace QuickTime {

#ifdef USE_MAD

namespace {

// How many frames before the first one asked for are decoded to bring the filters to the state that
// a stream played from its start has
const uint kWarmFrames = 2;

// A sample of the decoder as a 16 bit one at twice the level of the decoder, which is the level
// that QuickTime 5 plays MPEG sound at: rounded, and kept in range
int16 toSample(mad_fixed_t sample) {
	const int32 level = (sample + (1L << (MAD_F_FRACBITS - 17))) >> (MAD_F_FRACBITS - 16);
	return (int16)CLIP<int32>(level, -32768, 32767);
}

} // End of anonymous namespace

MpegAudioDecoder::MpegAudioDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream) : _info(info), _stream(stream) {
}

bool MpegAudioDecoder::isOpen() const {
	return _stream && _info.hasAudio && !_info.frames.empty();
}

uint MpegAudioDecoder::decode(uint first, uint count, Common::Array<int16> &pcm) {
	pcm.clear();
	if (!isOpen() || first >= _info.frames.size() || count == 0)
		return 0;

	const uint end = MIN<uint>(first + count, _info.frames.size());
	const uint begin = first - MIN(first, kWarmFrames);

	// The frame that follows the last one is read too: the decoder looks at its header before it
	// accepts the frame before it
	const uint last = MIN<uint>(end, _info.frames.size() - 1);
	const MpegAudioFrame &lastFrame = _info.frames[last];
	const uint64 from = _info.frames[begin].streamOffset;
	const uint64 to = MIN<uint64>(lastFrame.streamOffset + lastFrame.bytes, (uint64)_stream->size());
	if (to <= from)
		return 0;

	_bytes.resize((uint)(to - from) + MAD_BUFFER_GUARD);
	if (!_stream->seek(from) || _stream->read(_bytes.data(), (uint32)(to - from)) != (uint32)(to - from))
		return 0;

	memset(&_bytes[(uint)(to - from)], 0, MAD_BUFFER_GUARD);

	mad_stream stream;
	mad_frame frame;
	mad_synth synth;
	mad_stream_init(&stream);
	mad_frame_init(&frame);
	mad_synth_init(&synth);
	mad_stream_buffer(&stream, _bytes.data(), _bytes.size());

	uint decoded = 0;
	for (uint i = begin; i < end; i++) {
		bool good = true;
		if (mad_frame_decode(&frame, &stream) != 0) {
			// A frame that cannot be decoded is silence, as long as the decoder can find the next
			// one
			good = false;
			if (!MAD_RECOVERABLE(stream.error))
				break;
		}

		const uint channels = _info.audio.channels();
		uint length = _info.audio.samplesPerFrame;
		if (good) {
			mad_synth_frame(&synth, &frame);
			length = synth.pcm.length;
		}

		if (i < first)
			continue;

		const uint at = pcm.size();
		pcm.resize(at + length * channels);
		for (uint n = 0; n < length; n++) {
			for (uint c = 0; c < channels; c++)
				pcm[at + n * channels + c] = good ? toSample(synth.pcm.samples[MIN<uint>(c, synth.pcm.channels - 1)][n]) : 0;
		}

		decoded++;
	}

	mad_synth_finish(&synth);
	mad_frame_finish(&frame);
	mad_stream_finish(&stream);
	return decoded;
}

#else

MpegAudioDecoder::MpegAudioDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream) : _info(info), _stream(stream) {
}

bool MpegAudioDecoder::isOpen() const {
	return false;
}

uint MpegAudioDecoder::decode(uint first, uint count, Common::Array<int16> &pcm) {
	pcm.clear();
	return 0;
}

#endif

} // End of namespace QuickTime
