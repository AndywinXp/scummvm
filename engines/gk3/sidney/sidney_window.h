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

#ifndef GK3_SIDNEY_SIDNEY_WINDOW_H
#define GK3_SIDNEY_SIDNEY_WINDOW_H

#include "common/str.h"

#include "gk3/base/notify.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class GNotifyTarget;
class Persist;

class SidneyWindow : public ParentControl {
public:
	SidneyWindow();
	explicit SidneyWindow(int dynamicCtor);
	~SidneyWindow() override;

	int onLeftDown(const Point *point) override;
	void draw(int surface, const RectList *clip) override;

	virtual void setSelected(bool selected);
	virtual void setHighlighted(bool highlighted);

	void init(int32 left, int32 top, int32 right, int32 bodyBottom, GNotifyTarget *target);
	void setBodySize(int32 width, int32 height);
	void setTitle(const char *title);
	void setTitleAlignment(int alignment);
	void setBitmap(int sprite);
	void setText(const char *text);
	void setHighlightable(bool highlightable);
	void setCommandId(int commandId);

	bool isSelected() const { return _selected; }
	bool isHighlightable() const { return _highlightable; }
	int getCommandId() const { return _commandId; }
	const Common::String &getTitle() const { return _title; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyWindow *object, Persist *persist, int version);
	static SidneyWindow *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	Common::String _title;
	int _bitmap;
	TextBox _bodyText;
	SidneyTextControl _titleText;
	SidneyControl _frame;
	SpriteControl _bitmapSprite;
	Control *_control;
	int _commandId;
	Notify _notify;
	bool _highlightable;
	bool _highlighted;
	bool _selected;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_WINDOW_H
