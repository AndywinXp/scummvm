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

#include "video/quicktime/legacy/scheduler.h"

#include "video/quicktime/legacy/data_handler.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/sound.h"

namespace QuickTimeLegacy {

LegacyScheduler::LegacyScheduler(LegacyRuntime &runtime) : _runtime(runtime) {
}

LegacyScheduler::~LegacyScheduler() {
}

int LegacyScheduler::findSlot(const LegacyMovie *movie) const {
	for (uint i = 0; i < _slots.size(); i++) {
		if (_slots[i].movie == movie)
			return i;
	}
	return -1;
}

bool LegacyScheduler::add(LegacyMovie *movie) {
	if (!movie || findSlot(movie) >= 0)
		return movie != nullptr;

	for (uint i = 0; i < _slots.size(); i++) {
		if (!_slots[i].movie) {
			_slots[i].movie = movie;
			_slots[i].alarm = 0;
			return true;
		}
	}

	Slot slot;
	slot.movie = movie;
	_slots.push_back(slot);
	return true;
}

void LegacyScheduler::remove(LegacyMovie *movie) {
	int index = findSlot(movie);
	if (index >= 0)
		_slots[index] = Slot();
}

bool LegacyScheduler::isScheduled(const LegacyMovie *movie) const {
	return movie && findSlot(movie) >= 0;
}

bool LegacyScheduler::setAlarm(LegacyMovie *movie, uint32 clockMs) {
	int index = findSlot(movie);
	if (index < 0)
		return false;

	if (_slots[index].alarm == 0 || clockMs <= _slots[index].alarm)
		_slots[index].alarm = clockMs;
	return true;
}

uint32 LegacyScheduler::alarm(const LegacyMovie *movie) const {
	int index = findSlot(movie);
	return index >= 0 ? _slots[index].alarm : 0;
}

uint32 LegacyScheduler::nextAlarm() const {
	uint32 earliest = 0;
	for (uint i = 0; i < _slots.size(); i++) {
		if (_slots[i].movie && _slots[i].alarm != 0 && (earliest == 0 || _slots[i].alarm < earliest))
			earliest = _slots[i].alarm;
	}
	return earliest;
}

void LegacyScheduler::task() {
	uint32 now = _runtime.timeSource().millis();
	for (uint i = 0; i < _slots.size(); i++) {
		LegacyMovie *movie = _slots[i].movie;
		if (!movie)
			continue;

		// The timer of the original clears an alarm when it posts the idle event for it
		if (_slots[i].alarm != 0 && _slots[i].alarm <= now)
			_slots[i].alarm = 0;

		moviesTask(movie, now);
		movie->handleEndOfSegment();
	}
}

void LegacyScheduler::moviesTask(LegacyMovie *movie, uint32 now) {
	movie->beginTask(now);

	// 2.01 and 2.12 give the data handler its turn first, also for a movie that is not active
	if (_runtime.version() >= QuickTime::kVersion2_01 && _runtime.version() < QuickTime::kVersion3_0)
		_runtime.dataHandlers().task();

	if (movie->taskRuns()) {
		const uint32 nextUpdate = now + budgetMs();

		if (_runtime.version() >= QuickTime::kVersion2_01 && _runtime.version() < QuickTime::kVersion3_0 && movie->updatePending()) {
			movie->clearUpdatePending();
			movie->fillExposed();
		}

		Common::Array<MediaPlayer *> updated = movie->players(kOpTask);
		DataReader *reader = movie->reader();
		if (_runtime.version() == QuickTime::kVersion1_1 && reader) {
			// 1.1 gives the data handler its turn after the picture; when the turn reads a block
			// the sound track is not updated in this task
			bool soundPlaying = false;
			for (uint i = 0; i < updated.size(); i++) {
				if (updated[i]->kind() == kPlayerSound)
					soundPlaying = soundPlaying || static_cast<SoundMedia *>(updated[i])->isPlaying();
				else
					updated[i]->update();
			}

			if (!reader->task(!soundPlaying)) {
				for (uint i = 0; i < updated.size(); i++) {
					if (updated[i]->kind() == kPlayerSound)
						updated[i]->update();
				}
			}
		} else {
			for (uint i = 0; i < updated.size(); i++)
				updated[i]->update();
		}

		movie->scheduleUpdate(nextUpdate);
	}

	movie->endTask();
}

void LegacyScheduler::forceTask(LegacyMovie *movie, uint32 now) {
	movie->setForcedTask(true);
	moviesTask(movie, now);
	movie->setForcedTask(false);
}

void LegacyScheduler::setRate(LegacyMovie *movie, Fixed rate) {
	MovieTimeBase &time = movie->timeBase();
	if (time.rate() == rate)
		return;

	typedef Common::Array<MediaPlayer *> PlayerList;

	if (_runtime.version() >= QuickTime::kVersion2_01) {
		if (rate == 0)
			movie->setPrerollDone(false);
		else if (!movie->prerollDone())
			movie->preroll(movie->getCurrentTime(), rate);
	}

	// The sound sees the old state of the movie
	PlayerList sounds = movie->playersOfKind(kPlayerSound);
	for (uint i = 0; i < sounds.size(); i++)
		sounds[i]->setRate(rate);

	const TimeValue current = movie->getCurrentTime();
	if (_runtime.version() < QuickTime::kVersion2_01 || rate != 0) {
		movie->restartSystem(current);
		if (_runtime.version() >= QuickTime::kVersion2_01)
			movie->setPrerollDone(true);
	} else {
		time.freezeAt(current);
	}

	if (_runtime.version() >= QuickTime::kVersion2_01) {
		for (uint i = 0; i < sounds.size(); i++)
			sounds[i]->update();
	}

	PlayerList mpegs = movie->playersOfKind(kPlayerMpeg);
	for (uint i = 0; i < mpegs.size(); i++)
		mpegs[i]->setRate(rate);

	time.setRate(rate);

	PlayerList music = movie->playersOfKind(kPlayerMusic);
	for (uint i = 0; i < music.size(); i++)
		music[i]->setRate(rate);

	// The video track learns of the rate where the original stores the tolerance of its sample
	// search: after the rate and its factors
	PlayerList videos = movie->playersOfKind(kPlayerVideo);
	for (uint i = 0; i < videos.size(); i++)
		videos[i]->setRate(rate);

	movie->scheduleUpdate(0xFFFFFFFFu);
}

void LegacyScheduler::start(LegacyMovie *movie) {
	setRate(movie, movie->timeBase().preferredRate());
	movie->setActive(true);
}

void LegacyScheduler::stop(LegacyMovie *movie) {
	movie->setActive(false);
	setRate(movie, 0);
}

uint32 LegacyScheduler::budgetMs() const {
	return _runtime.options().taskBudgetMs ? _runtime.options().taskBudgetMs :
			(_runtime.version() == QuickTime::kVersion1_1 ? 50 : (_runtime.version() < QuickTime::kVersion3_0 ? 35 : 0));
}

} // End of namespace QuickTimeLegacy
