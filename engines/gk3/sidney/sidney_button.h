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

#ifndef GK3_SIDNEY_SIDNEY_BUTTON_H
#define GK3_SIDNEY_SIDNEY_BUTTON_H

#include "common/str.h"

#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/button.h"

namespace Gk3 {

class Font;
class SidneyMenu;

struct SidneyButtonSpec;

class SidneyButton : public Button {
public:
	SidneyButton();
	explicit SidneyButton(int dynamicCtor);
	~SidneyButton() override;

	void releaseResources() override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	void updateSprite() override;
	void draw(int surface, const RectList *clip) override;

	void init(const SidneyButtonSpec *spec, GNotifyTarget *target);
	void createSprites(bool applyToButton);
	void renderSprite(GAutoSprite *sprite, int state);
	Point *measure(Point *size);
	void setMenu(SidneyMenu *menu);
	void click(bool animate);

	int32 getWidth() const { return _width; }
	int32 getHeight() const { return _height; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyButton *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyButton *createInstance();
	static ClassInfo *initClassInfo();

protected:
	int _sideSprite;
	int _middleSprite;
	int _sideSpriteOn;
	int _middleSpriteOn;
	GAutoSprite _localSpriteOn;
	GAutoSprite _localSpriteOff;
	GAutoSprite _localSpriteDisabled;
	SidneyMenu *_menu;
	int32 _width;
	int32 _height;
	int32 _textWidth;
	bool _center;
	Common::String _text;
	Font *_font;
	Font *_fontOn;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_BUTTON_H
