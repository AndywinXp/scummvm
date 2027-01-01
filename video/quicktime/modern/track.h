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

#ifndef VIDEO_QUICKTIME_MODERN_TRACK_H
#define VIDEO_QUICKTIME_MODERN_TRACK_H

#include "common/ptr.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/samples.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * Make the region of a QuickDraw region as a file holds it (big endian): its size, its bounds
 * and then the rows of the scan line form.
 *
 * @return false for a region that holds no pixel
 */
bool decodeQuickDrawRegion(const Common::Array<byte> &bytes, QuickTime::Region &region);

/**
 * Put a region through a matrix as the image compression manager does: a
 * rectangle that goes through a matrix that only moves and scales stays the
 * rectangle of the transformed bounds, a region of any other shape and
 * anything that a matrix turns is mapped pixel by pixel.
 */
QuickTime::Region transformRegion(const QuickTime::Region &source, const QuickTime::Matrix &matrix);

/**
 * The usage flags of a track (SetTrackUsage, the flags of the 'tkhd' atom):
 * a track plays when it is enabled and has the usage that the movie asks for,
 * which is kUsageInMovie for a movie that plays.
 */
enum TrackUsage {
	kUsageEnabled = 1,
	kUsageInMovie = 2,
	kUsageInPreview = 4,
	kUsageInPoster = 8
};

/**
 * What the movie asks of a track when it works out which tracks play at a
 * time: the movie time and the direction go in, the next time at which the
 * answer can change comes out.
 */
struct TrackEvaluation {
	QuickTime::Fixed rate;                 // The rate of the movie: the direction of the search.
	QuickTime::TimeValue movieTime;
	QuickTime::TimeValue activeEnd;        // The end of the active segment (the duration of the movie when it is the whole movie).
	uint32 usageMask;                      // The usage that a track needs: the movie's preview state.
	QuickTime::TimeValue nextTaskTime;     // In and out: the earliest time of the tracks so far at which to look again, -1 for none.
	bool hasNonOpaqueTrack;                // Out: some track showing media has pictures that hide nothing.

	TrackEvaluation() : rate(0), movieTime(0), activeEnd(0), usageMask(kUsageInMovie), nextTaskTime(-1), hasNonOpaqueTrack(false) {}
};

/**
 * The media of a track: its tables, the data they read, and the handler that
 * plays them.
 *
 * The data of a media is a data reference: the media's own reference when it
 * has one, otherwise the one of the movie, which is the stream it was opened
 * from. The handler is found by the component manager as the first component
 * of {'mhlr', media type}. The media owns the sample source, the data source
 * and the handler instance; the handler object belongs to the instance.
 */
class ModernMedia {
public:
	/**
	 * @param info  The parsed media; it must outlive the object.
	 */
	explicit ModernMedia(const QuickTime::MediaInfo &info);
	~ModernMedia();

	const QuickTime::MediaInfo &info() const { return _info; }
	QuickTime::TimeScale timeScale() const { return _info.timeScale; }
	QuickTime::TimeValue duration() const { return (QuickTime::TimeValue)_info.duration; }

	/** The media type: the subtype of its handler ('vide', 'soun'...). */
	QuickTime::OSType type() const { return _info.type; }

	/**
	 * Open the data of the media.
	 *
	 * The reference is the one of the first sample description (its data
	 * reference index counts from 1); a media with no reference table, or one
	 * whose entry says that the data is in the movie file itself, reads the
	 * reference of the movie.
	 *
	 * @param movieRef    The data reference of the movie itself.
	 * @param resolver    The resolver of the options, for media whose data is
	 *                    in another file; 0 for none.
	 * @return kNoErr, kCouldNotResolveDataRef when the data is elsewhere and
	 *         cannot be found, or the error of the data handler
	 */
	QuickTime::ComponentResult openData(QuickTime::ComponentManager &manager, const QuickTime::DataRef &movieRef, QuickTime::DataRefResolver *resolver);

	/**
	 * Find and open the handler of the media and start it.
	 *
	 * @param host     The track, the handler's view of it.
	 * @param init     What the handler is told at the start.
	 * @return kNoErr, kCantFindHandler when no component handles the type,
	 *         kCantOpenHandler, or the error of the handler; the track is then
	 *         disabled
	 */
	QuickTime::ComponentResult openHandler(QuickTime::ComponentManager &manager, MediaHost &host, const MediaInit &init);

	/** The samples, 0 until openData succeeded. */
	SampleSource *samples() const { return _samples.get(); }

	/** The handler, 0 until openHandler succeeded. */
	MediaHandler *handler() const { return _handler; }

private:
	const QuickTime::MediaInfo &_info;
	QuickTime::ComponentManager *_manager;
	Common::ScopedPtr<DataSource> _data;
	Common::ScopedPtr<SampleSource> _samples;
	QuickTime::ComponentInstance *_handlerInstance;
	MediaHandler *_handler;
};

/**
 * A track of a modern movie: the flags, matrix, layer, clip, matte and
 * volume of the track header, its edit list, its media and the picture that
 * it has in the movie (the display state).
 *
 * The track is the MediaHost of its handler. The movie owns the track; the
 * track owns its media. Unlike the legacy engine every property can be
 * changed: the setters mark what depends on them, and the movie works it out
 * at the next task (the matrix and the clip reach the handler as a display
 * state change; the layer re-sorts the movie's tracks; the usage is applied by
 * the movie as a deferred edit before its task).
 *
 * A track whose media or handler could not be started stays in the movie
 * disabled and unusable: no call reaches its handler any more and it cannot be
 * enabled (SetTrackEnabled answers kCantEnableTrack).
 */
class ModernTrack : public QuickTime::Track, public MediaHost {
public:
	/**
	 * @param movie  The owner.
	 * @param info   The track of the parsed movie; it outlives the track.
	 * @param index  The place in the movie, counted from 0 in file order.
	 */
	ModernTrack(ModernMovie &movie, const QuickTime::TrackInfo &info, uint index);
	~ModernTrack() override;

	// QuickTime::Track
	QuickTime::OSType mediaType() const override { return _info.media.type; }
	bool enabled() const override { return (_usage & kUsageEnabled) != 0; }
	void setEnabled(bool enabled) override;
	int16 layer() const override { return _layer; }
	void setLayer(int16 layer) override;
	const QuickTime::Matrix &matrix() const override { return _matrix; }
	void setMatrix(const QuickTime::Matrix &matrix) override;
	int16 volume() const override { return _volume; }
	void setVolume(int16 volume) override;

	uint32 id() const override { return _info.id; }

	/** The place in the movie, counted from 0. */
	uint index() const { return _index; }

	/** The usage flags (TrackUsage). */
	uint32 usage() const { return _usage; }

	/**
	 * Change the usage bits of the mask (SetTrackUsage): the active list of
	 * the movie is worked out again, a handler of a movie that is active is
	 * told that its track started or stopped, and the movie applies the edit
	 * before its next task.
	 */
	void setUsage(uint32 flags, uint32 mask);

	/** The alternate group, 0 for none: one track of a group plays. */
	int16 alternateGroup() const { return _info.alternateGroup; }

	/** The size of the track, 16.16: the one of the header until setSize() changes it. */
	QuickTime::Fixed width() const { return _width; }
	QuickTime::Fixed height() const { return _height; }

	/**
	 * SetTrackDimensions: a size that differs from the one the track has makes the movie work out its
	 * tracks and its box again.
	 */
	void setSize(QuickTime::Fixed width, QuickTime::Fixed height);

	/**
	 * The clip region of the track in track coordinates (the 'clip' atom); 0
	 * for none.
	 */
	const QuickTime::Region *clip() const override { return _clip.get(); }

	/** Set the clip region; the track takes a copy. 0 removes it. */
	void setClip(const QuickTime::Region *clip) override;

	/**
	 * The mode that the pictures are drawn with: the one that a modifier gave, or
	 * the own one.
	 */
	const GraphicsMode &graphicsMode() const override { return _hasModifierMode ? _modifierMode : _graphicsMode; }

	void setGraphicsMode(const GraphicsMode &mode);

	/**
	 * Set the matte, decoded by the movie when the track was made; the track
	 * takes it.
	 */
	void setMatte(Matte *matte);
	const Matte *matte() const override { return _matte.get(); }

	void setBalance(int16 balance);
	int16 balance() const override { return _balance; }

	/**
	 * GetTrackOffset: the length of the empty edit that the track starts with, movie time scale; 0 for
	 * a track that starts with media.
	 */
	QuickTime::TimeValue offset() const override;
	void dimensions(QuickTime::Fixed &width, QuickTime::Fixed &height) const override;
	void setDimensions(QuickTime::Fixed width, QuickTime::Fixed height) override { setSize(width, height); }

	/** GetTrackUsage, SetTrackUsage: the usage bits without the enabled flag. */
	uint32 trackUsage() const override { return _usage & 0xE; }
	void setTrackUsage(uint32 usage) override { setUsage(usage, 0xE); }

	/** GetTrackAlternate: the next track of the alternate group, counting from the end back to the first. */
	QuickTime::Track *alternate() override;

	/**
	 * PtInTrack: whether a point of the movie is where the track shows something, for a point that
	 * the display clip of the movie leaves in.
	 */
	bool containsPoint(const Common::Point &where) const override;

	bool getTrackMatte(Common::Rect &bounds, Common::Array<byte> &alpha) const override;
	void setTrackMatte(const Common::Rect &bounds, const Common::Array<byte> &alpha) override;

	QuickTime::TimeScale mediaTimeScale() const override { return _info.media.timeScale; }
	QuickTime::TimeValue mediaDuration() const override { return (QuickTime::TimeValue)_info.media.duration; }
	int16 mediaLanguage() const override { return (int16)_info.media.language; }
	int16 mediaQuality() const override { return (int16)_info.media.quality; }
	QuickTime::TimeValue trackTimeToMediaTime(QuickTime::TimeValue movieTime) const override { return movieToMediaTime(movieTime); }
	QuickTime::UserDataView userData() const override;

	/**
	 * GetMediaSample and GetMediaSampleInfo: the sample that a media time is in, as one sample (the
	 * table of samples gives the samples that a run holds one at a time).
	 */
	QuickTime::ComponentResult mediaSample(QuickTime::TimeValue mediaTime, bool withData, QuickTime::MediaSample &sample) override;
	const QuickTime::SampleDescription *sampleDescription(int32 index) const override;
	QuickTime::ComponentResult mediaTimeToSample(QuickTime::TimeValue mediaTime, int32 &sample, QuickTime::TimeValue *start, QuickTime::TimeValue *duration) const override;
	QuickTime::ComponentResult sampleToMediaTime(int32 sample, QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const override;
	int32 sampleCount() const override;
	int32 syncSampleCount() const override;
	QuickTime::Track *trackReference(QuickTime::OSType type, int32 index) override;
	QuickTime::OSType nextTrackReferenceType(QuickTime::OSType type) const override;
	int32 trackReferenceCount(QuickTime::OSType type) override;
	Graphics::Surface *pictureAt(QuickTime::TimeValue movieTime, int32 &error) override;

	ModernMedia &media() { return _media; }
	const EditMap &edits() const override { return _edits; }

	/**
	 * The edits of the track, for the calls that edit the track (SetTrackOffset and the segments). The
	 * caller tells the track with editsChanged() when it has changed them.
	 */
	EditMap &editList() { return _edits; }

	/**
	 * The edits of the track were changed: the duration of the movie is worked out again, the movie
	 * looks at its tracks again and the handler is told (TrackEdit_NotifyMediaTimeMappingChanged).
	 */
	void editsChanged();

	/** The duration of the track: the sum of its edits, movie scale. */
	QuickTime::TimeValue duration() const override { return _edits.duration(); }

	/** The handler of the media, 0 when none was started. */
	MediaHandler *handler() const { return _unusable ? nullptr : _media.handler(); }

	/** Whether the handler of the track started. */
	bool usable() const { return !_unusable; }

	/** The handler could not start: the track is disabled for good. */
	void markUnusable();

	/**
	 * Work out whether the track shows media at a time and when to look again.
	 *
	 * A track that is not enabled, has no size or lacks the usage is not active
	 * and opaque. Otherwise the next time at which it starts or stops showing
	 * media in the direction of play, or the time its handler asks a task for
	 * (nextTaskTime of the handler), lowers the time of the evaluation, and the
	 * handler says whether its pictures hide what is below them.
	 */
	void evaluate(TrackEvaluation &evaluation);

	/** Whether the track showed media at the last evaluation. */
	bool isActive() const { return _active; }

	/** Whether the pictures of the track hide what is below them. */
	bool isOpaque() const { return _opaque; }

	/** Whether the handler draws by itself what is below its pictures. */
	bool usesComposite() const { return _usesComposite; }
	bool drawsOver() const { return _drawsOver; }

	/**
	 * The time at which the movie has to look at this track again; -1 for none.
	 */
	QuickTime::TimeValue nextTaskTime() const { return _nextTaskTime; }

	/**
	 * The handler changes the matrix of the track by itself while it plays: the
	 * track is tasked before the others and the movie does not count its area
	 * in the box (the dirty matrix of the original).
	 */
	bool matrixDirty() const { return _matrixDirty; }
	void setMatrixDirty(bool dirty) override;

	/**
	 * The bounds of the track in movie coordinates: its size through the matrix
	 * of the track and the one of the movie cut by
	 * the clip of the track.
	 */
	Common::Rect displayBounds() const;

	/**
	 * The region of the movie that the track covers: its bounds cut by its
	 * clip, in movie coordinates.
	 */
	QuickTime::Region displayRegion() const;

	/**
	 * The size of the track as a region in the coordinates of the track, cut
	 * by the clip; empty for a track without size or with a dirty matrix.
	 *
	 * @param bounds    Receives the bounding box of the region.
	 * @param modifier  The region that a modifier cuts the track to, 0 for none; it
	 *                  takes the place of the whole size, within the size.
	 */
	QuickTime::Region ownRegion(Common::Rect &bounds, const QuickTime::Region *modifier = nullptr) const;

	/**
	 * The same as ownRegion() for a track whose matrix is dirty too: the area that the size of the
	 * track takes, which a track that has nothing to draw gives the box of the movie.
	 */
	QuickTime::Region sizeRegion(Common::Rect &bounds, const QuickTime::Region *modifier = nullptr) const;

	/**
	 * Take the matrix that a modifier gave the handler into the matrix of the display when it
	 * changed since the last time.
	 */
	void refreshModifierMatrix();

	/**
	 * The region of the track that the handler is cut to by a modifier at a movie time,
	 * when it has one and the track shows media then.
	 */
	bool modifierRegion(QuickTime::TimeValue movieTime, QuickTime::Region &region) const;

	/**
	 * Find the next movie time, in the direction of the rate, at which the track
	 * has something interesting.
	 *
	 * That is where an edit starts or ends, or what the handler finds in the media
	 * (a sample, a key frame, a step), looked up through the edits: see
	 * findNextInterestingMovieTime().
	 *
	 * @param flags  InterestingFlags.
	 * @param from   Where to start.
	 * @param rate   The direction of the search.
	 * @return the time, -1 for none
	 */
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate) const;

	/**
	 * Find the next interesting time like nextInterestingTime(), comparing the sample
	 * descriptions with the one at another time.
	 *
	 * A movie that looks again from a time that it found compares with the time that
	 * it started from.
	 *
	 * @param flags           InterestingFlags.
	 * @param from            Where to start.
	 * @param rate            The direction of the search.
	 * @param comparisonTime  The movie time whose sample description a search for a
	 *                        change of the description leaves.
	 * @return the time, -1 for none
	 */
	QuickTime::TimeValue nextInterestingTimeCompared(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate,
		QuickTime::TimeValue comparisonTime) const;

	/**
	 * Whether the movie asks this track for its interesting times.
	 *
	 * The track has to be enabled, to have a handler and to show pictures.
	 */
	bool hasPictures() const;

	/**
	 * The number of the sample that the track shows at a movie time, counted from 0.
	 *
	 * The active segment of the movie does not matter.
	 *
	 * @return the number, -1 where the track shows no sample
	 */
	int32 sampleShownAt(QuickTime::TimeValue movieTime) const;

	/**
	 * The key frame that the picture shown at a movie time is decoded from.
	 *
	 * Two times that have the same key frame are in the same run of pictures. A
	 * media that has no table of key frames is made of them.
	 *
	 * @return the number of the sample of the key frame, -1 where the track shows no
	 *         sample
	 */
	int32 keyFrameShownAt(QuickTime::TimeValue movieTime) const;

	/**
	 * Cut a time that was found to the active segment of the movie.
	 *
	 * The time starts a picture that lasts for a distance. A picture that starts
	 * before the segment and goes on into it is shown from the start of the segment,
	 * one that is wholly outside it gives no time. Nothing is cut when the movie has
	 * no active segment or the flags say that it does not matter.
	 *
	 * @param flags     InterestingFlags.
	 * @param time      The time found; receives where the part inside the segment
	 *                  starts, or -1 when none is.
	 * @param distance  How long the picture lasts (before the time when the search goes
	 *                  backward); receives how long the part inside lasts.
	 * @param rate      The direction of the search.
	 * @return whether any part of the picture is inside the segment
	 */
	bool hasInterestingTimeWithin(uint32 flags, QuickTime::TimeValue &time, QuickTime::TimeValue &distance, QuickTime::Fixed rate) const;

	/**
	 * Whether an edit of the track that is not empty is at a time
	 *
	 * @param usageMask  The usage that the track needs, besides being enabled.
	 */
	bool hasPlayableEdit(uint32 usageMask, QuickTime::TimeValue movieTime) const;

	/**
	 * The part of the picture that shows the track, in movie coordinates: its
	 * display region without what the opaque tracks in front of it cover. Made
	 * by the movie at every evaluation.
	 */
	const QuickTime::Region &visibleRegion() const { return _visible; }
	bool hasVisibleRegion() const { return _hasVisible; }

	/**
	 * Whether the track is drawn through the composite of the movie: some
	 * track in front of it, or it itself, has pictures that hide nothing and
	 * meet its visible region.
	 */
	bool needsComposite() const { return _needsComposite; }

	/** The movie made a new visible region of the track at an evaluation. */
	void setVisible(const QuickTime::Region &region, bool needsComposite);

	/** The track shows nothing any more. */
	void dropVisible();

	/**
	 * The track has to be drawn again at the next task of a movie that does not
	 * move (the bounds of the original were invalidated).
	 */
	bool boundsDirty() const { return _boundsDirty; }
	void setBoundsDirty(bool dirty) { _boundsDirty = dirty; }

	/** Whether the matrix or the clip changed since the handler was told. */
	bool displayStateDirty() const { return _displayDirty; }

	/**
	 * The surface that the track draws into was made again: the handler is told
	 * about the display and draws again at the next task, without the movie
	 * working out its tracks again.
	 */
	void requestRedraw() {
		_displayDirty = true;
		_boundsDirty = true;
	}

	/**
	 * Whether the stream of the sound of the track is in the mix of the movie.
	 */
	bool inMix() const { return _inMix; }
	void setInMix(bool inMix) { _inMix = inMix; }

	/**
	 * Forget what the movie worked out of the display state of the track; the
	 * handler is told at the next task.
	 */
	void invalidateDisplay();

	/**
	 * Make the matrix that the picture of the track goes through: the one that a modifier
	 * gave, when there is one, times the one of the track times the one of the movie.
	 */
	void updateDisplayMatrix();

	/**
	 * The matrix of the track times the one of the movie, without what a modifier made of
	 * it: the matrix that the box and the natural size of the movie are worked out with.
	 */
	const QuickTime::Matrix &compositeMatrix() const { return _compositeMatrix; }

	/** Whether the display matrix is the one of the movie as it is now. */
	bool displayMatrixValid() const { return _displayValid; }

	/**
	 * Tell the handler what changed and clear
	 * the flag.
	 */
	void applyDisplayState();

	/**
	 * Tell the handler what changed: the matrix when it did, the clip when the
	 * movie says so.
	 */
	void applyDisplayState(bool matrix, bool clip);

	/**
	 * Give the handler the volume of the movie times the one of the track
	 */
	void applyEffectiveVolume();

	// MediaHost
	QuickTime::Version version() const override;
	const ModernCapabilities &capabilities() const override;
	const QuickTime::Options &options() const override;
	QuickTime::ComponentManager &components() override;
	ImageCodecManager &icm() override;
	Compositor &compositor() override;
	TimeBase &timeBase() override;
	QuickTime::TimeScale movieTimeScale() const override;
	QuickTime::TimeValue movieDuration() const override;
	void activeSegment(QuickTime::TimeValue &start, QuickTime::TimeValue &end) const override;
	const QuickTime::MovieInfo &movieInfo() const override;
	const QuickTime::TrackInfo &trackInfo() const override { return _info; }
	SampleSource &samples() override;
	QuickTime::TimeValue movieToMediaTime(QuickTime::TimeValue movieTime) const override;
	const QuickTime::Matrix &displayMatrix() const override { return _displayMatrix; }
	const QuickTime::Region *displayClip() const override;
	int16 effectiveVolume() const override;
	void setError(int32 error) override;
	void invalidateTracks() override;
	void setModifierGraphicsMode(const GraphicsMode *mode) override;
	void setVolumeScale(int16 scale) override;
	MediaHandler *trackHandler(uint32 trackId) override;
	QuickTime::TimeValue trackNextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate) const override;
	ModernMovie *ownerMovie() override { return &_movie; }
	ModernTrack *ownerTrack() override { return this; }
	QuickTime::Fixed trackWidth() const override { return _width; }
	QuickTime::Fixed trackHeight() const override { return _height; }
	void setTrackSize(QuickTime::Fixed width, QuickTime::Fixed height) override { setSize(width, height); }
	const QuickTime::Matrix &trackMatrix() const override { return _matrix; }
	void setTrackMatrix(const QuickTime::Matrix &matrix) override { setMatrix(matrix); }
	void setTrackClip(const QuickTime::Region *clip) override { setClip(clip); }

private:
	ModernMovie &_movie;
	const QuickTime::TrackInfo &_info;
	uint _index;
	uint32 _usage;
	int16 _layer;
	int16 _volume;
	int16 _balance;
	QuickTime::Matrix _matrix;
	QuickTime::Matrix _displayMatrix;
	QuickTime::Matrix _compositeMatrix;
	uint32 _mediaGeneration;
	QuickTime::Fixed _width;
	QuickTime::Fixed _height;
	GraphicsMode _graphicsMode;
	GraphicsMode _modifierMode;
	bool _hasModifierMode;
	int16 _volumeScale;
	Common::ScopedPtr<QuickTime::Region> _clip;
	Common::ScopedPtr<Matte> _matte;
	EditMap _edits;
	ModernMedia _media;
	QuickTime::Region _visible;
	bool _hasVisible;
	bool _needsComposite;
	bool _unusable;
	bool _active;
	bool _opaque;
	bool _usesComposite;
	bool _drawsOver;
	bool _matrixDirty;
	bool _boundsDirty;
	bool _displayDirty;
	bool _displayValid;
	bool _inMix;
	QuickTime::TimeValue _nextTaskTime;
};

} // End of namespace QuickTimeModern

#endif
