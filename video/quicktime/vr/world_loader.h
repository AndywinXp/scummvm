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

#ifndef VIDEO_QUICKTIME_VR_WORLD_LOADER_H
#define VIDEO_QUICKTIME_VR_WORLD_LOADER_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/world.h"

/**
 * @file
 * What the readers of the two file formats have in common: the interface that
 * World drives them through, and the rules that both apply to the angles and
 * the images of a node.
 */

namespace QuickTimeVr {

/**
 * What a loader reads once for the whole movie: the table of nodes and the
 * imaging settings.
 */
struct WorldHeader {
	uint32 defaultNodeId;
	Common::Array<NodeEntry> nodes;
	ImagingSettings staticImaging;
	ImagingSettings motionImaging;

	WorldHeader() : defaultNodeId(0) {}
};

/** The reader of one file format. World owns one and asks it for the nodes. */
class WorldLoader {
public:
	virtual ~WorldLoader() {}

	/**
	 * Read what the movie says about its nodes.
	 *
	 * @param header  Receives the table of nodes.
	 * @param error   Receives kErrNone, or why the movie was refused.
	 * @return false when the movie is not a usable QuickTime VR movie
	 */
	virtual bool readWorld(WorldHeader &header, int32 &error) = 0;

	/**
	 * Read one node.
	 *
	 * @param entry  The node, as readWorld() listed it.
	 * @param data   Receives the node; its entry is set already.
	 * @return kErrNone, kErrInvalidNodeType or kErrBadNodeData
	 */
	virtual int32 loadNode(const NodeEntry &entry, NodeData &data) = 0;

	/**
	 * The data of a cursor that the world of the movie carries: a child of its list of cursors.
	 *
	 * @param type  'crsr' for a colour cursor, 'CURS' for one of two colours.
	 * @param id    The id that the hot spot names.
	 * @param data  Receives the resource as it was stored, in big-endian order.
	 * @return false when the world has no such cursor
	 */
	virtual bool readCursor(QuickTime::OSType type, int32 id, Common::Array<byte> &data) const { return false; }
};

/**
 * Make the reader of the movies that have a 'qtvr' track: the second format.
 */
WorldLoader *createVr2Loader(MovieSource &source, QuickTime::Version version);

/**
 * Make the reader of the panoramas of the first format, which keep their nodes
 * in a track of the 'STpn' handler.
 */
WorldLoader *createPanorama1Loader(MovieSource &source, QuickTime::Version version);

/**
 * Make the reader of the objects of the first format, which keep a 'NAVG' item
 * in the user data of the movie.
 */
WorldLoader *createObject1Loader(MovieSource &source, QuickTime::Version version);

/**
 * The angles of a panorama sample as a file gives them, in degrees, before the
 * rules of the loader are applied.
 */
struct PanoramaAngles {
	float minPan;
	float maxPan;
	float minTilt;
	float maxTilt;
	float minFieldOfView;
	float maxFieldOfView;
	float defaultPan;
	float defaultTilt;
	float defaultFieldOfView;

	PanoramaAngles() : minPan(0.0f), maxPan(0.0f), minTilt(0.0f), maxTilt(0.0f), minFieldOfView(0.0f), maxFieldOfView(0.0f), defaultPan(0.0f),
		defaultTilt(0.0f), defaultFieldOfView(0.0f) {}

	bool finite() const;
};

/**
 * Apply the rules of the loader to the angles of a panorama sample and store
 * them as radians.
 *
 * A pan that does not end after it starts wraps once around, twice at most; a
 * tilt given the wrong way round is swapped; a field of view that is not above
 * 0 is replaced by what the tilt range allows (the largest), by a twentieth of
 * the largest (the smallest) or by three quarters of the largest (the default);
 * the defaults are brought into their ranges.
 *
 * @param folded  True when the release folds the angle constant into one (5.02).
 * @param sample  Receives the angles; the ranges of the constraints are given
 *                the same values as the limits.
 */
void settlePanoramaAngles(const PanoramaAngles &angles, bool folded, PanoramaSample &sample);

/**
 * The rectangle that a record of a hot spot gives with its four sides, as they
 * are written. A hot spot that crosses the seam of a panorama has its left side
 * to the right of its right side, which makes the rectangle an invalid one for
 * the functions that need one.
 */
Common::Rect hotSpotRect(int16 top, int16 left, int16 bottom, int16 right);

/**
 * The size of the tiles of an image: the size of the picture of the first
 * sample.
 *
 * @param track        The track of the tiles; it must be a video track.
 * @return false when the track has no such sample or its pictures have no size
 */
bool firstTileSize(const QuickTime::TrackInfo &track, uint32 firstSample, uint16 &width, uint16 &height);

/**
 * Describe the tiles of an image: the track, the first sample and the size of
 * a tile, which is the size of the picture of the first sample.
 *
 * @param imageWidth    The size of the whole image as it is stored.
 * @param imageHeight   The size of the whole image as it is stored.
 * @param verticalFile  Whether the file stores the image turned by a quarter.
 * @return false when the track is not a video track, has no such sample or its
 *         pictures have no size
 */
bool describeTiles(const QuickTime::TrackInfo &track, uint32 firstSample, uint32 imageWidth, uint32 imageHeight, bool verticalFile, TileSetInfo &set);

/**
 * The first sample of an image track that shows with a node.
 *
 * @param nodeStart  The movie time at which the node starts.
 * @param sample     Receives the sample, counted from 0.
 */
bool firstTileSample(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue nodeStart, uint32 &sample);

/**
 * Read a string of a string atom of a container.
 *
 * The atom holds a usage, the length of the text and the text; an atom of the
 * encoding kind with the same id says how to read it. The text is returned as
 * UTF-8.
 *
 * @param first      The atom to look in first; 0 is the root.
 * @param second     The atom to look in when the first has no such string.
 * @param id         The id of the string; 0 means no string.
 * @return the text, empty when there is none
 */
Common::String readStringAtom(const QuickTime::AtomContainer &container, QuickTime::AtomContainer::Atom first, QuickTime::AtomContainer::Atom second,
		int32 id);

} // End of namespace QuickTimeVr

#endif
