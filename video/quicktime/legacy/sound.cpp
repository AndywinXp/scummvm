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

#include "video/quicktime/legacy/sound.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/avi.h"
#include "video/quicktime/legacy/data_handler.h"
#include "video/quicktime/legacy/errors.h"

namespace QuickTimeLegacy {

namespace {

const Fixed kUnityRate = 0x10000;
const int32 kUnityRatio = 0x1000000;       // 1.0 as an 8.24 number
const uint32 kMaxPieceBytes = 1 << 24;     // a piece that would grow beyond this is dropped
const int16 kMaxVolume = 0x100;
const uint32 kIma4PacketFrames = 64;
const uint32 kIma4PacketBytes = 34;
const int64 kNothingRead = 0x4000000000000000;   // no block of the file has been read yet

// bytes of the 'ima4' packets that hold a number of frames
uint32 ima4Bytes(uint32 frames, uint channels) {
	return ((frames + kIma4PacketFrames - 1) / kIma4PacketFrames) * kIma4PacketBytes * channels;
}

// A read that crosses the end of the file is completed with the bytes that the buffers of the read
// cache held before: those of the place one cache size earlier, and when that is past the end too,
// the place one more cache size earlier. Bytes of a place that was never read into the cache,
// before the lowest block that was read, are zero.
void fillPastEnd(Common::SeekableReadStream *stream, int64 position, byte *destination, uint32 size, uint32 cacheBytes, int64 lowest) {
	const int64 fileSize = stream->size();

	while (size > 0) {
		int64 source = position;
		if (source >= fileSize)
			source -= ((source - fileSize) / cacheBytes + 1) * cacheBytes;

		uint32 count = size;
		if (source < lowest) {
			count = (uint32)MIN<int64>(count, lowest - source);
			memset(destination, 0, count);
		} else {
			count = (uint32)MIN<int64>(count, fileSize - source);
			if (!stream->seek(source) || stream->read(destination, count) != count)
				memset(destination, 0, count);
		}

		position += count;
		destination += count;
		size -= count;
	}
}

} // End of anonymous namespace

SoundStream::SoundStream(SoundMedia &media) : _media(media) {
}

int SoundStream::readBuffer(int16 *buffer, const int numSamples) {
	const uint bytesPerSample = _media.outputFormat().bits / 8;
	if (bytesPerSample == 0)
		return 0;

	const int32 gain = (int32)_media.outputGain();
	byte chunk[4096];
	int done = 0;
	while (done < numSamples) {
		const int wanted = MIN<int>(numSamples - done, ARRAYSIZE(chunk) / bytesPerSample);
		const int samples = (int)(_media.readOutput(chunk, wanted * bytesPerSample) / bytesPerSample);

		for (int i = 0; i < samples; i++) {
			int32 sample = bytesPerSample == 2 ? (int16)READ_LE_UINT16(chunk + 2 * i) : (int16)((chunk[i] - 128) * 256);
			if (gain != 0xFFFF)
				sample = sample * gain / 0xFFFF;
			buffer[done + i] = (int16)sample;
		}

		done += samples;
		if (samples < wanted)
			break;
	}
	return done;
}

bool SoundStream::isStereo() const {
	return _media.outputFormat().channels == 2;
}

int SoundStream::getRate() const {
	return _media.outputFormat().rate;
}

bool SoundStream::endOfData() const {
	return _media.queuedBytes() == 0;
}

bool SoundStream::endOfStream() const {
	return _media.finished();
}

SoundMedia::SoundMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) : _trackInfo(track), _usable(false), _bits(0),
		_sampleRate16(0), _dataKind(kDataRaw), _trackDuration((TimeValue)track.duration), _preload(0), _host(host), _version(host.version()),
		_next(nullptr), _previous(nullptr), _enabled(true), _active(false), _forward(true), _closed(false), _wantsLoop(false), _paused(false), _releases(0),
		_volume(movie.preferredVolume), _rate(0), _activeStart(0), _activeEnd((TimeValue)track.duration), _prerollDone(false), _prerolledTime(0),
		_prerollMovieTime(0), _prerollRate(0), _currentPiece(0), _currentPieceTime(0), _elapsedFrames(0), _outputOpen(false),
		_ratio(0), _absRatio(0), _device16(0), _pieceRate(kUnityRate), _convertedRate(0), _ima4(host.version() >= QuickTime::kVersion2_12),
		_adjuster(host.math()), _queueStart(0), _queuedTotal(0), _takenTotal(0), _chunks(-1), _lostHeaders(0), _lowestRead(kNothingRead), _playedBytes(0),
		_noteClock(0), _noted(false), _capture(nullptr) {
	_stream.reset(new SoundStream(*this));
	_usable = validate(movie, track);
	if (_usable) {
		_preload = computePreload();
		adoptMoviePreload(movie, track);
		primeCache();
	}
}

SoundMedia::~SoundMedia() {
	if (_previous && _previous->_next == this)
		_previous->_next = _next;
	if (_next && _next->_previous == this)
		_next->_previous = _previous;
}

bool SoundMedia::validate(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	if (!QuickTime::audioFormatOf(movie, track, _version, _audio))
		return false;

	const QuickTime::SampleDescription &description = track.media.samples.descriptions[0];
	const uint channels = description.sound.channels;
	_bits = description.sound.sampleSize;
	_sampleRate16 = description.sound.sampleRate;
	if ((channels != 1 && channels != 2) || (_bits != 8 && _bits != 16))
		return false;
	if ((_sampleRate16 >> 16) == 0 || _audio.editRate == 0 || _audio.movieTimeScale <= 0)
		return false;

	const OSType format = description.format;
	if (format == MKTAG('t', 'w', 'o', 's')) {
		_dataKind = kDataTwos;
	} else if (format == QuickTime::kAviPcmFormat) {
		_dataKind = kDataLittle;
	} else if (format == MKTAG('i', 'm', 'a', '4') && _version >= QuickTime::kVersion2_01) {
		// the decoders write 16 bit samples
		if (_bits != 16)
			return false;
		_dataKind = kDataIma4;
	} else if (format == MKTAG('r', 'a', 'w', ' ') || format == 0 || _version < QuickTime::kVersion2_01) {
		_dataKind = kDataRaw;
	} else {
		return false;
	}

	if (!QuickTime::buildAudioPieces(movie, track, _version, _pieces))
		return false;

	_format.rate = roundOutputRate(_sampleRate16 >> 16);
	_format.channels = (uint8)channels;
	_format.bits = (uint8)_bits;

	const OutputRates rates = evaluateOutputRates(_host.math(), _sampleRate16, _version >= QuickTime::kVersion2_12);
	_ratio = rates.ratio;
	_absRatio = rates.ratio;
	_device16 = rates.device16;
	return true;
}

TimeValue SoundMedia::computePreload() const {
	// the original reads 2 seconds ahead; from 2.01 on 2 seconds when the first data of the track
	// plays on for more than 1.25 seconds, else half a second
	uint32 milliseconds = 2000;
	const uint count = _pieces.size();

	if (_version >= QuickTime::kVersion2_01) {
		milliseconds = 1998;
		if (count != 0) {
			int64 expected = _pieces[0].offset;
			const TimeValue runStart = _pieces[0].movieTime;
			uint i = 0;
			while (i < count && _pieces[i].offset == -1)
				i++;

			if (i < count) {
				for (; i < count; i++) {
					const QuickTime::AudioPiece &piece = _pieces[i];
					if (piece.offset != expected || (uint32)piece.movieTime > (uint32)(2 * _audio.movieTimeScale))
						break;

					// the original counts the bytes of an 'ima4' piece wrongly, so its runs end
					// after one piece
					expected = _dataKind == kDataIma4 ? -2 : expected + ((int64)piece.frames << _audio.frameShift);
				}

				const TimeValue runEnd = i == count ? _trackDuration : _pieces[i].movieTime;
				const int32 length = _host.math().mulDiv(runEnd - runStart, 1000, _audio.movieTimeScale);
				milliseconds = (uint32)length > 1250u ? 2000 : 500;
			}
		}
	}
	return _host.math().mulDiv((int32)milliseconds, _audio.movieTimeScale, 1000);
}

void SoundMedia::adoptMoviePreload(const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	if (_version < QuickTime::kVersion2_01)
		return;

	QuickTime::SelectionHints hints;
	hints.displayBits = _host.options().display.depth;
	QuickTime::TrackSelection selection;
	QuickTime::selectTracks(movie, _version, hints, selection);
	if (selection.video < 0 || selection.sound.empty())
		return;

	QuickTime::FrameSchedule video;
	const QuickTime::TrackInfo &picture = movie.tracks[selection.video];
	if (!video.build(movie, picture, _version))
		return;

	// the offsets are those of the sound track that heads the list of the movie, which is the first
	// one of the file
	const QuickTime::TrackInfo &head = movie.tracks[selection.sound.front()];
	Common::Array<QuickTime::AudioPiece> headPieces;
	const bool own = &head == &track;
	if (!own && !QuickTime::buildAudioPieces(movie, head, _version, headPieces))
		return;

	int32 dataRate = -1;
	const int32 amount = QuickTime::audioPreloadAmount(own ? _pieces : headPieces, (TimeValue)head.duration, video, picture.media.samples,
		(TimeValue)movie.duration, movie.timeScale, _version, &dataRate);

	// the loader tells the data handler how fast the movie reads its file
	DataReader *reader = dataRate != -1 ? _host.dataReader(_trackInfo) : nullptr;
	if (reader)
		reader->setDataRate(dataRate);

	if (amount >= 0)
		_preload = _host.math().mulDiv(amount, _audio.movieTimeScale, 1000);
}

OSType SoundMedia::mediaType() const {
	return MKTAG('s', 'o', 'u', 'n');
}

// When the first piece of the track starts at byte 8 (the data of a 'mdat' atom that follows its
// header) the cache is asked to read ahead the first piece and the one that follows.
void SoundMedia::primeCache() {
	DataReader *reader = _version == QuickTime::kVersion1_1 ? _host.dataReader(_trackInfo) : nullptr;
	if (!reader || _pieces.empty() || _pieces[0].offset != 8)
		return;

	uint32 byteCount = (uint16)((uint16)_pieces[0].frames << (_audio.frameShift & 31));
	if (_pieces.size() > 1)
		byteCount += (uint16)((uint16)_pieces[1].frames << (_audio.frameShift & 31));

	reader->prefetch(8, (int32)byteCount);
}

// The reads that were announced are not wanted any more.
void SoundMedia::cacheHint() {
	DataReader *reader = _version == QuickTime::kVersion1_1 ? _host.dataReader(_trackInfo) : nullptr;
	if (reader)
		reader->cacheControl(0, 0, 0);
}

// The data of the piece that is next is wanted in the time that is left before the sound needs it,
// at least 40 milliseconds.
void SoundMedia::cacheControl(int32 remaining) {
	DataReader *reader = _version == QuickTime::kVersion1_1 ? _host.dataReader(_trackInfo) : nullptr;
	if (!reader)
		return;

	const QuickTime::AudioPiece &piece = _pieces[_currentPiece];
	const int32 leadTime = _host.math().mulDiv(remaining, 1000, _audio.movieTimeScale);
	const uint16 leadMilliseconds = leadTime < 40 ? 40 : (uint16)leadTime;
	const uint16 byteCount = (uint16)((uint16)piece.frames << (_audio.frameShift & 31));

	reader->cacheControl((int32)piece.offset, byteCount, leadMilliseconds);
}

void SoundMedia::setNext(SoundMedia *next) {
	_next = next;
	if (next)
		next->_previous = this;
}

int32 SoundMedia::status() const {
	return QuickTime::kNoErr;
}

int32 SoundMedia::dataSize(TimeValue start, TimeValue end) const {
	return framesInto(end - start) << _audio.frameShift;
}

int32 SoundMedia::framesInto(TimeValue elapsed) const {
	return _host.math().mulDiv(elapsed, (int32)_audio.editRate, _audio.movieTimeScale);
}

void SoundMedia::setCapture(Common::WriteStream *capture) {
	_capture = capture;
}

// the output: what the device of the original does

bool SoundMedia::deviceBusy() const {
	const SoundMedia *first = this;
	while (first->_previous)
		first = first->_previous;

	for (const SoundMedia *track = first; track; track = track->_next) {
		if (track != this && track->_outputOpen)
			return true;
	}
	return false;
}

bool SoundMedia::openOutput() {
	if (_outputOpen)
		return true;
	if (!_usable || deviceBusy())
		return false;

	_ima4.reset();
	_outputOpen = true;
	_closed = false;

	// opening the device works the ratios out again, which forgets what the rate adjustment learned
	const OutputRates rates = evaluateOutputRates(_host.math(), _sampleRate16, _version >= QuickTime::kVersion2_12);
	_ratio = rates.ratio;
	_absRatio = rates.ratio;
	_device16 = rates.device16;
	return true;
}

void SoundMedia::flushDevice() {
	// whatever the tap has seen is a stretch of its own now
	if (_capture)
		_capture->flush();

	Common::StackLock lock(_lock);
	_queue.clear();
	_queueStart = 0;
	_pieceEnds.clear();
	_takenTotal = _queuedTotal;
	_chunks = -1;
	_playedBytes = 0;
	_noted = false;
}

void SoundMedia::dropPrepared() {
	_prepared.clear();
	_prerollDone = false;
}

void SoundMedia::closeOutput() {
	if (!_outputOpen)
		return;

	flushDevice();
	_outputOpen = false;
	_ima4.reset();
	cacheHint();
}

void SoundMedia::pause() {
	if (_version < QuickTime::kVersion2_12 || _paused)
		return;

	_paused = true;
	_adjuster.clearWritten();
}

void SoundMedia::unpause() {
	if (_version < QuickTime::kVersion2_12 || !_paused)
		return;

	_paused = false;
	_releases++;
	if (_host.options().ini.soundDisableAutoRateAdjust)
		return;

	int32 position;
	uint32 time;
	{
		Common::StackLock lock(_lock);
		position = (int32)_playedBytes;
		time = _noted ? _noteClock : _host.playState().now;
	}
	_adjuster.start(position, time, (int32)((uint32)_device16 >> 16));
}

bool SoundMedia::playable() const {
	return _enabled && _active && _rate != 0 && _volume > 0;
}

int SoundMedia::chunksOutstanding() const {
	Common::StackLock lock(_lock);
	return _chunks;
}

uint32 SoundMedia::queuedBytes() const {
	Common::StackLock lock(_lock);
	return _queue.size() - _queueStart;
}

uint32 SoundMedia::outputGain() const {
	Common::StackLock lock(_lock);
	return deviceGain(_volume, _version >= QuickTime::kVersion2_01);
}

void SoundMedia::keepVolume(int16 volume) {
	Common::StackLock lock(_lock);
	_volume = volume;
}

bool SoundMedia::finished() const {
	Common::StackLock lock(_lock);
	return _closed;
}

void SoundMedia::notePlayed(uint32 bytes, uint32 clockMs) {
	_playedBytes += bytes;
	_noteClock = clockMs;
	_noted = true;
}

void SoundMedia::noteConsumed(uint32 frames, uint32 clockMs) {
	Common::StackLock lock(_lock);
	notePlayed(frames << _audio.frameShift, clockMs);
}

uint32 SoundMedia::readOutput(byte *buffer, uint32 size) {
	Common::StackLock lock(_lock);
	const uint32 available = _queue.size() - _queueStart;
	const uint32 count = MIN(size, available);

	if (count != 0)
		memcpy(buffer, _queue.data() + _queueStart, count);

	_queueStart += count;
	_takenTotal += count;
	if (_queueStart >= 65536 && _queueStart * 2 >= _queue.size()) {
		_queue.erase(_queue.begin(), _queue.begin() + _queueStart);
		_queueStart = 0;
	}

	while (!_pieceEnds.empty() && _pieceEnds.front() <= _takenTotal) {
		_pieceEnds.pop_front();
		if (_chunks > 0)
			_chunks--;
	}

	return count;
}

void SoundMedia::append(const byte *data, uint32 size) {
	size -= size % (_format.channels * (_format.bits / 8));

	if (_capture && size != 0)
		_capture->write(data, size);

	Common::StackLock lock(_lock);
	const uint32 before = _queue.size();
	_queue.resize(before + size);
	if (size != 0)
		memcpy(_queue.data() + before, data, size);

	_queuedTotal += size;
	_pieceEnds.push_back(_queuedTotal);
	_chunks = _chunks == -1 ? 1 : _chunks + 1;
}

// time and position in the pieces

TimeValue SoundMedia::soundTime() const {
	// from 2.01 on a stopped track holds the time it was prepared for instead of asking the movie
	if (_version >= QuickTime::kVersion2_01 && _rate == 0)
		return _prerolledTime;
	return _host.playState().movieTime;
}

void SoundMedia::reposition(TimeValue timeArgument) {
	const TimeValue time = timeArgument == -1 ? soundTime() : timeArgument;
	_currentPieceTime = time;
	_elapsedFrames = 0;
	_currentPiece = 0;

	if (!_pieces.empty()) {
		const uint index = QuickTime::audioPieceAtTime(_pieces, time);
		_currentPiece = (int32)index;
		_elapsedFrames = QuickTime::audioFramesInto(_pieces[index], time, _audio, _version);
	}
	_resample.accumulator = -1;
}

void SoundMedia::updatePieceRate() {
	const int32 previous = _convertedRate;
	_convertedRate = _absRatio;
	if (_pieceRate != kUnityRate)
		_convertedRate = _host.math().fromInt16((uint32)_convertedRate, (uint32)_pieceRate);

	if (_resample.accumulator == -1 || _convertedRate != previous)
		_resample.accumulator = _convertedRate <= 0x10000 ? -1 : 0;
}

void SoundMedia::updateAbsoluteRate() {
	Fixed rate = _rate;
	// The original has a bug here: when the rate comes back to 1 it keeps the ratio
	// of the last other rate, so the sound stays slowed down or sped up until the
	// output is opened again. The plain device ratio is put back at once instead.
	if (rate == kUnityRate || rate == -kUnityRate) {
		_absRatio = _ratio;
		return;
	}

	if (rate < 0)
		rate = -rate;
	_absRatio = _host.math().fromInt16((uint32)_ratio, (uint32)rate);
}

// producing pieces

void SoundMedia::setupForPlayback() {
	// the device has played everything it was given: start again from where the movie is
	if (chunksOutstanding() != 0)
		return;

	const int32 count = (int32)_pieces.size();
	if (_forward) {
		if (_version >= QuickTime::kVersion2_12 ? count - 1 <= _currentPiece : count <= _currentPiece)
			return;
	} else if (_currentPiece < 0) {
		return;
	}

	pause();
	reposition(-1);
	cacheHint();
	_ima4.reset();
	Common::StackLock lock(_lock);
	_chunks = -1;
}

bool SoundMedia::headerFree() const {
	int pending;
	{
		Common::StackLock lock(_lock);
		pending = (int)_pieceEnds.size();
	}
	return pending + (int)_prepared.size() + _lostHeaders < (int)(_version < QuickTime::kVersion2_01 ? 16 : 64);
}

void SoundMedia::fetch() {
	fetchPieces();
}

void SoundMedia::fetchPieces() {
	if (!_prerollDone)
		_prerolledTime = soundTime();

	setupForPlayback();

	const int32 count = (int32)_pieces.size();
	const uint32 eighth = (uint32)_audio.movieTimeScale >> 3;

	if (_forward) {
		uint32 target = (uint32)_prerolledTime + (uint32)_preload;
		if (target > (uint32)_trackDuration)
			target = (uint32)_trackDuration;
		if (target > (uint32)_activeEnd)
			target = (uint32)_activeEnd;

		// less than an eighth of a second to prepare is left for the next call
		if ((uint32)_currentPieceTime >= target || eighth > target - (uint32)_currentPieceTime)
			return;

		for (;;) {
			if (_currentPiece >= count)
				return;

			// 1.1 goes on to ask the data handler for the next piece when it runs out of headers
			if (!headerFree())
				break;

			movePiece();
			if ((uint32)_currentPieceTime >= target)
				break;
		}

		if (_version == QuickTime::kVersion1_1 && _currentPiece < count && !_prerollDone) {
			const int32 remaining = (int32)((uint32)_currentPieceTime + (uint32)_prerolledTime) - soundTime() - (int32)target;
			cacheControl(remaining);
		}

		return;
	}

	const uint32 pieceTime = (uint32)_currentPieceTime;
	int32 start = (int32)(pieceTime - (uint32)_preload);
	if (start < 0)
		start = 0;
	if ((uint32)start < (uint32)_activeStart)
		start = _activeStart;

	if ((uint32)start >= pieceTime || eighth > pieceTime - (uint32)start)
		return;

	do {
		if (_currentPiece < 0 || !headerFree())
			return;

		movePiece();
	} while ((uint32)_currentPieceTime > (uint32)start);
}

void SoundMedia::movePiece() {
	const int32 last = (int32)_pieces.size() - 1;
	const QuickTime::AudioPiece piece = _pieces[CLIP<int32>(_currentPiece, 0, last)];

	Prepared prepared;
	if (makePiece(piece, prepared))
		_prepared.push_back(prepared);

	if (_forward) {
		if (_currentPiece <= last)
			_currentPiece++;
		_currentPieceTime = _pieces[CLIP<int32>(_currentPiece, 0, last)].movieTime;
	} else {
		_currentPieceTime = piece.movieTime;
		if (_currentPiece >= 0)
			_currentPiece--;
	}
}

bool SoundMedia::makePiece(const QuickTime::AudioPiece &piece, Prepared &out) {
	const SampleLayout layout = layoutOf(_format.bits, _format.channels);
	const bool eightBit = _format.bits == 8;
	const bool silent = piece.offset == -1;
	const bool ima4 = _dataKind == kDataIma4;
	const uint channels = _format.channels;
	int32 frames = (int32)piece.frames;

	out.start = piece.movieTime;
	out.skip = (uint32)MAX<int32>(_elapsedFrames, 0) << _audio.frameShift;
	_elapsedFrames = 0;
	_pieceRate = piece.rate;
	updatePieceRate();

	const uint32 sourceBytes = ima4 ? ima4Bytes(piece.frames, channels) : piece.frames << _audio.frameShift;
	uint32 sizeBefore = sourceBytes;
	Common::Array<byte> data;
	data.resize(sourceBytes);

	if (silent) {
		fillSilence(data.data(), sourceBytes, layout);
	} else if (DataReader *reader = _host.dataReader(_trackInfo)) {
		// the data handler answers a read whole when it starts inside the data
		if (piece.offset > 0x7FFFFFFF || reader->read(data.data(), (int32)piece.offset, (int32)sourceBytes) != (int32)sourceBytes) {
			if (_version >= QuickTime::kVersion2_01)
				_host.setError(kEndOfDataReached);
			_lostHeaders++;
			return false;
		}
	} else {
		Common::SeekableReadStream *stream = _host.dataStream();
		if (!stream || piece.offset > stream->size() || !stream->seek((int64)piece.offset)) {
			if (_version >= QuickTime::kVersion2_01)
				_host.setError(kEndOfDataReached);
			_lostHeaders++;
			return false;
		}

		if (_version == QuickTime::kVersion1_1)
			_lowestRead = MIN<int64>(_lowestRead, (int64)piece.offset - (int64)piece.offset % (_version < QuickTime::kVersion2_01 ? 16384 : 0));

		const uint32 got = stream->read(data.data(), sourceBytes);
		if (got != sourceBytes) {
			// 1.1 reads through the blocks of its cache: what lies past the end of the file is
			// whatever the block held
			if (_version >= QuickTime::kVersion2_01) {
				_host.setError(kEndOfDataReached);
				_lostHeaders++;
				return false;
			}

			fillPastEnd(stream, (int64)piece.offset + got, data.data() + got, sourceBytes - got, _version < QuickTime::kVersion2_01 ? 131072 : 0,
					_lowestRead);
		}
	}

	if (ima4) {
		const uint32 packets = (piece.frames + kIma4PacketFrames - 1) / kIma4PacketFrames;
		Common::Array<byte> decoded;
		decoded.resize((2 * packets * kIma4PacketFrames) << (channels - 1));
		_ima4.decode(data.data(), decoded.data(), packets, channels == 2, true);
		data = decoded;
		sizeBefore = data.size();
	}

	// from 2.01 on the converter runs for every piece (the byte swap), before only for signed data
	uint flags = _version >= QuickTime::kVersion2_01 ? 4 : 0;
	if (ima4)
		flags = 1;
	if (_dataKind == kDataTwos && !(silent && eightBit))
		flags |= 1;

	// the sound of an AVI file has the byte order of the device already
	if (_dataKind == kDataLittle)
		flags = 0;

	ConvertFlags convert;
	convert.signedToUnsigned = (flags & 1) != 0;
	convert.swapBytes = _version < QuickTime::kVersion2_12 || (flags & 4) != 0;

	if (_convertedRate < kUnityRatio) {
		const uint frameBytes = frameBytesOf(layout);
		byte firstFrame[4] = {0, 0, 0, 0};
		memcpy(firstFrame, data.data(), MIN<uint32>(frameBytes, data.size()));

		data.resize(dropFrames(_resample, data.data(), data.size(), layout, _convertedRate, frames));
		if (data.empty()) {
			// 1.1 writes nothing for it; 2.x queues the piece anyway and drops again over it when
			// it writes it: the first frame can come out then
			if (_version < QuickTime::kVersion2_01)
				return false;

			data.resize(frameBytes);
			memcpy(data.data(), firstFrame, frameBytes);
			out.data = data;
			out.frames = 1;
			out.emptied = true;
			out.convertFrame = flags != 0;
			out.convert = convert;
			return true;
		}
	}

	if (flags != 0)
		convertLayout(data.data(), data.size(), layout, layout, convert);

	if (!_forward)
		reverseFrames(data.data(), data.size(), frameBytesOf(layout));

	if (_convertedRate > kUnityRatio) {
		const uint64 stretched = ((uint64)data.size() * (uint32)(_convertedRate >> 8)) >> 16;
		if (stretched + 64 > kMaxPieceBytes)
			return false;

		Common::Array<byte> wider;
		wider.reserve((uint32)stretched + 64);
		frames = addFrames(_resample, data.data(), frames, layout, _convertedRate, wider);
		data = wider;
		sizeBefore = data.size();
	}

	out.data = data;
	out.frames = frames;
	if (_version < QuickTime::kVersion2_01)
		out.skip = alignedSkip(out.skip, out.data.size(), sizeBefore);
	return !out.data.empty();
}

// writing pieces to the output

uint32 SoundMedia::alignedSkip(uint32 skip, uint32 size, uint32 sizeBefore) const {
	if (skip == 0)
		return 0;

	// the bytes to skip were counted in the data as it was read: a piece that changed its size
	// changes them in proportion
	if (size != sizeBefore)
		skip = (uint32)_host.math().mulDiv((int32)skip, (int32)size, (int32)sizeBefore);

	if (skip > size)
		skip = size;
	if (!_forward)
		skip = size - skip;

	const uint32 frameBytes = (uint32)(_bits >> 3) * _format.channels;
	return skip - skip % frameBytes;
}

void SoundMedia::send() {
	while (!_prepared.empty())
		writeToOutput();
}

bool SoundMedia::dropAgain(Prepared &piece) {
	piece.emptied = false;
	if (_convertedRate >= kUnityRatio || !keepFirstFrameAfterEmptyDrop(_resample, _convertedRate))
		return false;

	if (piece.convertFrame) {
		const SampleLayout layout = layoutOf(_format.bits, _format.channels);
		convertLayout(piece.data.data(), piece.data.size(), layout, layout, piece.convert);
	}
	return true;
}

void SoundMedia::writeToOutput() {
	Prepared &piece = _prepared.front();
	adjustRate();

	if (piece.emptied && !dropAgain(piece)) {
		_prepared.pop_front();
		return;
	}

	const uint32 size = piece.data.size();
	uint32 skip = piece.skip;
	bool played = true;

	if (_version >= QuickTime::kVersion2_01) {
		skip = alignedSkip(piece.skip, size, size);

		// the first piece after the output started, or after it ran dry, is cut to where the movie
		// is by now
		if (_forward && chunksOutstanding() <= 0) {
			const TimeValue time = soundTime();
			if ((uint32)time > (uint32)piece.start) {
				const int32 frames = framesInto(time - piece.start);
				if (piece.frames >= frames)
					skip = alignedSkip((uint32)frames << _audio.frameShift, size, size);
				else
					played = false;
			}
		}
	}

	if (played) {
		if (_version >= QuickTime::kVersion2_12)
			_adjuster.written((int32)(size - skip));

		append(piece.data.data() + skip, size - skip);
	}
	_prepared.pop_front();
}

void SoundMedia::adjustRate() {
	if (_version < QuickTime::kVersion2_12 || _host.options().ini.soundDisableAutoRateAdjust || _paused || !_adjuster.measuring())
		return;

	int32 position;
	uint32 now;
	{
		Common::StackLock lock(_lock);
		if (!_noted)
			return;

		position = (int32)_playedBytes;
		now = _noteClock;
	}

	if (!_adjuster.adjust(position, now, _audio.frameShift))
		return;

	_device16 = (Fixed)((uint32)_adjuster.rate() << 16);
	_ratio = _host.math().fromInt8_24((uint32)_device16, _sampleRate16);
	const Fixed rate = _rate < 0 ? -_rate : _rate;
	_absRatio = _host.math().fromInt16((uint32)_ratio, (uint32)rate);
	updatePieceRate();
}

// the calls of the movie, with the sequences of the release

void SoundMedia::startOutput() {
	reposition(-1);
	pause();
	fetch();
	send();
	unpause();
}

void SoundMedia::openAndStart() {
	if (!openOutput())
		return;

	updateAbsoluteRate();
	startOutput();
}

void SoundMedia::setActive(bool active) {
	if (_version < QuickTime::kVersion2_01)
		setActive1(active);
	else
		setActive2(active);
}

void SoundMedia::setActive2(bool active) {
	_active = active;
	if (!active) {
		if (_outputOpen) {
			flushDevice();
			dropPrepared();
			closeOutput();
		}
		return;
	}

	if (playable() && !_outputOpen) {
		if (!openOutput())
			return;
		updateAbsoluteRate();
	}

	if (playable() && _outputOpen) {
		// 2.01 restarts the output without dropping what was prepared
		if (_version >= QuickTime::kVersion2_12) {
			flushDevice();
			dropPrepared();
			_ima4.reset();
		}
		startOutput();
	}
}

void SoundMedia::setActive1(bool active) {
	_active = active;
	if (!active) {
		if (_outputOpen) {
			flushDevice();
			dropPrepared();
			closeOutput();
		}
		return;
	}

	if (_rate != 0 && _volume > 0 && !_outputOpen) {
		if (!openOutput())
			return;
		updateAbsoluteRate();
	}

	if (_rate != 0 && _volume > 0 && _outputOpen) {
		reposition(-1);
		fetch();
		send();
	}
}

void SoundMedia::restart(TimeValue time) {
	if (_version < QuickTime::kVersion2_01)
		restart1(time);
	else
		restart2(time);
}

void SoundMedia::restart2(TimeValue time) {
	if (_prerolledTime == time)
		return;

	_prerollDone = false;
	if (_outputOpen) {
		flushDevice();
		dropPrepared();
		_ima4.reset();
	}

	_prerolledTime = time;
	reposition(-1);
	if (playable() && _outputOpen) {
		pause();
		fetch();
		send();
		unpause();
	}
}

void SoundMedia::restart1(TimeValue time) {
	if (_prerolledTime == time)
		return;

	if (_outputOpen && !_prerollDone) {
		flushDevice();
		dropPrepared();
		cacheHint();
	}

	_prerolledTime = time;
	if (!_prerollDone)
		reposition(-1);

	if (_active && _rate != 0 && _volume > 0 && _outputOpen) {
		fetch();
		send();
	}
}

void SoundMedia::setRate(Fixed rate) {
	if (_version < QuickTime::kVersion2_01)
		setRate1(rate);
	else
		setRate2(rate);
}

void SoundMedia::setRate2(Fixed rate) {
	bool mismatch = false;
	if (_prerollDone && rate != 0) {
		_prerollDone = false;
		if (_prerolledTime == _prerollMovieTime && _prerollRate == rate) {
			_rate = rate;
			if (playable() && (_outputOpen || openOutput())) {
				if (_version >= QuickTime::kVersion2_12)
					updateAbsoluteRate();
				pause();
				fetch();
			}
			return;
		}
		mismatch = true;
	}

	if ((rate == 0 || _rate != 0 || mismatch) && _outputOpen) {
		flushDevice();
		dropPrepared();
		if (rate != 0)
			_ima4.reset();
		else
			closeOutput();
	}

	_forward = rate >= 0;
	_rate = rate;
	reposition(-1);

	if (_enabled && _active && rate != 0 && _volume > 0 && (_outputOpen || openOutput())) {
		updateAbsoluteRate();
		pause();
		fetch();
	}
}

void SoundMedia::setRate1(Fixed rate) {
	bool mismatch = false;
	if (_prerollDone && rate != 0) {
		_prerollDone = false;
		if (_prerolledTime == _prerollMovieTime && _prerollRate == rate) {
			_rate = rate;
			send();
			return;
		}
		mismatch = true;
	}

	if ((rate == 0 || _rate != 0 || mismatch) && _outputOpen) {
		flushDevice();
		dropPrepared();
		if (rate == 0)
			closeOutput();
		else
			cacheHint();
	}

	_forward = rate >= 0;
	_rate = rate;
	reposition(-1);

	if (!_active || rate == 0 || _volume <= 0)
		return;

	if (!_outputOpen && !openOutput())
		return;

	updateAbsoluteRate();
	fetch();
	send();
}

ComponentResult SoundMedia::preroll(TimeValue time, Fixed rate) {
	const ComponentResult result = _version < QuickTime::kVersion2_01 ? preroll1(time, rate) : preroll2(time, rate);
	return result;
}

ComponentResult SoundMedia::preroll2(TimeValue time, Fixed rate) {
	if (!_enabled || _rate != 0 || rate == 0 || _volume <= 0)
		return QuickTime::kNoErr;
	if (_prerollDone && _prerollMovieTime == time && _prerollRate == rate)
		return QuickTime::kNoErr;

	if (!_outputOpen) {
		// the output is opened only to learn the rates of the device
		if (!openOutput())
			return QuickTime::kNoErr;
		closeOutput();
	} else {
		dropPrepared();
	}

	_forward = rate >= 0;
	_prerolledTime = time;
	reposition(time);
	if (rate != kUnityRate && rate != -kUnityRate)
		_absRatio = _host.math().fromInt16((uint32)_ratio, (uint32)(rate < 0 ? -rate : rate));

	_prerollMovieTime = time;
	_prerollRate = rate;
	fetch();
	_prerollDone = true;
	return QuickTime::kNoErr;
}

ComponentResult SoundMedia::preroll1(TimeValue time, Fixed rate) {
	if (_rate != 0 || rate == 0)
		return QuickTime::kNoErr;
	if (_prerollDone && _prerollMovieTime == time && _prerollRate == rate)
		return QuickTime::kNoErr;

	if (!_outputOpen) {
		if (!openOutput())
			return QuickTime::kNoErr;
	} else {
		dropPrepared();
	}

	_forward = rate >= 0;
	_prerolledTime = time;
	reposition(time);
	if (rate != kUnityRate && rate != -kUnityRate)
		_absRatio = _host.math().fromInt16((uint32)_ratio, (uint32)(rate < 0 ? -rate : rate));

	_prerollDone = true;
	_prerollMovieTime = time;
	_prerollRate = rate;
	fetch();
	return QuickTime::kNoErr;
}

void SoundMedia::update() {
	if (!_outputOpen || !_active || _rate == 0 || _volume <= 0 || !_enabled)
		return;

	fetch();
	send();
	unpause();
}

void SoundMedia::setVolume(int16 volume) {
	volume = CLIP<int16>(volume, -kMaxVolume, kMaxVolume);
	if (_version < QuickTime::kVersion2_01)
		setVolume1(volume);
	else
		setVolume2(volume);
}

void SoundMedia::setVolume2(int16 volume) {
	if (volume <= 0) {
		if (_volume > 0 && _outputOpen) {
			flushDevice();
			dropPrepared();
			closeOutput();
		}
		keepVolume(volume);
		return;
	}

	bool resume = false;
	if (_volume <= 0 && _enabled && _active && _rate != 0 && !_outputOpen) {
		if (!openOutput())
			return;
		updateAbsoluteRate();
		resume = true;
	}

	keepVolume(volume);
	if (_rate != 0 && _enabled && _active && resume && _outputOpen)
		startOutput();
}

void SoundMedia::setVolume1(int16 volume) {
	if (volume <= 0) {
		if (_volume > 0 && _outputOpen) {
			flushDevice();
			dropPrepared();
			closeOutput();
		}
		keepVolume(volume);
		return;
	}

	bool resume = false;
	if (_volume <= 0 && _active && _rate != 0 && !_outputOpen) {
		if (!openOutput())
			return;
		updateAbsoluteRate();
		resume = true;
	}

	keepVolume(volume);
	if (_active && resume && _outputOpen) {
		reposition(-1);
		fetch();
		send();
	}
}

void SoundMedia::setEnabled(bool enabled) {
	if (_version < QuickTime::kVersion2_01)
		return;

	_enabled = enabled;
	if (enabled) {
		for (SoundMedia *other = _next; other; other = other->_next) {
			if (other->_enabled && other->_outputOpen) {
				other->flushDevice();
				other->dropPrepared();
				other->closeOutput();
			}
		}

		if (_active && _rate != 0 && _volume > 0 && !_outputOpen)
			openAndStart();
	} else if (_outputOpen) {
		flushDevice();
		dropPrepared();
		closeOutput();

		for (SoundMedia *other = _next; other; other = other->_next) {
			if (other->_enabled) {
				if (other->_active && other->_rate != 0 && other->_volume > 0 && !other->_outputOpen) {
					other->openAndStart();
				}
				break;
			}
		}
	}
}

void SoundMedia::flush() {
	if (_outputOpen) {
		flushDevice();
		closeOutput();
	}
	_prepared.clear();
	_prerollDone = false;

	Common::StackLock lock(_lock);
	_closed = true;
}

void SoundMedia::setActiveSegment(TimeValue start, TimeValue end) {
	_activeStart = start;
	_activeEnd = end;
}

void SoundMedia::setPlayHints(uint32 flags, uint32 mask) {
	if ((mask & 0x80) != 0)
		_resample.interpolate = (flags & 0x80) != 0;

	if (_version >= QuickTime::kVersion2_12 && (mask & 2) != 0)
		_wantsLoop = (flags & 2) != 0;
}

MediaPlayer *createSoundMedia(MediaHost &host, const QuickTime::MovieInfo &movie, const QuickTime::TrackInfo &track) {
	SoundMedia *player = new SoundMedia(host, movie, track);
	if (!player->usable()) {
		delete player;
		return nullptr;
	}
	return player;
}

} // End of namespace QuickTimeLegacy
