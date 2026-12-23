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

#ifndef GK3_INTERFACE_CAPTION_H
#define GK3_INTERFACE_CAPTION_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/point.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Timer;

class Caption : public Control, public GNotifyTarget {
public:
	enum {
		kMaxLines = 20
	};

	Caption(const Point *lowerLeft, int width, const char *text, Font *font);
	explicit Caption(int dynamicCtor);
	~Caption() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void layoutText();
	void setLowerLeft(const Point *lowerLeft);
	void startTimer(int duration, int useTime);

	uint32 getCaptionHandle() const { return _handle; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Caption *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static Caption *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	uint32 _handle;
	Common::String _text;
	Font *_font;
	int32 _numLines;
	int32 _breakOffsets[kMaxLines];
	int32 _xOffsets[kMaxLines];
	int32 _yOffset;
	int32 _width;
	Point _lowerLeft;
	Timer *_timer;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CAPTION_H
