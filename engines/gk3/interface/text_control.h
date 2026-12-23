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

#ifndef GK3_INTERFACE_TEXT_CONTROL_H
#define GK3_INTERFACE_TEXT_CONTROL_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class Font;

class TextControl : public Control {
public:
	TextControl();
	explicit TextControl(int dynamicCtor);
	~TextControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;
	void hide() override;

	void setText(const char *text);
	int32 getFittingLength(const char *text, int32 length);
	void setFont(Font *font);
	void setFontByName(const char *name);
	void setCentered(bool center, int method);
	void setBlink(bool blink, uint32 rate);
	void stopBlinkAndHide();

	const Common::String &getText() const { return _text; }
	Font *getFont() const { return _font; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextControl *object, Persist *persist, int version);
	static TextControl *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

protected:
	Common::String _text;
	int32 _borderWidth;
	Font *_font;
	bool _center;
	int _centerMethod;
	bool _blink;
	bool _blinkOn;
	uint32 _blinkStartTime;
	uint32 _blinkRate;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_TEXT_CONTROL_H
