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

#ifndef GK3_SOUND_SOUND_RESOURCE_WAV_H
#define GK3_SOUND_SOUND_RESOURCE_WAV_H

#include "common/scummsys.h"

#include "gk3/sound/sound_resource.h"
#include "gk3/sound/wave_format.h"

namespace Common {
class MemoryReadStream;
}

namespace Gk3 {

class SoundResourceWav : public SoundResource {
public:
	explicit SoundResourceWav(const char *name);
	~SoundResourceWav() override;

	void clearFormat();
	void freeData() override;
	bool load();
	bool parseWav();
	void setPcm(const WaveFormat *format, byte *data, int32 size);

	static SoundResourceWav *acquire(const char *name);
	static void release(SoundResource *resource);
	static WaveFormat *cloneWaveFormat(const WaveFormat *source);

	const WaveFormat *getFormat() const { return _format; }
	int32 getWavDataSize() const { return _wavDataSize; }
	int32 getDataOffset() const { return _dataOffset; }

private:
	static bool readTag(Common::MemoryReadStream *stream, uint32 *tag);
	static bool readSize(Common::MemoryReadStream *stream, uint32 *size);

	WaveFormat *_format;
	int32 _wavDataSize;
	int32 _dataOffset;
};

} // End of namespace Gk3

#endif // GK3_SOUND_SOUND_RESOURCE_WAV_H
