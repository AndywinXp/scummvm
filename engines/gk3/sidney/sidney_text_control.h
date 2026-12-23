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

#ifndef GK3_SIDNEY_SIDNEY_TEXT_CONTROL_H
#define GK3_SIDNEY_SIDNEY_TEXT_CONTROL_H

#include "gk3/interface/appearance_util.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class SidneyTextControl : public TextControl {
public:
	SidneyTextControl();
	explicit SidneyTextControl(int dynamicCtor);
	~SidneyTextControl() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setText(const char *text);
	void setHighlighted(bool highlighted);
	void setBorderWidth(int32 width);
	void setCentering(bool center, bool horizontal, bool vertical, int32 adjustY);
	void setRightJustify(bool rightJustify);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTextControl *object, Persist *persist, int version);
	static SidneyTextControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	AppearanceUtil _appearance;
	bool _hCenter;
	bool _vCenter;
	bool _rightJustify;
	int32 _yAdjust;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_TEXT_CONTROL_H
