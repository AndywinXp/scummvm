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

#ifndef GK3_INTERFACE_CONTROL_H
#define GK3_INTERFACE_CONTROL_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"

namespace Gk3 {

class CursorSpec;
class RectList;
class ToolTipSpec;

class Control : public EventHandler {
public:
	Control();
	explicit Control(const Rect *rect);
	Control(const Control &other);
	explicit Control(int dynamicCtor);
	~Control() override;

	virtual void acquireResources();
	virtual void releaseResources();
	virtual Control *getControlAt(const Point *point);
	virtual bool containsPoint(const Point *point);
	virtual void invalidate();
	virtual void refresh();
	virtual void draw(int surface, const RectList *clip);
	virtual void moveTo(const Point *position);
	virtual void setRect(const Rect *rect);
	virtual void setPosition(const Point *position);
	virtual void setVisible(bool visible);
	virtual void hide();
	virtual CursorSpec *getCursorAt(const Point *point);
	virtual ToolTipSpec *getToolTipAt(const Point *point);
	virtual void onRectChanged(const Rect *oldRect, const Rect *newRect);

	void setSize(const Point *size);
	void centerIn(const Rect *container);
	void moveBy(int32 deltaX, int32 deltaY);
	bool intersectsClip(const RectList *clip);
	void setCursor(CursorSpec *cursor);
	void setCursorByName(const char *name);
	ToolTipSpec *getToolTipSpec();
	void invalidateToolTip();
	void clearToolTip();
	void setToolTipFromConfig(const char *key);
	void setToolTipText(const char *text);
	void setToolTipExtraText(const char *text);

	bool isVisible() const { return _visible; }
	const Rect &getRect() const { return _rect; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Control *object, Persist *persist, int version);
	static Control *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	static const Rect defaultHotSpotRect;

protected:
	CursorSpec *_cursor;
	ToolTipSpec *_toolTip;
	bool _visible;
	bool _autoInvalidate;
	Rect _rect;

private:
	friend class ParentControl;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CONTROL_H
