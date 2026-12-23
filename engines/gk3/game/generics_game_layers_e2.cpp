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
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor.h"
#include "gk3/game/driving_follow_opener.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/layer_closer.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/control.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/plate.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_search_screen.h"

namespace Gk3 {

int Generics::followOnDrivingMap(int followState) {
	if (Gk3Engine::isDeveloperMode())
		warning("Trying to follow on the driving map, param: %d", followState);

	if (g_engine->getApp()->getLayerMgr()->isTop(4)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Driving interface is already shown");

		return 1;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Showing driving interface...");

	_waiter.wait(new DrivingFollowOpener(followState));
	return 0;
}

int Generics::showFingerprintInterface(const char *nounName) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(5)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Fingerprint interface is already shown");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Showing fingerprint interface...");

		layerMgr->push(5, 1);
		static_cast<FingerprintLayer *>(*layerMgr->getLayerSlot(5, true))->showItem(nounName);
	}

	return 0;
}

int Generics::sidneySearchLoadSubject(const char *subject) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*layerMgr->getLayerSlot(16, true));
	SidneySearchScreen *screen = static_cast<SidneySearchScreen *>(sidneyMgr->getScreen(1));

	screen->loadSubject(Common::String(subject));
	return 0;
}

int Generics::dumpInsetNames() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping inset names...\n\n");
	g_engine->getApp()->getStageMgr()->getStage()->reportInsets(nullptr);
	return 0;
}

int Generics::hideInset() {
	return !g_engine->getApp()->getStageMgr()->getStage()->hideInset();
}

int Generics::hidePlate(const char *plateName) {
	Plate *plate = Gk3Engine::getInsetPlateByName(plateName);
	if (plate) {
		if (plate->isVisible())
			plate->hide();

		return 0;
	}

	return 1;
}

int Generics::showInset(const char *insetName) {
	if (*insetName)
		return !g_engine->getApp()->getStageMgr()->getStage()->showInset(insetName);

	if (Gk3Engine::isDeveloperMode())
		warning("No inset specified");

	return 1;
}

int Generics::showPlate(const char *plateName) {
	Plate *plate = Gk3Engine::getInsetPlateByName(plateName);
	if (plate) {
		if (!plate->isVisible())
			plate->setVisible(true);

		return 0;
	}

	return 1;
}

int Generics::combineInvItems(const char *firstItem, const char *secondItem, const char *combinedItem) {
	if (!egoTakeInvItem(combinedItem) && !setInvItemStatus(firstItem, "USED"))
		return setInvItemStatus(secondItem, "USED") != 0;

	return 1;
}

int Generics::doesEgoHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	if (Gk3Engine::getEgo()) {
		int item = 0;
		if (!Gk3Engine::findInvItemByName(itemName, &item))
			warning("Generics::doesEgoHaveInvItem(): the inventory item '%s' does not exist", itemName);

		*out = g_engine->getApp()->getFlagMgr()->egoHasItem(item);
		return 0;
	}

	return 1;
}

int Generics::doesGabeHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		int status = g_engine->getApp()->getFlagMgr()->getInvStatus(item);

		*out = status == 3 || status == 4;
		return 0;
	}

	return 1;
}

int Generics::doesGraceHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		int status = g_engine->getApp()->getFlagMgr()->getInvStatus(item);

		*out = status == 2 || status == 4;
		return 0;
	}

	return 1;
}

int Generics::dumpEgoActiveInvItem() {
	if (Gk3Engine::isDeveloperMode())
		warning("Ego active inventory item is '%s'", Gk3Engine::getInvItemName(g_engine->getApp()->getFlagMgr()->getEgoItem()).c_str());

	return 0;
}

int Generics::egoTakeInvItem(const char *itemName) {
	Actor *ego = Gk3Engine::getEgo();
	int item = Gk3Engine::getInventoryItemByName(itemName);

	if (ego) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
		int status = flagMgr->getInvStatus(item);
		if (status != 4) {
			int newStatus;

			if (ego->getNoun() == 507) {
				newStatus = (status == 2) + 3;
			} else if (ego->getNoun() == 529) {
				newStatus = status != 3 ? 2 : 4;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Ego is neither Grace nor Gabe!");

				return 1;
			}

			flagMgr->setInvStatus(item, newStatus, true);
			flagMgr->setEgoItem(item);
			return 0;
		}
	}

	return 1;
}

int Generics::hideInventory() {
	if (g_engine->getApp()->getLayerMgr()->isTop(8))
		_waiter.wait(new LayerCloser(8));
	else if (Gk3Engine::isDeveloperMode())
		warning("Inventory screen is already hidden");

	return 0;
}

int Generics::inventoryInspect(const char *itemName) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(10) || layerMgr->isTop(1)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Can't inspect from close up screen");

		return 1;
	}

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		if (Gk3Engine::isDeveloperMode())
			warning("Going to inventory close up of '%s'...", itemName);

		if (item == 72) {
			layerMgr->push(10, 1);
		} else {
			static_cast<CloseUpLayer *>(*layerMgr->getLayerSlot(1, true))->setItem(item);
			layerMgr->push(1, 1);
		}

		return 0;
	}

	return 1;
}

int Generics::inventoryUnInspect() {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(1)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Closing inventory close up...");

		layerMgr->popIfTopMode1(1);
	} else {
		if (!layerMgr->isTop(10)) {
			if (Gk3Engine::isDeveloperMode())
				warning("Can only un-inspect from close up screen");

			return 1;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Closing inventory close up...");

		layerMgr->popIfTopMode1(10);
	}

	return 0;
}

int Generics::isActiveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		*out = item == g_engine->getApp()->getFlagMgr()->getEgoItem();
		return 0;
	}

	return 1;
}

int Generics::isTopLayerInventory(int *out) {
	*out = 0;

	int top = g_engine->getApp()->getLayerMgr()->getTopLayerIndex();
	if (top == 1 || top == 8 || top == 10)
		*out = 1;

	return 0;
}

int Generics::setEgoActiveInvItem(const char *itemName) {
	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		g_engine->getApp()->getFlagMgr()->setEgoItem(item);
		return 0;
	}

	return 1;
}

int Generics::setInvItemStatus(const char *itemName, const char *status) {
	int item = Gk3Engine::getInventoryItemByName(itemName);
	int statusId = Gk3Engine::getInventoryStatusByName(status);
	if (item && statusId != -1) {
		g_engine->getApp()->getFlagMgr()->setInvStatus(item, statusId, true);
		return 0;
	}

	return 1;
}

int Generics::setPamphletPage(int page) {
	if (Gk3Engine::isDeveloperMode())
		warning("Page Turning no longer supported");

	return 1;
}

int Generics::turnLSRPageLeft() {
	LSRLayer *layer = static_cast<LSRLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(10, true));
	if (layer->isTop()) {
		layer->turnPage(true);
		return 0;
	}

	return 1;
}

int Generics::turnLSRPageRight() {
	LSRLayer *layer = static_cast<LSRLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(10, true));
	if (layer->isTop()) {
		layer->turnPage(false);
		return 0;
	}

	return 1;
}

int Generics::showInventory() {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(8)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Inventory screen is already shown");
	} else {
		layerMgr->push(8, 1);
	}

	return 0;
}

} // End of namespace Gk3
