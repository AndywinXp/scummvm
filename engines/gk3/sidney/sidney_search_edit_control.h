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

#ifndef GK3_SIDNEY_SIDNEY_SEARCH_EDIT_CONTROL_H
#define GK3_SIDNEY_SIDNEY_SEARCH_EDIT_CONTROL_H

#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/single_line_edit_box.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SearchWindow;
class SidneySearchScreen;

class SidneySearchEditControl : public SingleLineEditBox, public GNotifyTarget {
public:
	SidneySearchEditControl();
	explicit SidneySearchEditControl(int dynamicCtor);
	~SidneySearchEditControl() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	void onReturnKey() override;

	void loadSearchTable();
	void moveByFontSlack(int32 deltaY);
	void setParents(SidneySearchScreen *screen, SearchWindow *window);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySearchEditControl *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneySearchEditControl *createInstance();
	static ClassInfo *initClassInfo();

private:
	AppearanceUtil _appearance;
	Common::StableMap<Common::String, Common::String, StringLessNoCase> _searchTable;
	SearchWindow *_windowParent;
	SidneySearchScreen *_screenParent;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_SEARCH_EDIT_CONTROL_H
