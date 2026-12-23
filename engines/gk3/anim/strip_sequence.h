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

#ifndef GK3_ANIM_STRIP_SEQUENCE_H
#define GK3_ANIM_STRIP_SEQUENCE_H

#include "common/scummsys.h"

#include "gk3/anim/anim_sequence.h"

namespace Gk3 {

class StripSequence : public AnimSequence {
public:
	StripSequence(const char *name, int32 frameCount, int32 frameRate);
	StripSequence(const StripSequence &other);
	explicit StripSequence(ConfigFile *config);
	explicit StripSequence(uint32 dynamicCtor);
	~StripSequence() override;

	void lock() override;
	void unlock() override;
	int32 getFrameCount() override;
	Point *getCelSize(Point *out, int32 frame) override;
	void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) override;
	bool hitTest(const Point *point, int32 frame) override;
	AnimSequence *clone() override;

	void setSpriteByName(const char *name, bool detectOrientation);
	Point *getCelOffset(Point *out, int32 frame);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StripSequence *object, Persist *persist, int version);
	static StripSequence *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int _strip;
	Point _celSize;
	int32 _frameCount;
	bool _horizontal;
};

} // End of namespace Gk3

#endif // GK3_ANIM_STRIP_SEQUENCE_H
