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

#ifndef GK3_DEV_INDICATORS_H
#define GK3_DEV_INDICATORS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/graphics/viewports.h"
#include "gk3/interface/control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class CameraAngleGizmo;
class ClassInfo;
class Font;
class Gizmo;
class Menu;
class MenuSpec;
class Persist;
class Subject;

class DevIndicator : public ParentControl, public Observer, public GNotifyTarget {
public:
	static const int32 kDefaultMoveResizeOptions = 0xFFF7;

	DevIndicator(int modes, int options);
	DevIndicator(const Point &size, int modes, int options);
	explicit DevIndicator(int dynamicCtor);
	~DevIndicator() override;

	void onDisable(int value) override;
	int onLeftDown(const Point *point) override;
	int onRightClick(const Point *point, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;
	void setRect(const Rect *rect) override;
	CursorSpec *getCursorAt(const Point *point) override;
	void onNotifyTarget(int code) override;
	void onSubjectDestroyed(Subject *subject) override;
	void onSubjectChanged(Subject *subject) override;

	virtual void onGizmoChanged(Subject *gizmo);
	virtual Menu *buildMenu(MenuSpec *spec);

	void requestRemoval();
	void initMoveResize(int modes, int options);
	void destroyContextMenu();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DevIndicator *object, Persist *persist, int version);
	static DevIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	MoveResizeUtil _moveResizeUtil;
	Menu *_contextMenu;
};

class KillIndicator : public Callback {
public:
	explicit KillIndicator(DevIndicator *indicator);
	explicit KillIndicator(int dynamicCtor);
	~KillIndicator() override;

	void execute() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(KillIndicator *object, Persist *persist, int version);
	static KillIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	DevIndicator *_indicator;
};

class ReportIndicator : public Control {
public:
	ReportIndicator(const char *fontName1, const char *fontName2, int top);
	explicit ReportIndicator(int dynamicCtor);
	~ReportIndicator() override;

	void update(uint32 now) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;

	void positionAtRight(int top);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportIndicator *object, Persist *persist, int version);
	static ReportIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class ReportMgr;

	Font *_font1;
	Font *_font2;
	Font *_currentFont;
	uint32 _nextTime;
	int32 _currentCount;
	int32 _totalCount;
};

class TextIndicator : public DevIndicator {
public:
	enum ShowMode {
		kShowMinimum = 4,
		kShowNormal = 5,
		kShowFull = 6
	};

	static const int32 kDefaultMoveResizeOptions = 0x24;

	explicit TextIndicator(Gizmo *gizmo);
	explicit TextIndicator(int dynamicCtor);
	~TextIndicator() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	void onGizmoChanged(Subject *gizmo) override;
	Menu *buildMenu(MenuSpec *spec) override;

	void setFont(Font *font);
	void updateText();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextIndicator *object, Persist *persist, int version);
	static TextIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _showMode;
	Gizmo *_gizmo;
	Font *_font;
	Common::String _text;
};

class ViewportIndicator : public DevIndicator {
public:
	explicit ViewportIndicator(CameraAngleGizmo *gizmo);
	explicit ViewportIndicator(int dynamicCtor);
	~ViewportIndicator() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void setVisible(bool visible) override;
	void draw(int surface, const RectList *clip) override;
	int onDragEnd(const Point *point, int buttons) override;
	int onLeftClick(const Point *point, int buttons) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void onGizmoChanged(Subject *gizmo) override;
	Menu *buildMenu(MenuSpec *spec) override;

	void updateViewportRect();
	void nextBorderColor();
	void toggleViewportFlag(int flag);
	void toggleRenderMask(int mask);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ViewportIndicator *object, Persist *persist, int version);
	static ViewportIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SpriteViewport _spriteViewport;
	CameraAngleGizmo *_gizmo;
	bool _reverseAngle;
	int32 _updateRate;
	uint32 _lastFrame;
	uint32 _lastTime;
	int32 _borderColor;
};

} // End of namespace Gk3

#endif // GK3_DEV_INDICATORS_H
