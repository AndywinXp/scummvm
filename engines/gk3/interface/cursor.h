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

#ifndef GK3_INTERFACE_CURSOR_H
#define GK3_INTERFACE_CURSOR_H

#include "gk3/anim/anim_sequencer.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/local_timer.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/interface/alpha_fader.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/interface/fake_control.h"

namespace Gk3 {

class Cursor : public GMousePainter, public GNotifyTarget {
public:
	Cursor();
	explicit Cursor(int dynamicCtor);
	~Cursor() override;

	Rect getRect(const Point *position) override;
	void draw(int surface, const Point *position) override;
	void invalidateInterface(int visible) override;
	void paintHook4() override;
	void paintHook5() override;
	void onNotifyTarget(int code) override;

	void setFadingEnabled(bool enable);
	void restartFadeTimer();
	void restartAutoWait();
	void setNormalSpec(CursorSpec *spec);
	Rect getCurrentBounds();
	void pushWait();
	void popWait();
	void update();
	void applySpec(CursorSpec *spec);
	void enableAutoWait(bool enable);
	void clearAutoWaiting();

	bool isFadingEnabled() const { return _enableFading; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Cursor *object, Persist *persist, int version);
	static Cursor *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	Point _maxSize;
	int32 _interval;
	AnimSequencer _sequencer;
	CursorSpec _normalSpec;
	CursorSpec _waitSpec;
	int32 _autoWaitDelay;
	bool _autoWaiting;
	LocalTimer _autoWaitTimer;
	int _waitCount;
	int32 _fadeCursorDelay;
	int32 _showCursorDelay;
	int32 _hideCursorDelay;
	bool _enableFading;
	LocalTimer _fadeTimer;
	AlphaFader _fader;
	FakeControl _fakeControl;
	Point _lastPosition;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CURSOR_H
