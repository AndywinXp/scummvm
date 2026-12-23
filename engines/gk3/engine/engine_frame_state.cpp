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

#include "gk3/gk3.h"

namespace Gk3 {

int Gk3Engine::getCurrentBuffer() const {
	return _currentBuffer;
}

int Gk3Engine::getPreviousBuffer() const {
	return _previousBuffer;
}

void Gk3Engine::addDirtyRect(const Rect *rect) {
	int count = getBufferCount();
	for (int i = 0; i < count; i++)
		_dirtyRects[i].add(rect);
}

void Gk3Engine::setSkipFrames(int frames) {
	if (_skipFramesLeft < frames)
		_skipFramesLeft = frames;

	_lastSkipFrames = _skipFramesLeft;
}

void Gk3Engine::blitSpriteClipped(int destination, int sprite, const Point *position, const Rect *sourceRect, const RectList *clip, const BlitFx *fx) {
	Point origin(0, 0);
	Rect source;

	if (position)
		origin = *position;

	if (sourceRect) {
		source = *sourceRect;
	} else {
		const Point *size = getSpriteSize(sprite);

		source = Rect(0, 0, size->x, size->y);
	}

	if (!clip) {
		blitSprite(destination, sprite, &origin, &source, fx);
		return;
	}

	if (clip->getCount() == 0)
		return;

	Rect destinationRect(origin.x, origin.y, origin.x + source.right - source.left, origin.y + source.bottom - source.top);
	Point offset(origin.x - source.left, origin.y - source.top);
	RectList clipped;

	if (!clip->clip(&destinationRect, &clipped))
		return;

	for (uint32 i = 0; i < clipped.getCount(); i++) {
		Rect sourcePart = clipped.getRect(i);
		Point destinationPosition(sourcePart.left, sourcePart.top);

		sourcePart -= offset;
		blitSprite(destination, sprite, &destinationPosition, &sourcePart, fx);
	}
}

} // End of namespace Gk3
