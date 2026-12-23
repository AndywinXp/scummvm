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

#ifndef GK3_INTERFACE_RC_BAR_POPPER_H
#define GK3_INTERFACE_RC_BAR_POPPER_H

#include "gk3/base/event_handler.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class FadingTextControl;
class Layer;
class Persist;
class RCBar;
class Timer;

class RCBarPopper : public EventHandler, public GNotifyTarget {
public:
	RCBarPopper();
	explicit RCBarPopper(int dynamicCtor);
	~RCBarPopper() override;

	void onEnable(int time) override;
	void onDisable(int time) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void onNotifyTarget(int id) override;

	RCBar *getRCBar();
	void createRCBar(const Point *point);
	void destroyRCBar();
	void showStatusText();
	void removeStatusText();

	static RCBarPopper *getInstance();
	static bool hasInstance();
	static void destroyInstance();

	void serializeFields(Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static void serializeFieldsCallback(RCBarPopper *object, Persist *persist, int version);
	static RCBarPopper *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	RefPtr<RCBarData> _spec;
	uint32 _statusState;
	RCBar *_rcBar;
	FadingTextControl *_status;
	Timer *_timer;
	Layer *_statusLayer;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_RC_BAR_POPPER_H
