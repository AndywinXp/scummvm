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

#ifndef GK3_GRAPHICS_SPRITE_VIEWPORT_H
#define GK3_GRAPHICS_SPRITE_VIEWPORT_H

#include "common/scummsys.h"

#include "gk3/game/camera_angle.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class SpriteViewport : public Control {
public:
	explicit SpriteViewport(const Rect *rect);
	explicit SpriteViewport(int dynamicCtor);
	~SpriteViewport() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void markDirty();
	void setMode(int mode);
	void setAntialiasScale(int32 scaleX, int32 scaleY);
	void setUserOptions(uint32 options);
	Point *getEffectiveScale(Point *out);
	Point *getScaledSize(Point *out);
	Point *getAlignedSize(Point *out);
	bool needsOffscreenRender();
	int renderScene(Rect *outRect);
	void getRenderRect(Rect *outRect);
	void renderOffscreenThumbnail();
	void updateSprites(bool force);

	CameraAngle *getCameraAngle() { return &_cameraAngle; }
	bool getNeedsRender() const { return _needsRender; }
	void setRenderOptions(uint32 options) { _renderOptions = options; }
	uint32 getUserOptions() const { return _userOptions; }
	uint32 getRenderOptions() const { return _renderOptions; }
	const Point &getAntialiasScale() const { return _antialiasScale; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SpriteViewport *object, Persist *persist, int version);
	static SpriteViewport *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	uint32 _mode;
	Point _antialiasScale;
	uint32 _userOptions;
	uint32 _renderOptions;
	CameraAngle _cameraAngle;
	GAutoSprite _viewport;
	GAutoSprite _backingStore;
	bool _needsRender;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SPRITE_VIEWPORT_H
