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

#ifndef GK3_INTERFACE_COLOR_CONTROL_H
#define GK3_INTERFACE_COLOR_CONTROL_H

#include "gk3/interface/control.h"

namespace Gk3 {

class ColorControl : public Control {
public:
	ColorControl(uint32 color, float darkness);
	ColorControl(const Rect *rect, uint32 color, float darkness);
	explicit ColorControl(int dynamicCtor);
	~ColorControl() override;

	void draw(int surface, const RectList *clip) override;

	virtual uint32 getColor();
	virtual float getDarkness();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ColorControl *object, Persist *persist, int version);
	static ColorControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	uint32 _color;
	float _darkness;

private:
	friend class CaptionMgr;
	friend class SidneyContentWindow;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_COLOR_CONTROL_H
