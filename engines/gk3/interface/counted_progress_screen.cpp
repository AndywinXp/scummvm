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
#include "gk3/interface/counted_progress_screen.h"

namespace Gk3 {

CountedProgressScreen::CountedProgressScreen() : _count(0), _lastDrawnCount(0), _total(0) {
	setBackground(g_engine->getSprite("progress_generic", 0, 0));

	Rect sliderRect(40, 99, 553, 149);

	setSlider(g_engine->getSprite("progress_slider", 0, 0), &sliderRect);
	GScreenBox::show();
}

CountedProgressScreen::~CountedProgressScreen() {
	GScreenBox::hide();
}

void CountedProgressScreen::setTotal(int32 total) {
	_total = total;
}

void CountedProgressScreen::advance(int32 steps) {
	_count += steps;

	if (_total == 0) {
		warning("CountedProgressScreen::advance(): the total is zero");
		return;
	}

	int32 percent = 100 * (_count - _lastDrawnCount) / _total;
	if (percent > 2 || !_count || _count == _total) {
		setProgress((float)((double)_count / (double)_total));
		_lastDrawnCount = _count;
	}
}

} // End of namespace Gk3
