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

#ifndef GK3_SIDNEY_SIDNEY_BUTTONS_H
#define GK3_SIDNEY_SIDNEY_BUTTONS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/buttons.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;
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
	static void operator delete(void *block);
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

struct SidneyButtonSpec {
	SidneyButtonSpec();

	bool persist(Persist *persist, const char *name);

	Point origin;
	Common::String text;
	Common::String font;
	Common::String fontOn;
	Common::String sideSprite;
	Common::String middleSprite;
	Common::String sideSpriteOn;
	Common::String middleSpriteOn;
	Common::String clickSound;
	Common::String cursor;
	int32 width;
	int shortcutKey;
	bool center;
	bool enabled;
	bool visible;
	int commandId;
};

class SidneyStickyButton : public SidneyButton {
public:
	SidneyStickyButton();
	explicit SidneyStickyButton(int dynamicCtor);
	~SidneyStickyButton() override;

	void enable() override;
	int onLeftUp(const Point *point) override;
	void updateSprite() override;
	void invalidate() override;

	void clearActive();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyStickyButton *object, Persist *persist, int version);
	static SidneyStickyButton *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool _active;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_BUTTONS_H
