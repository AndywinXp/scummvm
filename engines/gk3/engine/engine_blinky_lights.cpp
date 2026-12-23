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
#include "gk3/base/rect.h"
#include "gk3/dev/debug_flag.h"
#include "gk3/graphics/rect_blinker.h"

namespace Gk3 {

void Gk3Engine::pulseBlinkyLight(int lightIndex, int amount) {
	if (!isDeveloperMode())
		return;

	if (!_blinkyLights[0]) {
		Rect rect(6, 21, 21, 26);

		_blinkyLights[0] = new RectBlinker(0x3D1FD5, &rect, 50000);
	}

	if (!_blinkyLights[1]) {
		Rect rect(6, 29, 21, 34);

		_blinkyLights[1] = new RectBlinker(0x1195E9, &rect, 10);
	}

	if (!_blinkyLights[2]) {
		Rect rect(4, 21, 6, 26);

		_blinkyLights[2] = new RectBlinker(0xC000C0, &rect, 1);
	}

	if (!_blinkyLights[3]) {
		Rect rect(6, 37, 21, 42);

		_blinkyLights[3] = new RectBlinker(0xE9113A, &rect, 50);
	}

	if (hasDebugMgr()) {
		if (lightIndex < 0 || lightIndex > 3) {
			warning("Gk3Engine::pulseBlinkyLight(): light %d does not exist", lightIndex);
			return;
		}

		if (!getDebugManagerFlag(kDebugFlagDisableBlinkyLights))
			_blinkyLights[lightIndex]->update(amount);
	}
}

} // End of namespace Gk3
