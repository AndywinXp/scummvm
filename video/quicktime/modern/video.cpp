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

#include "video/quicktime/modern/video.h"

#include "common/textconsole.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

class VideoHandlerComponent : public MediaHandlerComponent {
public:
	explicit VideoHandlerComponent(bool asyncQueue) : _asyncQueue(asyncQueue) {}

	MediaHandler *createHandler() override {
		VideoQueue *queue = _asyncQueue ? static_cast<VideoQueue *>(new AsyncVideoQueue()) : static_cast<VideoQueue *>(new SyncVideoQueue());
		return new VideoMediaHandler(queue);
	}

private:
	bool _asyncQueue;
};

} // End of anonymous namespace

VideoMediaHandler::VideoMediaHandler(VideoQueue *queue) : _queue(queue), _shownSample(-1), _decodedSample(-1) {
}

VideoMediaHandler::~VideoMediaHandler() {
}

ComponentResult VideoMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	setCapabilities(kHandlerHasSpatial | kHandlerCanClip, kHandlerHasSpatial | kHandlerCanClip);
	return GenericMediaHandler::initialize(host, init);
}

ComponentResult VideoMediaHandler::setActive(bool active) {
	if (!active)
		_queue->flush();

	return GenericMediaHandler::setActive(active);
}

ComponentResult VideoMediaHandler::setRate(Fixed rate) {
	_queue->prime(0, rate);
	return GenericMediaHandler::setRate(rate);
}

ComponentResult VideoMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	_queue->prime(isInitialized() ? host().movieToMediaTime(movieTime) : -1, rate);
	return kNoErr;
}

void VideoMediaHandler::timeJumped() {
	_queue->flush();
	_shownSample = -1;
	_decodedSample = -1;
	GenericMediaHandler::timeJumped();
}

ComponentResult VideoMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	warning("QuickTimeModern: the video handler does not decode yet");
	result = 0;
	return kNoErr;
}

MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services) {
	return new VideoHandlerComponent(services.capabilities->has(kCapAsyncVideoQueue));
}

} // End of namespace QuickTimeModern
