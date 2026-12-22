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

#ifndef GK3_SOUND_SOUND_SOURCE_H
#define GK3_SOUND_SOUND_SOURCE_H

#include "common/scummsys.h"

#include "gk3/sound/wave_format.h"

namespace Gk3 {

class SoundResourceWav;
class XAudioDecompresser;

class SoundSource {
public:
	SoundSource();
	~SoundSource();

	bool openDecoder();
	const WaveFormat *getFormat() const;
	bool open(const char *name);
	void decodeToMemory();
	bool read(void *buffer, int32 size, int32 *count);
	bool readRaw(int32 position, void *buffer, int32 size, int32 *advance, int32 *count);
	void rewind();
	bool advance(int32 milliseconds);
	bool readDecoded(void *buffer, int32 *count);

	SoundResourceWav *getResource() const { return _resource; }

private:
	SoundSource(const SoundSource &other);
	SoundSource &operator=(const SoundSource &other);

	SoundResourceWav *_resource;
	int32 _rawPosition;
	int32 _bytesRead;
	XAudioDecompresser *_decoder;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_SOURCE_H
