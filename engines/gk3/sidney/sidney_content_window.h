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

#ifndef GK3_SIDNEY_SIDNEY_CONTENT_WINDOW_H
#define GK3_SIDNEY_SIDNEY_CONTENT_WINDOW_H

#include "common/str.h"

#include "gk3/game/std_deque.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/scroll_target.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class Cow;
class ScrollBar;
class SearchWindow;
class SidneyContentNode;

class SidneyContentWindow : public ParentControl, public ScrollTarget {
public:
	SidneyContentWindow();
	explicit SidneyContentWindow(int dynamicCtor);
	~SidneyContentWindow() override;

	void draw(int surface, const RectList *clip) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMove(const Point *point) override;
	void onScroll(int position) override;

	void setup(const Rect *rect, SearchWindow *parent);
	void createParser();
	void updateBackdrop(const char *spriteName);
	void setNodes(StdDeque<SidneyContentNode *> *nodes);
	void layoutNodes();
	void clear();
	bool loadHtml(const Common::String &name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyContentWindow *object, Persist *persist, int version);
	static SidneyContentWindow *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Cow *_parser;
	ScrollBar *_scrollBar;
	int32 _pos;
	int32 _drawWidth;
	StdDeque<SidneyContentNode *> _nodes;
	SearchWindow *_parent;
	TextControl _textControl;
	ColorControl _backdrop;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_CONTENT_WINDOW_H
