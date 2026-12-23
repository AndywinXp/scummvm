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

#ifndef GK3_ANIM_ANIM_SEQUENCE_H
#define GK3_ANIM_ANIM_SEQUENCE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class RectList;

class AnimSequence {
public:
	explicit AnimSequence(ConfigFile *config);
	explicit AnimSequence(int frameRate);
	explicit AnimSequence(uint32 dynamicCtor);
	AnimSequence(const AnimSequence &other);
	virtual ~AnimSequence();

	virtual void forceLoad();
	virtual void lock();
	virtual void unlock();
	virtual int32 getFrameCount() = 0;
	virtual Point *getCelSize(Point *out, int32 frame) = 0;
	virtual void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) = 0;
	virtual bool hitTest(const Point *point, int32 frame) = 0;
	virtual AnimSequence *clone() = 0;
	virtual void inheritLock(const AnimSequence *other);

	static AnimSequence *createFromData(ConfigFile *config);

	int32 getFrameRate() const { return _frameRate; }
	BlitFx *getBlitFx() { return &_blitFx; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimSequence *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int32 _frameRate;
	BlitFx _blitFx;
	bool _locked;
};

} // End of namespace Gk3

#endif // GK3_ANIM_ANIM_SEQUENCE_H
