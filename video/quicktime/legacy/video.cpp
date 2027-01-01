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

#include "video/quicktime/legacy/video.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/video_description.h"

namespace QuickTimeLegacy {

using QuickTime::DecompressRequest;
using QuickTime::FrameSchedule;
using QuickTime::SourceInfo;

namespace {

const int32 kBadSampleDescription = -2041;
const Fixed kScaleOne = 0x10000;
const Fixed kScaleTwo = 0x20000;
const Fixed kScaleHalf = 0x8000;
const Fixed kMatrixCorner = 0x40000000; // 2.30
const uint32 kMaxFrameBytes = 128u << 20;
const uint32 kMinBandBuffer = 0x20000;
const uint kMaxFrameSide = 32000;

// What the display tells the decompressors it wants, as the original learned it from its driver
uint8 bitmapTypeOf(const QuickTime::DisplayModel &display, Version version) {
	switch (display.depth) {
	case 1:
		return QuickTime::kBitmapMono;
	case 2:
		return QuickTime::kBitmapDib;
	case 4:
		return QuickTime::kBitmapPacked4;
	case 8:
		return QuickTime::kBitmapIndex8;
	case 15:
		return QuickTime::kBitmapRgb555;
	case 16:
		return QuickTime::kBitmapRgb565;
	case 24:
		return QuickTime::kBitmapRgb888;
	default:
		return version >= QuickTime::kVersion2_12 ? QuickTime::kBitmapBgra32 : QuickTime::kBitmapDib;
	}
}

// The surface of an image in the layout that the decompressor wants: indices, X1R5G5B5 words, red,
// green, blue or alpha, red, green, blue
Graphics::PixelFormat rawFormatOf(uint16 wantedPixelSize) {
	switch (wantedPixelSize) {
	case 16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case 24:
		return Graphics::PixelFormat::createFormatRGB24();
	case 32:
		return Graphics::PixelFormat::createFormatARGB32();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

uint32 roundUp(uint32 value, uint32 multiple) {
	return multiple > 1 ? (value + multiple - 1) / multiple * multiple : value;
}

bool sameBox(const Common::Rect &a, const Common::Rect &b) {
	return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

} // End of anonymous namespace

VideoMedia::VideoMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) : _host(host), _movie(movie),
		_track(track), _version(host.version()), _description(nullptr), _descriptionId(0), _scalingType(0), _current(0),
		_lastRendered(0), _lastDecoded(0), _failedKey(0), _searchSlack(0), _valid(false), _scrub(false), _scrubStarted(false),
		_invalidated(false), _path(kPathNone), _paletteSeed(0), _matrix(track.matrix) {
	memset(&_scale, 0, sizeof(_scale));

	if (!_schedule.build(movie, track, host.version()))
		return;

	const Common::Array<QuickTime::SampleDescription> &entries = track.media.samples.descriptions;
	if (entries.empty())
		return;

	_converter.reset(new QuickTime::FrameConverter(host.output().display(), host.version()));
	_valid = true;
	for (uint i = 0; i < entries.size(); i++) {
		VideoDescription *description = new VideoDescription(host.components(), entries[i]);
		_descriptions.push_back(description);
		if (!description->isValid())
			_valid = false;
	}
}

VideoMedia::~VideoMedia() {
	for (uint i = 0; i < _descriptions.size(); i++)
		delete _descriptions[i];
}

OSType VideoMedia::mediaType() const {
	return MKTAG('v', 'i', 'd', 'e');
}

void VideoMedia::setActive(bool active) {
}

void VideoMedia::restart(TimeValue time) {
}

void VideoMedia::setRate(Fixed rate) {
	// SetMovieRate gives the search of the sample a tolerance
	_searchSlack = 4;
}

ComponentResult VideoMedia::preroll(TimeValue time, Fixed rate) {
	return QuickTime::kNoErr;
}

void VideoMedia::flush() {
	_lastRendered = 0;
}

void VideoMedia::setPlayHints(uint32 flags, uint32 mask) {
	const uint32 scrubHintBit = _version >= QuickTime::kVersion2_12 ? 1 : 2;

	if (mask & scrubHintBit)
		_scrub = (flags & scrubHintBit) != 0;
}

void VideoMedia::invalidate() {
	_invalidated = true;
}

void VideoMedia::setBox(const Common::Rect &box) {
	_box = box;
}

int32 VideoMedia::dataSize(TimeValue start, TimeValue end) const {
	const uint32 count = _schedule.count();
	uint32 first = _schedule.recordAtTime(start) + 1;
	const uint32 last = _schedule.recordAtTime(end) + 1;

	// the samples that start with `start` belong to it, the ones that start before it do not
	if (_schedule.startTime(first - 1) == start) {
		while (first > 1) {
			first--;
			if (_schedule.startTime(first - 1) != start)
				break;
		}
	}

	if (_schedule.startTime(first - 1) < start) {
		while (last >= first) {
			first++;
			if (_schedule.startTime(first - 1) >= start)
				break;
		}
	}

	uint32 size = 0;
	for (uint32 id = first; id <= last && id <= count; id++) {
		const uint32 sample = _schedule.record(id - 1).sample;
		if (sample != FrameSchedule::kNoSample)
			size += _track.media.samples.sampleSize(sample);
	}

	return (int32)size;
}

bool VideoMedia::nextBoundary(TimeValue &time, bool forward) const {
	if (_current == 0)
		return false;

	// forwards the sample after the one in progress starts there, backwards the one in progress
	// started there
	time = _schedule.startTime(forward ? _current : _current - 1);
	return true;
}

bool VideoMedia::imageInfo(TimeValue time, VideoImageInfo &info) const {
	const uint16 id = descriptionIdOf(_schedule.recordAtTime(time) + 1);
	if (id == 0 || id > _descriptions.size())
		return false;

	const QuickTime::SampleDescription &entry = _descriptions[id - 1]->entry();
	info.codec = entry.format;
	info.width = entry.video.width;
	info.height = entry.video.height;
	info.depth = entry.video.depth;
	// the codecs of these two formats decode 32 bit data to 24 bit pixels
	if (info.depth == 32 && (entry.format == MKTAG('j', 'p', 'e', 'g') || entry.format == MKTAG('c', 'v', 'i', 'd')))
		info.depth = 24;

	info.clutId = (uint16)entry.video.clutId;
	info.frameCount = entry.video.frameCount;
	info.dataSize = entry.video.dataSize;
	info.name = entry.video.compressorName;
	return true;
}

uint32 VideoMedia::keyFrameOf(uint32 sampleId) const {
	return _schedule.previousKey(sampleId - 1, 0) + 1;
}

uint16 VideoMedia::descriptionIdOf(uint32 sampleId) const {
	const uint32 sample = _schedule.record(sampleId - 1).sample;
	QuickTime::SampleLocation location;
	if (sample == FrameSchedule::kNoSample || !_track.media.samples.sampleLocation(sample, location))
		return 0;

	return (uint16)location.descriptionId;
}

uint32 VideoMedia::selectSample(TimeValue time) const {
	const uint32 current = _current ? _current - 1 : FrameSchedule::kNoRecord;
	return _schedule.recordAtTime(time, current, _searchSlack) + 1;
}

bool VideoMedia::followDescription(uint32 sampleId) {
	const uint16 id = descriptionIdOf(sampleId);

	if (id == 0) {
		if (_version < QuickTime::kVersion2_01 || _descriptionId == 0)
			return false;

		_descriptionId = 0;
		return true;
	}

	if (_descriptionId == id)
		return false;

	// the decompressor of the description that goes out of force is closed; the next use of a
	// description opens one again
	if (_description)
		_description->closeCodec();

	_descriptionId = id;
	_description = id <= _descriptions.size() ? _descriptions[id - 1] : nullptr;
	return true;
}

bool VideoMedia::scalingChanged() {
	if (!_description)
		return false;

	const int width = _description->width();
	const int height = _description->height();
	const int boxWidth = _box.width();
	const int boxHeight = _box.height();
	int32 type = 3;
	if (width == boxWidth && height == boxHeight)
		type = 1;
	else if (2 * width == boxWidth && 2 * height == boxHeight)
		type = 2;
	else if (_version >= QuickTime::kVersion2_12 && 2 * boxWidth == width && 2 * boxHeight == height)
		type = 4;

	if (type == _scalingType)
		return false;

	_scalingType = type;
	return true;
}

void VideoMedia::update() {
	const PlayState state = _host.playState();
	const TimeValue time = state.movieTime;

	// back at the start of the active segment: a key frame that failed is tried again
	if (state.activeStart >= time)
		_failedKey = 0;

	uint32 sampleId = selectSample(time);

	if (_scrub) {
		// scrubbing follows key frames: backwards the next one, forwards the previous one, from the
		// second sample on
		const bool follow = _scrubStarted || _version < QuickTime::kVersion2_01;
		_scrubStarted = true;
		if (follow) {
			if (sampleId < _lastRendered) {
				const uint32 next = _schedule.nextKey(sampleId - 1, _lastRendered - 1) + 1;
				if (_lastRendered > next)
					sampleId = next;
			} else {
				const uint32 previous = keyFrameOf(sampleId);
				if (_lastRendered < previous)
					sampleId = previous;
			}
		}
	} else {
		_scrubStarted = false;
	}

	_current = sampleId;

	if (_failedKey != 0 && keyFrameOf(sampleId) == _failedKey) {
		_invalidated = false;
		return;
	}

	_failedKey = 0;

	if (state.activeStart > time)
		return;

	if (time >= state.activeEnd && state.duration > state.activeEnd)
		return;

	if (followDescription(sampleId))
		_path = kPathNone;

	const uint16 seed = _host.output().paletteSeed();
	if (_paletteSeed != seed) {
		_converter->displayPaletteChanged();
		_path = kPathNone;
	} else if (scalingChanged()) {
		_path = kPathNone;
	} else if (_version >= QuickTime::kVersion2_12 && !sameBox(_box, _setUpBox)) {
		_lastRendered = 0;
		_setUpBox = _box;
	}

	if (_invalidated)
		_lastRendered = 0;

	const ComponentResult result = renderSample(sampleId);
	if (result != QuickTime::kNoErr) {
		_failedKey = keyFrameOf(sampleId);
		_path = kPathNone;
		if (_version < QuickTime::kVersion2_01) {
			_lastRendered = 0;
			_lastDecoded = 0;
			_invalidated = false;
			_paletteSeed = seed;
		}

		_host.setError(result);
	}
}

ComponentResult VideoMedia::renderSample(uint32 sampleId) {
	const FrameSchedule::Record &record = _schedule.record(sampleId - 1);

	if (record.flags & FrameSchedule::kLast)
		return QuickTime::kNoErr;

	if (descriptionIdOf(sampleId) == 0) {
		const bool drawn = _lastRendered == sampleId && !_invalidated;
		_lastDecoded = 0;
		_lastRendered = sampleId;
		if (!drawn)
			drawEmpty();

		_invalidated = false;
		_paletteSeed = _host.output().paletteSeed();
		return QuickTime::kNoErr;
	}

	if (!_description)
		return kBadSampleDescription;

	if (_path == kPathNone) {
		_lastDecoded = 0;
		_lastRendered = 0;
		scalingChanged();
		const ComponentResult result = setUpDecoder();
		if (result != QuickTime::kNoErr)
			return result;

		_paletteSeed = _host.output().paletteSeed();
		_setUpBox = _box;
	}

	if (_lastRendered == sampleId && !_invalidated)
		return QuickTime::kNoErr;

	if (_lastDecoded == sampleId) {
		presentFrame(0, _description->height());
		_invalidated = false;
		_lastRendered = sampleId;
		_paletteSeed = _host.output().paletteSeed();
		return QuickTime::kNoErr;
	}

	// the decoding starts at the key frame, or after the sample that was decoded last when that one
	// is in between
	const PlayState state = _host.playState();
	const uint32 keyFrame = keyFrameOf(sampleId);
	uint32 sample = keyFrame;
	if (keyFrame <= _lastDecoded && _lastDecoded < sampleId)
		sample = _lastDecoded + 1;

	uint32 deadline = 0;
	for (;; sample++) {
		const FrameSchedule::Record &step = _schedule.record(sample - 1);
		const bool target = sample == sampleId;

		if (step.sample != FrameSchedule::kNoSample) {
			bool whole = true;
			const ComponentResult result = decodeSample(sample, target, whole);
			if (result != QuickTime::kNoErr)
				return result;

			if (!target) {
				_lastRendered = 0;
				_lastDecoded = sample;
			} else if (whole) {
				_lastDecoded = sample;
				_lastRendered = sampleId;
				_invalidated = false;
			} else {
				_invalidated = false;
				_lastDecoded = 0;
				_lastRendered = sample;
			}
		}

		_paletteSeed = _host.output().paletteSeed();
		if (target)
			break;

		// a long catch-up must not starve the output
		_host.updateSound();

		// a host that drops late frames gives up the catching up when the next key frame is due
		if (_host.options().dropLateFrames && state.rate > 0) {
			if (deadline == 0)
				deadline = _host.timeBase().clockOf(_schedule.startTime(_schedule.nextKey(sampleId - 1, 0)));

			if (_host.timeSource().millis() >= deadline)
				break;
		}
	}

	return QuickTime::kNoErr;
}

ComponentResult VideoMedia::setUpDecoder() {
	VideoDescription &description = *_description;
	const QuickTime::DisplayModel &display = _host.output().display();
	const int width = description.width();
	const int height = description.height();
	const int boxWidth = _box.width();
	const int boxHeight = _box.height();

	if (width == 0 || height == 0)
		return kInternalQuickTimeError;

	const uint8 bitmapType = bitmapTypeOf(display, _host.version());
	Fixed scale = kScaleOne;
	if (_scalingType == 2)
		scale = kScaleTwo;
	else if (_scalingType == 4)
		scale = kScaleHalf;

	memset(&_scale, 0, sizeof(_scale));
	_scale.m[0][0] = scale;
	_scale.m[1][1] = scale;
	_scale.m[2][2] = kMatrixCorner;

	DecompressRequest query;
	query.width = description.width();
	query.height = description.height();
	query.depth = description.depth();
	query.palette = description.palette();
	query.paletteSize = (uint16)description.paletteSize();
	query.sourceRect = Common::Rect(width, height);
	query.destRect = Common::Rect(boxWidth, boxHeight);
	query.matrix = (_host.version() >= QuickTime::kVersion2_12 || _scalingType == 2) ? &_scale : nullptr;
	query.bitmapType = bitmapType;
	query.outputType = _scalingType == 3 ? QuickTime::kOutputRaw : QuickTime::kOutputBitmap;
	query.converter = _converter.get();
	query.dither = _converter->ditherTable();
	query.sequenceId = _descriptionId;

	QuickTime::DecompressorChoice &choice = description.choice();
	const ComponentResult result = QuickTime::findBestDecompressor(_host.components(), _host.version(), description.codec(), bitmapType,
			query, choice);
	if (choice.stickyError != QuickTime::kNoErr)
		_host.setError(choice.stickyError);

	if (result != QuickTime::kNoErr)
		return result;

	// the decoded image has the layout of the answer: the codec's own or the one of the display
	uint frameWidth, frameHeight;
	Graphics::PixelFormat format;
	if (choice.outputType == QuickTime::kOutputBitmap && _scalingType != 3) {
		frameWidth = boxWidth;
		frameHeight = boxHeight;
		format = display.frameFormat();
		_path = kPathBitmap;
	} else if (choice.outputType == QuickTime::kOutputRaw) {
		frameWidth = width;
		frameHeight = height;
		format = rawFormatOf(choice.capabilities.wantedPixelSize);
		_path = kPathRaw;
	} else {
		return kInternalQuickTimeError;
	}

	frameWidth += choice.capabilities.extendWidth;
	frameHeight += choice.capabilities.extendHeight;
	if (frameWidth > kMaxFrameSide || frameHeight > kMaxFrameSide || frameWidth * frameHeight * format.bytesPerPixel > kMaxFrameBytes) {
		_path = kPathNone;
		return kInsufficientMemory;
	}

	_frame.free();
	_frame.create(frameWidth, frameHeight, format);

	_request = query;
	_request.bitmapType = bitmapType;
	_request.outputType = choice.outputType;
	return QuickTime::kNoErr;
}

ComponentResult VideoMedia::readSample(uint32 sampleId, Common::Array<byte> &data) const {
	QuickTime::SampleLocation location;
	const uint32 sample = _schedule.record(sampleId - 1).sample;
	Common::SeekableReadStream *stream = _host.dataStream();
	if (!_track.media.samples.sampleLocation(sample, location) || !stream)
		return kEndOfDataReached;

	// a sample that ends past the data is not read
	const int64 total = stream->size();
	if (total >= 0 && location.offset + location.size > (uint64)total)
		return kEndOfDataReached;

	data.resize(location.size);
	if (!stream->seek(location.offset) || stream->read(data.data(), location.size) != location.size)
		return kEndOfDataReached;

	return QuickTime::kNoErr;
}

ComponentResult VideoMedia::decodeSample(uint32 sampleId, bool present, bool &whole) {
	whole = true;
	const ComponentResult read = readSample(sampleId, _sample);
	if (read != QuickTime::kNoErr)
		return read;

	const FrameSchedule::Record &record = _schedule.record(sampleId - 1);
	const int height = _description->height();
	QuickTime::ComponentInstance *codec = _description->choice().instance;

	// a sample of no bytes is still a call: the decompressor keeps what it showed
	static const byte kNothing = 0;
	DecompressRequest request = _request;
	request.compressed = _sample.empty() ? &kNothing : _sample.data();
	request.compressedSize = _sample.size();
	request.frameNumber = (int32)record.sample + 1;
	request.startRow = 0;
	request.stopRow = height;
	request.firstBand = true;

	// the samples before the one that is shown only rebuild the state of the decoder
	if (!present) {
		request.destination = nullptr;
		return QuickTime::callDecompressBand(_host.components(), codec, request);
	}

	request.destination = _frame.surfacePtr();
	if (_path == kPathBitmap) {
		const ComponentResult result = QuickTime::callDecompressBand(_host.components(), codec, request);
		if (result == QuickTime::kNoErr)
			presentFrame(0, height);

		return result;
	}

	whole = _description->choice().capabilities.bandMinimum >= height;
	return decodeBands(request);
}

ComponentResult VideoMedia::decodeBands(const DecompressRequest &request) {
	const QuickTime::CodecCapabilities &capabilities = _description->choice().capabilities;
	const uint32 width = _description->width();
	const uint32 height = _description->height();
	const uint32 wanted = capabilities.wantedPixelSize;
	const uint32 increment = MAX<uint32>(capabilities.bandIncrement, 1);

	// the rows that fit in the buffer of the original decide how the image is cut into bands
	uint32 bandRows = height;
	if (capabilities.bandMinimum < height && (wanted >> 3) != 0) {
		const bool packed24 = _host.version() >= QuickTime::kVersion2_01 ? wanted == 24 : _description->dataDepth() == 24;
		const uint32 rowBytes = roundUp((wanted * width + 7) >> 3, packed24 ? 1 : 4);
		const uint32 extendHeight = MAX<uint32>(capabilities.extendHeight, 1);
		const uint32 frameBytes = rowBytes * roundUp(height, extendHeight) + capabilities.extendWidth + 4;
		uint32 bufferBytes = frameBytes;
		if (frameBytes > kMinBandBuffer)
			bufferBytes = MAX<uint32>(kMinBandBuffer, capabilities.extendWidth + rowBytes * capabilities.bandMinimum + 4);

		bandRows = bufferBytes / (width * (wanted >> 3));
		if (bandRows < height)
			bandRows = MAX<uint32>(bandRows - bandRows % increment, 1);
		else
			bandRows = height;
	}

	DecompressRequest band = request;
	const bool inPlace = _scalingType == 1;
	uint32 top = 0;
	while (top < height) {
		const uint32 bottom = MIN<uint32>(top + bandRows, height);
		band.startRow = (int32)top;
		band.stopRow = (int32)bottom;
		band.firstBand = top == 0;
		const ComponentResult result = QuickTime::callDecompressBand(_host.components(), _description->choice().instance, band);
		if (result != QuickTime::kNoErr)
			return result;

		// a band that is not scaled is shown as soon as it is decoded, the others when the image is
		// complete
		if (inPlace)
			presentFrame((int)top, (int)bottom);

		top = bottom;
	}

	if (!inPlace)
		presentFrame(0, (int)height);

	return QuickTime::kNoErr;
}

bool VideoMedia::onOutput(Common::Rect &area) const {
	const MovieOutput &output = _host.output();
	const Common::Rect &outputBox = output.box();
	area = Common::Rect(_box.left - outputBox.left, _box.top - outputBox.top, _box.right - outputBox.left, _box.bottom - outputBox.top);
	const Common::Rect surface(output.surface().w, output.surface().h);
	return surface.contains(area) || area.isEmpty();
}

void VideoMedia::presentFrame(int top, int bottom) {
	MovieOutput &output = _host.output();
	Common::Rect area;
	const bool inside = onOutput(area);
	const int width = _description->width();
	const int height = _description->height();
	Graphics::Surface *target = output.surface().surfacePtr();

	if (_path == kPathBitmap) {
		// the decompressor wrote the box in the layout of the display
		const Common::Rect visible = area.findIntersectingRect(Common::Rect(target->w, target->h));
		if (!visible.isEmpty()) {
			const Graphics::Surface image = _frame.getSubArea(Common::Rect(area.width(), area.height()));
			target->copyRectToSurface(image, visible.left, visible.top,
				Common::Rect(visible.left - area.left, visible.top - area.top, visible.right - area.left, visible.bottom - area.top));
		}
	} else {
		SourceInfo info;
		info.palette = _description->palette();
		info.paletteSize = _description->paletteSize();
		info.depth = MIN<uint8>(_description->dataDepth(), 8);

		const Graphics::Surface image = _frame.getSubArea(Common::Rect(width, height));
		if (inside && area.width() == width && area.height() == height) {
			Graphics::Surface view = target->getSubArea(area);
			_converter->convert(image, info, view, top, bottom);
		} else {
			_converter->convertScaled(image, Common::Rect(width, height), info, *target, area);
		}

		// A display whose palette follows the movie takes the colour table of the track
		const QuickTime::DisplayModel &display = output.display();
		if (display.depth == 8 && display.paletteMode == QuickTime::DisplayModel::kPaletteMovie)
			output.setPalette(_converter->outputPalette(), 0, 256);
	}

	_host.output().damage(_box);
}

void VideoMedia::drawEmpty() {
	MovieOutput &output = _host.output();
	output.fill(_box, output.background());
}

MediaPlayer *createVideoMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	VideoMedia *media = new VideoMedia(host, movie, track);
	if (!media->isValid()) {
		delete media;
		return nullptr;
	}

	return media;
}

} // End of namespace QuickTimeLegacy
