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

#ifndef VIDEO_QUICKTIME_COMMON_ATOMS_H
#define VIDEO_QUICKTIME_COMMON_ATOMS_H

#include "common/array.h"
#include "common/stream.h"
#include "common/str.h"

#include "video/quicktime/types.h"

/**
 * @file
 * A QuickTime movie file as typed tables.
 *
 * The tables never refer to atoms or to byte offsets of the header. What the
 * file stores as 1-based numbers is converted as each field says. Times are
 * 32 bit like the ones of the legacy engines, in the time scale of the movie
 * or of the media as noted.
 */

namespace QuickTime {

/** The kind of media that a track holds, from the sub type of its handler. */
enum MediaKind {
	kMediaOther,
	kMediaVideo,    // 'vide'
	kMediaSound,    // 'soun'
	kMediaText,     // 'text'
	kMediaSprite,   // 'sprt'
	kMediaMusic,    // 'musi'
	kMediaMpeg,     // 'MPEG'
	kMediaTimecode, // 'tmcd'
	kMediaMovie     // 'moov': a track whose samples name movies that play in it
};

MediaKind mediaKindOf(OSType handlerSubType);

enum TrackFlags {
	kTrackEnabled = 1,
	kTrackInMovie = 2,
	kTrackInPreview = 4,
	kTrackInPoster = 8
};

struct ColorTableEntry {
	uint16 value;
	uint16 red;
	uint16 green;
	uint16 blue;
};

/**
 * A color table: the 'ctab' atom, or the table that follows an image
 * description. It holds a seed, flags and then one more entry than its size
 * field says.
 */
struct ColorTable {
	uint32 seed;
	uint16 flags;
	Common::Array<ColorTableEntry> entries;
	ColorTable() : seed(0), flags(0) {}
};

struct UserDataItem {
	OSType type;
	Common::Array<byte> data;
	UserDataItem() : type(0) {}
};

struct EditEntry {
	uint32 duration;  // Movie time scale.
	int32 mediaTime;  // Media time scale, -1 for an empty edit.
	Fixed rate;       // 16.16.
	EditEntry() : duration(0), mediaTime(0), rate(0x10000) {}
};

/** The preload hints of a track ('load'). */
struct LoadSettings {
	TimeValue startTime;  // Media time scale.
	TimeValue duration;
	uint32 flags;
	uint32 defaultHints;
	LoadSettings() : startTime(0), duration(0), flags(0), defaultHints(0) {}
};

/**
 * An atom that follows the fixed part of a sample description and that the
 * reader does not decode.
 */
struct DescExtension {
	OSType type;
	Common::Array<byte> data;
	DescExtension() : type(0) {}
};

/**
 * The ImageDescription of a video sample description.
 *
 * The fields that a short description does not hold are 0.
 */
struct VideoFields {
	uint16 version;
	uint16 revision;
	OSType vendor;
	uint32 temporalQuality;
	uint32 spatialQuality;
	uint16 width;
	uint16 height;
	Fixed hRes;       // 16.16, pixels per inch.
	Fixed vRes;
	uint32 dataSize;
	uint16 frameCount;
	Common::String compressorName;
	uint16 depth;     // Bits per pixel; 33 to 40 are grey levels of depth - 32.
	int16 clutId;     // 0: table in the description, -1: that of the depth, > 0: 'clut' resource.
	bool hasColorTable;
	ColorTable colorTable;
	VideoFields() : version(0), revision(0), vendor(0), temporalQuality(0), spatialQuality(0), width(0), height(0),
		hRes(0), vRes(0), dataSize(0), frameCount(0), depth(0), clutId(0), hasColorTable(false) {}
};

/**
 * The SoundDescription of a sound sample description, version 0, 1 or 2.
 */
struct SoundFields {
	uint16 version;
	uint16 revision;
	OSType vendor;
	uint16 channels;
	uint16 sampleSize;       // Bits per sample.
	int16 compressionId;
	uint16 packetSize;
	uint32 sampleRate;       // Unsigned 16.16; a version 2 rate is converted.
	double sampleRateFloat;  // The rate as a float, from version 2 or from sampleRate.
	uint32 samplesPerPacket; // Version 1; version 2 gives this and bytesPerPacket.
	uint32 bytesPerPacket;
	uint32 bytesPerFrame;    // Version 1.
	uint32 bytesPerSample;   // Version 1.
	uint32 formatFlags;      // Version 2.
	SoundFields() : version(0), revision(0), vendor(0), channels(0), sampleSize(0), compressionId(0), packetSize(0),
		sampleRate(0), sampleRateFloat(0.0), samplesPerPacket(0), bytesPerPacket(0), bytesPerFrame(0), bytesPerSample(0),
		formatFlags(0) {}
};

/**
 * An entry of the 'stsd' atom.
 *
 * The typed part that applies is the one of the kind. The bytes of every
 * description are kept, so that the media that the reader does not know can
 * decode them.
 */
struct SampleDescription {
	MediaKind kind;
	OSType format;
	uint16 dataRefIndex;  // 1-based.
	VideoFields video;
	SoundFields sound;
	Common::Array<DescExtension> extensions;  // Atoms after the fixed part, not the color table.
	Common::Array<byte> data;                 // All after the 16 byte header, as in the file.
	SampleDescription() : kind(kMediaOther), format(0), dataRefIndex(0) {}
};

/** An entry of the 'stts' atom: count samples of the same duration. */
struct TimeToSampleEntry {
	uint32 count;
	uint32 duration;  // Media time scale.
};

/** An entry of the 'stsc' atom. */
struct SampleToChunkEntry {
	uint32 firstChunk;       // 0-based; the file counts from 1.
	uint32 samplesPerChunk;
	uint32 descriptionId;    // 1-based.
};

struct SampleLocation {
	uint64 offset;
	uint32 size;
	uint32 chunk;          // 0-based.
	uint32 descriptionId;  // 1-based.
};

struct ChunkInfo {
	uint32 index;          // 0-based.
	uint32 firstSample;
	uint32 sampleCount;    // What 'stsc' says, which may reach past the samples of 'stsz'.
	uint64 offset;
	uint32 descriptionId;  // 1-based.
};

/**
 * The tables of an 'stbl' atom.
 *
 * Fill the public members, as the parser does, and call finish() once: every
 * lookup works on the tables that it derives. Samples and chunks are 0-based.
 */
class SampleTable {
public:
	bool hasStsd, hasStts, hasStsc, hasStsz, hasStco, hasStss;
	/**
	 * The count of 'stsd' was refused by the limits of the release, and no
	 * description was read.
	 */
	bool descriptionLimitExceeded;

	Common::Array<SampleDescription> descriptions;
	Common::Array<TimeToSampleEntry> timeToSample;
	Common::Array<SampleToChunkEntry> sampleToChunk;
	uint32 constantSize;                 // 'stsz': the size of every sample, 0 when sizes lists them.
	uint32 declaredSamples;              // 'stsz': the sample count.
	Common::Array<uint32> sizes;
	Common::Array<uint64> chunkOffsets;  // 'stco' or 'co64'.
	/**
	 * 'stss' in file order, 0-based. An entry 0 of the file becomes
	 * 0xFFFFFFFF.
	 */
	Common::Array<uint32> syncSamples;

	SampleTable();

	/** Derive the tables that the lookups use. */
	void finish();

	/**
	 * Check whether the atoms that a legacy loader needs are there: a valid
	 * 'stsd', 'stsc' with an entry, 'stsz' and 'stco', and 'stts' when the
	 * track is timed by its samples.
	 */
	bool isComplete(bool needTiming) const;

	uint32 sampleCount() const { return _sampleCount; }

	/** Number of samples that 'stts' gives a time. */
	uint64 timedSampleCount() const { return _timedSamples; }

	/** Sum of the sample durations, in the media time scale. */
	uint64 totalDuration() const { return _timedDuration; }

	bool timingCoversAllSamples() const { return _timedSamples >= _sampleCount; }

	bool chunksCoverAllSamples() const { return _coveredSamples >= _sampleCount; }

	/**
	 * Get the start and the duration of a sample, in the media time scale.
	 *
	 * @return false when 'stts' does not reach the sample.
	 */
	bool sampleTiming(uint32 sample, uint64 &start, uint32 &duration) const;

	/**
	 * Get the last sample that starts at or before a time.
	 *
	 * @return the sample, 0 for earlier times and for a table without samples.
	 */
	uint32 sampleAtTime(int64 mediaTime) const;

	/** Get the size of a sample, 0 beyond the last. */
	uint32 sampleSize(uint32 sample) const;

	/**
	 * Get where a sample is and which description it uses.
	 *
	 * @return false when no chunk holds the sample.
	 */
	bool sampleLocation(uint32 sample, SampleLocation &location) const;

	uint32 chunkCount() const { return _chunkCount; }

	bool chunk(uint32 index, ChunkInfo &info) const;

	bool chunkOfSample(uint32 sample, ChunkInfo &info) const;

	/**
	 * Check whether a sample is a sync sample.
	 *
	 * All the samples are when there is no 'stss'.
	 */
	bool isSyncSample(uint32 sample) const;

	bool syncSampleAtOrBefore(uint32 sample, uint32 &sync) const;

	bool syncSampleAfter(uint32 sample, uint32 &sync) const;

	/**
	 * Get a description by the 1-based id that 'stsc' uses.
	 *
	 * @return the description, or null for an id out of range.
	 */
	const SampleDescription *description(uint32 id) const;

private:
	struct TimeRun {
		uint64 firstSample;
		uint64 start;
		uint32 duration;
		uint32 count;
	};

	struct ChunkRun {
		uint64 firstSample;
		uint32 firstChunk;
		uint32 chunkCount;
		uint32 samplesPerChunk;
		uint32 descriptionId;
	};

	uint32 _sampleCount;
	uint64 _timedSamples;
	uint64 _timedDuration;
	uint64 _coveredSamples;
	uint32 _chunkCount;
	Common::Array<TimeRun> _timeRuns;
	Common::Array<ChunkRun> _chunkRuns;
	Common::Array<uint64> _sizePrefix;  // Sizes of the samples before each one; only for a table of sizes.
	Common::Array<uint32> _sync;        // Sorted and in range.

	uint64 bytesBefore(uint32 sample) const;
	const ChunkRun *runOfSample(uint32 sample) const;
};

/** A handler of a media ('mhlr') or of its data ('dhlr'). */
struct HandlerInfo {
	OSType type;
	OSType subType;       // The media type for a media handler.
	OSType manufacturer;
	uint32 flags;
	uint32 flagsMask;
	Common::String name;
	HandlerInfo() : type(0), subType(0), manufacturer(0), flags(0), flagsMask(0) {}
};

/** An entry of the 'dref' atom. */
struct DataRefEntry {
	OSType type;      // 'alis', 'rsrc' or 'url '.
	uint32 flags;     // Bit 0: the data is in the movie file itself.
	Common::Array<byte> data;
	DataRefEntry() : type(0), flags(0) {}

	bool selfContained() const { return (flags & 1) != 0; }
};

/**
 * What a track refers to in other tracks (the 'tref' atom): one entry per kind
 * of reference, such as 'tmcd' for the time code of a track or 'ssrc' for the
 * track that modifies it.
 */
struct TrackReference {
	OSType type;
	Common::Array<uint32> trackIds;  // The tracks that are referred to, in the order of the file.
	TrackReference() : type(0) {}
};

struct MediaInfo {
	bool hasMdhd;
	bool hasHdlr;
	TimeScale timeScale;
	uint32 duration;          // Media time scale.
	uint16 language;
	uint16 quality;
	uint32 creationTime;
	uint32 modificationTime;
	HandlerInfo handler;      // The handler of the media.
	HandlerInfo dataHandler;  // The handler of the data, in 'minf'.
	OSType type;              // The sub type of handler.
	MediaKind kind;

	uint16 graphicsMode;      // From 'vmhd' or 'gmin'.
	uint16 opColor[3];        // Likewise.
	int16 balance;            // From 'smhd' or 'gmin'.

	Common::Array<DataRefEntry> dataRefs;
	SampleTable samples;

	/**
	 * A cloned media ('clon' in the 'mdia' of 5.02): the id of the track whose sample table and
	 * data references this media shares, 0 for a media of its own, and the flags of the atom.
	 * The parser has already given this media the tables of that track.
	 */
	uint32 cloneSourceTrackId;
	uint32 cloneFlags;

	/**
	 * The content of the 'imap' atom of the media: the inputs that other tracks
	 * make to this one, as a QuickTime atom container.
	 */
	Common::Array<byte> inputMap;

	/**
	 * The content of the 'code' atom of the media information ('minf'): the
	 * properties of the media as a QuickTime atom container. A sprite track keeps
	 * its background colour and its other settings there.
	 */
	Common::Array<byte> propertyAtoms;

	/**
	 * The atoms of the generic media header ('gmhd') besides 'gmin': the
	 * information that belongs to one kind of media, such as 'tmcd' for the
	 * time code display of a time code track. The data is the atom's content.
	 */
	Common::Array<UserDataItem> mediaInfoAtoms;

	MediaInfo();
};

struct TrackInfo {
	bool hasTkhd;
	uint32 id;
	uint32 flags;          // TrackFlags.
	uint32 creationTime;
	uint32 modificationTime;
	uint32 duration;       // Movie time scale.
	int16 layer;
	uint16 alternateGroup;
	int16 volume;          // 8.8.
	Matrix matrix;
	Fixed width;           // 16.16.
	Fixed height;

	bool hasEditList;
	Common::Array<EditEntry> edits;

	Common::Array<byte> clip;   // The 'crgn' of 'clip': a QuickDraw region.

	/**
	 * The matte of the track, not decoded: a 'kmat' atom, which holds a version and flags word, the
	 * image description and the compressed picture. It is the content of the 'matt' atom, or the
	 * 'cmat' atom of the 'clip' atom made into the same form.
	 */
	Common::Array<byte> matte;
	bool hasLoad;
	LoadSettings load;
	Common::Array<UserDataItem> userData;
	Common::Array<TrackReference> references;  // The 'tref' atom.

	MediaInfo media;

	TrackInfo();

	bool enabled() const { return (flags & kTrackEnabled) != 0; }
	bool inMovie() const { return (flags & kTrackInMovie) != 0; }

	/**
	 * The references of one kind.
	 *
	 * @return the reference, or 0 when the track makes none of that kind.
	 */
	const TrackReference *reference(OSType type) const;
};

/**
 * One check that a target of a reference movie asks of the machine: the 'rmvc', 'rmcd' and
 * 'rmcr' atoms, in the order of the file.
 */
struct ReferenceCheck {
	enum Kind {
		kVersion,   // 'rmvc': a value of the system information
		kComponent, // 'rmcd': a component that has to be there
		kCpuRating  // 'rmcr': the rating of the processor
	};

	Kind kind;
	OSType selector;      // kVersion: the selector of the system information
	uint32 value;         // kVersion
	uint32 mask;          // kVersion
	int16 checkType;      // kVersion: 0 at least the value, 1 the masked bits equal the value
	OSType type;          // kComponent: the description of the component and its least version
	OSType subType;
	OSType manufacturer;
	uint32 flags;         // kComponent; kCpuRating: the flags that the machine must not have
	uint32 flagsMask;
	uint32 minimumVersion;
	uint16 rating;        // kCpuRating
	ReferenceCheck() : kind(kVersion), selector(0), value(0), mask(0), checkType(0), type(0), subType(0), manufacturer(0), flags(0),
		flagsMask(0), minimumVersion(0), rating(0) {}
};

/**
 * One 'rmda' atom of a reference movie ('rmra'): a place where the movie can be found and what
 * the machine has to be like for the place to be used.
 */
struct ReferenceMovieEntry {
	bool hasTarget;       // the 'rdrf' atom was there
	DataRefEntry target;  // its flags (bit 0: the movie is the file itself), type and data reference
	bool hasDataRate;     // 'rmdr'
	uint32 dataRate;      // bytes per second
	uint32 quality;       // 'rmqu'
	uint16 language;      // 'rmla', 0xFFFF for any
	uint16 cpuSpeed;      // 'rmcs', 0 for any
	bool hasNetworkTypes; // 'rnet' (5.02)
	Common::Array<uint32> networkTypes;
	Common::Array<ReferenceCheck> checks;
	ReferenceMovieEntry() : hasTarget(false), hasDataRate(false), dataRate(0), quality(0), language(0xFFFF), cpuSpeed(0), hasNetworkTypes(false) {}
};

struct MovieInfo {
	TimeScale timeScale;
	uint32 duration;        // Movie time scale.
	uint32 creationTime;    // Seconds since 1904.
	uint32 modificationTime;
	Fixed preferredRate;
	int16 preferredVolume;  // 8.8.
	Matrix matrix;
	TimeValue previewTime;
	TimeValue previewDuration;
	TimeValue posterTime;
	TimeValue selectionTime;
	TimeValue selectionDuration;
	TimeValue currentTime;
	uint32 nextTrackId;

	Common::Array<byte> clip;  // The 'crgn' of the 'clip' of the movie: a QuickDraw region.
	bool headerWasCompressed;  // The 'moov' came out of a 'cmov'.
	bool hasColorTable;
	ColorTable colorTable;     // The 'ctab' of the movie.
	Common::Array<UserDataItem> userData;
	Common::Array<TrackInfo> tracks;

	/**
	 * The places that a reference movie ('rmra') names, in the order of the file; empty for a
	 * movie that holds its header. Only parseMovieOrReference() reads them.
	 */
	Common::Array<ReferenceMovieEntry> references;

	/**
	 * The place that a shortcut movie ('mdra' with its 'dref') names. Only
	 * parseMovieOrReference() reads it.
	 */
	bool hasShortcut;
	DataRefEntry shortcut;

	MovieInfo();

	const TrackInfo *trackById(uint32 id) const;

	/** Whether this is a movie that only says where another movie is. */
	bool isReference() const { return timeScale == 0 && (hasShortcut || !references.empty()); }
};

/**
 * Read the movie header of a file.
 *
 * The 'moov' atom may be anywhere in the file, in the clear or compressed in
 * a 'cmov'. Atoms with 64 bit sizes and atoms that run to the end of the file
 * are understood.
 *
 * A damaged track is kept as far as it could be read: the has... flags of the
 * tracks and the counts of their sample tables say how far. The tables are
 * never larger than the bytes that hold them.
 *
 * @param stream  the movie file, which stays owned by the caller. Its
 *                position is undefined afterwards.
 * @param info    receives the movie
 * @return false when the stream holds no usable movie: no 'moov', no complete
 *         'mvhd' or a movie time scale of 0.
 */
bool parse(Common::SeekableReadStream *stream, Version version, MovieInfo &info);

/**
 * Read the movie header of a file, or what a reference movie or a shortcut movie says about where
 * the movie is.
 *
 * Like parse(), but a file whose header is only a reference ('rmra') or a shortcut ('mdra')
 * answers true and gives the places in MovieInfo::references or MovieInfo::shortcut, with no
 * tracks: isReference() is then true. Only for the releases from 3.0.
 */
bool parseMovieOrReference(Common::SeekableReadStream *stream, Version version, MovieInfo &info);

/**
 * The tracks of a movie that a legacy release uses, as indexes into
 * MovieInfo::tracks; -1 for none.
 */
struct TrackSelection {
	int video;
	int text;
	int sprite;
	int mpeg;
	int music;
	Common::Array<uint> sound;  // In file order: all of them from 2.01 on, the best one in 1.1.
	TrackSelection() : video(-1), text(-1), sprite(-1), mpeg(-1), music(-1) {}
};

/** What the choice of tracks depends on besides the movie. */
struct SelectionHints {
	uint16 systemLanguage;   // The QuickTime language code of the user; 0 is English.
	uint16 displayBits;      // Bits of the display, to prefer the quality that suits it.
	bool allowExternalData;  // Keep the tracks whose data is in another file.
	SelectionHints() : systemLanguage(0), displayBits(32), allowExternalData(false) {}
};

/**
 * Choose the tracks that the loader of a release keeps.
 *
 * A track is kept when it is in the movie (2.x), is of a kind that the release
 * plays and its first data reference is an alias of the movie's own file,
 * unless allowExternalData is set. Of the tracks of a kind the one with the
 * lowest layer is used. Of equal layers, inside an alternate group, the one in
 * the language of the user wins, then the better quality, and then the higher
 * track id.
 */
void selectTracks(const MovieInfo &movie, Version version, const SelectionHints &hints, TrackSelection &selection);

/**
 * Get the place of the data of a reference: the file name of an 'alis'
 * reference or the address of a 'url ' one.
 *
 * @return the path, empty for the other types.
 */
Common::String dataRefPath(const DataRefEntry &entry);

} // End of namespace QuickTime

#endif
