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
 * from. The handler is found by the component manager as the best match of
 * {'mhlr', media type}. The media owns the sample source, the data source and
 * the handler instance; the handler object belongs to the instance.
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
	 * @param movieRef    The data reference of the movie itself.
	 * @param resolver    The reference of the options' resolver, for media whose
	 *                    data is in another file; 0 for none.
	 * @return kNoErr, kCouldNotResolveDataRef when the data is elsewhere and
	 *         cannot be found, or the error of the data handler
	 */
	QuickTime::ComponentResult openData(QuickTime::ComponentManager &manager, const QuickTime::DataRef &movieRef, QuickTime::DataRefResolver *resolver);

	/**
	 * Find and open the handler of the media and start it
	 * (Media_OpenAndInstallHandler).
	 *
	 * @param host     The track, the handler's view of it.
	 * @param init     What the handler is told at the start.
	 * @return kNoErr, kNoMediaHandler when no component handles the type, or
	 *         the error of the handler; the track is then disabled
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

	uint32 id() const { return _info.id; }

	/** The place in the movie, counted from 0. */
	uint index() const { return _index; }

	/** The usage flags (TrackUsage). */
	uint32 usage() const { return _usage; }

	/**
	 * Change the usage bits of the mask (SetTrackUsage); the movie applies it
	 * before its next task.
	 */
	void setUsage(uint32 flags, uint32 mask);

	/** The alternate group, 0 for none: one track of a group plays. */
	int16 alternateGroup() const { return _info.alternateGroup; }

	/** The size of the track, 16.16. */
	QuickTime::Fixed width() const { return _info.width; }
	QuickTime::Fixed height() const { return _info.height; }

	/**
	 * The clip region of the track in track coordinates (the 'clip' atom); 0
	 * for none.
	 */
	const QuickTime::Region *clip() const { return _clip.get(); }

	/** Set the clip region; the track takes a copy. 0 removes it. */
	void setClip(const QuickTime::Region *clip);

	const GraphicsMode &graphicsMode() const override { return _graphicsMode; }

	void setGraphicsMode(const GraphicsMode &mode);

	/**
	 * Set the matte, decoded by the movie when the track was made; the track
	 * takes it.
	 */
	void setMatte(Matte *matte);
	const Matte *matte() const override { return _matte.get(); }

	void setBalance(int16 balance);
	int16 balance() const override { return _balance; }

	ModernMedia &media() { return _media; }
	const EditMap &edits() const override { return _edits; }

	/** The duration of the track: the sum of its edits, movie scale. */
	QuickTime::TimeValue duration() const { return _edits.duration(); }

	/**
	 * Work out whether the track shows media at a time and when to look again
	 * (Movie_UpdateCurrentTime_TrackCallback).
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

	/**
	 * The time at which the movie has to look at this track again; -1 for none.
	 */
	QuickTime::TimeValue nextTaskTime() const { return _nextTaskTime; }

	/**
	 * The bounds of the track in movie coordinates at a time: its size
	 * through the matrix of the track and the one of the movie
	 * (Track_BuildDisplayRegion).
	 */
	Common::Rect displayBounds() const;

	/**
	 * The region of the movie that the track covers: its bounds cut by its clip
	 * and the movie's.
	 */
	QuickTime::Region displayRegion() const;

	/** Whether the matrix or the clip changed since the handler was told. */
	bool displayStateDirty() const { return _displayDirty; }

	/**
	 * Tell the handler what changed (Media_UpdateTrackDisplayState) and clear
	 * the flag.
	 */
	void applyDisplayState();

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
	GraphicsMode _graphicsMode;
	Common::ScopedPtr<QuickTime::Region> _clip;
	Common::ScopedPtr<Matte> _matte;
	EditMap _edits;
	ModernMedia _media;
	bool _active;
	bool _opaque;
	bool _displayDirty;
	QuickTime::TimeValue _nextTaskTime;
};

} // End of namespace QuickTimeModern

#endif
