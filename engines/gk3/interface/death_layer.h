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

#ifndef GK3_INTERFACE_DEATH_LAYER_H
#define GK3_INTERFACE_DEATH_LAYER_H

#include "gk3/base/notify_targets.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/layers.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class DeathLayer : public Layer, public GNotifyTarget {
public:
	DeathLayer();
	explicit DeathLayer(int dynamicCtor);
	~DeathLayer() override;

	void onEvent(int id) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onNotifyTarget(int message) override;

	void loadBackground();
	void layoutButtons();
	void updateRestoreButton();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DeathLayer *object, Persist *persist, int version);
	static DeathLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Button _buttonRetry;
	Button _buttonRestore;
	Button _buttonQuit;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_DEATH_LAYER_H
