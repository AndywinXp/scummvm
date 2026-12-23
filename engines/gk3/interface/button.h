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

#ifndef GK3_INTERFACE_BUTTON_H
#define GK3_INTERFACE_BUTTON_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class CursorSpec;
class Persist;

class Button : public SpriteControl, public GNotifyTarget {
public:
	Button();
	explicit Button(int dynamicCtor);
	~Button() override;

	void setVisible(bool visible) override;
	void acquireResources() override;
	void releaseResources() override;
	bool isPixelOpaque(const Point *point) override;
	CursorSpec *getCursorAt(const Point *point) override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	int onKeyDown(int key, int modifiers) override;
	int onLeftDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;
	void onEvent(int id) override;

	void init(const Point *position, int upSprite, int downSprite, int hoverSprite, int disabledSprite, const char *clickSound, CursorSpec *cursor, const Notify *notify);
	void initFromSpecNames(const ButtonSpec *spec, GNotifyTarget *target);
	void initFromSpecHandles(const ButtonSpec *spec, GNotifyTarget *target);
	void setActive(bool active);
	void click(bool pressed);
	virtual void updateSprite();
	void refreshHoverState();

	void setDefault(bool isDefault) { _default = isDefault; }
	void setCancel(bool isCancel) { _cancel = isCancel; }
	void setWaitForSound(bool wait) { _waitForSound = wait; }
	bool isDefault() const { return _default; }
	bool isCancel() const { return _cancel; }
	uint32 getMode() const { return _mode; }
	Notify *getNotify() { return &_notify; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Button *object, Persist *persist, int version);
	static Button *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	static const char *const defaultClickSound;

protected:
	int _upSprite;
	int _downSprite;
	int _hoverSprite;
	int _disabledSprite;
	char _clickSound[32];
	uint32 _shortcutKey;
	Notify _notify;
	bool _default;
	bool _cancel;
	bool _waitForSound;
	uint32 _waitMode;
	uint32 _mode;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_BUTTON_H
