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

#include "video/quicktime/vr/world_loader.h"

namespace QuickTimeVr {

namespace {

// Which formats a release reads: the second format only from 3.0 on, the first one with the library
// of the second format or with the players that the older releases had for it.
bool releaseReadsFormat(MovieFormat format, QuickTime::Version version) {
	switch (format) {
	case kFormatVr2:
		return version >= QuickTime::kVersion3_0;
	case kFormatPanorama1:
		return version >= QuickTime::kVersion3_0 || version == QuickTime::kVersion2_12;
	case kFormatObject1:
		return version >= QuickTime::kVersion3_0 || version == QuickTime::kVersion2_12 || version == QuickTime::kVersion2_01 ||
				version == QuickTime::kVersion2_12;
	default:
		return false;
	}
}

WorldLoader *createLoader(MovieFormat format, MovieSource &source, QuickTime::Version version) {
	switch (format) {
	case kFormatVr2:
		return createVr2Loader(source, version);
	case kFormatPanorama1:
		return createPanorama1Loader(source, version);
	case kFormatObject1:
		return createObject1Loader(source, version);
	default:
		return nullptr;
	}
}

} // End of anonymous namespace

World::World(QuickTime::Version version, MovieFormat format) : _version(version), _format(format), _defaultNodeId(0) {
}

World::~World() {
}

World *World::open(MovieSource &source, QuickTime::Version version) {
	int32 error;
	return tryOpen(source, version, error);
}

World *World::tryOpen(MovieSource &source, QuickTime::Version version, int32 &error) {
	error = kErrNone;

	MovieFormat format = detectFormat(source.info());
	if (!releaseReadsFormat(format, version)) {
		error = kErrNoObjectPlayer;
		return nullptr;
	}

	Common::ScopedPtr<World> world(new World(version, format));
	world->_loader.reset(createLoader(format, source, version));

	WorldHeader header;
	if (!world->_loader->readWorld(header, error))
		return nullptr;

	world->_defaultNodeId = header.defaultNodeId;
	world->_nodes = header.nodes;
	world->_static = header.staticImaging;
	world->_motion = header.motionImaging;
	return world.release();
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

	data = NodeData();
	data.entry = *entry;
	return _loader->loadNode(*entry, data);
}

bool World::readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const {
	return _loader->readCursor(type, id, data);
}

} // End of namespace QuickTimeVr
