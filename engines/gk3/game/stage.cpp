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
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/angel_scene.h"
#include "gk3/game/bridge_scene.h"
#include "gk3/game/chess_scene.h"
#include "gk3/game/circle_scene.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/coordinate_device_scene.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/holy_scene.h"
#include "gk3/game/inset.h"
#include "gk3/game/inset_data.h"
#include "gk3/game/langolier_scene.h"
#include "gk3/game/laser_scene.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/nvc_index.h"
#include "gk3/game/scene.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

Stage::Stage(int location, int timeblock) {
	_nouns = nullptr;
	_actions = nullptr;
	_conversations = nullptr;
	_sifData = nullptr;
	_nvcIndex = nullptr;
	_scene = nullptr;
	_inset = nullptr;
	g_engine->setStageInstance(this);

	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	_nouns = new NounList();
	_actions = new ActionData();
	_conversations = new ConversationMgr();
	_inset = nullptr;
	_sifData = new SifData(location, timeblock, _nouns, _actions);

	uint32 insetFileCount = _sifData->_insetFiles.size();
	uint32 insetIndex = 0;
	while (insetIndex != insetFileCount) {
		if (insetIndex > insetFileCount) {
			warning("Stage::Stage(): the inset file list has an odd number of entries");
			break;
		}

		_insetColl.push_back(new InsetData(_sifData->_insetFiles[insetIndex].c_str(), _nouns, _actions));
		insetIndex += 2;
	}

	g_engine->getInventoryLayer()->addInventoryActions(timeblock, _nouns, _actions);
	_actions->readNvcFiles(&_sifData->_actionFiles);
	_nvcIndex = new NVCIndex(_actions);
	attachNounNodes();
	app->getActionMgr()->pushNounList(_nouns);

	StdDeque<CaseSpec> *cases = _actions->getCases();
	if (!cases->empty()) {
		bool added = false;

		for (uint32 i = 0; i < cases->size(); i++) {
			const CaseSpec &spec = (*cases)[i];
			if (app->getFlagMgr()->addCaseLogic(spec.caseId, spec.evalString.c_str())) {
				added = true;
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Stage::Stage(): unable to use case '%s' {%s} - there was an error when attempting to check its syntax", Gk3Engine::getCaseName(spec.caseId), spec.evalString.c_str());
			}
		}

		if (added)
			app->getFlagMgr()->endCaseLogic();
	}

	switch (_sifData->_sceneType) {
	case 1:
		_scene = new BridgeScene();
		break;
	case 2:
		_scene = new ChessScene();
		break;
	case 3:
		_scene = new CircleScene();
		break;
	case 4:
		_scene = new CoordinateDeviceScene();
		break;
	case 7:
		_scene = new LaserScene();
		break;
	case 8:
		_scene = new AngelScene();
		break;
	case 9:
		_scene = new HolyScene();
		break;
	case 10:
		_scene = new LangolierScene();
		break;
	default:
		_scene = new Scene();
		break;
	}

	_scene->loadScene(_sifData);
	_conversations->loadSifConversations(_sifData);
}

Stage::Stage(int dynamicCtor) {
	_nouns = nullptr;
	_actions = nullptr;
	_conversations = nullptr;
	_sifData = nullptr;
	_nvcIndex = nullptr;
	_scene = nullptr;
	_inset = nullptr;
}

Stage::~Stage() {
	g_engine->getApp()->getActionMgr()->popNounList(_nouns);

	if (_scene) {
		_scene->unloadScene();
		delete _scene;
	}

	if (_inset) {
		_inset->close();
		delete _inset;
	}

	for (uint32 i = 0; i < _insetColl.size(); i++)
		delete _insetColl[i];

	delete _conversations;
	delete _nvcIndex;
	delete _sifData;
	g_engine->setStageInstance(nullptr);
	delete _actions;
	delete _nouns;
}

Stage *Stage::createInstance() {
	return new Stage(0);
}

void Stage::serializeFieldsCallback(Stage *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Stage::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mNouns", (void **)&_nouns, ClassInfo::findByName("NounList"));
	persist->persistInstanceReference("mActions", (void **)&_actions, ClassInfo::findByName("ActionData"));
	persist->persistInstanceReference("mConversations", (void **)&_conversations, ClassInfo::findByName("ConversationMgr"));
	persist->persistInstanceReference("mSifData", (void **)&_sifData, ClassInfo::findByName("SifData"));
	persist->persistInstanceReference("mNVCIndex", (void **)&_nvcIndex, ClassInfo::findByName("NVCIndex"));
	persist->persistInstanceReference("mScene", (void **)&_scene, ClassInfo::findByName("Scene"));
	persist->persistInstanceReference("mInset", (void **)&_inset, ClassInfo::findByName("Inset"));
	persist->persistPointerDeque("mInsetColl", &_insetColl, false, "InsetData");
}

void Stage::serializeStatics(Persist *persist) {
	Stage *stage = g_engine->getStageInstance();

	persist->persistInstanceReference("mpCurrentStage", (void **)&stage, ClassInfo::findByName("Stage"));
	g_engine->setStageInstance(stage);
}

void Stage::attachNounNodes() {
	if (!_nvcIndex || !_nouns)
		return;

	_nouns->resetCursor();

	int noun = _nouns->getCurrentNounId();
	while (noun) {
		_nouns->setCurrentNounScript(_nvcIndex->findNounNode(noun));
		_nouns->nextNoun();
		noun = _nouns->getCurrentNounId();
	}
}

Common::String Stage::getFloorName() const {
	return _sifData->_floorName;
}

bool Stage::showInset(const char *name) {
	uint32 found = 0;
	while (found < _insetColl.size()) {
		if (Gk3Engine::stringsEqualIgnoreCase(name, _insetColl[found]->getName().c_str()))
			break;

		found++;
	}

	if (found == _insetColl.size()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Stage::showInset(): unknown inset '%s'", name);

		return false;
	}

	LayerPush *push = nullptr;

	if (InterfaceMgr::getTopOrPendingLayer() != g_engine->getInsetLayer()) {
		LayerPush *created = new LayerPush(g_engine->getInsetLayer(), 1);
		if (push != created) {
			delete push;
			push = created;
		}

		push->beginPush();
	}

	if (_inset) {
		_inset->close();
		delete _inset;
	}

	if (push)
		push->openLayer();

	_inset = new Inset(_insetColl[found]);
	_inset->open();

	if (push)
		push->finishPush();

	delete push;
	return true;
}

bool Stage::hideInset() {
	if (!_inset) {
		if (Gk3Engine::isDeveloperMode())
			warning("Stage::hideInset(): no inset to hide in HideInset()");

		return false;
	}

	_inset->close();
	delete _inset;
	_inset = nullptr;
	g_engine->getInsetLayer()->popIfTopMode1();
	return true;
}

} // End of namespace Gk3
