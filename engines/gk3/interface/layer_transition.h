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

#ifndef GK3_INTERFACE_LAYER_TRANSITION_H
#define GK3_INTERFACE_LAYER_TRANSITION_H

#include "common/scummsys.h"

#include "gk3/interface/layer_stack_entry.h"

namespace Gk3 {

class InterfaceMgr;
class Layer;

class LayerTransition {
public:
	LayerTransition();
	virtual ~LayerTransition();

protected:
	InterfaceMgr *_interfaceMgr;
};

class LayerPush : public LayerTransition {
public:
	LayerPush(Layer *layer, int saveAmbientSound);
	~LayerPush() override;

	virtual void beginPush();
	virtual void pauseBelow();
	virtual void openLayer();
	virtual void finishPush();

private:
	int _state;
	Layer *_layer;
	Layer *_previousTop;
	LayerStackEntry _entry;
};

class LayerPop : public LayerTransition {
public:
	explicit LayerPop(bool resumeBelow);
	~LayerPop() override;

	virtual void beginPop();
	virtual void resumeBelow();
	virtual void finishPop();

private:
	bool _resumeBelow;
	int _state;
	Layer *_poppedLayer;
	Layer *_revealedLayer;
	LayerStackEntry _entry;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LAYER_TRANSITION_H
