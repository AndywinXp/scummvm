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

#include "video/quicktime/legacy/music.h"

#include "common/debug.h"
#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/legacy/errors.h"

namespace QuickTimeLegacy {

namespace {

// A message with the top bit set is not for the device: it makes the sender wait until the clock
// reaches the time in its low 31 bits.
const uint32 kTimeMarker = 0x80000000u;
const uint32 kNoDeviceVolume = 0xFFFFFFFFu;
const uint16 kMaxAlarmPeriod = 1000;
const byte kNone = 0xFF;
const int32 kMaxSamples = 1 << 20;

// The device volume (0 to 0xFFFF) for a track volume of 0 to 255.
const uint16 kVolumeCurve[256] = {
	0x0000, 0x1FFF, 0x32B7, 0x3FFF, 0x4A4C, 0x52B7, 0x59D5, 0x5FFF,
	0x656F, 0x6A4C, 0x6EB3, 0x72B7, 0x7669, 0x79D5, 0x7D04, 0x7FFF,
	0x82CB, 0x856F, 0x87EE, 0x8A4C, 0x8C8D, 0x8EB3, 0x90C0, 0x92B7,
	0x9499, 0x9669, 0x9827, 0x99D5, 0x9B74, 0x9D04, 0x9E88, 0x9FFF,
	0xA16B, 0xA2CB, 0xA422, 0xA56F, 0xA6B3, 0xA7EE, 0xA921, 0xAA4C,
	0xAB70, 0xAC8D, 0xADA3, 0xAEB3, 0xAFBC, 0xB0C0, 0xB1BE, 0xB2B7,
	0xB3AB, 0xB499, 0xB584, 0xB669, 0xB74A, 0xB827, 0xB900, 0xB9D5,
	0xBAA6, 0xBB74, 0xBC3E, 0xBD04, 0xBDC8, 0xBE88, 0xBF45, 0xBFFF,
	0xC0B6, 0xC16B, 0xC21C, 0xC2CB, 0xC378, 0xC422, 0xC4CA, 0xC56F,
	0xC612, 0xC6B3, 0xC751, 0xC7EE, 0xC889, 0xC921, 0xC9B8, 0xCA4C,
	0xCADF, 0xCB70, 0xCBFF, 0xCC8D, 0xCD19, 0xCDA3, 0xCE2C, 0xCEB3,
	0xCF38, 0xCFBC, 0xD03F, 0xD0C0, 0xD140, 0xD1BE, 0xD23B, 0xD2B7,
	0xD331, 0xD3AB, 0xD423, 0xD499, 0xD50F, 0xD584, 0xD5F7, 0xD669,
	0xD6DA, 0xD74A, 0xD7B9, 0xD827, 0xD894, 0xD900, 0xD96B, 0xD9D5,
	0xDA3E, 0xDAA6, 0xDB0D, 0xDB74, 0xDBD9, 0xDC3E, 0xDCA1, 0xDD04,
	0xDD66, 0xDDC8, 0xDE28, 0xDE88, 0xDEE7, 0xDF45, 0xDFA2, 0xDFFF,
	0xE05B, 0xE0B6, 0xE111, 0xE16B, 0xE1C4, 0xE21C, 0xE274, 0xE2CB,
	0xE322, 0xE378, 0xE3CD, 0xE422, 0xE476, 0xE4CA, 0xE51D, 0xE56F,
	0xE5C1, 0xE612, 0xE663, 0xE6B3, 0xE702, 0xE751, 0xE7A0, 0xE7EE,
	0xE83C, 0xE889, 0xE8D5, 0xE921, 0xE96D, 0xE9B8, 0xEA02, 0xEA4C,
	0xEA96, 0xEADF, 0xEB28, 0xEB70, 0xEBB8, 0xEBFF, 0xEC46, 0xEC8D,
	0xECD3, 0xED19, 0xED5E, 0xEDA3, 0xEDE7, 0xEE2C, 0xEE6F, 0xEEB3,
	0xEEF6, 0xEF38, 0xEF7A, 0xEFBC, 0xEFFE, 0xF03F, 0xF080, 0xF0C0,
	0xF100, 0xF140, 0xF17F, 0xF1BE, 0xF1FD, 0xF23B, 0xF279, 0xF2B7,
	0xF2F4, 0xF331, 0xF36E, 0xF3AB, 0xF3E7, 0xF423, 0xF45E, 0xF499,
	0xF4D4, 0xF50F, 0xF549, 0xF584, 0xF5BD, 0xF5F7, 0xF630, 0xF669,
	0xF6A2, 0xF6DA, 0xF712, 0xF74A, 0xF782, 0xF7B9, 0xF7F0, 0xF827,
	0xF85E, 0xF894, 0xF8CA, 0xF900, 0xF935, 0xF96B, 0xF9A0, 0xF9D5,
	0xFA09, 0xFA3E, 0xFA72, 0xFAA6, 0xFADA, 0xFB0D, 0xFB41, 0xFB74,
	0xFBA6, 0xFBD9, 0xFC0B, 0xFC3E, 0xFC70, 0xFCA1, 0xFCD3, 0xFD04,
	0xFD35, 0xFD66, 0xFD97, 0xFDC8, 0xFDF8, 0xFE28, 0xFE58, 0xFE88,
	0xFEB7, 0xFEE7, 0xFF16, 0xFF45, 0xFF74, 0xFFA2, 0xFFD1, 0xFFFF
};

// The number of the n-th word of the events, 0 beyond the end: the original reads what lies after
// them.
uint32 wordAt(const Common::Array<uint32> &words, uint index) {
	return index < words.size() ? words[index] : 0;
}

// The number of words that the general event with this header takes: a length of 0 would make the
// reader return to the same event for ever.
uint32 generalEventLength(uint32 header) {
	uint32 length = header & 0xFFFFu;
	return length < 1 ? 1 : length;
}

} // End of anonymous namespace

MusicMedia::MusicMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track, QuickTime::MusicOutput *output)
		: _host(host), _out(output), _usable(false), _currentSample(-1), _eventPos(-1), _trackVolume(0), _deviceVolume(kNoDeviceVolume),
		_trackRate(0), _trackEnabled(true), _trackActive(false), _deviceOpen(false), _mediaTimeScale(0), _movieTimeScale(0),
		_startOfActiveSegment(0), _endOfActiveSegment(0), _trackDuration(0), _totalMediaDuration(0), _mediaToMovieScale(0x10000),
		_currentEditStart(0), _editDuration(0), _editMediaTime(0), _editMediaRate(0x10000), _noteLimit(0), _currentMediaTime(0),
		_soundSchedulingTime(0), _currentEditAbsoluteTime(0), _lookAhead(0), _channelGroups(kMusicExtendedChannels), _language(0),
		_ringRead(0), _ringWrite(0), _alarmSet(false), _alarmArmed(false), _alarmTime(0) {
	memset(_instrumentMap, 0, sizeof(_instrumentMap));
	memset(_extendedChannelMap, kNone, sizeof(_extendedChannelMap));
	memset(_baseChannelMap, kNone, sizeof(_baseChannelMap));
	memset(_channelInstrument, kNone, sizeof(_channelInstrument));
	memset(_channelNoteOffTime, 0, sizeof(_channelNoteOffTime));
	memset(_ring, 0, sizeof(_ring));

	_usable = load(movie, track);
}

MusicMedia::~MusicMedia() {
	if (_deviceOpen) {
		resetChannels();
		closeDevice();
	}
}

OSType MusicMedia::mediaType() const {
	return MKTAG('m', 'u', 's', 'i');
}

// Reading the atoms of the track

bool MusicMedia::load(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	const QuickTime::SampleTable &table = track.media.samples;

	if (!track.hasTkhd || !track.media.hasMdhd || !table.hasStco || !table.hasStsc || !table.hasStsd || !table.hasStsz || !table.hasStts)
		return false;

	if (table.descriptions.empty())
		return false;

	_movieTimeScale = (uint32)movie.timeScale;
	_trackVolume = movie.preferredVolume;
	_mediaTimeScale = track.media.timeScale;
	_language = track.media.language;
	_trackDuration = track.duration;
	_lookAhead = 2u * _movieTimeScale;
	_endOfActiveSegment = 0;

	loadEdits(track);
	if (!loadSamples(track))
		return false;

	if (_movieTimeScale == _mediaTimeScale)
		_mediaToMovieScale = 0x10000;
	else
		_mediaToMovieScale = _host.math().timeScaleFactor((int32)_movieTimeScale, _mediaTimeScale, 0x10000u);

	loadInstruments(table.descriptions[0]);
	preloadSamples(track);
	return true;
}

void MusicMedia::loadEdits(const QuickTime::TrackInfo &track) {
	const FixMath &math = _host.math();
	const uint count = track.hasEditList ? track.edits.size() : 0;

	if (count > 1) {
		int32 absoluteTime = 0;

		for (uint i = 0; i < count; i++) {
			Edit edit;
			edit.start = absoluteTime;
			edit.duration = (int32)track.edits[i].duration;
			edit.mediaTime = track.edits[i].mediaTime;
			edit.mediaRate = track.edits[i].rate;
			absoluteTime += edit.duration;
			_edits.push_back(edit);
		}
	} else if (count == 1) {
		_currentEditStart = 0;
		_editDuration = (int32)track.edits[0].duration;
		_editMediaTime = track.edits[0].mediaTime;
		const uint32 rate = (uint32)track.edits[0].rate;
		_editMediaRate = rate != 0x10000 ? math.fromInt16(0x10000u, rate) : 0x10000;
	} else {
		_currentEditStart = 0;
		_editDuration = (int32)track.duration;
		_editMediaRate = 0x10000;
	}
}

// The table of the samples: the time, the place and the size of each one, from the sample tables of
// the track. The run of chunks is left for the next one when the next entry of the table starts at
// or before the chunk that follows, which it tests for the second entry of the table every time.
bool MusicMedia::loadSamples(const QuickTime::TrackInfo &track) {
	const QuickTime::SampleTable &table = track.media.samples;
	// A table of sizes cannot give more samples than it lists; a constant size is bounded by the
	// data of the movie
	int32 total = (int32)table.declaredSamples;

	if (!table.constantSize && (uint32)total > table.sizes.size())
		total = (int32)table.sizes.size();

	if (total > kMaxSamples)
		total = kMaxSamples;

	if (total <= 0)
		return true;

	int32 offsetInChunk = 0;
	int32 mediaTime = 0;
	int32 runIndex = 0;
	int32 timeRunIndex = 0;
	int32 chunkNumber = 0;
	int32 chunkOffsetIndex = 0;
	int32 samplesLeftInTimeRun = table.timeToSample.empty() ? 0 : (int32)table.timeToSample[0].count;
	int32 samplesPerChunk = table.sampleToChunk.empty() ? 0 : (int32)table.sampleToChunk[0].samplesPerChunk;
	int32 samplesLeftInChunk = samplesPerChunk;
	const int32 runs = (int32)table.sampleToChunk.size();
	const int32 timeRuns = (int32)table.timeToSample.size();

	_samples.reserve(total);
	for (int32 index = 0; index < total; index++) {
		Sample sample;
		sample.startTime = mediaTime;
		sample.duration = timeRunIndex < timeRuns ? (int32)table.timeToSample[timeRunIndex].duration : 0;

		const uint32 chunkOffset = (uint32)chunkOffsetIndex < table.chunkOffsets.size() ? (uint32)table.chunkOffsets[chunkOffsetIndex] : 0;
		sample.fileOffset = offsetInChunk + (int32)chunkOffset;

		if (table.constantSize)
			sample.dataSize = (int32)table.constantSize;
		else
			sample.dataSize = (uint32)index < table.sizes.size() ? (int32)table.sizes[index] : 0;

		sample.preloaded = -1;
		_samples.push_back(sample);

		offsetInChunk += sample.dataSize;
		mediaTime += sample.duration;

		if (!--samplesLeftInChunk) {
			chunkNumber++;
			chunkOffsetIndex++;
			offsetInChunk = 0;

			// The table holds the first chunk of a run counted from 0, the original counts from 1
			if (runs - 1 > runIndex && (int32)(table.sampleToChunk[1].firstChunk + 1) <= chunkNumber + 1) {
				runIndex++;
				samplesPerChunk = (int32)table.sampleToChunk[runIndex].samplesPerChunk;
			}

			samplesLeftInChunk = samplesPerChunk;
		}

		if (!--samplesLeftInTimeRun) {
			if (timeRuns - 1 > timeRunIndex)
				timeRunIndex++;

			samplesLeftInTimeRun = timeRunIndex < timeRuns ? (int32)table.timeToSample[timeRunIndex].count : 0;
		}
	}

	_totalMediaDuration = mediaTime;
	return true;
}

// The instrument of each part comes from the note requests at the start of the sample description:
// a general event whose last word marks a request for a note channel. A part that has none plays
// the first instrument.
void MusicMedia::loadInstruments(const QuickTime::SampleDescription &description) {
	const Common::Array<byte> &data = description.data;
	Common::Array<uint32> words;

	for (uint i = 4; i + 4 <= data.size(); i += 4)
		words.push_back(READ_BE_UINT32(&data[i]));

	uint position = 0;
	while (position < words.size()) {
		const uint32 word = words[position];

		if (word & 0x80000000u) {
			if ((word & 0xF0000000u) != 0xF0000000u) {
				position += 2;
				continue;
			}

			const uint32 length = word & 0xFFFFu;
			if (length < 2)
				break;

			const uint request = position;
			position += length;
			const uint32 trailer = wordAt(words, position - 1);
			if ((trailer & 0xC0000000u) != 0xC0000000u)
				break;

			if ((trailer & 0x3FFF0000u) == 0x10000u) {
				// The instrument number is the word after the 20 of the note request
				int32 instrument = (int32)wordAt(words, request + 21) - 1;
				byte mapped;

				if (instrument >= 0x402F || (instrument >= 0x80 && instrument < 0x4000)) {
					mapped = kNone;
				} else {
					if (instrument >= 0x4000)
						instrument -= 0x3F80;

					mapped = (byte)instrument;
				}

				_instrumentMap[(word & 0xFFF0000u) >> 16] = mapped;
			}
		} else {
			if ((word & 0xE0000000u) == 0x60000000u)
				break;

			position++;
		}
	}
}

// The samples that the load settings of the track ask for are read now and kept
void MusicMedia::preloadSamples(const QuickTime::TrackInfo &track) {
	if (!track.hasLoad)
		return;

	int32 rangeStart = track.load.startTime;
	int32 rangeEnd = track.load.duration + rangeStart;

	if (rangeStart == -1 && (track.load.flags & 3) != 0) {
		rangeStart = 0;
		rangeEnd = (int32)_trackDuration;
	}

	if (rangeStart == rangeEnd)
		rangeEnd++;

	if (rangeStart < 0 || rangeEnd <= 0)
		return;

	uint64 totalSize = 0;
	for (uint i = 0; i < _samples.size(); i++) {
		if ((uint32)rangeStart <= (uint32)_samples[i].startTime && (uint32)_samples[i].startTime < (uint32)rangeEnd)
			totalSize += (uint32)_samples[i].dataSize;
	}

	Common::SeekableReadStream *stream = _host.dataStream();
	if (!totalSize || !stream || totalSize > (uint64)stream->size())
		return;

	_preload.resize(totalSize);
	uint32 place = 0;

	for (uint i = 0; i < _samples.size(); i++) {
		Sample &sample = _samples[i];

		if ((uint32)rangeStart <= (uint32)sample.startTime && (uint32)sample.startTime < (uint32)rangeEnd) {
			sample.preloaded = (int32)place;
			const uint32 size = (uint32)sample.dataSize;

			if (!stream->seek((uint32)sample.fileOffset) || stream->read(&_preload[place], size) != size)
				sample.preloaded = -1;

			place += size;
		}
	}
}

bool MusicMedia::readSampleData(const Sample &sample, byte *bytes) {
	const uint32 size = (uint32)sample.dataSize;

	if (sample.preloaded >= 0) {
		memcpy(bytes, &_preload[sample.preloaded], size);
		return true;
	}

	Common::SeekableReadStream *stream = _host.dataStream();
	return stream && stream->seek((uint32)sample.fileOffset) && stream->read(bytes, size) == size;
}

// The time and the device

uint32 MusicMedia::now() const {
	return _host.playState().now;
}

bool MusicMedia::playing() const {
	return _trackEnabled && _trackActive && _trackRate > 0 && _trackVolume > 0;
}

// The message goes to the device unless a data byte has its top bit set: the device refuses such a
// message.
void MusicMedia::send(uint32 message) {
	if (!_out)
		return;

	const uint32 first = (message >> 8) & 0xFF;
	const uint32 second = (message >> 16) & 0xFF;
	const uint32 status = message & 0xF0;

	if (first > 0x7F)
		return;

	if (status != 0xC0 && second > 0x7F)
		return;

	_out->send(message & 0xFFFFFFu);
}


// The device is taken for the music: its queue starts empty and it gets the volume of the track.
bool MusicMedia::openDevice() {
	_ringRead = 0;
	_ringWrite = 0;
	cancelAlarm();
	_alarmSet = false;
	_deviceOpen = true;
	_deviceVolume = kNoDeviceVolume;
	setDeviceVolume(_trackVolume);
	return true;
}

// The device goes back to the volume it had before the track took it.
void MusicMedia::closeDevice() {
	if (!_deviceOpen)
		return;

	resetDevice();
	setMasterVolume(_deviceVolume);
	_deviceOpen = false;
}

// A device that has played notes goes back to its starting state: no note sounds, no controller is
// left where a tune set it.
void MusicMedia::resetDevice() {
	static const byte kGeneralMidiOn[] = {0x7E, 0x7F, 0x09, 0x01};

	if (!_out)
		return;

	_out->sysEx(kGeneralMidiOn, sizeof(kGeneralMidiOn));
	for (uint32 channel = 0; channel < kChannels; channel++) {
		_out->send(0xB0 | channel | (0x78 << 8));
		_out->send(0xB0 | channel | (0x79 << 8));
	}
}

// The volume of the device is its master volume. It takes the louder of the two sides, as a device
// with one volume does.
void MusicMedia::setMasterVolume(uint32 stereo) {
	const uint32 left = stereo & 0xFFFFu;
	const uint32 right = stereo >> 16;
	const uint32 level = MAX(left, right);
	const uint32 volume = (level * 0x3FFFu + 0x7FFFu) / 0xFFFFu;
	const byte message[] = {0x7F, 0x7F, 0x04, 0x01, (byte)(volume & 0x7F), (byte)(volume >> 7)};

	if (_out)
		_out->sysEx(message, sizeof(message));
}

// The track volume, 8.8 numbers from -256 to 256 of which only the size counts, goes through a
// curve to the volume of the device.
void MusicMedia::setDeviceVolume(int16 volume) {
	volume = CLIP<int16>(volume, -256, 256);
	_trackVolume = volume;

	if (!_deviceOpen)
		return;

	int16 magnitude = volume < 0 ? (int16)-volume : volume;
	if (magnitude > 255)
		magnitude = 255;

	const FixMath &math = _host.math();
	const int32 curve = kVolumeCurve[magnitude];
	const int32 left = math.mulDiv(curve, (int32)(_deviceVolume & 0xFFFFu), 0xFFFF);
	const int32 right = math.mulDiv(curve, (int32)(_deviceVolume >> 16), 0xFFFF);

	setMasterVolume((uint32)left | ((uint32)right << 16));
}

// What the queue holds is dropped and the delivery stops. The notes that sound are ended by the
// reset of the device.
void MusicMedia::resetChannels() {
	dropQueuedMessages();
	cancelAlarm();

	if (_deviceOpen) {
		resetDevice();
		setDeviceVolume(_trackVolume);
	}

	clearSchedule();
	_currentEditAbsoluteTime = 0;
	_noteLimit = 0;
	_currentSample = -1;
	_eventPos = -1;
	_alarmSet = false;
	memset(_extendedChannelMap, kNone, sizeof(_extendedChannelMap));
	memset(_baseChannelMap, kNone, sizeof(_baseChannelMap));
	memset(_channelInstrument, kNone, sizeof(_channelInstrument));
}

void MusicMedia::dropQueuedMessages() {
	_ringRead = _ringWrite;
}

void MusicMedia::clearSchedule() {
	_schedule.clear();
}

// Reading the events

// The edit that the movie time is in decides where in the media the events come from and how fast
// they play.
void MusicMedia::updateCurrentEdit(uint32 clock) {
	const MovieTimeBase &timeBase = _host.timeBase();
	const FixMath &math = _host.math();

	if (!_edits.empty()) {
		const uint32 movieRelativeTime = (uint32)timeBase.timeAt(clock);
		uint current = 0;

		for (uint i = 1; i < _edits.size() && (uint32)_edits[i].start <= movieRelativeTime; i++)
			current = i;

		const Edit &edit = _edits[current];
		_currentEditStart = edit.start;
		_editDuration = edit.duration;
		_editMediaTime = edit.mediaTime;

		if (edit.mediaRate == 0x10000)
			_editMediaRate = 0x10000;
		else
			_editMediaRate = math.fromInt16(0x10000u, (uint32)edit.mediaRate);
	}

	_noteLimit = (uint32)timeBase.clockDelta(_editDuration);
	if (_editMediaRate != 0x10000) {
		const Fixed inverse = math.fromInt16(0x10000u, (uint32)_editMediaRate);
		_noteLimit = (uint32)math.fixedMul((int32)_noteLimit, inverse);
	}

	_noteLimit += timeBase.clockOf(_currentEditStart);
}

// The events of a sample are 32 bit numbers in the order of the file.
bool MusicMedia::loadSample(int index) {
	const Sample &sample = _samples[index];
	Common::SeekableReadStream *stream = _host.dataStream();
	Common::Array<byte> bytes;

	// A sample that lies outside the data of the movie cannot be read
	if (sample.dataSize < 0 || (sample.preloaded < 0 && (!stream || (uint64)(uint32)sample.fileOffset + (uint32)sample.dataSize > (uint64)stream->size())))
		return false;

	bytes.resize((uint32)sample.dataSize);
	if (sample.dataSize > 0 && !readSampleData(sample, bytes.data()))
		return false;

	_sampleData.resize((uint32)sample.dataSize / 4);
	for (uint i = 0; i < _sampleData.size(); i++)
		_sampleData[i] = READ_BE_UINT32(&bytes[i * 4]);

	_currentSample = index;
	return true;
}

// The events go on in the sample that follows the one being read.
bool MusicMedia::advanceToNextSample() {
	if (_currentSample < 0 || _currentSample + 1 >= (int)_samples.size())
		return false;

	if (!loadSample(_currentSample + 1)) {
		_currentSample = -1;
		return false;
	}

	return true;
}

// The first event to play after a jump to a movie time: the sample that the time is in is read from
// its start, the rests add up to the time, and the last event before it is the first one played.
// The time that is left of the rest that it is in goes to _currentMediaTime, so that the rest is
// shortened.
bool MusicMedia::seekToTime(int32 movieTime) {
	if (_samples.empty())
		return false;

	const FixMath &math = _host.math();
	const uint32 mediaTime = (uint32)math.mulDiv(movieTime, (int32)_mediaTimeScale, (int32)_movieTimeScale);
	uint next = 1;

	for (; next < _samples.size(); next++) {
		if ((uint32)_samples[next].startTime >= mediaTime)
			break;
	}

	const int index = (int)next - 1;
	if (!loadSample(index))
		return false;

	uint32 time = (uint32)_samples[index].startTime;
	uint position = 0;
	uint restart = 0;
	int32 editMediaTime = _editMediaTime;

	if (_mediaToMovieScale != 0x10000)
		editMediaTime = math.fixedMul(editMediaTime, _mediaToMovieScale);

	const uint32 target = (uint32)editMediaTime + mediaTime;
	uint32 previousTime = time;

	while (time < target) {
		if (position >= _sampleData.size())
			break;

		const uint32 word = _sampleData[position++];

		if (!(word & 0x80000000u)) {
			if ((word & 0xE0000000u) == 0x60000000u)
				break;

			if ((word & 0x60000000u) == 0) {
				previousTime = time;
				time += word & 0xFFFFFFu;

				if (time <= target)
					restart = position;
				else
					position = restart;
			}
		} else if ((word & 0xF0000000u) == 0xF0000000u) {
			position += generalEventLength(word) - 1;
		} else {
			position++;
		}
	}

	_eventPos = (int)position;
	_currentMediaTime = (int32)(target - previousTime);
	return true;
}

// Messages and channels

// The messages wait in the order of their time; a message that is already there for the same time
// is not queued again.
void MusicMedia::queueMessage(uint32 time, uint32 message) {
	Common::List<Scheduled>::iterator it = _schedule.begin();

	for (; it != _schedule.end(); ++it) {
		if (time < it->time)
			break;

		if (time == it->time && it->message == message)
			return;
	}

	Scheduled entry;
	entry.time = time;
	entry.message = message;
	_schedule.insert(it, entry);
}

// What is due moves from the schedule to the ring that the delivery reads; a full ring loses the
// message that did not fit.
void MusicMedia::moveToRing(uint32 schedulingTime) {
	uint write = _ringWrite;
	const uint read = _ringRead;

	while (!_schedule.empty() && _schedule.front().time <= schedulingTime) {
		_ring[write] = _schedule.front().message;
		_schedule.pop_front();
		const uint written = write++;

		if (write >= kRingSize)
			write = 0;

		if (read == write) {
			write = written;
			break;
		}
	}

	_ringWrite = write;
}

// A channel that no instrument holds, or else one whose last note has ended, or 255
int MusicMedia::findFreeChannel(int first, int last, uint32 time) const {
	for (int channel = first; channel <= last; channel++) {
		if (_channelInstrument[channel] == kNone)
			return channel;
	}

	for (int channel = first; channel <= last; channel++) {
		if (_channelNoteOffTime[channel] < time)
			return channel;
	}

	return 255;
}

// The first note of an instrument takes a channel and sets the instrument on it; the drum kits all
// play on the drum channel.
int MusicMedia::allocateExtendedChannel(uint32 time, uint8 instrument) {
	byte &mapped = _extendedChannelMap[instrument];
	int channel;

	if (mapped != kNone)
		return mapped;

	if (instrument < 0x80) {
		channel = findFreeChannel(0, 8, time);
		if (channel == 255)
			return 255;

		queueMessage(time, (uint32)channel | ((uint32)instrument << 8) | 0xC0u);
	} else {
		channel = 9;
	}

	mapped = (byte)channel;
	_channelInstrument[channel] = instrument;
	return channel;
}

int MusicMedia::allocateBaseChannel(uint32 time, uint8 instrument) {
	byte &mapped = _baseChannelMap[instrument];
	int channel;

	if (mapped != kNone)
		return mapped;

	if (instrument < 0x80) {
		channel = findFreeChannel(12, 14, time);
		if (channel == 255)
			return 255;

		queueMessage(time, (uint32)channel | ((uint32)instrument << 8) | 0xC0u);
	} else {
		channel = 15;
	}

	mapped = (byte)channel;
	_channelInstrument[channel] = instrument;
	return channel;
}

// The end of the note: a time marker makes the delivery wait for it, then the note is switched off
void MusicMedia::playNote(uint32 time, uint32 endTime, int part, int note, int velocity) {
	const uint8 instrument = _instrumentMap[part];

	if (instrument == kNone)
		return;

	const uint32 end = MIN(endTime, _noteLimit);
	const int noteByte = instrument < 0x80 ? note : instrument - 93;

	if (_channelGroups & kMusicExtendedChannels) {
		const int channel = allocateExtendedChannel(time, instrument);
		if (channel == 255)
			return;

		queueMessage(time, (uint32)channel | ((uint32)noteByte << 8) | ((uint32)velocity << 16) | 0x90u);
		queueMessage(end, end | kTimeMarker);
		queueMessage(end, (uint32)channel | ((uint32)noteByte << 8) | 0x80u);

		if (_channelNoteOffTime[channel] < end)
			_channelNoteOffTime[channel] = end;
	}

	if (_channelGroups & kMusicBaseChannels) {
		const int channel = allocateBaseChannel(time, instrument);

		if (channel != 255) {
			queueMessage(time, (uint32)channel | ((uint32)noteByte << 8) | ((uint32)velocity << 16) | 0x90u);
			queueMessage(end, end | kTimeMarker);
			queueMessage(end, (uint32)channel | ((uint32)noteByte << 8) | 0x80u);

			if (_channelNoteOffTime[channel] < end)
				_channelNoteOffTime[channel] = end;
		}
	}
}

// A controller has a high and a low byte: the controller itself takes the high one, the controller
// 32 above it the low one
void MusicMedia::sendControlChange(uint32 time, int part, int controller, int high, int low) {
	const uint8 instrument = _instrumentMap[part];

	if (instrument == kNone)
		return;

	const int controllerNumber = controller & 0x1F;

	if (_channelGroups & kMusicExtendedChannels) {
		const int channel = allocateExtendedChannel(time, instrument);
		if (channel == 255)
			return;

		queueMessage(time, (uint32)channel | ((uint32)high << 16) | ((uint32)controllerNumber << 8) | 0xB0u);
		queueMessage(time, (uint32)channel | ((uint32)low << 16) | ((uint32)(controllerNumber + 32) << 8) | 0xB0u);
	}

	if (_channelGroups & kMusicBaseChannels) {
		const int channel = allocateBaseChannel(time, instrument);

		if (channel != 255) {
			queueMessage(time, (uint32)channel | ((uint32)high << 16) | ((uint32)controllerNumber << 8) | 0xB0u);
			queueMessage(time, (uint32)channel | ((uint32)low << 16) | ((uint32)(controllerNumber + 32) << 8) | 0xB0u);
		}
	}
}

// The bend is a signed 8.8 number of semitones: 2 semitones and more bend the note up as far as the
// device goes, -2 and less down
void MusicMedia::sendPitchBend(uint32 time, int part, int high, int low) {
	const uint8 instrument = _instrumentMap[part];

	if (instrument == kNone)
		return;

	const int16 value = (int16)(uint16)(((uint32)high << 8) | (uint32)low);
	int bend;

	if (value >= 512)
		bend = 0x3FFF;
	else if (value <= -512)
		bend = 1;
	else
		bend = value * 16 + 0x2000;

	const int bendHigh = (bend & 0x3F80) >> 7;
	const int bendLow = bend & 0x7F;

	if (_channelGroups & kMusicExtendedChannels) {
		const int channel = allocateExtendedChannel(time, instrument);
		if (channel == 255)
			return;

		queueMessage(time, (uint32)channel | ((uint32)bendHigh << 16) | ((uint32)bendLow << 8) | 0xE0u);
	}

	if (_channelGroups & kMusicBaseChannels) {
		const int channel = allocateBaseChannel(time, instrument);

		if (channel != 255)
			queueMessage(time, (uint32)channel | ((uint32)bendHigh << 16) | ((uint32)bendLow << 8) | 0xE0u);
	}
}

// The length of a note or a rest, in media time units, as a number of clock ticks
uint32 MusicMedia::scaledEventDuration(int32 delta) const {
	const FixMath &math = _host.math();

	if (_mediaToMovieScale != 0x10000)
		delta = math.fixedMul(delta, _mediaToMovieScale);

	if (_editMediaRate != 0x10000)
		delta = math.fixedMul(delta, _editMediaRate);

	return (uint32)_host.timeBase().clockDelta(delta);
}

// A note of two words: the pitch (with a fraction of a semitone in the low byte when it is above
// 0x80), the part, the velocity and the duration
void MusicMedia::processNoteEvent(uint32 first, uint32 second, uint32 time) {
	uint32 pitch = first & 0x7FFFu;
	const uint32 part = (first & 0xFFF0000u) >> 16;
	const uint32 duration = second & 0x3FFFFFu;
	const uint32 velocity = (second & 0x1FC00000u) >> 22;

	if ((uint32)_currentMediaTime >= duration)
		return;

	const uint32 delta = duration - (uint32)_currentMediaTime;
	uint32 fraction = 0;

	if (pitch > 0x80u) {
		fraction = pitch & 0xFFu;
		pitch >>= 8;
	}

	const uint32 endTime = scaledEventDuration((int32)delta) + time;

	if (fraction) {
		const int32 bend = _host.math().fixedMul(4096, (int32)(fraction << 8)) + 0x2000;
		sendPitchBend(time, (int)part, (bend & 0x3F80) >> 7, bend & 0x7F);
	}

	playNote(time, endTime, (int)part, (int)pitch, (int)velocity);
	if (fraction)
		sendPitchBend(endTime, (int)part, 64, 0);
}

// A note of one word: the part, the pitch from 32, the velocity and the duration
void MusicMedia::processCompressedNoteEvent(uint32 word, uint32 time) {
	const uint32 part = (word & 0x1F000000u) >> 24;
	const uint32 note = ((word & 0xFC0000u) >> 18) + 0x20u;
	const uint32 velocity = (word & 0x3F800u) >> 11;
	const uint32 duration = word & 0x7FFu;

	if (duration > (uint32)_currentMediaTime) {
		const uint32 endTime = scaledEventDuration((int32)(duration - (uint32)_currentMediaTime)) + time;
		playNote(time, endTime, (int)part, (int)note, (int)velocity);
	}
}

// A rest: the time of the next event is marked, and the clock of the events moves on by the length
// of the rest
uint32 MusicMedia::processRestEvent(uint32 word, uint32 time) {
	uint32 delta = (word & 0xFFFFFFu) - (uint32)_currentMediaTime;

	if (delta <= 1)
		delta = 1;

	const uint32 endTime = scaledEventDuration((int32)delta) + time;
	if (time < endTime)
		queueMessage(endTime, endTime | kTimeMarker);

	_currentMediaTime = 0;
	return endTime - time;
}

void MusicMedia::processImmediateControlEvent(uint32 word, uint32 time) {
	const uint32 part = (word & 0x1F000000u) >> 24;
	const uint32 controller = (word & 0xFF0000u) >> 16;
	const uint32 high = (word >> 8) & 0xFFu;
	const uint32 low = word & 0xFFu;

	if (controller == 32)
		sendPitchBend(time, (int)part, (int)high, (int)low);
	else
		sendControlChange(time, (int)part, (int)controller, (int)high, (int)low);
}

void MusicMedia::processControlChangeEvent(uint32 first, uint32 second, uint32 time) {
	const uint32 part = (first & 0xFFF0000u) >> 16;
	const uint32 high = (first >> 8) & 0xFFu;
	const uint32 low = first & 0xFFu;
	const uint32 controller = second & 0xFFu;

	if (controller == 32)
		sendPitchBend(time, (int)part, (int)high, (int)low);
	else
		sendControlChange(time, (int)part, (int)controller, (int)high, (int)low);
}

// The events are read up to a movie time and turned into messages with the clock reading at which
// they are due. The top bit of an event word clear: a rest, a note of one word, an immediate
// control change or (011 in the top three bits) the end of the tune; set: a general event (its
// length in words in the low 16 bits), a note (9) or a control change (A) of two words; other
// events of two words are skipped.
void MusicMedia::processEventsUntilTime(int32 movieRelativeTime) {
	const MovieTimeBase &timeBase = _host.timeBase();
	const uint32 targetTime = timeBase.clockOf(movieRelativeTime);
	uint32 schedulingTime = _soundSchedulingTime;
	int event = _eventPos;
	int end = _currentSample >= 0 ? (int)_sampleData.size() : 0;

	while (schedulingTime < targetTime) {
		if (_noteLimit < schedulingTime)
			updateCurrentEdit(schedulingTime);

		if (event < 0) {
			if (!seekToTime(timeBase.timeAt(schedulingTime)))
				break;

			event = _eventPos;
			end = (int)_sampleData.size();
		}

		if (event >= end) {
			if (!advanceToNextSample())
				break;

			event = 0;
			end = (int)_sampleData.size();
		}

		const uint32 word = _sampleData[event++];

		if (word & 0x80000000u) {
			const uint32 kind = word & 0xF0000000u;

			if (kind == 0xF0000000u) {
				event += (int)generalEventLength(word) - 1;
			} else {
				const uint32 second = wordAt(_sampleData, event++);

				if ((second & 0xA0000000u) == 0x80000000u) {
					if (kind == 0x90000000u)
						processNoteEvent(word, second, schedulingTime);
					else if (kind == 0xA0000000u)
						processControlChangeEvent(word, second, schedulingTime);
				}
			}
		} else {
			const uint32 kind = word & 0xE0000000u;

			if (kind == 0x60000000u)
				break;

			if (kind == 0x20000000u)
				processCompressedNoteEvent(word, schedulingTime);
			else if (kind == 0x40000000u)
				processImmediateControlEvent(word, schedulingTime);
			else if (kind == 0)
				schedulingTime += processRestEvent(word, schedulingTime);
		}
	}

	_soundSchedulingTime = schedulingTime;
	_currentEditAbsoluteTime = (uint32)movieRelativeTime;
	_eventPos = event;
}

// The delivery

// Reads the events up to two seconds ahead of the movie time (never past the end of the track or of
// the active segment) when at least half a second of them is not read yet, and gets the messages
// ready.
void MusicMedia::updateScheduler() {
	if (_ringRead == _ringWrite) {
		_alarmSet = false;
		cancelAlarm();
	}

	uint32 fetchedTime = (uint32)_host.playState().movieTime + _lookAhead;
	if (_trackDuration < fetchedTime)
		fetchedTime = _trackDuration;

	if ((uint32)_endOfActiveSegment < fetchedTime)
		fetchedTime = (uint32)_endOfActiveSegment;

	const uint32 editTime = _currentEditAbsoluteTime;
	if (editTime < fetchedTime && (_movieTimeScale >> 1) <= fetchedTime - editTime) {
		processEventsUntilTime((int32)fetchedTime);
		moveToRing(_soundSchedulingTime);

		if (!_alarmSet) {
			if (_host.version() >= QuickTime::kVersion2_12) {
				// The scheduler is asked for a delivery as soon as possible
				armAlarm(now());
			} else {
				// QuickTime 2.01 runs the delivery at once
				sendMessages(now());
			}

			_alarmSet = true;
		}
	}
}

// What the scheduler (QuickTime 2.12) or the timer (QuickTime 2.01) runs when the delivery is due.
// A message that is not a marker is sent; a marker whose time has not come stops the delivery until
// its time, or for 1000 ms when it is further away.
void MusicMedia::sendMessages(uint32 clock) {
	const bool timerBased = _host.version() < QuickTime::kVersion2_12;
	uint32 marker = 0;
	uint16 delay = 0;

	if (timerBased && _ringRead == _ringWrite)
		return;

	if (_ringRead != _ringWrite) {
		for (;;) {
			marker = _ring[_ringRead];

			if (marker & kTimeMarker) {
				if (!(clock & kTimeMarker))
					marker &= 0x7FFFFFFFu;

				if (clock < marker) {
					const bool consume = marker - clock <= kMaxAlarmPeriod;

					delay = consume ? (uint16)(marker - clock) : kMaxAlarmPeriod;
					if (consume)
						_ringRead = (_ringRead + 1) % kRingSize;

					break;
				}
			} else {
				send(marker);
			}

			_ringRead = (_ringRead + 1) % kRingSize;
			if (_ringRead == _ringWrite)
				break;
		}

		if (delay != 0)
			armAlarm(timerBased ? clock + delay : marker);
	}

	if (delay == 0 || _ringRead == _ringWrite) {
		_alarmSet = false;
		if (!timerBased)
			cancelAlarm();
	}
}

void MusicMedia::armAlarm(uint32 clock) {
	_alarmArmed = true;
	_alarmTime = clock;
}

void MusicMedia::cancelAlarm() {
	_alarmArmed = false;
	_alarmTime = 0;
}

void MusicMedia::pump() {
	if (!_alarmArmed)
		return;

	const uint32 clock = now();
	if (_alarmTime > clock)
		return;

	_alarmArmed = false;
	sendMessages(clock);
}

uint32 MusicMedia::nextWake() const {
	return _alarmArmed ? _alarmTime : 0;
}

uint MusicMedia::queuedMessages() const {
	return (_ringWrite + kRingSize - _ringRead) % kRingSize;
}

// The calls of the movie

void MusicMedia::setEnabled(bool enabled) {
	_trackEnabled = enabled;
}

void MusicMedia::setActive(bool active) {
	_trackActive = active;

	if (active) {
		if (_trackRate > 0 && _trackVolume > 0 && !_deviceOpen) {
			if (openDevice())
				updateScheduler();
		}
	} else if (_deviceOpen) {
		resetChannels();
		closeDevice();
	}
}

void MusicMedia::restart(TimeValue time) {
	if (_deviceOpen)
		resetChannels();

	_soundSchedulingTime = _host.timeBase().clockOf(time) - 1;
	if (playing() && _deviceOpen)
		updateScheduler();
}

void MusicMedia::setRate(Fixed rate) {
	if (rate <= 0) {
		if (_deviceOpen) {
			resetChannels();
			closeDevice();
		}
	}

	if (_deviceOpen) {
		if (_trackRate == rate)
			return;

		resetChannels();
	}

	_trackRate = rate;

	if (_trackEnabled && _trackActive) {
		if (rate > 0 && _trackVolume > 0 && (_deviceOpen || openDevice())) {
			const uint32 clock = now();

			if (_soundSchedulingTime > clock)
				_soundSchedulingTime = clock - 10;

			updateScheduler();
		}
	}
}

ComponentResult MusicMedia::preroll(TimeValue time, Fixed rate) {
	return QuickTime::kNoErr;
}

void MusicMedia::update() {
	if (playing() && (_deviceOpen || openDevice()))
		updateScheduler();

	pump();
}

void MusicMedia::setActiveSegment(TimeValue start, TimeValue end) {
	_startOfActiveSegment = start;
	_endOfActiveSegment = end;
}

void MusicMedia::setVolume(int16 volume) {
	volume = CLIP<int16>(volume, -256, 256);

	if (volume > 0) {
		if (_trackVolume <= 0 && _trackEnabled && _trackActive && _trackRate > 0 && !_deviceOpen) {
			setDeviceVolume(volume);

			if (openDevice()) {
				_soundSchedulingTime = now() - 1;
				updateScheduler();
			}
		} else {
			setDeviceVolume(volume);
		}
	} else {
		if (_trackVolume > 0 && _deviceOpen) {
			resetChannels();
			closeDevice();
		}

		_trackVolume = volume;
	}
}

int32 MusicMedia::status() const {
	// Without a device that plays the music the answer is that sound is not supported
	return _out ? (int32)QuickTime::kNoErr : (int32)kSoundSupportNotAvailable;
}

MediaPlayer *createMusicMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track, QuickTime::MusicOutput *output) {
	// Without an output of the caller the music goes to the MIDI device of the host
	QuickTime::MusicOutput *own = nullptr;
	const QuickTime::Options &options = host.options();

	if (!output && options.midi) {
		own = new QuickTime::MidiDriverOutput(options.midi);
		output = own;
	}

	MusicMedia *player = new MusicMedia(host, movie, track, output);

	if (!player->usable()) {
		delete player;
		delete own;
		return nullptr;
	}

	player->ownOutput(own);

	if (!output)
		warning("QuickTime music: no MIDI device, the music of this movie is silent");
	else if (own)
		warning("QuickTime music: MIDI device %s", options.midiName.empty() ? "of the host" : options.midiName.c_str());

	return player;
}

} // End of namespace QuickTimeLegacy
