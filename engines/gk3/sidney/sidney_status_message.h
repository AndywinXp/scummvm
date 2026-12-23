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

#ifndef GK3_SIDNEY_SIDNEY_STATUS_MESSAGE_H
#define GK3_SIDNEY_SIDNEY_STATUS_MESSAGE_H

#include "common/str.h"

#include "gk3/interface/appearance_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class SidneyStatusMessage : public ParentControl {
public:
	SidneyStatusMessage();
	explicit SidneyStatusMessage(int dynamicCtor);
	~SidneyStatusMessage() override;

	void update(uint32 now) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void place(int32 x, int32 y);
	void setMessage(const char *text);
	void setFlash(bool flash, uint32 rate);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyStatusMessage *object, Persist *persist, int version);
	static SidneyStatusMessage *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _text;
	SidneyTextControl _textControl;
	bool _flash;
	uint32 _startTime;
	uint32 _flashRate;
	bool _flashFont;
	AppearanceUtil _appearance;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_STATUS_MESSAGE_H
