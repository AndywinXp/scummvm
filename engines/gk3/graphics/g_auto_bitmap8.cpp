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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_auto_bitmap8.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

void GAutoBitmap8::create(int32 width, int32 height) {
	Point currentSize(0, 0);

	if (_bitmapHandle)
		currentSize = g_engine->getBitmap8Size(_bitmapHandle);

	if (!_bitmapHandle || currentSize.x != width || currentSize.y != height) {
		release();

		int &counter = g_engine->getAutoBitmap8Counter();
		Common::String name = Common::String::format("TempBitmap8:%d", counter);

		counter++;
		_bitmapHandle = g_engine->createBitmap8(name.c_str(), width, height);
	}
}

void GAutoBitmap8::release() {
	if (_bitmapHandle) {
		g_engine->unlockBitmap8Pixels(_bitmapHandle);

		GBitmap8 *bitmap = g_engine->getBitmap8Object(_bitmapHandle);

		g_engine->getBitmap8Table()->destroy(bitmap);
		_bitmapHandle = 0;
	}
}

} // End of namespace Gk3
