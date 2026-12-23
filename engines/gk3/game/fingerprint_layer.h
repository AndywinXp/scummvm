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

#ifndef GK3_GAME_FINGERPRINT_LAYER_H
#define GK3_GAME_FINGERPRINT_LAYER_H

#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/interface/button.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class HideCursor;
class Notify;
class Persist;

class FingerprintLayer : public Layer, public GNotifyTarget {
public:
	FingerprintLayer();
	explicit FingerprintLayer(int dynamicCtor);
	~FingerprintLayer() override;

	void onNotifyTarget(int code) override;
	void onLayerOpening(Layer *layer, Layer *other) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	int onKeyDown(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;

	void showItem(const char *itemNoun);

	static int findItemIndex(int noun);
	static bool playDialogue(const char *dialogueId, Notify *notify, int lineNo);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FingerprintLayer *object, Persist *persist, int version);
	static FingerprintLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	void recalcLayout();
	void pickUpPrintWithTape(const Point *point);
	void setState(int state);
	void dustWithBrush(const Point *point);
	void storeLiftedPrint();

	Point _cursorLocation;
	Point _origin;
	SpriteControl _cursorSprite;
	SpriteControl _baseSprite;
	SpriteControl _restingBrushSprite;
	SpriteControl _printSprites[7];
	SpriteControl _itemSprite;
	Button _exitButton;
	ColorControl _borders[4];
	int _printState;
	int _printItem;
	bool _printUncovered;
	bool _alreadyWarned;
	int _numPrints;
	int _whichPrint;
	int _noPrintCounter;
	BlitFx _blitFx[7];
	Rect _brushRect;
	Rect _tapeRect;
	Rect _powderRect;
	Rect _cardRect;
	Rect _interfaceRect;
	HideCursor *_hideCursor;
};

} // End of namespace Gk3

#endif // GK3_GAME_FINGERPRINT_LAYER_H
