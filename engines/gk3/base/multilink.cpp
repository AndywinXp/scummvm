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

#include "gk3/base/multilink.h"

namespace Gk3 {

Multilink::Multilink() {
}

Multilink::Multilink(int dynamicCtor) {
}

Multilink::Multilink(const Multilink &other) : _links(other._links) {
}

Multilink::~Multilink() {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it)
		(*it)->onPeerDestroyed(this);

	_links.clear();
}

void Multilink::link(Multilink *other) {
	_links.push_back(other);
	other->_links.push_back(this);
}

void Multilink::unlinkPeer(Multilink *other) {
	removeLink(other);
	other->removeLink(this);
}

void Multilink::onPeerDestroyed(Multilink *other) {
	removeLink(other);
}

void Multilink::removeLink(Multilink *other) {
	for (Common::List<Multilink *>::iterator it = _links.begin(); it != _links.end(); ++it) {
		if (*it == other) {
			_links.erase(it);
			return;
		}
	}

	warning("Multilink::removeLink(): peer is not linked");
}

} // End of namespace Gk3
