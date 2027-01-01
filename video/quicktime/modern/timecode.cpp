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

#include "video/quicktime/modern/timecode.h"

#include "common/endian.h"
#include "common/util.h"
#include "graphics/font.h"
#include "graphics/fontman.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The size of the fixed part of the description of a time code track: a reserved word, the flags,
// the time scale and the duration of a frame, the number of frames and a pad byte
const uint32 kDescriptionSize = 18;

// The quotient of a time by the duration of a frame, truncated, with the answer of the Toolbox for
// a duration of 0 and for a result that does not fit in 32 bits
int32 framesIn(int64 time, TimeValue frameDuration) {
	if (frameDuration == 0)
		return 0x7FFFFFFF;

	const int64 divisor = frameDuration < 0 ? -(int64)frameDuration : (int64)frameDuration;
	const int64 quotient = time / divisor;
	if (frameDuration < 0)
		return quotient > 0x80000000LL ? (int32)0x80000000 : (int32)-quotient;

	return quotient > 0x7FFFFFFFLL ? 0x7FFFFFFF : (int32)quotient;
}

// The two digits of a number, as the characters that the arithmetic makes of it: a number above 99
// gives characters after '9'
char tens(int value) {
	return (char)(value / 10 + '0');
}

char units(int value) {
	return (char)(value % 10 + '0');
}

class TimecodeHandlerComponent : public MediaHandlerComponent {
public:
	MediaHandler *createHandler() override { return new TimecodeMediaHandler(); }
};

} // End of anonymous namespace

void frameNumberToTimeCode(int32 frameNumber, const TimeCodeDef &def, TimeCodeRecord &record) {
	record = TimeCodeRecord();
	const int32 framesPerSecond = def.numFrames;
	if (framesPerSecond == 0)
		return;

	if (def.flags & kTimeCodeCounter) {
		record.counter = frameNumber / framesPerSecond;
		return;
	}

	int32 frames = frameNumber;
	bool negative = false;
	if (frameNumber < 0) {
		frames = -frameNumber;
		negative = true;
	}

	if (def.flags & kTimeCodeDropFrame) {
		// A cycle of ten minutes holds 18 frame numbers fewer than the frames: two at the start of
		// each minute but the tenth
		const int32 cycle = 600 * framesPerSecond - 18;
		int32 dropped = 18 * (frames / cycle);
		const int32 remainder = frames % cycle;
		const int32 firstMinute = 60 * framesPerSecond;
		if (remainder >= firstMinute)
			dropped += 2 * ((remainder - firstMinute) / (firstMinute - 2)) + 2;

		frames += dropped;
	}

	record.frames = (uint8)(frames % framesPerSecond);
	const int32 totalSeconds = frames / framesPerSecond;
	record.seconds = (uint8)(totalSeconds % 60);
	record.minutes = (uint8)(totalSeconds / 60 % 60);
	int32 hours = totalSeconds / 3600;

	if (def.flags & kTimeCode24HourMax) {
		hours %= 24;
		if (negative && !(def.flags & kTimeCodeNegativeOk)) {
			negative = false;
			hours = 23 - hours;
		}
	}

	record.hours = (uint8)hours;
	record.negative = negative;
}

int32 timeCodeToFrameNumber(const TimeCodeDef &def, const TimeCodeRecord &record) {
	const int32 framesPerSecond = def.numFrames;
	if (framesPerSecond == 0)
		return 0;

	if (def.flags & kTimeCodeCounter)
		return framesPerSecond * record.counter;

	const int32 framesPerMinute = 60 * framesPerSecond;
	int32 total = (60 * record.hours + record.minutes) * framesPerMinute + record.seconds * framesPerSecond + record.frames;

	if (def.flags & kTimeCodeDropFrame) {
		// The frame numbers that the ten minute cycles and the minutes in the cycle skipped before
		// this time
		const int32 cycle = 600 * framesPerSecond;
		int32 dropped = -18 * (total / cycle);
		const int32 remainder = total % cycle;
		if (remainder > 1 && remainder / framesPerMinute > 0) {
			dropped += 2 * (1 - remainder / framesPerMinute);
			if (remainder % framesPerMinute <= 1)
				dropped -= remainder % framesPerMinute + 1;
			else
				dropped -= 2;
		}

		total += dropped;
	}

	return record.negative ? -total : total;
}

Common::String timeCodeToString(const TimeCodeDef &def, const TimeCodeRecord &record) {
	if (def.flags & kTimeCodeCounter)
		return Common::String::format("%d", record.counter);

	Common::String text;
	text += record.negative ? '-' : ' ';
	text += tens(record.hours % 100);
	text += units(record.hours % 100);
	text += ':';
	text += tens(record.minutes);
	text += units(record.minutes);
	text += ':';
	text += tens(record.seconds);
	text += units(record.seconds);
	text += (def.flags & kTimeCodeDropFrame) ? ';' : ':';
	text += tens(record.frames);
	text += units(record.frames);
	return text;
}

bool readTimeCodeDescription(const byte *data, uint32 size, TimeCodeDef &def, Common::Array<byte> *sourceReference) {
	if (size < kDescriptionSize)
		return false;

	def.flags = (int32)READ_BE_UINT32(data + 4);
	def.timeScale = (TimeScale)READ_BE_UINT32(data + 8);
	def.frameDuration = (TimeValue)READ_BE_UINT32(data + 12);
	def.numFrames = data[16];

	if (sourceReference) {
		sourceReference->clear();

		// The source reference is a list of user data atoms; the size of the first is how much of
		// the description it takes
		if (size >= kDescriptionSize + 4) {
			uint32 length = READ_BE_UINT32(data + kDescriptionSize);
			if (length > size - kDescriptionSize)
				length = size - kDescriptionSize;

			sourceReference->resize(length);
			for (uint32 i = 0; i < length; i++)
				(*sourceReference)[i] = data[kDescriptionSize + i];
		}
	}

	return true;
}

TimecodeMediaHandler::TimecodeMediaHandler() : _flags(0), _shownFrame(0) {
}

TimecodeMediaHandler *TimecodeMediaHandler::from(MediaHandler *handler) {
	if (!handler || handler->mediaType() != kTimecodeMediaType)
		return nullptr;

	return static_cast<TimecodeMediaHandler *>(handler);
}

ComponentResult TimecodeMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	readMediaInfo();
	applyDisplayFlags();
	return kNoErr;
}

// The media information atom of the time code track: the display flags and the text options
void TimecodeMediaHandler::readMediaInfo() {
	const Common::Array<UserDataItem> &atoms = host().trackInfo().media.mediaInfoAtoms;
	for (uint i = 0; i < atoms.size(); i++) {
		if (atoms[i].type != kTimecodeMediaType)
			continue;

		const Common::Array<byte> &data = atoms[i].data;
		for (uint32 position = 0; position + 8 <= data.size();) {
			const uint32 size = READ_BE_UINT32(&data[position]);
			const OSType type = READ_BE_UINT32(&data[position + 4]);
			if (size < 8 || size > data.size() - position)
				break;

			// size, type, version and flags, font, face and size, a pad word, the two colours and
			// the name of the font
			if (type == MKTAG('t', 'c', 'm', 'i') && size >= 32) {
				const byte *atom = &data[position];
				_text.font = (int16)READ_BE_UINT16(atom + 12);
				_text.face = (int16)READ_BE_UINT16(atom + 14);
				_text.size = (int16)READ_BE_UINT16(atom + 16);
				for (int c = 0; c < 3; c++) {
					_text.foreColor[c] = READ_BE_UINT16(atom + 20 + 2 * c);
					_text.backColor[c] = READ_BE_UINT16(atom + 26 + 2 * c);
				}

				_text.fontName.clear();
				if (size > 32) {
					uint32 length = atom[32];
					if (length > size - 33)
						length = size - 33;

					for (uint32 c = 0; c < length; c++)
						_text.fontName += (char)atom[33 + c];
				}

				_flags = READ_BE_UINT32(atom + 8) & 0xFFFF;
			}

			position += size;
		}
	}
}

// A track that shows its time code has a picture of its own and is served at every task; one that
// does not is served never
void TimecodeMediaHandler::applyDisplayFlags() {
	const uint32 mask = kHandlerHasSpatial | kHandlerNeedsBuffer | kHandlerNoIdle | kHandlerWantsTime;
	if (_flags & kTimeCodeShowText)
		setCapabilities(kHandlerHasSpatial | kHandlerNeedsBuffer | kHandlerWantsTime, mask);
	else
		setCapabilities(kHandlerNoIdle, mask);
}

void TimecodeMediaHandler::setTimeCodeFlags(uint32 flags, uint32 mask) {
	if (_flags == flags)
		return;

	const bool shownBefore = (_flags & kTimeCodeShowText) != 0;
	_flags = (flags & mask & 0xFFFF) | (~mask & _flags);
	if (shownBefore != ((_flags & kTimeCodeShowText) != 0)) {
		applyDisplayFlags();
		invalidate();
	}
}

void TimecodeMediaHandler::setDisplayOptions(const TimeCodeText *options) {
	_text = options ? *options : TimeCodeText();
	invalidate();
}

ComponentResult TimecodeMediaHandler::currentTimeCode(int32 &frameNumber, TimeCodeDef &def, TimeCodeRecord &record, Common::Array<byte> *sourceReference) {
	if (!isInitialized())
		return kInvalidTime;

	const TimeValue movieTime = host().timeBase().getTime(host().movieTimeScale());
	TimeValue mediaTime = host().movieToMediaTime(movieTime);
	if (mediaTime >= 0)
		return timeCodeAtTime(mediaTime, frameNumber, def, record, sourceReference);

	// A movie that has run to its end shows the last frame of a track as long as the movie
	const TimeValue duration = host().movieDuration();
	if (host().edits().duration() == duration && duration == movieTime) {
		mediaTime = host().movieToMediaTime(movieTime - 1);
		if (mediaTime >= 0)
			return timeCodeAtTime(mediaTime, frameNumber, def, record, sourceReference);
	}

	return kInvalidTime;
}

ComponentResult TimecodeMediaHandler::timeCodeAtTime(TimeValue mediaTime, int32 &frameNumber, TimeCodeDef &def, TimeCodeRecord &record,
		Common::Array<byte> *sourceReference) {
	if (mediaTime < 0 || !isInitialized())
		return kInvalidTime;

	SampleSource &samples = host().samples();
	uint32 sample = 0;
	TimeValue start = 0;
	if (!samples.sampleAtTime(mediaTime, sample, &start)) {
		return kTimeNotInMedia;
	}

	Common::Array<byte> bytes;
	ComponentResult error = samples.read(sample, bytes);
	if (error != kNoErr)
		return error;

	if (bytes.size() < 4)
		return kInvalidSampleNum;

	const SampleDescription *description = samples.description(sample);
	TimeCodeDef definition;
	if (!description || !readTimeCodeDescription(description->data.data(), description->data.size(), definition, sourceReference))
		return kInvalidSampleDescription;

	// The sample holds the frame number of its first frame; every frame that fits in the time since
	// its start comes after it
	const int64 elapsed = convertTimeScale(mediaTime - start, samples.timeScale(), definition.timeScale);
	frameNumber = (int32)((uint32)READ_BE_UINT32(bytes.data()) + (uint32)framesIn(elapsed, definition.frameDuration));
	def = definition;
	frameNumberToTimeCode(frameNumber, definition, record);
	return kNoErr;
}

ComponentResult TimecodeMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	if (!(_flags & kTimeCodeShowText) || !target)
		return kNoErr;

	// A time code that cannot be read counts as a frame 0 of an empty definition, which is what the
	// display shows until it can
	int32 frameNumber = 0;
	TimeCodeDef def;
	TimeCodeRecord record;
	const ComponentResult error = currentTimeCode(frameNumber, def, record);

	// A track that is shown again is drawn again; otherwise the picture stays as long as the time
	// code does
	if (!(flags & kTaskForce) && _shownFrame == frameNumber && _shownDef.flags == def.flags && _shownDef.timeScale == def.timeScale &&
			_shownDef.frameDuration == def.frameDuration && _shownDef.numFrames == def.numFrames)
		return error;

	_shownFrame = frameNumber;
	_shownDef = def;
	frameNumberToTimeCode(frameNumber, def, record);
	draw(target, def, record);
	result = kResultDrew;
	return kNoErr;
}

// The time code as text in the middle of the area of the track, in the colours of the media
// information
void TimecodeMediaHandler::draw(Layer *target, const TimeCodeDef &def, const TimeCodeRecord &record) {
	Graphics::ManagedSurface &surface = surfaceOf(target);
	if (surface.w <= 0 || surface.h <= 0)
		return;

	Common::Rect area(0, 0, fixRound(host().trackInfo().width), fixRound(host().trackInfo().height));
	transformRect(drawMatrix(), area);
	area.clip(Common::Rect(surface.w, surface.h));
	if (area.isEmpty())
		return;

	const Graphics::PixelFormat &format = surface.format;
	const uint32 back = format.RGBToColor(_text.backColor[0] >> 8, _text.backColor[1] >> 8, _text.backColor[2] >> 8);
	const uint32 fore = format.RGBToColor(_text.foreColor[0] >> 8, _text.foreColor[1] >> 8, _text.foreColor[2] >> 8);
	surface.fillRect(area, back);

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	if (!font)
		return;

	const Common::String text = timeCodeToString(def, record);
	font->drawString(&surface, text, area.left, area.top, area.width(), fore, Graphics::kTextAlignCenter);
}

MediaHandlerComponent *createTimecodeHandlerComponent(const MediaServices &services) {
	return new TimecodeHandlerComponent();
}

} // End of namespace QuickTimeModern
