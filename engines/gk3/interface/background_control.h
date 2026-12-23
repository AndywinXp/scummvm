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

#ifndef GK3_INTERFACE_BACKGROUND_CONTROL_H
#define GK3_INTERFACE_BACKGROUND_CONTROL_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class BackgroundControl : public Control {
public:
	explicit BackgroundControl(const Rect *rect);
	BackgroundControl(const BackgroundControl &other);
	explicit BackgroundControl(int dynamicCtor);
	~BackgroundControl() override;

	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setBackground(int image, const Point *offset, uint32 borderColor, int32 tileX, int32 tileY);
	void drawTiledArea(int surface, int32 left, int32 top, const Rect *area);
	void recalcTiling();
	bool calcAxisTiling(int32 tileSize, int32 span, int32 *tileCount, int32 *offset, int32 *start, int32 *end);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BackgroundControl *object, Persist *persist, int version);
	static BackgroundControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	friend class Menu;
	friend class MiniConsole;

protected:
	int _image;
	Point _offset;
	uint32 _borderColor;
	int32 _tileX;
	int32 _tileY;
	int32 _extraRight;
	int32 _extraBottom;
	int _calcImage;
	Point _calcOffset;
	int32 _calcTileX;
	int32 _calcTileY;
	Rect _tiledRect;
	Point _tileSize;
	Rect _leftBorder;
	Rect _topBorder;
	Rect _rightBorder;
	Rect _bottomBorder;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_BACKGROUND_CONTROL_H
