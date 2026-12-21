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

#include "gk3/base/observer.h"
#include "gk3/base/subject.h"

namespace Gk3 {

Observer::Observer() : Multilink() {
}

Observer::Observer(int dynamicCtor) : Multilink(dynamicCtor) {
}

Observer::~Observer() {
}

void Observer::addSubject(Subject *other) {
	Multilink::link(other);
}

void Observer::removeSubject(Subject *other) {
	removeLink(other);
	other->removeLink(this);
}

void Observer::onSubjectUpdate(Subject *subject) {
	for (uint32 i = 0; i < _ignoreChanges.size(); i++) {
		if (_ignoreChanges[i] == subject)
			return;
	}

	onSubjectChanged(subject);
}

void Observer::onSubjectDestroyed(Subject *subject) {
}

void Observer::onPeerDestroyed(Multilink *other) {
	onSubjectDestroyed(static_cast<Subject *>(other));
	removeLink(other);
}

} // End of namespace Gk3
