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

#ifndef GK3_INTERFACE_SCROLL_CONTROLS_H
#define GK3_INTERFACE_SCROLL_CONTROLS_H

#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class BackgroundControl;
class ClassInfo;
class Persist;
class ScrollBar;

class ScrollTarget {
public:
	ScrollTarget();
	explicit ScrollTarget(int dynamicCtor);
	virtual ~ScrollTarget();

	virtual void onScroll(int position) = 0;

	static ClassInfo *initClassInfo();
};

class ScrollThumb : public SpriteControl, public GNotifyTarget {
public:
	ScrollThumb(int32 minimumY, int32 maximumY);
	explicit ScrollThumb(int dynamicCtor);
	~ScrollThumb() override;

	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;

	void setScrollBar(ScrollBar *scrollBar);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ScrollThumb *object, Persist *persist, int version);
	static ScrollThumb *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class ScrollBar;

	ScrollBar *_scrollBar;
	int32 _minY;
	int32 _maxY;
	int32 _slideRange;
	Point _offset;
};

class ScrollBarSkin {
public:
	Point position;
	Point size;
	Point buttonSize;
	const char *upButtonSprites[4] = {};
	const char *downButtonSprites[4] = {};
	uint32 thumbColor = 0;
	const char *backgroundSprite = nullptr;
	int32 maxPosition = 0;
	int32 viewArea = 0;
};

class ScrollBar : public ParentControl, public GNotifyTarget {
public:
	ScrollBar(const ScrollBarSkin *skin, ScrollTarget *parent);
	explicit ScrollBar(int dynamicCtor);
	~ScrollBar() override;

	int onLeftClick(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;
	void moveTo(const Point *position) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;

	void setMaxPosition(int32 maxPosition);
	void setHoldDelays(uint32 initDelay, uint32 delay) {
		_upButton.setInitDelay(initDelay);
		_upButton.setDelay(delay);
		_downButton.setInitDelay(initDelay);
		_downButton.setDelay(delay);
	}

	void setViewArea(int32 viewArea);
	void setArrowScrollByValue(int32 value);
	void reset(int32 viewArea);
	int32 getThumbPosition();
	void setThumbPosition(int32 position, bool moveThumb);
	void rebuildThumbSprite(const Point *size);
	void scrollBy(int32 delta);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ScrollBar *object, Persist *persist, int version);
	static ScrollBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class InventoryLayer;
	friend class ListBox;
	friend class LoadSaveLayer;
	friend class ScrollThumb;

	ScrollTarget *_parent;
	ScrollThumb *_thumb;
	int32 _maxPosition;
	int32 _thumbPosition;
	int32 _viewArea;
	GAutoSprite _thumbSprite;
	Point _sliderOrigin;
	int32 _sliderRange;
	int32 _arrowScrollByValue;
	Point _buttonSize;
	BackgroundControl *_back;
	HoldButton _upButton;
	HoldButton _downButton;
	uint32 _thumbColor;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_SCROLL_CONTROLS_H
