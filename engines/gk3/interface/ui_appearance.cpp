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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/sprite.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/interface/control.h"
#include "gk3/interface/specs.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AlphaFader::AlphaFader() : _control(nullptr), _useSystemTime(false), _maxOpacity(1.0f), _minOpacity(0.0f), _hideTime(1000), _showTime(500), _state(3), _startTime(0) {
	ClassInfo::registerObject("AlphaFader", this);
}

AlphaFader::AlphaFader(int dynamicCtor) : _control(nullptr), _useSystemTime(false), _maxOpacity(1.0f), _minOpacity(0.0f), _hideTime(0), _showTime(0), _state(0), _startTime(0) {
	ClassInfo::registerObject("AlphaFader", this);
}

AlphaFader::~AlphaFader() {
	ClassInfo::unregisterObject("AlphaFader", this);
}

ClassInfo *AlphaFader::initClassInfo() {
	return new ClassInfo("AlphaFader", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&AlphaFader::createInstance), reinterpret_cast<PersistCallbackFunction>(&AlphaFader::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *AlphaFader::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AlphaFader", kInstanceKindHeap);
}

void AlphaFader::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AlphaFader *AlphaFader::createInstance() {
	return new AlphaFader(0);
}

void AlphaFader::serializeFieldsCallback(AlphaFader *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AlphaFader::serializeFields(Persist *persist, int version) {
	const float defaultMinOpacity = 0.0f;
	const uint32 defaultZero = 0;
	const BlitFx defaultBlitFx;

	persist->persistInstanceReference("mControl", (void **)&_control, ClassInfo::findByName("Control"));
	Persist::persistBool(persist, "mUseSystemTime", &_useSystemTime);
	Persist::persistValue(persist, "mMaxOpacity", &_maxOpacity);
	Persist::persistValue(persist, "mMinOpacity", &_minOpacity, &defaultMinOpacity);
	Persist::persistValue(persist, "mHideTime", &_hideTime, &defaultZero);
	Persist::persistValue(persist, "mShowTime", &_showTime, &defaultZero);
	Persist::persistHexValue(persist, "mState", &_state, &defaultZero);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistValue(persist, "mStartTime", &_startTime, &defaultZero);
}

void AlphaFader::setControl(Control *control) {
	_control = control;
	_state = control->isVisible() ? 3 : 0;
}

void AlphaFader::setParams(const BlitFx *blitFx, int32 hideTime, int32 showTime) {
	finish();
	_blitFx = *blitFx;
	_blitFx.function = 1;
	_maxOpacity = _blitFx.srcOpacity;
	_minOpacity = _blitFx.dstOpacity;
	_hideTime = hideTime;
	_showTime = showTime;
}

void AlphaFader::update(uint32 now) {
	if (_state != 1 && _state != 2)
		return;

	double ratio;

	if (_state == 2) {
		if (now > _showTime + _startTime) {
			finish();
			return;
		}

		ratio = (double)(now - _startTime) / (double)(int32)_showTime;
	} else {
		if (now > _hideTime + _startTime) {
			finish();
			return;
		}

		ratio = 1.0 - (double)(now - _startTime) / (double)(int32)_hideTime;
	}

	setOpacity((float)(ratio * _maxOpacity));
}

void AlphaFader::show(bool immediate) {
	if (immediate) {
		_state = 3;

		if (!_control->isVisible())
			_control->setVisible(true);

		return;
	}

	uint32 now = _useSystemTime ? g_engine->getSystemTime() : g_engine->getLayerTime();

	if (_state != 0) {
		if (_state != 1)
			return;

		if (now > _startTime)
			now -= (uint32)(int64)((1.0 - (double)(now - _startTime) / (double)(int32)_hideTime) * (double)(int32)_showTime);
	}

	if (!_control->isVisible())
		_control->setVisible(true);

	_state = 2;
	_startTime = now;
	update(now);
}

void AlphaFader::hide(bool immediate) {
	if (!immediate) {
		uint32 now = _useSystemTime ? g_engine->getSystemTime() : g_engine->getLayerTime();

		if (_state == 2) {
			if (now > _startTime)
				now -= (uint32)(int64)((1.0 - (double)(now - _startTime) / (double)(int32)_showTime) * (double)(int32)_hideTime);
		} else if (_state != 3) {
			return;
		}

		_state = 1;
		_startTime = now;
		update(now);
		return;
	}

	_state = 0;

	if (_control->isVisible())
		_control->hide();
}

void AlphaFader::finish() {
	if (_state == 1) {
		setOpacity(0.0f);

		if (_control->isVisible())
			_control->hide();

		_state = 0;
	} else if (_state == 2) {
		setOpacity(_maxOpacity);
		_state = 3;
	}
}

void AlphaFader::setOpacity(float opacity) {
	double clamped = opacity;

	if (opacity >= 0.0f) {
		if (clamped > _maxOpacity)
			clamped = _maxOpacity;
	} else {
		clamped = 0.0;
	}

	_blitFx.srcOpacity = (float)clamped;

	if (_blitFx.alphaChannel == 0)
		_blitFx.dstOpacity = (float)(1.0 - clamped / _maxOpacity * _minOpacity);
	else
		_blitFx.dstOpacity = _minOpacity;

	_control->invalidate();
}

AppearanceUtil::AppearanceUtil() : _control(nullptr), _tileBackground(0), _colorBackground(0), _opacity(1.0f) {
	ClassInfo::registerObject("AppearanceUtil", this);

	_upperLeftCorner = g_engine->getSprite("s_box_corner_tl", 0, 0);
	_lowerRightCorner = g_engine->getSprite("s_box_corner_br", 0, 0);
	_lowerLeftCorner = g_engine->getSprite("s_box_corner_bl", 0, 0);
	_upperRightCorner = g_engine->getSprite("s_box_corner_tr", 0, 0);
	_verticalBorder = g_engine->getSprite("s_box_side", 0, 0);
	_horizontalBorder = g_engine->getSprite("s_box_top", 0, 0);
}

AppearanceUtil::AppearanceUtil(int dynamicCtor) : _control(nullptr), _upperLeftCorner(0), _lowerRightCorner(0), _lowerLeftCorner(0), _upperRightCorner(0), _verticalBorder(0), _horizontalBorder(0), _tileBackground(0), _colorBackground(0), _opacity(0.0f) {
	ClassInfo::registerObject("AppearanceUtil", this);
}

AppearanceUtil::~AppearanceUtil() {
	ClassInfo::unregisterObject("AppearanceUtil", this);

	_cachedSurface.release();
}

ClassInfo *AppearanceUtil::initClassInfo() {
	return new ClassInfo("AppearanceUtil", 3, 48, 500, reinterpret_cast<CreateInstanceFunction>(&AppearanceUtil::createInstance), reinterpret_cast<PersistCallbackFunction>(&AppearanceUtil::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *AppearanceUtil::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AppearanceUtil", kInstanceKindHeap);
}

void AppearanceUtil::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AppearanceUtil *AppearanceUtil::createInstance() {
	return new AppearanceUtil(0);
}

void AppearanceUtil::serializeFieldsCallback(AppearanceUtil *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AppearanceUtil::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const uint32 defaultZero = 0;
	const float defaultZeroFloat = 0.0f;

	persist->persistInstanceReference("mControl", (void **)&_control, ClassInfo::findByName("Control"));
	persist->persistSpriteHandle("mULCorner", &_upperLeftCorner, &defaultSpriteHandle);
	persist->persistSpriteHandle("mLRCorner", &_lowerRightCorner, &defaultSpriteHandle);
	persist->persistSpriteHandle("mLLCorner", &_lowerLeftCorner, &defaultSpriteHandle);
	persist->persistSpriteHandle("mURCorner", &_upperRightCorner, &defaultSpriteHandle);
	persist->persistSpriteHandle("mVerticalBorder", &_verticalBorder, &defaultSpriteHandle);
	persist->persistSpriteHandle("mHorizontalBorder", &_horizontalBorder, &defaultSpriteHandle);
	persist->persistSpriteHandle("mTileBackground", &_tileBackground, &defaultSpriteHandle);
	Persist::persistHexValue(persist, "mColorBackground", &_colorBackground, &defaultZero);
	Persist::persistValue(persist, "mOpacity", &_opacity, &defaultZeroFloat);
}

void AppearanceUtil::setControl(Control *control) {
	_control = control;
}

void AppearanceUtil::setBorderSprites(const char *upperLeft, const char *lowerRight, const char *lowerLeft, const char *upperRight, const char *vertical, const char *horizontal) {
	_upperLeftCorner = g_engine->getSprite(upperLeft, 0, 0);
	g_engine->setSpriteTransparent(_upperLeftCorner, 1);
	_lowerRightCorner = g_engine->getSprite(lowerRight, 0, 0);
	g_engine->setSpriteTransparent(_lowerRightCorner, 1);
	_lowerLeftCorner = g_engine->getSprite(lowerLeft, 0, 0);
	g_engine->setSpriteTransparent(_lowerLeftCorner, 1);
	_upperRightCorner = g_engine->getSprite(upperRight, 0, 0);
	g_engine->setSpriteTransparent(_upperRightCorner, 1);
	_verticalBorder = g_engine->getSprite(vertical, 0, 0);
	_horizontalBorder = g_engine->getSprite(horizontal, 0, 0);
}

void AppearanceUtil::setBackground(uint32 color, float opacity) {
	_colorBackground = color;
	_opacity = opacity;
	_tileBackground = 0;
}

void AppearanceUtil::renderBox() {
	int32 width = _control->getRect().right - _control->getRect().left;
	int32 height = _control->getRect().bottom - _control->getRect().top;

	_cachedSurface.create("AppearanceUtil", width, height, 0);

	int surface = _cachedSurface.getHandle();

	g_engine->getSpriteObject(surface)->setVisible(false);

	if (_tileBackground) {
		const Point *tileSize = g_engine->getSpriteSize(_tileBackground);
		int32 tileWidth = tileSize->x;
		int32 tileHeight = tileSize->y;
		if (tileWidth == 0 || tileHeight == 0) {
			warning("AppearanceUtil::renderBox(): the tile sprite has no size");
		} else {
			int32 columns = width / tileWidth;

			if (width % tileWidth)
				columns++;

			int32 rows = height / tileHeight;

			if (height % tileHeight)
				rows++;

			Point position(0, 0);

			for (int32 row = 0; row < rows; row++) {
				for (int32 column = 0; column < columns; column++) {
					g_engine->blitSprite(surface, _tileBackground, &position, nullptr, nullptr);
					position.x += tileWidth;
				}

				position.x = 0;
				position.y += tileHeight;
			}
		}
	} else if (_opacity == 1.0f) {
		g_engine->fillSpriteRectFactor(surface, _colorBackground, nullptr, 1.0f);
		g_engine->getSpriteObject(surface)->setTransparent(0);
	} else {
		g_engine->fillSpriteRectFactor(surface, 0xF800F8, nullptr, 1.0f);
		g_engine->getSpriteObject(surface)->setTransparent(1);
	}

	const Point *horizontalSize = g_engine->getSpriteSize(_horizontalBorder);
	int32 horizontalWidth = horizontalSize->x;
	int32 horizontalHeight = horizontalSize->y;
	const Point *verticalSize = g_engine->getSpriteSize(_verticalBorder);
	int32 verticalWidth = verticalSize->x;
	int32 verticalHeight = verticalSize->y;
	if (horizontalWidth <= 0 || verticalHeight <= 0) {
		warning("AppearanceUtil::renderBox(): a border sprite has no size");
		return;
	}

	Point position(0, 0);

	for (int32 x = 0; x < width; x += horizontalWidth) {
		position.x = x;
		position.y = 0;
		g_engine->blitSprite(surface, _horizontalBorder, &position, nullptr, nullptr);
	}

	for (int32 y = 0; y < height; y += verticalHeight) {
		position.x = 0;
		position.y = y;
		g_engine->blitSprite(surface, _verticalBorder, &position, nullptr, nullptr);
	}

	if (width > 0) {
		int32 x = 0;

		do {
			position.x = x;
			position.y = height - horizontalHeight;
			g_engine->blitSprite(surface, _horizontalBorder, &position, nullptr, nullptr);
			x += horizontalWidth;
		} while (x < width);
	}

	if (height > 0) {
		int32 y = 0;

		do {
			position.x = width - verticalWidth;
			position.y = y;
			g_engine->blitSprite(surface, _verticalBorder, &position, nullptr, nullptr);
			y += verticalHeight;
		} while (y < height);
	}

	const Point *lowerRightSize = g_engine->getSpriteSize(_lowerRightCorner);
	int32 lowerRightWidth = lowerRightSize->x;
	int32 lowerRightHeight = lowerRightSize->y;
	const Point *lowerLeftSize = g_engine->getSpriteSize(_lowerLeftCorner);
	int32 lowerLeftHeight = lowerLeftSize->y;
	const Point *upperRightSize = g_engine->getSpriteSize(_upperRightCorner);
	int32 upperRightWidth = upperRightSize->x;

	position.x = 0;
	position.y = 0;
	g_engine->blitSprite(surface, _upperLeftCorner, &position, nullptr, nullptr);
	position.x = width - lowerRightWidth;
	position.y = height - lowerRightHeight;
	g_engine->blitSprite(surface, _lowerRightCorner, &position, nullptr, nullptr);
	position.x = 0;
	position.y = height - lowerLeftHeight;
	g_engine->blitSprite(surface, _lowerLeftCorner, &position, nullptr, nullptr);
	position.x = width - upperRightWidth;
	position.y = 0;
	g_engine->blitSprite(surface, _upperRightCorner, &position, nullptr, nullptr);
}

void AppearanceUtil::draw(int surface, const RectList *clip) {
	if (!_cachedSurface.getHandle())
		renderBox();

	if (_control->isVisible() && _cachedSurface.getHandle()) {
		Point position(_control->getRect().left, _control->getRect().top);

		if (_opacity != 1.0f) {
			BlitFx fx;

			fx.function = 1;
			fx.srcOpacity = _opacity;
			fx.alphaChannel = 0;

			RectList clipped;
			Rect controlRect = _control->getRect();
			if (clip->clip(&controlRect, &clipped)) {
				for (uint32 i = 0; i < clipped.getCount(); i++)
					g_engine->fillSpriteRect(surface, _colorBackground, &clipped.getRect(i), &fx);
			}

			clipped.clear();
		}

		g_engine->blitSpriteClipped(surface, _cachedSurface.getHandle(), &position, nullptr, clip, nullptr);
	}
}

} // End of namespace Gk3
