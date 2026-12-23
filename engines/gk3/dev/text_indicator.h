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

#ifndef GK3_DEV_TEXT_INDICATOR_H
#define GK3_DEV_TEXT_INDICATOR_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/dev/dev_indicator.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Gizmo;
class Persist;

class TextIndicator : public DevIndicator {
public:
	enum ShowMode {
		kShowMinimum = 4,
		kShowNormal = 5,
		kShowFull = 6
	};

	static const int32 kDefaultMoveResizeOptions = 0x24;

	explicit TextIndicator(Gizmo *gizmo);
	explicit TextIndicator(int dynamicCtor);
	~TextIndicator() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	void onGizmoChanged(Subject *gizmo) override;
	Menu *buildMenu(MenuSpec *spec) override;

	void setFont(Font *font);
	void updateText();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextIndicator *object, Persist *persist, int version);
	static TextIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int32 _showMode;
	Gizmo *_gizmo;
	Font *_font;
	Common::String _text;
};

} // End of namespace Gk3

#endif // GK3_DEV_TEXT_INDICATOR_H
