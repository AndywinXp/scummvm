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

#ifndef GK3_INTERFACE_TEXT_BOX_H
#define GK3_INTERFACE_TEXT_BOX_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;

class TextBox : public Control {
public:
	TextBox();
	explicit TextBox(int dynamicCtor);
	~TextBox() override;

	void draw(int surface, const RectList *clip) override;

	void setup(const char *text, const Rect *rect, Font *font);
	void setText(const char *text);
	void wrapText();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextBox *object, Persist *persist, int version);
	static TextBox *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	friend class ArcadiaYesNoBox;
	friend class EMailText;
	friend class LanguageChooser;
	friend class SidneyMessageBox;
	friend class SidneyWindow;
	friend class SolomonLayout;
	friend class TranslateWindow;
	friend class ZoomWindow;

	Font *_font;
	Common::String _textData;
	bool _center;
	int32 _numLines;
	Common::Array<int32> _breakOffsets;
	Common::Array<int32> _xOffsets;
	int32 _yOffset;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_TEXT_BOX_H
