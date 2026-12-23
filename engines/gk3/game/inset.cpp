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
#include "gk3/game/inset.h"
#include "gk3/game/inset_data.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/plate.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

Inset::Inset(InsetData *data) : ParentControl(g_engine->getScreenRectCopy4()), _background(nullptr), _data(data) {
	WaitCursor waitCursor;

	g_engine->setCurrentInset(this);
	g_engine->getInsetLayer()->setCenter(this);
}

Inset::Inset(int dynamicCtor) : ParentControl(dynamicCtor), _background(nullptr), _data(nullptr) {
}

Inset::~Inset() {
	g_engine->getInsetLayer()->setCenter(nullptr);
	g_engine->setCurrentInset(nullptr);
}

Inset *Inset::createInstance() {
	return new Inset(0);
}

void Inset::serializeFieldsCallback(Inset *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Inset::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpData", (void **)&_data, ClassInfo::findByName("InsetData"));
	persist->persistInstanceReference("mpBackground", (void **)&_background, ClassInfo::findByName("SpriteControl"));
	persist->persistPointerDeque("mPlates", &_plates, false, "Plate");
}

void Inset::serializeStatics(Persist *persist) {
	Inset *inset = g_engine->getCurrentInset();

	persist->persistInstanceReference("mpCurrentInset", (void **)&inset, ClassInfo::findByName("Inset"));
	g_engine->setCurrentInset(inset);
}

void Inset::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

void Inset::open() {
	preOpen();
	createPlates();
	createBackground();
	setVisible(true);
	postOpen();
}

void Inset::close() {
	preClose();
	destroyBackground();
	destroyPlates();
	postClose();
}

void Inset::preOpen() {
}

void Inset::postOpen() {
}

void Inset::preClose() {
}

void Inset::postClose() {
}

void Inset::createPlates() {
	const StdDeque<PlateSpec> &cyclers = _data->getCyclers();
	for (uint32 i = 0; i < cyclers.size(); i++) {
		Plate *plate = new Plate(cyclers[i]);

		_plates.push_back(plate);
		addChildLast(plate, true);
	}

	const StdDeque<HotSpotSpec> &hotSpots = _data->getHotSpots();
	for (uint32 i = 0; i < hotSpots.size(); i++) {
		Plate *plate = new Plate(hotSpots[i]);

		_plates.push_back(plate);
		addChildLast(plate, true);
	}
}

void Inset::createBackground() {
	Point position(g_engine->getScreenRectCopy4()->left, g_engine->getScreenRectCopy4()->top);

	_background = new SpriteControl(&position, g_engine->getSprite(_data->getName().c_str(), 0, 0));
	addChildLast(_background, true);
	_background->setVisible(true);
}

void Inset::destroyBackground() {
	removeChild(_background);
	delete _background;
	_background = nullptr;
}

void Inset::destroyPlates() {
	for (uint32 i = 0; i < _plates.size(); i++) {
		removeChild(_plates[i]);
		delete _plates[i];
	}

	_plates.clear();
}

Plate *Inset::findPlateByName(const char *name) {
	Plate *result = nullptr;

	for (uint32 i = 0; i < _plates.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_plates[i]->getName().c_str(), name))
			result = _plates[i];
	}

	return result;
}

Inset *Inset::getCurrentInset() {
	return g_engine->getCurrentInset();
}

} // End of namespace Gk3
