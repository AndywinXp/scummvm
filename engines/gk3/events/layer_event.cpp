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

#include "gk3/events/layer_event.h"

namespace Gk3 {

LayerEvent::~LayerEvent() {
}

RefPtr<ActionEvent> LayerEvent::makeOpeningEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x407, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeActivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x408, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeDeactivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x409, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeClosedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x40A, layer, otherLayer));
}

} // End of namespace Gk3
