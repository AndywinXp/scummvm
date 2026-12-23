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
#include "gk3/graphics/blinker.h"
#include "gk3/graphics/rect_blinker.h"

namespace Gk3 {

Blinker::Blinker(int32 period) : _period(period), _elapsed(0), _state(false), _drawing(false) {
}

Blinker::~Blinker() {
}

void Blinker::update(int32 elapsed) {
	_elapsed += elapsed;

	if (_period <= 0 && _elapsed > _period) {
		warning("Blinker::update(): the period %d never lets the elapsed time run out", _period);
		return;
	}

	while (_elapsed > _period) {
		_elapsed -= _period;
		fireDraw();
		_state = !_state;
	}
}

void Blinker::setState(bool state) {
	_state = state;
	fireDraw();
}

void Blinker::fireDraw() {
	if (_drawing)
		return;

	_drawing = true;
	draw(_state);
	_drawing = false;
}

RectBlinker::RectBlinker(uint32 color, const Rect *rect, int32 period) : Blinker(period), _colorOn(color), _rect(*rect) {
	_colorOff = ((color & 0xFF) >> 1) | ((((color >> 8) & 0xFE) | ((((color >> 16) & 0xFE)) << 8)) << 7);
}

RectBlinker::~RectBlinker() {
}

void RectBlinker::draw(bool state) {
	if (!g_engine || g_engine->isInFatalError() || !g_engine->isStartupComplete())
		return;

	Rect rect = _rect;
	Rect shifted;

	g_engine->addDirtyRect(&rect);
	rect.offsetBy(&shifted, g_engine->getWindowOrigin());
	rect = shifted;
	g_engine->fillSpriteRectFactor(g_engine->getSecondarySprite(), state ? _colorOn : _colorOff, &rect, 1.0f);
}

} // End of namespace Gk3
