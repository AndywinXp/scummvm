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

#ifndef GK3_INTERFACE_ANIMATED_CONTROL_H
#define GK3_INTERFACE_ANIMATED_CONTROL_H

#include "common/scummsys.h"

#include "gk3/graphics/blit_fx.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class AnimSequence;

class AnimatedControl : public Control {
public:
	explicit AnimatedControl(int dynamicCtor);
	~AnimatedControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;

	virtual void setSequenceAt(const Point *position, AnimSequence *sequence);
	virtual bool isPixelOpaque(const Point *point);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimatedControl *object, Persist *persist, int version);
	static AnimatedControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	void applyFrameSize();

	AnimSequence *_sequence;
	BlitFx _blitFx;
	bool _useBlitFx;
	int32 _currentFrame;
	uint32 _nextUpdate;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_ANIMATED_CONTROL_H
