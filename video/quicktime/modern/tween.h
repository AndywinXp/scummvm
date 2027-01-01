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

#ifndef VIDEO_QUICKTIME_MODERN_TWEEN_H
#define VIDEO_QUICKTIME_MODERN_TWEEN_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/media.h"
#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/modern/tween_core.h"

namespace QuickTimeModern {

static const QuickTime::OSType kTweenMediaType = MKTAG('t', 'w', 'e', 'n');

/**
 * What an input of a track is for: the type that the input map of the media
 * gives each input ('\0\0ty' of the input). The handler of the track that
 * takes the value knows what to do with it; the types that belong to every
 * track are these.
 */
enum TrackInputType {
	kInputMatrix = 1,          // A matrix that is put on the matrix of the track.
	kInputClip = 2,            // A region that the track is cut to.
	kInputVolume = 3,          // A scale of the volume, 8.8.
	kInputBalance = 4,         // The balance of the track, 8.8.
	kInputGraphicsMode = 5,    // A graphics mode and its colour.
	kInputSoundLocalization = 10
};

/**
 * The tween media handler, {'mhlr', 'twen', 'appl'}: makes values that change
 * with time and hands them to the tracks that they modify.
 *
 * A tween track has no picture. Another track makes it its modifier by a track
 * reference of the type 'ssrc' to the tween track; the input map of the media
 * of that track says what each reference is for (an input, of a type, with the
 * id of the tween in the sample that makes the value). The samples of the tween
 * track are atom containers with one 'twen' atom for each tween; the handler
 * reads the sample at the time of the media, sets up a tween for each input
 * that is a modifier of the track, asks it for the value at the time since the
 * start of the sample, and gives the value to the handler of the track
 * (MediaHandler::setInputData). When the track has no media at the time, the
 * inputs are told that there is no value.
 *
 * The sample may be compressed: the description of the media then names the
 * compressor ('zlib'), and the sample is the size that it has once expanded and
 * the compressed bytes.
 *
 * The types of value that are made are the ones of the TweenType enumeration. The
 * paths ('gxmt' and the like), the polygons, the regions and the three
 * dimensional kinds are not: a tween of one of those makes no value.
 */
class TweenMediaHandler : public GenericMediaHandler {
public:
	/** The input of a track that this track modifies. */
	struct Source {
		uint32 trackId;                   // The track whose handler takes the values.
		int32 inputIndex;                 // The input in the input map of its media.
		int32 tweenId;                    // The tween in the sample.
		Common::SharedPtr<Tween> tween;   // Set up for the sample; 0 when the sample has none with that id.
	};

	TweenMediaHandler();
	~TweenMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kTweenMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void trackEdited() override;
	void trackReferencesChanged() override;

	/**
	 * The media has the characteristic that the generic handler says, and a tween
	 * track can be stepped by the controller ('step') from 4.1.2.
	 */
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;

	/**
	 * With the step flag, the next step of a thirtieth of a second (from 4.1.2);
	 * anything else as the generic handler.
	 */
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const override;

	/**
	 * Find the inputs that this track modifies (MediaRebuildTrackInputMap): the
	 * tracks of the movie that refer to this one with a 'ssrc' reference, and the
	 * inputs that their input maps give to the references. The tweens are set up
	 * again at the next time the track is asked for.
	 */
	void rebuildInputMap();

	uint sourceCount() const { return _sources.size(); }
	const Source &source(uint index) const { return _sources[index]; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	Common::Array<Source> _sources;
	bool _inputMapDirty;
	QuickTime::TimeValue _lastMediaTime;
	bool _haveSample;
	QuickTime::TimeValue _sampleTime;
	QuickTime::TimeValue _sampleDuration;
	QuickTime::AtomContainer _atoms;
	QuickTime::TimeValue _segmentEnd;
	QuickTime::TimeScale _mediaTimeScale;
	QuickTime::TimeValue _mediaDuration;

	void dropSample();
	QuickTime::ComponentResult loadSample(QuickTime::TimeValue mediaTime);
	QuickTime::ComponentResult rebuildTweens();
	void clearInputs();
	void deliver(const Source &source, const TweenOutput &output);
};

/**
 * The component of the tween handler.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createTweenHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
