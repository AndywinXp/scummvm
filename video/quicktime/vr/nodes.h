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

#ifndef VIDEO_QUICKTIME_VR_NODES_H
#define VIDEO_QUICKTIME_VR_NODES_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/vr/object.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * The nodes of a movie as the player moves between them: the table that it asks,
 * the maker of the views, and the stack that remembers where the view has been.
 */

namespace QuickTimeVr {

/** The view that was left, and the node it was in. */
struct ViewSnapshot {
	uint32 nodeId;
	ViewState view;

	ViewSnapshot() : nodeId(0) {}
};

/**
 * The stack of the views that the user has left, which a link to the previous
 * node pops. A view that was left from no node (the first entry of a movie) is
 * not worth remembering and is not kept.
 */
class ViewHistory {
public:
	/**
	 * Remember a view that is about to be left.
	 *
	 * @param nodeId  The node that the view is in; 0 pushes nothing.
	 */
	void push(uint32 nodeId, const ViewState &view);

	/**
	 * Take back the last view that was left.
	 *
	 * @return false when the stack is empty
	 */
	bool pop(ViewSnapshot &snapshot);

	bool empty() const { return _stack.empty(); }
	uint size() const { return _stack.size(); }
	void clear() { _stack.clear(); }

private:
	Common::Array<ViewSnapshot> _stack;
};

/**
 * What the player asks of the nodes of its movie. World is the one over a
 * movie; the tests make others.
 */
class NodeSource {
public:
	virtual ~NodeSource() {}

	virtual MovieFormat format() const = 0;
	virtual uint nodeCount() const = 0;
	virtual const NodeEntry &nodeAt(uint index) const = 0;
	virtual const NodeEntry *findNode(uint32 id) const = 0;

	virtual uint32 defaultNodeId() const = 0;

	/** The imaging settings that a node sets for a mode when it is entered. */
	virtual const ImagingSettings &imaging(ImagingMode mode) const = 0;

	/** Read a node, with the answers of World::loadNode(). */
	virtual int32 loadNode(uint32 id, NodeData &data) = 0;

	/** A cursor that the movie carries for its hot spots, as World::readCursor(). */
	virtual bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const { return false; }
};

/**
 * Makes the views of the nodes, and answers what depends on the kind of view
 * that it made: the player works with the NodeView of the base class and asks
 * the factory for the rest.
 */
class ViewFactory {
public:
	virtual ~ViewFactory() {}

	/**
	 * Make the view of a node: its images are decoded.
	 *
	 * @param node  The node as it was loaded.
	 * @return the view, 0 when the node cannot be shown
	 */
	virtual NodeView *createView(const NodeData &node) = 0;

	/**
	 * How much of the pan a picture of a panorama covers.
	 *
	 * @param view  A view that createView() made.
	 * @return the horizontal field of view in radians, 0 when it is not known
	 */
	virtual float horizontalFieldOfView(NodeView &view) { return 0.0f; }

	/**
	 * The angles that a view had before the last call that moved each of them,
	 * from which a swing starts.
	 *
	 * @param view   A view that createView() made.
	 * @param state  Receives the angles.
	 * @return false when the view does not keep them
	 */
	virtual bool previousViewState(NodeView &view, ViewState &state) { return false; }

	/**
	 * The frame that a view of an object shows.
	 *
	 * @param view  A view that createView() made.
	 * @param box   The box of the image track in the picture.
	 * @return false when the view is not the view of an object
	 */
	virtual bool objectFrame(NodeView &view, const Common::Rect &box, ObjectFrame &frame) { return false; }

	/**
	 * Tell the view of an object where the image track lies: the box that its zoom and its centre are worked out in.
	 *
	 * @param view  A view that createView() made.
	 */
	virtual void setObjectBox(NodeView &view, const Common::Rect &box) {}

	/** The cell of the grid of an object that an angle falls in. */
	virtual void objectCell(NodeView &view, float pan, float tilt, int &row, int &column) {
		row = column = 0;
	}

	/** The angles of the centre of a cell of the grid of an object. */
	virtual void objectAngles(NodeView &view, int row, int column, float &pan, float &tilt) {
		pan = tilt = 0.0f;
	}

	/** Show another state of an object: 1 to the number of states. */
	virtual void setObjectViewState(NodeView &view, uint16 state) {}

	/**
	 * The view of an object as an object view, which keeps the animation, the rates and the view
	 * states that a host can read and set.
	 *
	 * @param view  A view that createView() made.
	 * @return the object view, 0 for the view of a panorama
	 */
	virtual ObjectView *objectView(NodeView &view) { return nullptr; }
};

class WorldNodes : public NodeSource {
public:
	/**
	 * @param world  The world; it belongs to this object.
	 */
	explicit WorldNodes(World *world) : _world(world) {}

	MovieFormat format() const override { return _world->format(); }
	uint nodeCount() const override { return _world->nodeCount(); }
	const NodeEntry &nodeAt(uint index) const override { return _world->nodeAt(index); }
	const NodeEntry *findNode(uint32 id) const override { return _world->findNode(id); }
	uint32 defaultNodeId() const override { return _world->defaultNodeId(); }
	const ImagingSettings &imaging(ImagingMode mode) const override { return _world->imaging(mode); }
	int32 loadNode(uint32 id, NodeData &data) override { return _world->loadNode(id, data); }
	bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const override { return _world->readCursor(type, id, data); }

private:
	Common::ScopedPtr<World> _world;
};

} // End of namespace QuickTimeVr

#endif
