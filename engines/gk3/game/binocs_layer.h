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

#ifndef GK3_GAME_BINOCS_LAYER_H
#define GK3_GAME_BINOCS_LAYER_H

#include "common/scummsys.h"

#include "gk3/game/camera_angle.h"
#include "gk3/game/generic_waiter.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/layer.h"

namespace Gk3 {

class BinocsController;
class ClassInfo;
class ModelObject;
class Persist;

class BinocsLayer : public Layer {
public:
	BinocsLayer();
	explicit BinocsLayer(int dynamicCtor);
	~BinocsLayer() override;

	void onEvent(int id) override;
	void draw(int surface, const RectList *clip) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	void hideSceneObjects(bool store);
	void showHiddenObjects();

	static const char *getClassName();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BinocsLayer *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static BinocsLayer *createInstance();
	static ClassInfo *initClassInfo();

private:
	static bool isObjectTypeBelow4(uint32 type);

	template<class T>
	static void hideSceneObjects(StdDeque<ModelObject *> *stored, const StdDeque<T *> &source, bool store);

	static void showStoredSceneObjects(StdDeque<ModelObject *> *stored);

	CameraAngle _savedCameraAngle;
	BinocsController *_binocsController;
	StdDeque<ModelObject *> _showObjects;
	GenericWaiter _waiter;
};

} // End of namespace Gk3

#endif // GK3_GAME_BINOCS_LAYER_H
