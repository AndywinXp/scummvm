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

Subject::Subject() : Multilink() {
}

Subject::Subject(int dynamicCtor) : Multilink(dynamicCtor) {
}

Subject::Subject(const Subject &other) : Multilink(other) {
}

Subject::~Subject() {
}

void Subject::addObserver(Observer *other) {
	Multilink::link(other);
}

void Subject::removeObserver(Observer *other) {
	removeLink(other);
	other->removeLink(this);
}

void Subject::notifyObservers() {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it)
		static_cast<Observer *>(*it)->onSubjectUpdate(this);
}

void Subject::onPeerRemoved(Multilink *peer) {
}

void Subject::onPeerDestroyed(Multilink *other) {
	onPeerRemoved(other);
	removeLink(other);
}

} // End of namespace Gk3
