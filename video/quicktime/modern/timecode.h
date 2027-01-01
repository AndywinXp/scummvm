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

#ifndef VIDEO_QUICKTIME_MODERN_TIMECODE_H
#define VIDEO_QUICKTIME_MODERN_TIMECODE_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/modern/media.h"

namespace QuickTimeModern {

static const QuickTime::OSType kTimecodeMediaType = MKTAG('t', 'm', 'c', 'd');

enum TimeCodeFlag {
	kTimeCodeDropFrame = 1,   // The frame numbers 0 and 1 of most minutes are skipped (29.97 frames a second counted as 30).
	kTimeCode24HourMax = 2,   // The hours wrap at 24, and a time before 0 counts back from 24:00:00:00.
	kTimeCodeNegativeOk = 4,  // With the 24 hour wrap, a time before 0 stays negative.
	kTimeCodeCounter = 8      // The track holds a frame counter, not a time of day.
};

enum TimeCodeDisplayFlag {
	kTimeCodeShowText = 1     // The track draws the time code as text.
};

/**
 * How a track counts: the description of its samples (TimeCodeDef).
 */
struct TimeCodeDef {
	int32 flags;                       // TimeCodeFlag bits.
	QuickTime::TimeScale timeScale;    // The time scale of frameDuration.
	QuickTime::TimeValue frameDuration;// How long a frame lasts, in timeScale units.
	uint8 numFrames;                   // How many frames a second the numbers go to (30 for a 29.97 frame rate).

	TimeCodeDef() : flags(0), timeScale(0), frameDuration(0), numFrames(0) {}
};

/**
 * A time code: a time of day or, for a track that counts frames, a counter
 * (TimeCodeRecord).
 */
struct TimeCodeRecord {
	uint8 hours;
	uint8 minutes;     // 0 to 59.
	uint8 seconds;
	uint8 frames;
	bool negative;     // The time is before 0.
	int32 counter;     // The counter of a track that counts frames.

	TimeCodeRecord() : hours(0), minutes(0), seconds(0), frames(0), negative(false), counter(0) {}
};

/**
 * How a track draws its time code: the text options that a time code media
 * information atom holds (TCTextOptions).
 */
struct TimeCodeText {
	int16 font;
	int16 face;
	int16 size;
	uint16 foreColor[3];
	uint16 backColor[3];
	Common::String fontName;

	TimeCodeText() : font(0), face(0), size(12) {
		foreColor[0] = foreColor[1] = foreColor[2] = 0;
		backColor[0] = backColor[1] = backColor[2] = 0xFFFF;
	}
};

/**
 * The time code of a frame number: hours, minutes, seconds and frames, or the
 * counter for a track that counts.
 *
 * With the drop frame flag the frame numbers skip two frames at the start of
 * every minute but the tenth. A negative frame number gives a negative time,
 * unless the hours wrap at 24 and negative times are not allowed: then it
 * counts back from 24 hours. A definition with no frames a second gives a zero
 * time.
 */
void frameNumberToTimeCode(int32 frameNumber, const TimeCodeDef &def, TimeCodeRecord &record);

/** The frame number of a time code: the reverse of frameNumberToTimeCode. */
int32 timeCodeToFrameNumber(const TimeCodeDef &def, const TimeCodeRecord &record);

/**
 * A time code as text: " 01:02:03:04" with a sign column (a minus sign for a
 * negative time) and a semicolon before the frames of a drop frame time code,
 * or the decimal number of a counter.
 */
Common::String timeCodeToString(const TimeCodeDef &def, const TimeCodeRecord &record);

/**
 * Read the definition of a time code track from the bytes of one of its sample
 * descriptions (what follows the 16 byte header of the description).
 *
 * @param sourceReference Receives the source reference when not 0: the user
 *                        data of the description that names the source tape.
 * @return false when the description is too short
 */
bool readTimeCodeDescription(const byte *data, uint32 size, TimeCodeDef &def, Common::Array<byte> *sourceReference);

/**
 * The time code media handler, {'mhlr', 'tmcd', 'appl'}: the frame number or
 * the time of day that a time code track holds at a time.
 *
 * Each sample of the track is a 32 bit frame number, which holds from the start
 * of the sample for as long as the sample lasts; the time that has passed since
 * the start counts frames of the duration that the description gives. The
 * handler answers the time code at a time of the media or of the movie
 * (currentTimeCode and timeCodeAtTime); an application or the controller
 * reads them. It draws nothing unless the media information atom asks for it
 * (kTimeCodeShowText): then the time code is drawn as text in the area of the
 * track, with the font and the colours of the atom.
 */
class TimecodeMediaHandler : public GenericMediaHandler {
public:
	TimecodeMediaHandler();

	QuickTime::OSType mediaType() const override { return kTimecodeMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;

	/**
	 * The handler as a time code handler, 0 for any other.
	 */
	static TimecodeMediaHandler *from(MediaHandler *handler);

	/**
	 * The time code at the time of the movie (TCGetCurrentTimeCode): the time
	 * of the movie goes through the edits of the track to a time of the media.
	 * At the very end of a movie as long as the track the last frame counts.
	 *
	 * @param def              Receives the definition of the sample description.
	 * @param sourceReference  Receives the source reference when not 0.
	 * @return kNoErr, or kInvalidTime when the track shows no media at the time
	 */
	QuickTime::ComponentResult currentTimeCode(int32 &frameNumber, TimeCodeDef &def, TimeCodeRecord &record, Common::Array<byte> *sourceReference = nullptr);

	/**
	 * The time code at a time of the media (TCGetTimeCodeAtTime): the frame
	 * number of the sample plus the frames that have passed since its start.
	 *
	 * @return kNoErr, kInvalidTime for a negative time, or the error of the
	 *         sample that holds the time
	 */
	QuickTime::ComponentResult timeCodeAtTime(QuickTime::TimeValue mediaTime, int32 &frameNumber, TimeCodeDef &def, TimeCodeRecord &record,
		Common::Array<byte> *sourceReference = nullptr);

	/** The display flags (TimeCodeDisplayFlag). */
	uint32 timeCodeFlags() const { return _flags; }

	/**
	 * Change the display flags (TCSetTimeCodeFlags): the bits of the mask are
	 * taken from the flags. Showing the time code gives the track a picture and
	 * a task at every time; hiding it takes both away.
	 */
	void setTimeCodeFlags(uint32 flags, uint32 mask);

	const TimeCodeText &displayOptions() const { return _text; }

	/**
	 * Set the text options (TCSetDisplayOptions); 0 is the default: 12 point,
	 * black on white.
	 */
	void setDisplayOptions(const TimeCodeText *options);

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	uint32 _flags;
	TimeCodeText _text;
	int32 _shownFrame;            // The frame number and the definition of the time code on show.
	TimeCodeDef _shownDef;

	void applyDisplayFlags();
	void readMediaInfo();
	void draw(Layer *target, const TimeCodeDef &def, const TimeCodeRecord &record);
};

/**
 * The component of the time code handler.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createTimecodeHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
