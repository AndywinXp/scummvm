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

#ifndef GK3_DEV_VIEWPORT_INDICATOR_H
#define GK3_DEV_VIEWPORT_INDICATOR_H

#include "common/scummsys.h"

#include "gk3/dev/dev_indicator.h"
#include "gk3/graphics/sprite_viewport.h"

namespace Gk3 {

class CameraAngleGizmo;
class ClassInfo;
class Persist;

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

#endif // GK3_DEV_VIEWPORT_INDICATOR_H
