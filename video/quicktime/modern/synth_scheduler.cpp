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

#include "video/quicktime/modern/synth_scheduler.h"

namespace QuickTimeModern {

namespace {

const double kInitialLatency = 40000.0;     // microseconds
const double kResyncLimit = 200000.0;
const double kDriftLimit = 5000.0;
const double kDriftStep = 300.0;

} // End of anonymous namespace

SynthScheduler::SynthScheduler() : _graph(nullptr), _queueCount(0), _secondsRendered(0.0),
		_framesRendered(0), _hostTime(0.0), _latency(kInitialLatency), _sampleRate(22050.0) {
	for (int32 i = 0; i < kMaxQueues; i++)
		_queues[i] = nullptr;
}

void SynthScheduler::setGraph(AudioGraph *graph) {
	_graph = graph;
	if (graph) {
		_sampleRate = graph->sampleRate();
		graph->setRenderObserver(this);
	}
}

double SynthScheduler::outputTime() const {
	return _graph ? _graph->outputTime() : 0.0;
}

void SynthScheduler::resetClock() {
	_secondsRendered = 0.0;
	_hostTime = 0.0;
	_framesRendered = 0;
	_latency = kInitialLatency;
}

int32 SynthScheduler::registerQueue(SynthEventQueue *queue) {
	for (int32 i = 0; i < kMaxQueues; i++) {
		if (!_queues[i]) {
			_queues[i] = queue;
			break;
		}
	}

	_queueCount++;
	return _queueCount;
}

int32 SynthScheduler::unregisterQueue(SynthEventQueue *queue) {
	for (int32 i = 0; i < kMaxQueues; i++) {
		if (_queues[i] == queue) {
			_queues[i] = nullptr;
			break;
		}
	}

	_queueCount--;
	if (_queueCount == 0) {
		resetClock();
		return 0;
	}

	return _queueCount;
}

void SynthScheduler::renderBlock(int32 frames) {
	const double output = outputTime();
	double drift = _hostTime - output;
	if (drift < 0.0)
		drift = -drift;

	// The host time follows the output: at once when far from it, by small steps otherwise
	if (drift > kResyncLimit) {
		_hostTime = output;
	} else if (drift > kDriftLimit) {
		if (output > _hostTime)
			_hostTime = _hostTime + kDriftStep;
		else
			_hostTime = _hostTime - kDriftStep;
	}

	if (_graph) {
		for (int32 i = 0; i < kMaxQueues; i++) {
			if (_queues[i])
				_queues[i]->flush(frames);
		}
	}

	const double framesValue = (double)frames;
	_framesRendered += frames;
	_secondsRendered = framesValue / _sampleRate + _secondsRendered;
	_hostTime = framesValue * 1000000.0 / _sampleRate + _hostTime;
}

int32 SynthScheduler::renderNotify(uint32 actionFlags, const AudioTimeStamp &stamp, uint32 bus,
		const AudioBuffer &data) {
	if (actionFlags & kAudioActionPreRender)
		renderBlock((int32)(data.frames));

	return 0;
}

SynthEventQueue::SynthEventQueue(SynthScheduler *scheduler, SynthEventTarget *target) :
		_scheduler(scheduler), _target(target), _flushAll(false) {
	_scheduler->registerQueue(this);
}

SynthEventQueue::~SynthEventQueue() {
	_scheduler->unregisterQueue(this);
}

bool SynthEventQueue::isGraphRunning() const {
	return _scheduler->graph() && _scheduler->graph()->isRunning();
}

SynthEventQueue::Event *SynthEventQueue::takeFreeEvent() {
	for (int32 i = 0; i < kEvents; i++) {
		if (_events[i].vacant)
			return &_events[i];
	}

	return nullptr;
}

uint32 SynthEventQueue::waitingEvents() const {
	uint32 count = 0;
	for (int32 i = 0; i < kEvents; i++) {
		if (!_events[i].vacant)
			count++;
	}

	return count;
}

int32 SynthEventQueue::scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity) {
	if (!isGraphRunning())
		return 0;

	const double queuedAt = _scheduler->outputTime();
	Event *event = takeFreeEvent();
	if (!event)
		return 0;

	event->kind = kNote;
	event->patchOrParameter = patch;
	event->groupOrElement = group;
	event->queuedAt = queuedAt;
	event->vacant = false;
	event->pitch = pitch;
	event->velocity = velocity;
	return 0;
}

int32 SynthEventQueue::scheduleParameter(int32 element, uint16 parameter, double value) {
	if (!isGraphRunning())
		return 0;

	const double queuedAt = _scheduler->outputTime();
	Event *event = takeFreeEvent();
	if (!event)
		return 0;

	event->queuedAt = queuedAt;
	event->kind = kParameter;
	event->value = (float)value;
	event->patchOrParameter = parameter;
	event->groupOrElement = element;
	event->vacant = false;
	return 0;
}

int32 SynthEventQueue::startNote(int32 patch, int32 group, uint8 pitch, uint8 velocity, int32 offsetSampleFrame) {
	if (_target)
		_target->startNote(patch, group, (float)pitch, (float)velocity, offsetSampleFrame);

	return 0;
}

int32 SynthEventQueue::setParameter(int32 element, int32 parameter, double value, int32 offsetSampleFrame) {
	if (_target)
		_target->setPartParameter((uint32)parameter, (uint32)element, (float)value, offsetSampleFrame);

	return 0;
}

int32 SynthEventQueue::clear() {
	for (int32 i = 0; i < kEvents; i++)
		_events[i].vacant = true;

	return 0;
}

// The times are in microseconds. An event waits four times the latency after the time that it was
// queued at; the latency is at least four blocks long and grows by a millisecond for every event
// that is already late, up to 200 ms more than that.
void SynthEventQueue::flush(int32 frames) {
	if (!isGraphRunning() || !_target)
		return;

	const double framesValue = (double)frames;
	const double rate = _scheduler->sampleRate();
	const double clockTime = _scheduler->hostTime();
	const int32 clockFrames = _scheduler->framesRendered();
	const double blockEnd = framesValue * 1000000.0 / rate + clockTime;
	const double window = framesValue * 4000000.0 / rate;
	const double maxLatency = window + 200000.0;

	if (window > _scheduler->latency())
		_scheduler->setLatency(window);

	for (int32 index = 0; index < kEvents; index++) {
		Event *event = &_events[index];
		if (event->vacant)
			continue;

		const double eventTime = event->queuedAt + _scheduler->latency() * 4.0;
		if (!_flushAll && !(eventTime < blockEnd))
			continue;

		if (eventTime < clockTime) {
			double latency = _scheduler->latency() + 1000.0;
			if (latency > maxLatency)
				latency = maxLatency;

			_scheduler->setLatency(latency);
		}

		int32 offsetSampleFrame = clockFrames;

		if (event->kind != kNote) {
			_target->setPartParameter((uint32)(uint16)event->patchOrParameter, (uint32)event->groupOrElement, event->value, clockFrames);
			event->vacant = true;
		} else {
			if (!_flushAll && !(eventTime < clockTime))
				offsetSampleFrame = clockFrames - (int32)(int64)((eventTime - clockTime) * rate * -0.000001);

			_target->startNote(event->patchOrParameter, event->groupOrElement,
					(float)(uint16)event->pitch, (float)(uint16)event->velocity, offsetSampleFrame);
			event->vacant = true;
		}
	}

	_flushAll = false;
}

} // End of namespace QuickTimeModern
