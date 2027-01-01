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

#ifndef VIDEO_QUICKTIME_VR_WORLD_H
#define VIDEO_QUICKTIME_VR_WORLD_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/rect.h"
#include "common/str.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/types.h"

/**
 * @file
 * The data of a QuickTime VR movie as typed structures: the world with its
 * nodes, and for each node the hot spots, the geometry of its images and the
 * limits of its view. Both file formats end up here, so that nothing above
 * this file knows which one a movie has. Every angle is in radians (the file
 * holds degrees), every float is the 32-bit value the original kept.
 */

namespace QuickTimeVr {

class WorldLoader;

/**
 * Where the pieces of one image are: a run of samples of an image track, one
 * sample for each tile.
 *
 * The image is stored turned by a quarter: its width is the extent of the
 * scene from top to bottom and its height is the extent around the pan.
 * A cube has no such image: its tiles are the faces, which are as many tiles
 * across and one down.
 */
struct TileSetInfo {
	uint32 trackId;        // The track whose samples are the tiles; 0 when the node has no such image.
	uint32 firstSample;    // The sample of the first tile of the node, counted from 0.
	uint32 imageWidth;     // The size of the whole image as it is stored, in pixels.
	uint32 imageHeight;
	uint16 tileWidth;      // The size of one tile: the picture of the first tile sample.
	uint16 tileHeight;
	uint16 tilesAcross;    // How many tiles make the width of the image.
	uint16 tilesDown;      // How many make its height.
	bool verticalLayout;   // True: stored turned by a quarter, tiles numbered along the rows; false: stored upright, numbered down the columns.

	TileSetInfo() : trackId(0), firstSample(0), imageWidth(0), imageHeight(0), tileWidth(0), tileHeight(0), tilesAcross(0), tilesDown(0),
		verticalLayout(true) {}
};

struct LinkTarget {
	uint32 nodeId;
	uint32 validMask;   // Which parts of the new view the link gives: 1 pan, 2 tilt, 4 field of view, 8 centre.
	float pan;
	float tilt;
	float fieldOfView;  // 0 keeps the field of view that the view has.
	float centerX;
	float centerY;

	LinkTarget() : nodeId(0), validMask(0), pan(0.0f), tilt(0.0f), fieldOfView(0.0f), centerX(0.0f), centerY(0.0f) {}
};

/** A hot spot of a node: a part of the picture that answers the pointer. */
struct HotSpot {
	uint32 id;                 // 1 to 255: the value of its pixels in the hot spot image.
	QuickTime::OSType type;    // kHotSpotLink, kHotSpotUrl, kHotSpotUndefined or kHotSpotNavigation.
	Common::String name;       // Shown while the pointer is over it.
	int32 cursorIds[3];        // The cursors for the pointer over it, pressed on it and released on it.
	float bestPan;             // The view that shows it best: used to bring it into view.
	float bestTilt;
	float bestFieldOfView;
	float bestCenterX;
	float bestCenterY;
	Common::Rect bounds;       // Its rectangle in the image, as the file writes it: left may be greater than right when it crosses the seam.
	uint32 flags;
	LinkTarget link;           // For a link.
	Common::String url;        // For an address.

	HotSpot() : id(0), type(0), bestPan(0.0f), bestTilt(0.0f), bestFieldOfView(0.0f), bestCenterX(0.0f), bestCenterY(0.0f), flags(0) {
		cursorIds[0] = cursorIds[1] = cursorIds[2] = 0;
	}
};

/**
 * One face of a cube: its orientation as a quaternion, and where its centre
 * lies.
 */
struct CubicFace {
	float w;
	float x;
	float y;
	float z;
	float centerX;  // Where the axis of the face meets it, as a fraction of its half size.
	float centerY;
	float aspect;
	float skew;

	CubicFace() : w(1.0f), x(0.0f), y(0.0f), z(0.0f), centerX(0.0f), centerY(0.0f), aspect(1.0f), skew(0.0f) {}
};

/**
 * What the panorama sample of a node says: the limits of the view, the images,
 * and for a cube its faces.
 *
 * The angles are the ones of the file after the rules of the loader: a pan that
 * ends before it starts wraps once around, a tilt given the wrong way round is
 * swapped, a field of view of 0 is replaced by what the tilt range allows, and
 * the defaults are brought into their ranges.
 */
struct PanoramaSample {
	float minPan;
	float maxPan;
	float minTilt;
	float maxTilt;
	float minFieldOfView;
	float maxFieldOfView;
	float defaultPan;
	float defaultTilt;
	float defaultFieldOfView;
	uint8 constraintMask;               // Which ranges below replace the limits: 1 pan, 2 tilt, 4 field of view.
	float constraintMin[3];             // Pan, tilt and field of view.
	float constraintMax[3];
	QuickTime::OSType panoramaType;     // 'vcyl', 'hcyl', 'cube' or 0 when the sample does not say.
	bool cubic;
	TileSetInfo scene;                  // The picture of the panorama: for a cube one tile for each face.
	TileSetInfo hotSpots;               // The picture of the hot spot ids; trackId 0 for none.
	Common::Array<CubicFace> faces;     // A cube: the faces in the order of their tiles; empty for the six default faces.

	PanoramaSample() : minPan(0.0f), maxPan(0.0f), minTilt(0.0f), maxTilt(0.0f), minFieldOfView(0.0f), maxFieldOfView(0.0f), defaultPan(0.0f),
		defaultTilt(0.0f), defaultFieldOfView(0.0f), constraintMask(0), panoramaType(0), cubic(false) {
		for (int i = 0; i < 3; i++)
			constraintMin[i] = constraintMax[i] = 0.0f;
	}
};

/**
 * How an object answers the mouse: the kinds of user interface of an object
 * movie.
 */
enum ObjectInterface {
	kObjectGrabberScroller = 1,
	kObjectOldJoystick = 2,
	kObjectJoystick = 3,
	kObjectGrabber = 4,
	kObjectAbsolute = 5
};

/** The bits of ObjectSample::animationSettings. */
enum ObjectAnimationBits {
	kAnimateViewFrames = 1 << 0,
	kPalindromeViewFrames = 1 << 1,
	kStartFirstViewFrame = 1 << 2,
	kAnimateViews = 1 << 3,
	kPalindromeViews = 1 << 4,
	kSyncViewToFrameRate = 1 << 5,
	kDontLoopViewFrames = 1 << 6,
	kPlayEveryViewFrame = 1 << 7,
	kStreamingViews = 1 << 8
};

/** The bits of ObjectSample::controlSettings. */
enum ObjectControlBits {
	kWrapPan = 1 << 0,
	kWrapTilt = 1 << 1,
	kCanZoom = 1 << 2,
	kReverseHorizontal = 1 << 3,
	kReverseVertical = 1 << 4,
	kSwapHorizontalVertical = 1 << 5,
	kTranslation = 1 << 6
};

/**
 * What the object sample of a node says: the grid of views, the limits and the
 * defaults of the view, and how it animates.
 *
 * The views of an object are the frames of one image track, a grid of rows and
 * columns for each view state, one view after the other. The minimum tilt is
 * below the maximum: row 0 of the grid is at the maximum.
 */
struct ObjectSample {
	uint16 interface;          // An ObjectInterface.
	uint16 viewStateCount;
	uint16 defaultViewState;   // Counted from 1.
	uint16 mouseDownViewState;
	uint32 viewDuration;       // The duration of one view in the time scale of the image track.
	uint32 columns;
	uint32 rows;
	float mouseMotionScale;    // Degrees of turn for a drag across the view, as the file stores it.
	float minPan;
	float maxPan;
	float defaultPan;
	float minTilt;
	float maxTilt;
	float defaultTilt;
	float minFieldOfView;
	float fieldOfView;         // The field of view of the unzoomed image: the largest, and the reference of the zoom.
	float defaultFieldOfView;
	float defaultCenterX;
	float defaultCenterY;
	float viewRate;            // Views per second of the turn that plays by itself.
	float frameRate;           // The rate of the frames inside one view.
	uint32 animationSettings;  // ObjectAnimationBits.
	uint32 controlSettings;    // ObjectControlBits.
	uint32 imageTrackId;
	uint32 hotSpotTrackId;     // 0 for none.

	ObjectSample() : interface(kObjectGrabberScroller), viewStateCount(1), defaultViewState(1), mouseDownViewState(1), viewDuration(0), columns(1),
		rows(1), mouseMotionScale(0.0f), minPan(0.0f), maxPan(0.0f), defaultPan(0.0f), minTilt(0.0f), maxTilt(0.0f), defaultTilt(0.0f),
		minFieldOfView(0.0f), fieldOfView(0.0f), defaultFieldOfView(0.0f), defaultCenterX(0.0f), defaultCenterY(0.0f), viewRate(0.0f),
		frameRate(0.0f), animationSettings(0), controlSettings(0), imageTrackId(0), hotSpotTrackId(0) {}
};

/** What the world says about one node: how to find it. */
struct NodeEntry {
	uint32 id;
	QuickTime::OSType type;      // kNodePanorama or kNodeObject.
	QuickTime::TimeValue startTime;  // The movie time at which the samples of the node start.

	NodeEntry() : id(0), type(0), startTime(0) {}
};

/** The imaging properties that a node sets for a mode when it is entered. */
struct ImagingSettings {
	bool present;
	uint32 validFlags;   // Which of the values count: 1 correction, 2 quality, 4 direct drawing.
	uint32 correction;
	uint32 quality;
	uint32 directDraw;

	ImagingSettings() : present(false), validFlags(0), correction(0), quality(0), directDraw(0) {}
};

/** Everything that is known of a node once it is loaded. */
struct NodeData {
	NodeEntry entry;
	Common::String name;
	Common::Array<HotSpot> hotSpots;
	PanoramaSample panorama;   // Valid for a panorama node, and for a cube.
	ObjectSample object;       // Valid for an object node.
	QuickTime::AtomContainer info;   // The sample of the world track of the node: its hot spots and the scripts of its events. Empty when the format has none.
};

/**
 * The world of a QuickTime VR movie: its nodes and what a node holds.
 *
 * A movie of the first file format has no world atoms; the loader builds the
 * same description from what it has, one node for a panorama or an object, or
 * the nodes of the node table of a panorama. Nodes are loaded one at a time,
 * when the view goes to them.
 */
class World {
public:
	~World();

	/**
	 * Read the world of a movie.
	 *
	 * @param source  The movie; it must outlive the world.
	 * @return the world, 0 when the movie is not a QuickTime VR movie or its
	 *         world is damaged
	 */
	static World *open(MovieSource &source, QuickTime::Version version);

	/**
	 * Read the world of a movie and tell why it was refused.
	 *
	 * @param source  The movie; it must outlive the world.
	 * @param error   Receives kErrNone, or kErrBadVersion for a world that a
	 *                later version of the format wrote, or kErrBadNodeData for a
	 *                world that is damaged or lacks what a node needs.
	 * @return the world, 0 when it was refused
	 */
	static World *tryOpen(MovieSource &source, QuickTime::Version version, int32 &error);

	MovieFormat format() const { return _format; }

	QuickTime::Version version() const { return _version; }

	uint32 defaultNodeId() const { return _defaultNodeId; }

	uint nodeCount() const { return _nodes.size(); }

	/** The node at a place of the table, counted from 0. */
	const NodeEntry &nodeAt(uint index) const { return _nodes[index]; }

	/**
	 * The entry of a node.
	 *
	 * @param id  The id of the node; the special ids are not looked up.
	 * @return the entry, 0 for an id that is not in the table
	 */
	const NodeEntry *findNode(uint32 id) const;

	/**
	 * The settings that the nodes get for a mode when they are entered.
	 *
	 * @param mode  kImagingStatic or kImagingMotion.
	 */
	const ImagingSettings &imaging(ImagingMode mode) const { return mode == kImagingMotion ? _motion : _static; }

	/**
	 * Read a node: its name and hot spots, and the sample of its panorama or
	 * object track.
	 *
	 * @param id    The id of a node of the table.
	 * @return kErrNone, kErrNodeNotFound, kErrInvalidNodeType for a node that is
	 *         neither a panorama nor an object, or kErrBadNodeData
	 */
	int32 loadNode(uint32 id, NodeData &data);

	/**
	 * A cursor that the movie carries for its hot spots.
	 *
	 * @param type  'crsr' or 'CURS'.
	 * @return false when the movie has none by that id
	 */
	bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const;

private:
	World(QuickTime::Version version, MovieFormat format);

	QuickTime::Version _version;
	MovieFormat _format;
	uint32 _defaultNodeId;
	Common::Array<NodeEntry> _nodes;
	ImagingSettings _static;
	ImagingSettings _motion;
	Common::ScopedPtr<WorldLoader> _loader;
};

} // End of namespace QuickTimeVr

#endif
