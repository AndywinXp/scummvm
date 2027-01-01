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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_MOVIE_H
#define VIDEO_QUICKTIME_VR_LEGACY_MOVIE_H

#include "common/array.h"
#include "common/rect.h"
#include "common/str.h"

#include "video/quicktime/vr/source.h"

/**
 * @file
 * What the first-generation players read of a movie of the first file format.
 *
 * A panorama is a video track of tiles of the image, optionally a second video
 * track of tiles of the hot spot ids, and a track of the handler 'STpn' whose
 * samples are the nodes. All the angles of the file are 16.16 numbers of degrees
 * and are kept as they are; the players convert them as the original did.
 */

namespace QuickTimeVr {

/** The record of a hot spot of a node sample. */
struct LegacyHotSpotRecord {
	uint16 id;
	uint16 flags;
	uint32 type;             // 'link', 'navg', 'stil' or 'misc'.
	int32 targetNode;        // The id of a link or of a navigation record.
	int32 pan;
	int32 tilt;
	int32 fieldOfView;
	int16 top;
	int16 left;
	int16 bottom;
	int16 right;
	int32 nameId;
	int32 cursorId;
	uint32 interactionFlags;
	uint32 actionType;
	int32 nameOffset;        // Where the name lies in the string table.
};

/** The record of a link of a node sample: where it takes the view. */
struct LegacyLinkRecord {
	uint16 id;
	uint16 flags;
	uint32 type;
	int32 targetNode;
	int32 pan;
	int32 tilt;
	int32 fieldOfView;
	uint32 actionType;
	int32 nameOffset;
};

/** The record of a navigation hot spot of a node sample. */
struct LegacyNavigationRecord {
	uint16 nodeId;
	uint16 flags;
	uint32 type;
	int32 pan;
	int32 tilt;
	int32 fieldOfView;
	int16 zoomTop;
	int16 zoomLeft;
	int16 zoomBottom;
	int16 zoomRight;
	int32 nameOffset;
};

/** The header of a node sample. */
struct LegacyNodeHeader {
	int32 nodeId;
	int32 defaultPan;
	int32 defaultTilt;
	int32 defaultFieldOfView;
	int32 minPan;
	int32 minTilt;
	int32 minFieldOfView;
	int32 maxPan;
	int32 maxTilt;
	int32 maxFieldOfView;
	uint16 flags;
	int32 nameOffset;

	LegacyNodeHeader() : nodeId(0), defaultPan(0), defaultTilt(0), defaultFieldOfView(0), minPan(0), minTilt(0), minFieldOfView(0), maxPan(0),
		maxTilt(0), maxFieldOfView(0), flags(0), nameOffset(0) {}
};

/** What a node sample says. */
struct LegacyNodeSample {
	LegacyNodeHeader header;
	Common::Array<LegacyHotSpotRecord> hotSpots;
	Common::Array<LegacyLinkRecord> links;
	Common::Array<LegacyNavigationRecord> navigation;
	Common::Array<byte> strings;   // The atom of the string table, whose header is counted by the offsets.

	/**
	 * The Pascal string that lies at an offset of the string table, empty for
	 * none.
	 */
	Common::String stringAt(int32 offset) const;
};

/**
 * The geometry that the description of the panorama track gives, the same for
 * every node.
 */
struct LegacyPanoramaGeometry {
	uint32 imageTrackIds[8];   // The track of the tiles of the image, for each level of resolution.
	uint32 hotSpotTrackId;     // The track of the tiles of the hot spot ids, 0 for none.
	int32 panStart;            // The pan range of the image.
	int32 panEnd;
	int32 upperTilt;           // The tilt range of the image.
	int32 lowerTilt;
	int32 minFieldOfView;
	int32 maxFieldOfView;
	uint32 imageWidth;         // The size of the whole image as it is stored, in pixels.
	uint32 imageHeight;
	uint32 hotSpotImageHeight;
	uint32 hotSpotImageWidth;
	uint16 hotSpotTileRows;
	uint16 hotSpotTileColumns;

	LegacyPanoramaGeometry();
};

/**
 * A reference of the panorama track to a node: its id and the time of the node.
 */
struct LegacyNodeReference {
	int32 id;
	uint32 time;
};

/**
 * A movie of the first file format with panoramas.
 *
 * It knows the nodes of the 'STpn' track, the geometry and the tracks of the
 * tiles. It reads samples through the source of the movie and keeps no data
 * of the tiles.
 */
class LegacyPanoramaMovie {
public:
	~LegacyPanoramaMovie();

	/**
	 * Read the tracks of a movie.
	 *
	 * @param source      The movie; it must outlive this object.
	 * @param resolution  The level of resolution to use, counted from 0; a level
	 *                    without a track of tiles takes the next one below.
	 * @return the movie, 0 when it lacks the panorama track, its description or
	 *         the track of the image
	 */
	static LegacyPanoramaMovie *open(MovieSource &source, uint resolution);

	const LegacyPanoramaGeometry &geometry() const { return _geometry; }

	uint resolutionLevel() const { return _resolution; }

	/** The size of the picture of a tile, which is the size of its track. */
	int tileWidth() const { return _tileWidth; }
	int tileHeight() const { return _tileHeight; }

	/** The size of the track of the panorama, which is the size of the view. */
	Common::Rect trackRect() const { return _trackRect; }

	/**
	 * The size of the picture of a tile of the hot spot ids, 0 without a track.
	 */
	int hotSpotTileWidth() const { return _hotSpotTileWidth; }
	int hotSpotTileHeight() const { return _hotSpotTileHeight; }

	/** The track of the tiles of the image that is used. */
	const QuickTime::TrackInfo *imageTrack() const { return _imageTrack; }
	const QuickTime::TrackInfo *hotSpotTrack() const { return _hotSpotTrack; }

	/** Whether the track has the info atom with the references to the nodes. */
	bool hasInfo() const { return _hasInfo; }
	const Common::String &name() const { return _name; }
	int32 defaultNodeId() const { return _defaultNode; }
	int32 defaultZoom() const { return _defaultZoom; }

	/** The number of the nodes that the movie names. */
	uint referenceCount() const { return _references.size(); }
	const LegacyNodeReference &reference(uint index) const { return _references[index]; }

	/**
	 * The number of the sample of the first node whose id is not below the one
	 * that is asked for, counted from 1. A movie that names no nodes has one,
	 * and an id above all of them gives the first.
	 */
	int32 nodeSampleNumber(int32 id) const;

	/** The id of that node. */
	int32 nodeId(int32 id) const;

	/**
	 * Read the sample of a node.
	 *
	 * @param id      The id of the node, as nodeId() answers it.
	 * @return false when the sample cannot be read or has no header
	 */
	bool readNodeSample(int32 id, LegacyNodeSample &sample);

	/** The 1-based number of the sample of a tile of the image of a node. */
	int32 tileSampleBase(int32 id, int tileRows, int tileColumns) const;

private:
	LegacyPanoramaMovie(MovieSource &source);

	bool readDescription(const QuickTime::TrackInfo &track);
	void readInfo(const QuickTime::TrackInfo &track);

	MovieSource &_source;
	const QuickTime::TrackInfo *_panoramaTrack;
	const QuickTime::TrackInfo *_imageTrack;
	const QuickTime::TrackInfo *_hotSpotTrack;
	LegacyPanoramaGeometry _geometry;
	uint _resolution;
	int _tileWidth;
	int _tileHeight;
	int _hotSpotTileWidth;
	int _hotSpotTileHeight;
	Common::Rect _trackRect;
	bool _hasInfo;
	Common::String _name;
	int32 _defaultNode;
	int32 _defaultZoom;
	Common::Array<LegacyNodeReference> _references;
};

/**
 * The record that the 'NAVG' atom of an object movie of the first file format
 * holds. The two modules that read it use different parts of it.
 */
struct LegacyObjectRecord {
	int columns;
	int rows;
	int viewStates;
	int framesPerView;
	int frameDuration;
	int navigationMode;
	int animationFlags;
	int32 mouseMotionScale;   // 16.16.
	int32 minPan;
	int32 maxPan;
	int32 minTilt;
	int32 maxTilt;
	int32 defaultPan;
	int32 defaultTilt;

	LegacyObjectRecord() : columns(0), rows(0), viewStates(0), framesPerView(0), frameDuration(0), navigationMode(0), animationFlags(0),
		mouseMotionScale(0), minPan(0), maxPan(0), minTilt(0), maxTilt(0), defaultPan(0), defaultTilt(0) {}
};

/**
 * Read the 'NAVG' atom of a movie.
 *
 * @param record  Receives the record; an atom that is shorter than the record
 *                reads as zero beyond its end.
 * @param length  Receives the number of bytes of the atom.
 * @return false when the movie has no such atom
 */
bool readObjectRecord(const QuickTime::MovieInfo &info, LegacyObjectRecord &record, uint &length);

} // End of namespace QuickTimeVr

#endif
