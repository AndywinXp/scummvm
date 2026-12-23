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
#include "gk3/game/binocs_layer.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/interface/app.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/config_controls_layer.h"
#include "gk3/interface/confirm_quit_layer.h"
#include "gk3/interface/death_layer.h"
#include "gk3/interface/finished_layer.h"
#include "gk3/interface/game_help_layer.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/load_game_layer.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/interface/pause_layer.h"
#include "gk3/interface/save_game_layer.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/title_layer.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

Layer **LayerMgr::getLayerSlot(int index, bool create) {
	if (index < 0 || index >= kLayerCount) {
		warning("LayerMgr::getLayerSlot(): layer index %d out of range", index);
		_invalidSlot = nullptr;
		return &_invalidSlot;
	}

	Layer **slot = &_layers[index];
	if (*slot || !create)
		return slot;

	switch (index) {
	case 0:
		*slot = new BinocsLayer();
		break;
	case 1:
		*slot = new CloseUpLayer();
		break;
	case 2:
		*slot = new ConfigControlsLayer();
		break;
	case 3:
		*slot = new ConfirmQuitLayer();
		break;
	case 4:
		*slot = new DrivingLayer();
		break;
	case 5:
		*slot = new FingerprintLayer();
		break;
	case 6:
		*slot = new GameHelpLayer();
		break;
	case 7:
	case 15: {
		GameLayer *gameLayer = new GameLayer();

		*slot = gameLayer;

		if (Gk3Engine::isDeveloperMode()) {
			if (index == 15)
				gameLayer->setLayerName("SceneLayer");
			else
				gameLayer->setLayerName("InsetLayer");
		}

		getLayerSlot(15, true);
		return slot;
	}
	case 8:
		*slot = new InventoryLayer();
		break;
	case 9:
		*slot = new LoadGameLayer();
		break;
	case 10:
		*slot = new LSRLayer();
		break;
	case 11:
		*slot = new ModalMessageLayer();
		break;
	case 12:
		*slot = new MovieLayer();
		break;
	case 13:
		*slot = new PauseLayer();
		break;
	case 14:
		*slot = new SaveGameLayer();
		break;
	case 16:
		*slot = new SidneyMgr();
		break;
	case 17:
		*slot = new TimeBlockLayer();
		break;
	case 18:
		*slot = new TitleLayer();
		break;
	case 19:
		*slot = new DeathLayer();
		break;
	case 20:
		*slot = new FinishedLayer();
		break;
	default:
		break;
	}

	return slot;
}

GameLayer *Gk3Engine::getSceneLayer() const {
	return static_cast<GameLayer *>(*_app->getLayerMgr()->getLayerSlot(15, true));
}

GameLayer *Gk3Engine::getInsetLayer() const {
	return static_cast<GameLayer *>(*_app->getLayerMgr()->getLayerSlot(7, true));
}

} // End of namespace Gk3
