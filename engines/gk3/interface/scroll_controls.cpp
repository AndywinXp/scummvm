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

#include "common/keyboard.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const uint32 kScrollBarThumbOuterColor = 0x201E5C;
static const uint32 kScrollBarThumbInnerColor = 0x017FB5;
static const uint32 kScrollBarDefaultThumbColor = 0x0F4C7F;
static const uint32 kScrollBarButtonShortcutKey = 0x28;

ScrollTarget::ScrollTarget() {
	ClassInfo::registerObject("ScrollTarget", this);
}

ScrollTarget::ScrollTarget(int dynamicCtor) {
	ClassInfo::registerObject("ScrollTarget", this);
}

ScrollTarget::~ScrollTarget() {
	ClassInfo::unregisterObject("ScrollTarget", this);
}

ClassInfo *ScrollTarget::initClassInfo() {
	return new ClassInfo("ScrollTarget", 1, 4, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

ScrollThumb::ScrollThumb(int32 minimumY, int32 maximumY) : SpriteControl(), GNotifyTarget(), _scrollBar(nullptr), _minY(minimumY), _maxY(maximumY), _slideRange(maximumY - minimumY), _offset(0, 0) {
	ClassInfo::registerObject("ScrollThumb", this);
}

ScrollThumb::ScrollThumb(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _scrollBar(nullptr), _minY(0), _maxY(0), _slideRange(0), _offset(0, 0) {
	ClassInfo::registerObject("ScrollThumb", this);
}

ScrollThumb::~ScrollThumb() {
	ClassInfo::unregisterObject("ScrollThumb", this);
}

ClassInfo *ScrollThumb::initClassInfo() {
	static const char *const parents[] = {"SpriteControl", "GNotifyTarget"};

	return new ClassInfo("ScrollThumb", 1, 108, 499, reinterpret_cast<CreateInstanceFunction>(&ScrollThumb::createInstance), reinterpret_cast<PersistCallbackFunction>(&ScrollThumb::serializeFieldsCallback), nullptr, 2, parents);
}

void *ScrollThumb::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ScrollThumb", kInstanceKindHeap);
}

void ScrollThumb::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ScrollThumb *ScrollThumb::createInstance() {
	return new ScrollThumb(0);
}

void ScrollThumb::serializeFieldsCallback(ScrollThumb *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScrollThumb::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	Persist::persistValue(persist, "minY", &_minY, &defaultZero);
	Persist::persistValue(persist, "maxY", &_maxY, &defaultZero);
	Persist::persistValue(persist, "slideRange", &_slideRange, &defaultZero);
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
}

void ScrollThumb::setScrollBar(ScrollBar *scrollBar) {
	_scrollBar = scrollBar;
}

void ScrollThumb::onNotifyTarget(int code) {
}

int ScrollThumb::onDragBegin(const Point *point, const Point *delta, int buttons) {
	_offset.x = _rect.left;
	_offset.y = _rect.top;
	_offset.x -= point->x;
	_offset.y -= point->y;
	g_engine->getInterfaceMgr()->setMouseCapture(this);
	return 1;
}

int ScrollThumb::onDrag(const Point *point, const Point *delta, int buttons) {
	int32 y = point->y + _offset.y;
	if (y > _maxY)
		y = _maxY;

	if (y < _minY)
		y = _minY;

	int32 position = 0;

	if (_slideRange == 0)
		warning("ScrollThumb::onDrag(): the slide range is zero");
	else
		position = (int32)(int64)((double)(y - _minY) * (double)_scrollBar->_maxPosition / (double)_slideRange);

	Point target(_rect.left, y);
	moveTo(&target);
	_scrollBar->setThumbPosition(position, false);
	return 1;
}

int ScrollThumb::onDragEnd(const Point *point, int buttons) {
	int32 position = _scrollBar->getThumbPosition();

	_scrollBar->setThumbPosition(position, true);
	g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);
	return 1;
}

ScrollBar::ScrollBar(const ScrollBarSkin *skin, ScrollTarget *parent) : ParentControl(), GNotifyTarget(), _parent(parent), _thumb(nullptr), _maxPosition(0), _thumbPosition(0), _viewArea(0), _sliderOrigin(0, 0), _sliderRange(0), _arrowScrollByValue(0), _buttonSize(0, 0), _back(nullptr), _upButton(), _downButton(), _thumbColor(0) {
	ClassInfo::registerObject("ScrollBar", this);

	_maxPosition = skin->maxPosition;
	_viewArea = skin->viewArea;
	if (!_viewArea)
		_viewArea = 1;

	_arrowScrollByValue = 1;

	Point position(skin->position.x, skin->position.y);

	setPosition(&position);

	Point size(skin->size.x, skin->size.y);

	setSize(&size);
	_buttonSize.x = skin->buttonSize.x;
	_buttonSize.y = skin->buttonSize.y;

	ButtonSpec upSpec(skin->position.x, skin->position.y, skin->upButtonSprites[0], skin->upButtonSprites[1], skin->upButtonSprites[2], skin->upButtonSprites[3], nullptr, nullptr, kScrollBarButtonShortcutKey, true, true, 0);

	_upButton.initFromSpecNames(&upSpec, this);
	addChildFirst(&_upButton, true);

	ButtonSpec downSpec(skin->position.x, skin->size.y - _buttonSize.y + skin->position.y, skin->downButtonSprites[0], skin->downButtonSprites[1], skin->downButtonSprites[2], skin->downButtonSprites[3], nullptr, nullptr, kScrollBarButtonShortcutKey, true, true, 1);

	_downButton.initFromSpecNames(&downSpec, this);
	addChildFirst(&_downButton, true);

	_sliderOrigin.x = skin->position.x;
	_sliderOrigin.y = skin->position.y;
	_sliderOrigin.y += _buttonSize.y;

	int32 track = skin->size.y - 2 * _buttonSize.y;
	Point thumbSize(skin->size.x - 1, 0);
	uint32 total = (uint32)(_maxPosition + _viewArea);
	if (total == 0) {
		warning("ScrollBar::ScrollBar(): the view area and the maximum position add up to zero");
		thumbSize.y = 0;
	} else {
		thumbSize.y = (int32)((uint32)(track * _viewArea) / total);
	}

	if (thumbSize.y < _buttonSize.y)
		thumbSize.y = _buttonSize.y;

	uint32 color = skin->thumbColor;
	if (!color)
		color = kScrollBarDefaultThumbColor;

	_thumbColor = color;
	_sliderRange = track - thumbSize.y;
	_thumb = new ScrollThumb(_sliderOrigin.y, _sliderRange + _sliderOrigin.y);
	_thumb->setScrollBar(this);
	rebuildThumbSprite(&thumbSize);
	_thumb->setVisible(true);
	addChildFirst(_thumb, true);

	if (!_maxPosition) {
		_upButton.setActive(false);
		_downButton.setActive(false);
		_thumb->hide();
	}

	_back = new BackgroundControl(&_rect);

	if (skin->backgroundSprite) {
		Point origin(0, 0);

		_back->setBackground(g_engine->getSprite(skin->backgroundSprite, 0, 0), &origin, 0, 1, 0x7FFFFFFF);
	}

	_back->setVisible(true);
	addChildLast(_back, true);
}

ScrollBar::ScrollBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _parent(nullptr), _thumb(nullptr), _maxPosition(0), _thumbPosition(0), _viewArea(0), _sliderOrigin(0, 0), _sliderRange(0), _arrowScrollByValue(0), _buttonSize(0, 0), _back(nullptr), _upButton(dynamicCtor), _downButton(dynamicCtor), _thumbColor(0) {
	ClassInfo::registerObject("ScrollBar", this);
}

ScrollBar::~ScrollBar() {
	ClassInfo::unregisterObject("ScrollBar", this);

	delete _back;
	_thumbSprite.release();
	delete _thumb;
}

ClassInfo *ScrollBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("ScrollBar", 4, 608, 500, reinterpret_cast<CreateInstanceFunction>(&ScrollBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&ScrollBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *ScrollBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ScrollBar", kInstanceKindHeap);
}

void ScrollBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ScrollBar *ScrollBar::createInstance() {
	return new ScrollBar(0);
}

void ScrollBar::serializeFieldsCallback(ScrollBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScrollBar::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->persistInstanceReference("mParent", (void **)&_parent, ClassInfo::findByName("ScrollTarget"));
	persist->persistInstanceReference("mThumb", (void **)&_thumb, ClassInfo::findByName("ScrollThumb"));
	Persist::persistInt(persist, "mMaxPosition", &_maxPosition, &defaultZero);
	Persist::persistCurrentIndex(persist, "mThumbPosition", &_thumbPosition);
	Persist::persistCurrentIndex(persist, "mViewArea", &_viewArea);
	_thumbSprite.persist(persist, "mThumbSprite");
	Persist::persistPointWithDefault(persist, "mSliderOrigin", &_sliderOrigin.x);
	Persist::persistValue(persist, "mSliderRange", &_sliderRange);
	Persist::persistValue(persist, "mArrowScrollByValue", &_arrowScrollByValue);
	Persist::persistPointWithDefault(persist, "mBtnSize", &_buttonSize.x);
	persist->persistInstanceReference("mpBack", (void **)&_back, ClassInfo::findByName("BackgroundControl"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "HoldButton", "ScrollBar");
		persist->comment("member: type=%s, owner type=%s", "HoldButton", "ScrollBar");
	}

	Persist::persistHexValue(persist, "mThumbColor", &_thumbColor, &defaultZeroUnsigned);

	if (!persist->isSaving()) {
		rebuildThumbSprite(_thumbSprite.getSize());

		if (!g_engine->isChineseBuild()) {
			double offset = 0.0;

			if (_maxPosition != 0)
				offset = (double)_sliderRange * (double)_thumbPosition / (double)_maxPosition;

			Point position(_sliderOrigin.x, _sliderOrigin.y + (int32)(int64)offset);

			_thumb->moveTo(&position);
		}
	}
}

void ScrollBar::setMaxPosition(int32 maxPosition) {
	if (maxPosition) {
		if (!_maxPosition) {
			if (!_thumb->isVisible())
				_thumb->setVisible(true);

			_upButton.setActive(true);
			_downButton.setActive(true);
		}
	} else if (_maxPosition) {
		if (_thumb->isVisible())
			_thumb->hide();

		_upButton.setActive(false);
		_downButton.setActive(false);
	}

	if (maxPosition != _maxPosition) {
		int32 track = _rect.bottom - _rect.top - 2 * _buttonSize.y;
		int32 width = _rect.right - _rect.left;
		int32 height = 0;
		uint32 total = (uint32)(_viewArea + maxPosition);
		if (total == 0)
			warning("ScrollBar::setMaxPosition(): the view area and the maximum position add up to zero");
		else
			height = (int32)((uint32)(track * _viewArea) / total);

		if (height < _buttonSize.y)
			height = _buttonSize.y;

		_thumbSprite.create("ScrollBar", width, height, 0);

		Rect rect(0, 0, width, height);

		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbOuterColor, nullptr, 1.0f);
		rect.bottom -= 2;
		rect.right -= 2;
		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbInnerColor, &rect, 1.0f);
		rect.top += 2;
		rect.left += 2;
		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), _thumbColor, &rect, 1.0f);
		_sliderRange = track - height;
		_maxPosition = maxPosition;

		Point thumbPosition(_thumb->getRect().left, _thumb->getRect().top);

		_thumb->setSprite(&thumbPosition, _thumbSprite.getHandle());
		_thumb->_minY = _sliderOrigin.y;
		_thumb->_maxY = _sliderRange + _sliderOrigin.y;
		_thumb->_slideRange = _thumb->_maxY - _thumb->_minY;
	}
}

void ScrollBar::setViewArea(int32 viewArea) {
	int32 newViewArea = viewArea;
	if (!newViewArea)
		newViewArea = 1;

	if (newViewArea != _viewArea) {
		uint32 total = (uint32)(_viewArea + _maxPosition);
		int32 track = _rect.bottom - _rect.top - 2 * _buttonSize.y;
		int32 width = _rect.right - _rect.left;
		int32 height = 0;

		if (total == 0)
			warning("ScrollBar::setViewArea(): the view area and the maximum position add up to zero");
		else
			height = (int32)((uint32)(track * _viewArea) / total);

		if (height < _buttonSize.y)
			height = _buttonSize.y;

		_thumbSprite.create("ScrollBar", width, height, 0);

		Rect rect(0, 0, width, height);

		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbOuterColor, nullptr, 1.0f);
		rect.bottom -= 2;
		rect.right -= 2;
		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbInnerColor, &rect, 1.0f);
		rect.top += 2;
		rect.left += 2;
		g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), _thumbColor, &rect, 1.0f);
		_sliderRange = track - height;

		Point thumbPosition(_thumb->getRect().left, _thumb->getRect().top);

		_thumb->setSprite(&thumbPosition, _thumbSprite.getHandle());
		_thumb->_minY = _sliderOrigin.y;
		_thumb->_maxY = _sliderRange + _sliderOrigin.y;
		_thumb->_slideRange = _thumb->_maxY - _thumb->_minY;
		_viewArea = newViewArea;
	}
}

void ScrollBar::setArrowScrollByValue(int32 value) {
	_arrowScrollByValue = value;
}

void ScrollBar::reset(int32 viewArea) {
	setThumbPosition(0, true);
	setMaxPosition(0);
	setViewArea(viewArea);
}

int ScrollBar::onLeftClick(const Point *point, int buttons) {
	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	if (getControlAt(point) == _back) {
		if (point->y >= _thumb->getRect().top)
			scrollBy(_viewArea);
		else
			scrollBy(-_viewArea);

		return 1;
	}

	return 0;
}

void ScrollBar::onNotifyTarget(int code) {
	if (code == 0)
		scrollBy(-_arrowScrollByValue);
	else if (code == 1)
		scrollBy(_arrowScrollByValue);
}

void ScrollBar::moveTo(const Point *position) {
	_sliderOrigin.x += position->x - _rect.left;
	_sliderOrigin.y += position->y - _rect.top;
	_thumb->_maxY = _sliderOrigin.y + _sliderRange;
	_thumb->_minY = _sliderOrigin.y;
	_thumb->_slideRange = _thumb->_maxY - _thumb->_minY;
	ParentControl::moveTo(position);
}

int32 ScrollBar::getThumbPosition() {
	return _thumbPosition;
}

void ScrollBar::setThumbPosition(int32 position, bool moveThumb) {
	if (_thumbPosition != position) {
		_thumbPosition = position;

		if (_parent)
			_parent->onScroll(position);
	}

	if (moveThumb) {
		double offset = 0.0;

		if (_maxPosition != 0)
			offset = (double)_sliderRange * (double)_thumbPosition / (double)_maxPosition;

		Point thumbPosition(_sliderOrigin.x, _sliderOrigin.y + (int32)(int64)offset);

		_thumb->moveTo(&thumbPosition);
	}
}

int ScrollBar::pollKeys() {
	return 0;
}

int ScrollBar::onKeyDown(int key, int modifiers) {
	if (g_engine->getButtonAndModifierState(0) & 0x38)
		return 0;

	int32 amount = 0;

	switch (key) {
	case Common::KEYCODE_PAGEUP:
		amount = -_viewArea;
		break;
	case Common::KEYCODE_PAGEDOWN:
		amount = _viewArea;
		break;
	case Common::KEYCODE_END:
		amount = _maxPosition;
		break;
	case Common::KEYCODE_HOME:
		amount = -_maxPosition;
		break;
	case Common::KEYCODE_UP:
		amount = -_arrowScrollByValue;
		break;
	case Common::KEYCODE_DOWN:
		amount = _arrowScrollByValue;
		break;
	default:
		return 0;
	}

	if (amount)
		scrollBy(amount);

	return 1;
}

void ScrollBar::rebuildThumbSprite(const Point *size) {
	_thumbSprite.create("ScrollBar", size->x, size->y, 0);

	Rect rect(0, 0, size->x, size->y);

	g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbOuterColor, nullptr, 1.0f);
	rect.bottom -= 2;
	rect.right += 2;
	g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), kScrollBarThumbInnerColor, &rect, 1.0f);
	rect.top += 2;
	rect.left += 2;
	g_engine->fillSpriteRectFactor(_thumbSprite.getHandle(), _thumbColor, &rect, 1.0f);
	_thumb->setSprite(&_sliderOrigin, _thumbSprite.getHandle());
}

void ScrollBar::scrollBy(int32 delta) {
	int32 adjusted = delta;
	int32 position = getThumbPosition();
	bool isZero = delta == 0;
	bool isNotPositive = delta <= 0;

	if (delta < 0) {
		if (-delta > position)
			adjusted = -position;

		isZero = adjusted == 0;
		isNotPositive = adjusted <= 0;
	}

	if (!isNotPositive) {
		uint32 maxPosition = (uint32)_maxPosition;
		if ((uint32)(position + adjusted) > maxPosition)
			adjusted = (int32)(maxPosition - (uint32)position);

		isZero = adjusted == 0;
	}

	if (!isZero)
		setThumbPosition(adjusted + position, true);
}

} // End of namespace Gk3
