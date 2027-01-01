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

#ifndef VIDEO_QUICKTIME_CODECS_YVU9_H
#define VIDEO_QUICKTIME_CODECS_YVU9_H

#include "video/quicktime/codecs/indeo3_component.h"

namespace QuickTime {

/**
 * The decoder of the frames of Indeo Raw (YVU9).
 *
 * A frame is the three planes of the image, uncompressed: the luma plane, then V and U at a fourth
 * of its size in both directions. Every byte goes through a table into the 7 bit sample of the
 * strips, which are the ones of Indeo 3 with rows of 160 bytes. There are no marks: every block of
 * every frame is converted.
 */
class Yvu9Decoder : public IndeoDecoder {
public:
	const IndeoLayout &layout() const override { return kYvu9Layout; }
	void setUp(uint width, uint height) override { _strips.setUp(kYvu9Layout, width, height); }
	IndeoStrips &strips() override { return _strips; }
	Result decode(const byte *data, uint32 size, uint width, uint height, int &planeSet) override;

private:
	IndeoStrips _strips;
};

/** The decompressor of Indeo Raw, which only the first two releases have. */
class Yvu9Component : public IndeoComponent {
public:
	Yvu9Component() : IndeoComponent(moduleOfYvu9()) {}

protected:
	IndeoDecoder *createDecoder() const override { return new Yvu9Decoder(); }

private:
	static Module moduleOfYvu9() {
		Module module;
		module.typeName = "Intel Indeo(TM) Video Raw R1.1";
		module.revisionLevel = 0x100A;
		module.decompressFlags = 0x0C5C;
		module.formatFlags = 0x2038;
		module.speed = 124;
		module.acceptsBgr24 = true;
		return module;
	}
};

} // End of namespace QuickTime

#endif
