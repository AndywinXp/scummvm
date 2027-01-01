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

#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

World::World(MovieSource &source, QuickTime::Version version, MovieFormat format) : _source(source), _version(version), _format(format),
	_defaultNodeId(0) {
}

World::~World() {
}

World *World::open(MovieSource &source, QuickTime::Version version) {
	// Reading the world is the work of the data package; until it is done no movie opens.
	return nullptr;
}

const NodeEntry *World::findNode(uint32 id) const {
	for (uint i = 0; i < _nodes.size(); i++) {
		if (_nodes[i].id == id)
			return &_nodes[i];
	}

	return nullptr;
}

int32 World::loadNode(uint32 id, NodeData &data) {
	const NodeEntry *entry = findNode(id);
	if (!entry)
		return kErrNodeNotFound;

	if (entry->type != kNodePanorama && entry->type != kNodeObject)
		return kErrInvalidNodeType;

	data.entry = *entry;
	if (!_source.findTrack(entry->type))
		return kErrBadNodeData;

	// The sample of the node is read by the data package; until it is done a node has no data.
	return kErrBadNodeData;
}

} // End of namespace QuickTimeVr
