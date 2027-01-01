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

#include "video/quicktime/modern/mpeg_media.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/samples.h"

using namespace QuickTime;

namespace QuickTimeModern {

namespace {

// The bytes that the stream of the sample keeps at hand
const uint32 kWindowSize = 64 * 1024;

const uint kFramesPerBlock = 8;

// How much sound is kept queued ahead of the time of the movie, on the clock of the stream
const int64 kLookahead = 90000;

const int64 kClockRate = 90000;

// The number of the atom of the first stream of a kind in the description of the media, and the kinds of
// the streams that the fork has: MPEG 1 video and audio
const int32 kStreamAtomIdBase = 1024;
const OSType kMpegSubTypeVideo = MKTAG('m', '1', 'v', ' ');
const OSType kMpegSubTypeAudio = MKTAG('m', '1', 'a', ' ');

// A track whose header names no graphics mode and no opcolor copies with dithering and the opcolor
// at half
GraphicsMode defaultMode(const GraphicsMode &track) {
	GraphicsMode mode = track;
	if (mode.mode == kModeSrcCopy && !mode.opColor[0] && !mode.opColor[1] && !mode.opColor[2]) {
		mode.mode = kModeDitherCopy;
		mode.opColor[0] = mode.opColor[1] = mode.opColor[2] = 0x8000;
	}

	return mode;
}

class MpegHandlerComponent : public MediaHandlerComponent {
public:
	MpegHandlerComponent(OSType mediaType, SoundClockComponent *soundClock) : _mediaType(mediaType), _clock(soundClock) {}

	MediaHandler *createHandler() override {
		return new MpegMediaHandler(_mediaType, _clock);
	}

private:
	OSType _mediaType;
	SoundClockComponent *_clock;
};

} // End of anonymous namespace

/**
 * The bytes of the one sample of the track, read through the sample source as the stream of the
 * file that they were made from.
 */
class MpegSampleStream : public Common::SeekableReadStream {
public:
	MpegSampleStream(SampleSource &samples, uint32 size) : _samples(samples), _size(size), _position(0), _eos(false), _windowStart(0) {}

	bool eos() const override { return _eos; }
	uint32 read(void *buffer, uint32 count) override;
	int64 pos() const override { return _position; }
	int64 size() const override { return _size; }

	bool seek(int64 offset, int whence = SEEK_SET) override {
		int64 target = offset;
		if (whence == SEEK_CUR)
			target = _position + offset;
		else if (whence == SEEK_END)
			target = (int64)_size + offset;

		if (target < 0 || target > (int64)_size)
			return false;

		_position = target;
		_eos = false;
		return true;
	}

private:
	SampleSource &_samples;
	uint32 _size;
	int64 _position;
	bool _eos;
	Common::Array<byte> _window;
	uint32 _windowStart;
};

uint32 MpegSampleStream::read(void *buffer, uint32 count) {
	byte *out = (byte *)buffer;
	uint32 done = 0;
	while (done < count && _position < (int64)_size) {
		const uint32 at = (uint32)_position;
		if (_window.empty() || at < _windowStart || at >= _windowStart + _window.size()) {
			const uint32 want = MIN<uint32>(kWindowSize, _size - at);
			if (_samples.readChunkBytes(0, at, want, _window) != kNoErr || _window.empty()) {
				_window.clear();
				break;
			}

			_windowStart = at;
		}

		const uint32 inWindow = at - _windowStart;
		const uint32 take = MIN<uint32>(count - done, _window.size() - inWindow);
		memcpy(out + done, &_window[inWindow], take);
		done += take;
		_position += take;
	}

	_eos = done < count;
	return done;
}

MpegMediaHandler::MpegMediaHandler(OSType mediaType, SoundClockComponent *soundClock) : _mediaType(mediaType), _clock(soundClock), _image(nullptr),
		_movieScale(0), _volume(0x100), _balance(0), _frameRate(0), _audioStarted(false), _nextFrame(0), _skipSamples(0), _queuedUntil(0),
		_videoStreamId(-1), _audioStreamId(-1), _streamStart(0), _streamKind(kMpegNoStream) {
}

MpegMediaHandler::~MpegMediaHandler() {
	releaseImage();
}

ComponentResult MpegMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	SampleSource &samples = host.samples();
	if (samples.sampleCount() < 1 || samples.sampleSize(0) == 0)
		return kInvalidMedia;

	_source.reset(new MpegSampleStream(samples, samples.sampleSize(0)));
	const MpegDetection detection = detectMpegStream(_source.get());
	if (detection.kind == kMpegNoStream || !scanMpegStream(_source.get(), detection.start, detection.kind, _info))
		return kInvalidMedia;

	_streamStart = detection.start;
	_streamKind = detection.kind;
	openDecoders();
	if (_audio)
		_output.reset(new SoundOutput(_clock));

	uint32 capabilities = 0;
	if (_video)
		capabilities |= kHandlerHasSpatial;

	if (_output)
		capabilities |= kHandlerWantsTime;

	setCapabilities(capabilities, kHandlerHasSpatial | kHandlerWantsTime);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_movieScale = init.movieTimeScale;
	_volume = init.volume;
	_balance = host.balance();
	_frameRate = _audio ? _audio->rate() : 0;

	if (_output) {
		_output->setOutputRate(host.version() >= kVersion4_12 ? 44100 : 22050);
		_output->setFilteredConversion(host.version() >= kVersion4_12);
		_output->setVolume(_volume, _balance);
	}

	return kNoErr;
}

// The decoders of the pictures and of the sound that the scan found
void MpegMediaHandler::openDecoders() {
	_video.reset();
	_audio.reset();

	if (_info.hasVideo) {
		_video.reset(new MpegVideoDecoder(_info, new MpegSegmentStream(_source.get(), _info.videoSegments)));
		if (!_video->isOpen())
			_video.reset();
	}

	if (_info.hasAudio) {
		_audio.reset(new MpegAudioDecoder(_info, new MpegSegmentStream(_source.get(), _info.audioSegments)));
		if (!_audio->isOpen())
			_audio.reset();
	}
}

// The streams of the system stream: each one has the number 1024 and its place among the streams of
// its kind (the last bits of the id of its packets), which is also the name that the list gives it as
// a number. The one that plays is the first, unless another was chosen; its kind is MPEG 1 video or
// audio.
ComponentResult MpegMediaHandler::streamList(bool audio, Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const {
	if (!isInitialized() || host().version() < kVersion5_02)
		return kBadComponentSelector;

	const Common::Array<byte> &ids = audio ? _info.audioStreamIds : _info.videoStreamIds;
	const int first = audio ? 0xC0 : 0xE0;
	list.clear();
	for (uint i = 0; i < ids.size(); i++) {
		MpegStreamEntry entry;
		entry.atomId = kStreamAtomIdBase + ((int)ids[i] - first);
		entry.name = Common::String::format("%d", entry.atomId);
		list.push_back(entry);
	}

	selected = MpegStreamChoice();
	const int wanted = audio ? _audioStreamId : _videoStreamId;
	if (!ids.empty()) {
		selected.streamId = (wanted >= 0 ? wanted : (int)ids[0]) - first;
		selected.subType = audio ? kMpegSubTypeAudio : kMpegSubTypeVideo;
	}

	return kNoErr;
}

ComponentResult MpegMediaHandler::videoStreamList(Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const {
	return streamList(false, list, selected);
}

ComponentResult MpegMediaHandler::audioStreamList(Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const {
	return streamList(true, list, selected);
}

ComponentResult MpegMediaHandler::selectStream(bool audio, const MpegStreamChoice &choice) {
	if (!isInitialized() || host().version() < kVersion5_02)
		return kBadComponentSelector;

	const Common::Array<byte> &ids = audio ? _info.audioStreamIds : _info.videoStreamIds;
	const int first = audio ? 0xC0 : 0xE0;
	const int id = first + choice.streamId;
	bool listed = false;
	for (uint i = 0; i < ids.size(); i++)
		listed = listed || (choice.streamId >= 0 && ids[i] == id);

	if (!listed)
		return kParamErr;

	// The stream is scanned again for the one that is asked for; what the track has of time stays
	const int videoId = audio ? _videoStreamId : id;
	const int audioId = audio ? id : _audioStreamId;
	MpegStreamInfo scanned;
	if (!scanMpegStream(_source.get(), _streamStart, _streamKind, scanned, videoId, audioId) || (audio ? !scanned.hasAudio : !scanned.hasVideo))
		return kInvalidMedia;

	scanned.firstTime = _info.firstTime;
	scanned.lastTime = _info.lastTime;
	_info = scanned;
	_videoStreamId = videoId;
	_audioStreamId = audioId;
	openDecoders();
	_frameRate = _audio ? _audio->rate() : 0;
	flushSound();
	invalidate();
	return kNoErr;
}

bool MpegMediaHandler::hasCharacteristic(OSType characteristic) const {
	if (characteristic == kAudioCharacteristic)
		return _output != nullptr;

	return GenericMediaHandler::hasCharacteristic(characteristic);
}

ComponentID MpegMediaHandler::offeredClock() const {
	if (!_clock || !_output || !isInitialized())
		return 0;

	return host().components().findNext(0, ComponentDescription(kClockComponentType, kClockSound, 0));
}

// The pictures

// The place in the order of showing of the picture that a media time falls in: the latest picture
// whose time has come, the first one before that
int32 MpegMediaHandler::pictureAt(TimeValue mediaTime) const {
	const uint count = _info.displayOrder.size();
	if (!_video || count == 0)
		return -1;

	const int64 streamTime = _info.firstTime + mediaTime;
	uint low = 0;
	uint high = count;
	while (low < high) {
		const uint middle = (low + high) / 2;
		if (_info.shown(middle).time <= streamTime)
			low = middle + 1;
		else
			high = middle;
	}

	return low ? (int32)low - 1 : 0;
}

// The first picture is on show from the start of the media
TimeValue MpegMediaHandler::pictureStart(uint index) const {
	return index == 0 ? 0 : (TimeValue)(_info.shown(index).time - _info.firstTime);
}

TimeValue MpegMediaHandler::pictureLength(uint index) const {
	if (index + 1 < _info.displayOrder.size())
		return pictureStart(index + 1) - pictureStart(index);

	return (TimeValue)_info.pictureTicks;
}

int32 MpegMediaHandler::sampleAt(TimeValue mediaTime) const {
	return _video ? pictureAt(mediaTime) : GenericMediaHandler::sampleAt(mediaTime);
}

bool MpegMediaHandler::sampleAtMediaTime(TimeValue mediaTime, uint32 &sample, TimeValue *start, TimeValue *duration) const {
	if (!_video)
		return GenericMediaHandler::sampleAtMediaTime(mediaTime, sample, start, duration);

	if (mediaTime < 0)
		return false;

	const int32 index = pictureAt(mediaTime);
	if (index < 0)
		return false;

	sample = (uint32)index;
	if (start)
		*start = pictureStart(index);

	if (duration)
		*duration = pictureLength(index);

	return true;
}

// The steps of the track are the pictures; the search of the other kinds of times is the one of the
// tables of the media
TimeValue MpegMediaHandler::nextInterestingTimeFrom(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue comparisonTime, bool &known) const {
	uint32 search = flags & 0xFF;
	if (flags & kNextTimeStep)
		search |= kNextTimeMediaSample;

	if (!_video || !(search & kNextTimeMediaSample))
		return GenericMediaHandler::nextInterestingTimeFrom(flags, mediaTime, rate, comparisonTime, known);

	known = true;
	const bool forward = rate >= 0;
	bool includeEdge = (flags & kNextTimeEdgeOK) != 0;
	TimeValue searchTime = mediaTime;
	for (;;) {
		uint32 sample = 0;
		TimeValue start = 0;
		TimeValue length = 0;
		if (!sampleAtMediaTime(searchTime, sample, &start, &length))
			return -1;

		if (includeEdge || forward) {
			TimeValue interesting = start;
			if ((!includeEdge || start != searchTime) && forward) {
				// There is no time after the last picture
				if (sample + 1 == _info.displayOrder.size())
					interesting = -1;
				else
					interesting += length;
			}

			return interesting;
		}

		includeEdge = true;
		searchTime = start - 1;
	}
}

TimeValue MpegMediaHandler::nextInterestingTime(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue *duration) const {
	uint32 search = flags & 0xFF;
	if (flags & kNextTimeStep)
		search |= kNextTimeMediaSample;

	if (!_video || !(search & kNextTimeMediaSample))
		return GenericMediaHandler::nextInterestingTime(flags, mediaTime, rate, duration);

	if (duration)
		*duration = 0;

	const TimeValue mediaDuration = (TimeValue)(_info.lastTime - _info.firstTime);
	if (mediaTime < 0 || mediaDuration < mediaTime)
		return -1;

	if (!(flags & kNextTimeEdgeOK)) {
		if ((rate < 0 && mediaTime == 0) || (rate >= 0 && mediaDuration == mediaTime))
			return -1;
	}

	bool known = true;
	const TimeValue result = nextInterestingTimeFrom(flags, mediaTime, rate, mediaTime, known);
	if (!known || result == -1)
		return -1;

	if (duration) {
		// The duration is the distance to the interesting time on the other side
		bool adjacentKnown = true;
		TimeValue adjacent = nextInterestingTimeFrom(flags & ~(uint32)kNextTimeEdgeOK, result, rate, result, adjacentKnown);
		if (!adjacentKnown || adjacent == -1)
			adjacent = rate < 0 ? 0 : mediaDuration;

		TimeValue length = result - adjacent;
		if (length < 0)
			length = adjacent - result;

		*duration = length;
	}

	return result;
}

// The picture

void MpegMediaHandler::ensureImage(uint width, uint height) {
	Compositor &compositor = host().compositor();
	const Graphics::PixelFormat format = compositor.display().isIndexed() ? DisplayModel::truecolor32().format : compositor.display().frameFormat();
	if (_image && (_image->bounds().width() != (int)width || _image->bounds().height() != (int)height || _image->surface().format != format))
		releaseImage();

	if (!_image)
		_image = compositor.newLayer(Common::Rect(width, height), format);
}

void MpegMediaHandler::releaseImage() {
	if (_image && isInitialized())
		host().compositor().releaseLayer(_image);

	_image = nullptr;
}

// Convert a picture and put it into the movie through the matrix, the clip and the graphics mode of
// the track, or into its layer
bool MpegMediaHandler::drawPicture(uint index, Layer *target) {
	MpegPlanes planes;
	if (!_video->picture(index, planes) || planes.width == 0 || planes.height == 0)
		return false;

	ensureImage(planes.width, planes.height);
	if (!_image)
		return false;

	_converter.convert(planes, *_image->surface().surfacePtr());

	// A picture is shown in the rectangle of the track, which has the shape that the pixels of the
	// stream ask for
	const int trackWidth = fixRound(host().trackInfo().width);
	const int trackHeight = fixRound(host().trackInfo().height);
	if (trackWidth <= 0 || trackHeight <= 0)
		return false;

	Matrix matrix;
	matrixFromRects(matrix, Common::Rect(0, 0, planes.width, planes.height), Common::Rect(0, 0, trackWidth, trackHeight));
	matrixConcat(drawMatrix(), matrix);

	Compositor &compositor = host().compositor();
	const bool ownLayer = target && target != compositor.composite();
	const GraphicsMode mode = defaultMode(ownLayer ? GraphicsMode() : host().graphicsMode());
	const Matte *matte = !ownLayer && host().matte() && !host().matte()->isEmpty() ? host().matte() : nullptr;
	compositor.drawImage(*_image, Common::Rect(planes.width, planes.height), matrix, ownLayer ? nullptr : host().displayClip(), matte, mode, target);
	return true;
}

ComponentResult MpegMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;

	feedSound();
	if (!_video || mediaTime < 0 || !(flags & kTaskForce))
		return kNoErr;

	const int32 index = pictureAt(mediaTime);
	if (index < 0)
		return kNoErr;

	if (flags & kTaskReportOnly) {
		result |= kResultDue;
		return kNoErr;
	}

	if (drawPicture((uint)index, target))
		result |= kResultDrew;

	return kNoErr;
}

// The sound

// The frame of sound that holds a time on the clock of the stream: the last one that starts at or
// before it, the first one before that
uint MpegMediaHandler::frameAt(int64 streamTime) const {
	const uint count = _info.frames.size();
	uint low = 0;
	uint high = count;
	while (low < high) {
		const uint middle = (low + high) / 2;
		if (_info.frames[middle].time <= streamTime)
			low = middle + 1;
		else
			high = middle;
	}

	return low ? low - 1 : 0;
}

void MpegMediaHandler::flushSound() {
	_audioStarted = false;
	if (_output)
		_output->flush();
}

// Queue the sound for the time of the movie, a second ahead
void MpegMediaHandler::feedSound() {
	if (!_output || !_audio || !isInitialized() || !isActive() || rate() <= 0 || _volume <= 0)
		return;

	const TimeValue movieNow = host().timeBase().getTime(_movieScale);
	const TimeValue mediaNow = host().movieToMediaTime(movieNow);
	if (mediaNow < 0)
		return;

	const int64 streamNow = _info.firstTime + mediaNow;
	const uint channels = _audio->channels();
	bool firstPiece = false;
	int64 delayTicks = 0;

	if (!_audioStarted) {
		_output->flush();
		_nextFrame = frameAt(streamNow);
		_skipSamples = 0;
		_queuedUntil = streamNow;

		const int64 frameTime = _info.frames[_nextFrame].time;
		if (streamNow >= frameTime) {
			// The time is inside a frame: the frame is decoded and the samples before the time are
			// dropped
			_skipSamples = (uint)MIN<int64>((streamNow - frameTime) * _frameRate / kClockRate, _info.audio.samplesPerFrame);
		} else {
			// The sound starts after the time
			delayTicks = frameTime - streamNow;
		}

		_audioStarted = true;
		firstPiece = true;
	}

	// The sound plays at the pitch that the rate of the movie gives it
	const Fixed movieRate = rate();
	const int64 ahead = kLookahead * movieRate / 0x10000;
	while (_nextFrame < _info.frames.size() && _queuedUntil < streamNow + ahead) {
		Common::Array<int16> pcm;
		const uint decoded = _audio->decode(_nextFrame, kFramesPerBlock, pcm);
		if (decoded == 0) {
			_nextFrame = _info.frames.size();
			break;
		}

		uint skip = MIN<uint>(_skipSamples, pcm.size() / channels);
		SoundPiece piece;
		piece.channels = (uint16)channels;
		piece.pcm.resize((pcm.size() / channels - skip) * channels);
		if (!piece.pcm.empty())
			memcpy(piece.pcm.data(), &pcm[skip * channels], piece.pcm.size() * sizeof(int16));

		piece.rate16 = (uint32)MIN<int64>((int64)_frameRate * movieRate, 0xFFFFFFFFLL);
		piece.rate = piece.rate16 >> 16;
		piece.contiguous = !firstPiece;
		piece.startMicros = firstPiece ? delayTicks * 1000000 / kClockRate * 0x10000 / (movieRate ? movieRate : 0x10000) : 0;
		if (!piece.pcm.empty())
			_output->queue(piece);

		_queuedUntil += (int64)piece.frames() * kClockRate / _frameRate;
		_nextFrame += decoded;
		_skipSamples = 0;
		firstPiece = false;
	}
}

ComponentResult MpegMediaHandler::setActive(bool active) {
	const ComponentResult error = GenericMediaHandler::setActive(active);
	if (!active)
		flushSound();

	return error;
}

ComponentResult MpegMediaHandler::setRate(Fixed rate) {
	const ComponentResult error = GenericMediaHandler::setRate(rate);

	// A new rate is a new pitch: what was queued goes, and the sound starts again at the time of
	// the movie
	flushSound();
	return error;
}

ComponentResult MpegMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	flushSound();
	return kNoErr;
}

void MpegMediaHandler::timeJumped() {
	GenericMediaHandler::timeJumped();
	flushSound();
}

void MpegMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	GenericMediaHandler::setActiveSegment(start, end);
	flushSound();
}

void MpegMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();
	flushSound();
}

void MpegMediaHandler::setVolume(int16 volume) {
	const int16 before = _volume;
	_volume = volume;
	if (_output)
		_output->setVolume(_volume, _balance);

	// A volume of 0 or less queues nothing: what was queued goes
	if (volume <= 0 && before > 0)
		flushSound();
}

void MpegMediaHandler::setBalance(int16 balance) {
	_balance = balance;
	if (_output)
		_output->setVolume(_volume, _balance);
}

MediaHandlerComponent *createMpegSystemHandlerComponent(const MediaServices &services) {
	return new MpegHandlerComponent(kMpegSystemMediaType, services.soundClock);
}

MediaHandlerComponent *createMpegVideoHandlerComponent(const MediaServices &services) {
	return new MpegHandlerComponent(kMpegVideoMediaType, services.soundClock);
}

MediaHandlerComponent *createMpegAudioHandlerComponent(const MediaServices &services) {
	return new MpegHandlerComponent(kMpegAudioMediaType, services.soundClock);
}

} // End of namespace QuickTimeModern
