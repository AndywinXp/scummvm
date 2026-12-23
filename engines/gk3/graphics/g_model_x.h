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

#ifndef GK3_GRAPHICS_G_MODEL_X_H
#define GK3_GRAPHICS_G_MODEL_X_H

#include "common/scummsys.h"

#include "gk3/base/rect.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_model.h"

namespace Gk3 {

class GModelX : public GModel {
public:
	explicit GModelX(const char *name);
	GModelX(void *unused, const char *name);
	GModelX(GModelX *source, const char *name);
	~GModelX() override;

	GModelX *clone(const char *name) override;
	void serializeFields(Persist *persist) override;
	void setLightColor(const Vec3 *color) override;
	void draw(Rect *outRect) override;

	void setVisible(bool visible) override;
	virtual void addLightColorSample(const Vec3 *color);

	static void registerFactory();
	static GModel *createModel(const char *name, int unused, bool persistConstructor);
	static bool sampleFloorLight(Vec3 *position, Vec3 *color);

	void setFixedLighting();
	Vec3 *getCenterPosition(Vec3 *out);
	void updateLightFromFloor();

	Rect *getDirtyRect(int page) { return &_dirtyRects[page]; }
	uint32 getDirtyUntilFrame() const { return _dirtyUntilFrame; }
	void setDirtyUntilFrame(uint32 frame) { _dirtyUntilFrame = frame; }
	int32 getMoveCountdown() const { return _moveCountdown; }

private:
	friend class Generics;
	friend class ModelObject;
	friend class Primitive;

	void initMembers();

	Rect _dirtyRects[3];
	uint32 _dirtyUntilFrame;
	bool _fixedLighting;
	bool _fixedShadow;
	Vec2 _lastPos;
	int32 _moveCountdown;
	Vec3 _lightRing[4];
	int32 _lightRingIndex;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MODEL_X_H
