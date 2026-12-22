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

#ifndef GK3_SOUND_X_AUDIO_DECOMPRESSER_H
#define GK3_SOUND_X_AUDIO_DECOMPRESSER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/sound/wave_format.h"

namespace Audio {
class SeekableAudioStream;
}

namespace Gk3 {

class XAudioDecompresser {
public:
	XAudioDecompresser();
	~XAudioDecompresser();

	void destroy();
	void reset();
	bool open(const byte *data, uint32 size);
	int32 estimateDecodedSize();
	void skipLeadingSilence();
	void trimTrailingSilence();
	bool seekTime(int32 milliseconds);
	bool decodeFrame();
	int32 copyDecoded(void *destination, int32 count);
	bool read(byte *destination, int32 count, int32 *bytesRead);
	bool decodeAll(byte **data, int32 *size);

	static byte touchMemory(const byte *address);

	const WaveFormat *getFormat() const { return &_format; }

private:
	enum {
		kFrameBufferSize = 4624
	};

	bool scanFrames(const byte *data, uint32 size);
	void seekToByte(uint32 position);
	void fetchFrame();
	bool decodeNextFrame();

	Audio::SeekableAudioStream *_stream;
	Common::Array<uint32> _frameOffsets;
	uint32 _inputSize;
	uint32 _inputPos;
	uint32 _frameIndex;
	int32 _durationSeconds;
	int32 _frameSamples;
	byte _pending[kFrameBufferSize];
	int32 _pendingBytes;
	bool _pendingValid;
	byte _pcm[kFrameBufferSize];
	int32 _readPos;
	int32 _decodedBytes;
	int32 _frameBytes;
	WaveFormat _format;
	float _decompressionRatio;
	bool _trimTrailingSilence;
};

} // End of namespace Gk3

#endif // GK3_SOUND_X_AUDIO_DECOMPRESSER_H
