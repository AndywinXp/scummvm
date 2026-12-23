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

#ifndef GK3_HOST_G_MOUSE_H
#define GK3_HOST_G_MOUSE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class GMouse {
public:
	static GMouse &instance();

	GMouse() : _started(false), _underSurface(0), _workSurface(0), _overlaySurface(0), _overlayWidth(0), _overlayHeight(0), _lastRect(Rect::zero), _savedRect(Rect::zero), _nextTick(0), _showCount(0), _period(0) {}
	~GMouse() {}

	void init(const Point *size, int period);
	void shutdown();

	void setShowCount(int count);
	int getShowCount() const;
	void showCursor(bool show);
	void setCursorVisible(bool visible);

	Rect getPaintRect(const Point *position) const;
	void drawCursor(int surface, const Point *position);

	void onBeforeFlip();
	void onAfterFlip();

private:
	bool ensureOverlay(int32 width, int32 height);
	void releaseOverlay();
	void updateOverlay();

	bool _started;
	int _underSurface;
	int _workSurface;
	int _overlaySurface;
	int32 _overlayWidth;
	int32 _overlayHeight;
	Common::Array<byte> _overlayAlpha;
	Rect _lastRect;
	Rect _savedRect;
	uint32 _nextTick;
	int _showCount;
	int _period;
};

} // End of namespace Gk3

#endif // GK3_HOST_G_MOUSE_H
