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
#include "gk3/interface/app.h"
#include "gk3/interface/confirm_quit_layer.h"
#include "gk3/interface/force_show_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const Point kConfirmQuitOrigin(0, 0);

ConfirmQuitLayer::ConfirmQuitLayer() : Layer(&kConfirmQuitOrigin, g_engine->getSprite("quitgame", 0, 0)), _showCursor(nullptr) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("ConfirmQuitLayer");

	ButtonSpec yesSpec(261, 133, "qg_yes_u", "qg_yes_d", "qg_yes_h", nullptr, "SidButn-1", nullptr, 'Y', true, true, 0);
	ButtonSpec noSpec(418, 133, "qg_no_u", "qg_no_d", "qg_no_h", nullptr, "SidButn-1", nullptr, 'N', true, true, 1);

	_buttonYes.initFromSpecNames(&yesSpec, this);
	_buttonYes.setDefault(true);
	addChildLast(&_buttonYes, true);

	_buttonNo.initFromSpecNames(&noSpec, this);
	_buttonNo.setCancel(true);
	addChildLast(&_buttonNo, true);

	centerIn(g_engine->getScreenRect());
	setVisible(true);
}

ConfirmQuitLayer::ConfirmQuitLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _showCursor(nullptr), _buttonYes(dynamicCtor), _buttonNo(dynamicCtor), _buttonUnused(dynamicCtor) {
}

ConfirmQuitLayer::~ConfirmQuitLayer() {
	delete _showCursor;
	_showCursor = nullptr;
}

ConfirmQuitLayer *ConfirmQuitLayer::createInstance() {
	return new ConfirmQuitLayer(0);
}

void ConfirmQuitLayer::serializeFieldsCallback(ConfirmQuitLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfirmQuitLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
}

void ConfirmQuitLayer::onNotifyTarget(int message) {
	if (message == 0) {
		g_engine->getApp()->requestClose(true, true);

		if (_showCursor)
			_showCursor->_oldShowCount = 0;
	} else if (message == 1) {
		if (InterfaceMgr::getTopOrPendingLayer() == static_cast<Layer *>(this))
			g_engine->getApp()->getLayerMgr()->popIfTopMode1(3);
	} else if (message == 2) {
		g_engine->getApp()->requestClose(true, false);
	}
}

void ConfirmQuitLayer::onEnable(int time) {
	ForceShowCursor *created = new ForceShowCursor();

	_isActive = true;
	delete _showCursor;
	_showCursor = created;
}

void ConfirmQuitLayer::onDisable(int time) {
	_isActive = false;
	delete _showCursor;
	_showCursor = nullptr;
}

} // End of namespace Gk3
