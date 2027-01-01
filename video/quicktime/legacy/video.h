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

#ifndef VIDEO_QUICKTIME_LEGACY_VIDEO_H
#define VIDEO_QUICKTIME_LEGACY_VIDEO_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/str.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/media.h"

namespace QuickTimeLegacy {

class PictureHost;
struct PictureNode;
class VideoDescription;

/**
 * What GetVideoInfo answers about the sample description in force at a time.
 */
struct VideoImageInfo {
	OSType codec;
	uint16 width;
	uint16 height;
	uint16 depth;
	uint16 clutId;
	uint32 frameCount;
	uint32 dataSize;
	Common::String name;
	VideoImageInfo() : codec(0), width(0), height(0), depth(0), clutId(0), frameCount(0), dataSize(0) {}
};

/**
 * The video track of a legacy movie: the sample shown at a movie time, the
 * decoder of its description, and the drawing into the movie output.
 *
 * It owns the frame schedule, the descriptions (each with its decoder
 * instance), the decoded frame and the compressed sample buffer. It borrows
 * the host, the track atoms, the shared data stream and the output surface,
 * which all outlive it.
 *
 * One update() picks the sample for the movie time, with the scrub mode
 * following key frames, follows a change of description, checks the palette
 * seed and the relation of image and box, and renders the sample: it decodes
 * from the previous key frame (or from the last decoded sample) up to it and
 * draws only the last one. The output path that the negotiation chose
 * decides who converts: RAW leaves the codec's own layout to the engine
 * (common/pixel converts and dithers), BITMAP has the codec write the display
 * layout. A sample without a description (an empty edit) fills its box with
 * the background.
 *
 * The decompressor is found by findBestDecompressor() and called through the
 * typed callers of codecs/codec_component.h.
 */
class VideoMedia : public MediaPlayer {
public:
	VideoMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);
	~VideoMedia() override;

	/**
	 * Whether the track can be played: it has a sample schedule and every
	 * description is valid.
	 */
	bool isValid() const { return _valid; }

	PlayerKind kind() const override { return kPlayerVideo; }
	OSType mediaType() const override;
	void setActive(bool active) override;
	void restart(TimeValue time) override;
	void setRate(Fixed rate) override;
	ComponentResult preroll(TimeValue time, Fixed rate) override;
	void update() override;
	void flush() override;
	void setPlayHints(uint32 flags, uint32 mask) override;
	void invalidate() override;
	void movieTimeAtStart() override { _failedKey = 0; }
	int32 dataSize(TimeValue start, TimeValue end) const override;
	bool nextBoundary(TimeValue &time, bool forward) const override;
	bool isVisual() const override { return true; }
	Common::Rect box() const override { return _box; }
	void setBox(const Common::Rect &box) override;

	/**
	 * The sample table with the edit list applied, in movie time, and its
	 * searches: the frame queries of the toolbox go through it.
	 */
	const QuickTime::FrameSchedule &schedule() const { return _schedule; }

	/** The matrix of the track header (GetTrackMatrix). */
	const QuickTime::Matrix &trackMatrix() const { return _matrix; }

	/**
	 * GetVideoInfo and QTGetVideoSampleDescription: the description of the
	 * sample at a time.
	 *
	 * @param time  The movie time.
	 * @param info  Receives the description.
	 * @return false when the sample has no description.
	 */
	bool imageInfo(TimeValue time, VideoImageInfo &info) const;

	/**
	 * GetMoviePict: make the node of a picture from the sample that the track shows at a time.
	 *
	 * The sample is decompressed, after the samples from its key frame, to the layout that its
	 * decompressor writes, and the node holds those pixels as raw data. The place of the node in
	 * the picture is the caller's.
	 *
	 * @param host  Finds the decompressor
	 * @param time  The movie time
	 * @param node  Receives the node
	 * @return 0 when the node is made, 1 when the track has no sample with a description at the
	 *         time, or the error
	 */
	int32 pictureNode(PictureHost &host, TimeValue time, PictureNode &node);

	/**
	 * GetMediaSample and GetMediaSampleInfo: the sample that the track shows at a media time, with
	 * what the toolbox says of it. A stretch of the track that shows nothing answers a sample of one
	 * byte that holds a zero, with no description and no place in the file.
	 *
	 * @param mediaTime  In the time scale of the media
	 * @param withData   Read the bytes too
	 * @return kNoErr, or the error that the call records
	 */
	ComponentResult mediaSample(TimeValue mediaTime, bool withData, QuickTime::MediaSample &out);

protected:
	enum OutputPath {
		kPathNone,  // the decoder is not set up
		kPathRaw,   // the decompressor writes its own layout and the converter shows it
		kPathBitmap // the decompressor writes the layout of the display
	};

	uint32 selectSample(TimeValue time) const;
	uint32 keyFrameOf(uint32 sampleId) const;
	uint16 descriptionIdOf(uint32 sampleId) const;
	bool followDescription(uint32 sampleId);
	bool scalingChanged(uint32 sampleId);
	void updateSample1(uint32 sampleId);
	void updateSample2(uint32 sampleId);
	ComponentResult renderSample1(uint32 sampleId, bool &presented);
	ComponentResult renderSample2(uint32 sampleId);
	ComponentResult decodeFrameAt1(uint32 first, uint32 last);
	bool sequenceSensitive() const;
	ComponentResult setUpDecoder();
	ComponentResult decodeSample(uint32 sampleId, bool present, bool &whole);
	bool fillBuffer(Common::SeekableReadStream *stream, uint64 offset, uint32 size);
	bool readThrough(DataReader &reader, uint64 offset, uint32 size);
	ComponentResult readSample(uint32 sampleId, uint32 &size);
	ComponentResult decodeBands(const QuickTime::DecompressRequest &request);
	void presentFrame(int top, int bottom);
	void drawEmpty();
	bool onOutput(Common::Rect &area) const;

	MediaHost &_host;
	const QuickTime::MovieInfo &_movie;
	const QuickTime::TrackInfo &_track;
	QuickTime::Version _version;
	QuickTime::FrameSchedule _schedule;              // 0-based records
	Common::Array<VideoDescription *> _descriptions; // by description id - 1
	VideoDescription *_description;                  // the one in force
	uint16 _descriptionId;                           // 1-based, 0 for none
	int32 _scalingType;                              // 1 same size, 2 twice, 3 other, 4 half, 0 unknown
	uint32 _current;                                 // the sample the playback is at
	uint32 _lastRendered;                            // the sample shown last, 0 for none
	uint32 _lastDecoded;                             // the sample whose image is in _frame, 0 for none
	uint32 _failedKey;                               // the key frame of the sample that failed
	TimeValue _searchSlack;                          // the tolerance of the search of the sample
	bool _valid;
	bool _scrub;
	bool _scrubStarted;
	bool _invalidated;                               // draw even if the sample did not change
	bool _regionDirty;                               // an empty stretch was cleared and no sample has been shown since
	int64 _dataOffset;                               // the offset in the file of the bytes in _sample, -1 for none
	OutputPath _path;
	uint16 _paletteSeed;                             // the seed of the palette the decoder was set up with
	Common::Rect _box;                               // the box of the track in movie coordinates
	Common::Rect _checkedBox;                        // the box at the last update that found nothing else to do
	QuickTime::Matrix _matrix;                       // the matrix of the track header
	QuickTime::Matrix _scale;                        // the scale the decompressor is asked for
	Graphics::ManagedSurface _frame;                 // the decoded image, delta frames draw on it
	Common::Array<byte> _sample;                     // the bytes that were read last, the compressed sample being decoded
	Common::ScopedPtr<QuickTime::FrameConverter> _converter;
	QuickTime::DecompressRequest _request;           // what every call of the decompressor has in common
};

/**
 * The player of a video track.
 *
 * @return 0 when the track cannot be built (no samples, a schedule that
 *         cannot be made, a description that cannot be shown): the movie goes
 *         on without it.
 */
MediaPlayer *createVideoMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track);

} // End of namespace QuickTimeLegacy

#endif
