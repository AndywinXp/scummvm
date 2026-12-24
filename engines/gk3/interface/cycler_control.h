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

#ifndef GK3_INTERFACE_CYCLER_CONTROL_H
#define GK3_INTERFACE_CYCLER_CONTROL_H

#include "gk3/base/notify_targets.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class AnimSequence;
class ClassInfo;
class Persist;

class CyclerControl : public Control {
public:
	CyclerControl();
	CyclerControl(const Point *position, AnimSequence *sequence, int mode);
	explicit CyclerControl(int dynamicCtor);
	~CyclerControl() override;

	void acquireResources() override;
	void setPosition(const Point *position) override;
	void draw(int surface, const RectList *clip) override;
	void update(uint32 now) override;

	virtual bool isPixelOpaque(const Point *point);
	virtual void setOrigin(const Point *position);
	virtual void setSequence(AnimSequence *sequence);
	virtual void setCycleMode(int mode);

	void setup(const Point *position, AnimSequence *sequence, int mode);
	void start(const Notify *notify);
	void loop();
	void stop(bool keepNotify);
	void setFrame(int32 frame);
	void updateSize();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CyclerControl *object, Persist *persist, int version);
	static CyclerControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	AnimSequence *_sequence;
	Notify _notify;
	int32 _currentFrame;
	uint32 _nextUpdate;
	int _cycle;
	bool _cycling;
	bool _looping;
	bool _forwardCycle;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CYCLER_CONTROL_H
