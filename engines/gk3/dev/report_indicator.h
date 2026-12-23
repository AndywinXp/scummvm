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

#ifndef GK3_DEV_REPORT_INDICATOR_H
#define GK3_DEV_REPORT_INDICATOR_H

#include "common/scummsys.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;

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

private:
	friend class ReportMgr;

	Font *_font1;
	Font *_font2;
	Font *_currentFont;
	uint32 _nextTime;
	int32 _currentCount;
	int32 _totalCount;
};

} // End of namespace Gk3

#endif // GK3_DEV_REPORT_INDICATOR_H
