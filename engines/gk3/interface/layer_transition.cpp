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
#include "gk3/events/action_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/interface/pause_cookie.h"

namespace Gk3 {

LayerTransition::LayerTransition() {
	_interfaceMgr = g_engine->getApp()->getInterfaceMgr();
}

LayerTransition::~LayerTransition() {
}

LayerPush::LayerPush(Layer *layer, int saveAmbientSound) : LayerTransition(), _state(0), _layer(layer), _previousTop(nullptr) {
	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPush::LayerPush(): the layer stack is empty");
	else
		_previousTop = _interfaceMgr->_layerStack.back().layer;

	_entry.layer = _previousTop;
	_entry.saveAmbientSound = saveAmbientSound;
}

LayerPush::~LayerPush() {
	if (_state != 4)
		_interfaceMgr->_pendingLayer = nullptr;
}

void LayerPush::beginPush() {
	_state = 1;
	_previousTop->dispatchEvent(LayerEvent::makeDeactivatedEvent(_previousTop, _layer));
	_interfaceMgr->beginLayerChange(_layer, _previousTop);
}

void LayerPush::pauseBelow() {
	if (_state != 1)
		beginPush();

	_state = 2;

	if (_entry.saveAmbientSound != 2) {
		int mode = 9;

		if (!_entry.saveAmbientSound)
			mode = 15;

		_entry.sndPauseCookie.reset(new SoundTrackPauseCookie());
		g_engine->getApp()->getSoundTrackMgr()->pauseTracks(_entry.sndPauseCookie.get(), mode, false);
		_entry.pauseCookie.reset(new PauseCookie());
		g_engine->pauseAnimsAndSounds(_entry.pauseCookie.get());
	}

	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPush::pauseBelow(): the layer stack is empty");
	else
		_interfaceMgr->_layerStack.back() = _entry;
}

void LayerPush::openLayer() {
	if (_state != 2)
		pauseBelow();

	_state = 3;
	_interfaceMgr->_pendingLayer = _layer;
	_layer->dispatchEvent(LayerEvent::makeOpeningEvent(_previousTop, _layer));
	_layer->dispatchEvent(ActionEvent::create(1037));
}

void LayerPush::finishPush() {
	if (_state != 3)
		openLayer();

	_state = 4;

	LayerStackEntry entry;

	entry.layer = _layer;
	_interfaceMgr->_layerStack.push_back(entry);
	_interfaceMgr->_pendingLayer = nullptr;
	_interfaceMgr->activateLayer(_layer);
	_layer->dispatchEvent(LayerEvent::makeActivatedEvent(_previousTop, _layer));
	g_engine->addDirtyRect(&_layer->getRect());
}

LayerPop::LayerPop(bool resumeBelow) : LayerTransition(), _resumeBelow(resumeBelow), _state(0), _poppedLayer(nullptr), _revealedLayer(nullptr) {
	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPop::LayerPop(): the layer stack is empty");
	else
		_poppedLayer = _interfaceMgr->_layerStack.back().layer;

	if (_interfaceMgr->_layerStack.size() <= 1)
		_entry.layer = nullptr;
	else
		_entry = _interfaceMgr->_layerStack[_interfaceMgr->_layerStack.size() - 2];

	_revealedLayer = _entry.layer;
}

LayerPop::~LayerPop() {
}

void LayerPop::beginPop() {
	_state = 1;
	_poppedLayer->dispatchEvent(ActionEvent::create(1038));
	_poppedLayer->dispatchEvent(LayerEvent::makeDeactivatedEvent(_poppedLayer, _revealedLayer));
	g_engine->addDirtyRect(&_poppedLayer->getRect());
	_interfaceMgr->beginLayerChange(nullptr, _poppedLayer);

	if (_entry.saveAmbientSound == 0 || _entry.saveAmbientSound == 2)
		g_engine->getApp()->getSoundTrackMgr()->destroyAllTracks();

	if (_interfaceMgr->_layerStack.empty())
		warning("LayerPop::beginPop(): the layer stack is empty");
	else
		_interfaceMgr->_layerStack.pop_back();
}

void LayerPop::resumeBelow() {
	if (_state != 1)
		beginPop();

	_state = 2;

	if (_resumeBelow) {
		if (_entry.pauseCookie.get())
			g_engine->resumeAnimsAndSounds(_entry.pauseCookie.get());

		if (_entry.sndPauseCookie.get())
			g_engine->getApp()->getSoundTrackMgr()->resumeTracks(_entry.sndPauseCookie.get());
	}

	_entry.pauseCookie.reset();
	_entry.sndPauseCookie.reset();
}

void LayerPop::finishPop() {
	if (_state != 2)
		resumeBelow();

	_state = 3;
	_interfaceMgr->activateLayer(_revealedLayer);

	if (_revealedLayer)
		_revealedLayer->dispatchEvent(LayerEvent::makeActivatedEvent(_poppedLayer, _revealedLayer));

	if (_poppedLayer)
		_poppedLayer->dispatchEvent(LayerEvent::makeClosedEvent(_poppedLayer, _revealedLayer));
}

} // End of namespace Gk3
