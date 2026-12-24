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

#ifndef GK3_INTERFACE_CURSORS_H
#define GK3_INTERFACE_CURSORS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/anim_sequences.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/base/timers.h"
#include "gk3/graphics/mouse_painter.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class AnimSequence;
class ClassInfo;
class GNotifyTarget;
class Persist;

class CursorSpec {
public:
	CursorSpec();
	explicit CursorSpec(const char *name);
	explicit CursorSpec(int dynamicCtor);
	~CursorSpec();

	CursorSpec &operator=(const CursorSpec &other);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CursorSpec *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static CursorSpec *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	Common::String _name;
	AnimSequence *_sequence;
	Point _hotSpot;
	bool _allowFading;

private:
	CursorSpec(const CursorSpec &other);
};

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
	static void operator delete(void *block);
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

class CursorSpecArray : public PtrArray {
public:
	CursorSpecArray();
	~CursorSpecArray() override;

	void deleteItem(void *item) override;
};

class CursorMgr {
public:
	static const char *const sPointSpecName;
	static const char *const sWaitSpecName;

	CursorMgr();
	explicit CursorMgr(int dynamicCtor);
	virtual ~CursorMgr();

	void setAutoDeleteSpecs();
	CursorSpec *getSpec(const char *name, int addRef);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CursorMgr *object, Persist *persist, int version);
	static CursorMgr *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	CursorSpecArray _cursorSpecs;
};

class ForceShowCursor {
public:
	ForceShowCursor();
	explicit ForceShowCursor(int dynamicCtor);
	~ForceShowCursor();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ForceShowCursor *object, Persist *persist, int version);
	static ForceShowCursor *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	friend class ConfirmQuitLayer;

	int32 _oldShowCount;
};

class HideCursor {
public:
	explicit HideCursor(bool saveOldPos);
	explicit HideCursor(int dynamicCtor);
	~HideCursor();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HideCursor *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static HideCursor *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	bool _saveOldPos;
	Point _pos;
};

class MouseTrap : public Control {
public:
	MouseTrap(GNotifyTarget *target, const Point *position, const Point *size, Control *ignore, int trapKeys);
	explicit MouseTrap(int dynamicCtor);
	~MouseTrap() override;

	void invalidate() override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MouseTrap *object, Persist *persist, int version);
	static MouseTrap *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	void sendTrapNotify();
	bool isInIgnoredControl(const Point *point);

	Control *_ignore;
	GNotifyTarget *_target;
	int _trapKeys;
};

class WaitCursor {
public:
	WaitCursor();
	~WaitCursor();
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CURSORS_H
