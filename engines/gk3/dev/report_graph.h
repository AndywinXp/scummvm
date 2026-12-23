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

#ifndef GK3_DEV_REPORT_GRAPH_H
#define GK3_DEV_REPORT_GRAPH_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/move_resize_util.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ReportGraph : public SpriteControl {
public:
	ReportGraph(const Rect *rect, uint32 backgroundColor, uint32 foregroundColor, uint32 peakColor);
	explicit ReportGraph(int dynamicCtor);
	~ReportGraph() override;

	void onDisable(int value) override;
	int onLeftDown(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void setRect(const Rect *rect) override;
	CursorSpec *getCursorAt(const Point *point) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void clearHistory();
	void addSample(int32 value);
	void setScale(float scale);
	void resizeBackBuffer(const Rect *rect);
	void renderBackBuffer();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ReportGraph *object, Persist *persist, int version);
	static ReportGraph *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	MoveResizeUtil _moveResizeUtil;
	GAutoSprite _backBuffer;
	bool _backInvalid;
	uint32 _background;
	uint32 _foreground;
	uint32 _peak;
	float _scale;
	Common::Array<int32> _history;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_GRAPH_H
