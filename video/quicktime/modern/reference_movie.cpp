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

#include "common/util.h"

#include "video/quicktime/modern/reference_movie.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const uint16 kNoLanguage = 0xFFFF;

// The flag of the data reference atom that says that the movie is the file that holds the reference
const uint32 kSelfReferenceFlag = 1;

} // End of anonymous namespace

ReferenceChooser::ReferenceChooser(const MovieInfo &info, Version version, const ReferenceSettings &settings, ComponentManager &components) :
		_version(version), _settings(settings), _components(components) {
	// the places are in a list that a new one joins at the head
	for (uint i = info.references.size(); i > 0; i--) {
		const ReferenceMovieEntry &entry = info.references[i - 1];
		Candidate candidate;
		candidate.entry = &entry;
		candidate.eligible = true;
		candidate.attempted = false;
		candidate.networkMatched = false;
		candidate.dataRate = entry.hasDataRate ? entry.dataRate : connectionSpeed();
		candidate.quality = entry.quality;
		candidate.language = entry.language;
		candidate.cpuSpeed = entry.cpuSpeed;
		candidate.cpuRating = 0;
		candidate.cpuRatingFlags = 0;
		applyChecks(candidate);
		_candidates.push_back(candidate);
	}

	if (_version >= kVersion4_12 && _candidates.size() > 1)
		excludeByMachine();
}

uint32 ReferenceChooser::connectionSpeed() const {
	if (_settings.connectionSpeed != 0)
		return _settings.connectionSpeed;

	return _version >= kVersion5_02 ? 5600 : 2800;
}

// The information about the system that the original keeps: the same for every movie, with the
// answers of the release.
bool ReferenceChooser::gestalt(OSType selector, int32 &response) const {
	struct Entry {
		OSType selector;
		int32 value;
	};

	static const Entry kCommon[] = {
		{MKTAG('o', 's', ' ', ' '), 48},
		{MKTAG('q', 't', 'r', 's'), 0},
		{MKTAG('e', 'v', 'n', 't'), 0},
		{MKTAG('h', 'e', 'l', 'p'), 0},
		{MKTAG('f', 'o', 'l', 'd'), 0},
		{MKTAG('s', 'y', 's', 'v'), 1872},
		{MKTAG('q', 'd', 'r', 'w'), 1},
		{MKTAG('q', 'd', ' ', ' '), 512},
		{MKTAG('a', 'd', 'd', 'r'), 1},
		{MKTAG('s', 'n', 'd', ' '), 7615},
		{MKTAG('d', 'i', 't', 'l'), 1},
		{MKTAG('x', 'l', 'a', 't'), 0},
		{MKTAG('s', 't', 'd', 'f'), 1},
		{MKTAG('s', 'n', 'h', 'w'), (int32)MKTAG('w', 'a', 'v', 'o')},
		{MKTAG('s', 'y', 's', 'a'), 4},
		{MKTAG('s', 'c', 'r', 'i'), 1872}
	};

	static const Entry kFrom4[] = {
		{MKTAG('a', 'p', 'p', 'r'), 1},
		{MKTAG('a', 'p', 'v', 'r'), 257},
		{MKTAG('f', 's', ' ', ' '), 4624}
	};

	if (selector == MKTAG('i', 'c', 'm', 'p')) {
		response = _version >= kVersion5_02 ? 20 : 19;
		return true;
	}

	if (selector == MKTAG('q', 't', 'i', 'm')) {
		if (_settings.quickTimeVersion != 0)
			response = (int32)_settings.quickTimeVersion;
		else
			response = _version >= kVersion5_02 ? 0x05020000 : (_version >= kVersion4_12 ? 0x04120000 : 0x03002000);

		return true;
	}

	for (uint i = 0; i < ARRAYSIZE(kCommon); i++) {
		if (kCommon[i].selector == selector) {
			response = kCommon[i].value;
			return true;
		}
	}

	if (_version >= kVersion4_12) {
		for (uint i = 0; i < ARRAYSIZE(kFrom4); i++) {
			if (kFrom4[i].selector == selector) {
				response = kFrom4[i].value;
				return true;
			}
		}
	}

	response = 0;
	return false;
}

bool ReferenceChooser::componentAvailable(const ReferenceCheck &check) const {
	const ComponentID id = _components.findNext(0, ComponentDescription(check.type, check.subType, check.manufacturer, check.flags, check.flagsMask));
	if (!id)
		return false;

	if (check.minimumVersion == 0)
		return true;

	uint32 version = 0;
	ComponentInstance *instance = _components.open(id);
	if (instance) {
		version = (uint32)_components.version(instance);
		_components.close(instance);
	}

	return check.minimumVersion <= version;
}

// The atoms that test the machine, in the order of the file: a version check sets the answer, the
// others can only take it away
void ReferenceChooser::applyChecks(Candidate &candidate) const {
	for (uint i = 0; i < candidate.entry->checks.size(); i++) {
		const ReferenceCheck &check = candidate.entry->checks[i];

		switch (check.kind) {
		case ReferenceCheck::kVersion: {
			bool allowed = true;
			int32 response;
			if (!gestalt(check.selector, response))
				allowed = false;
			else if (check.checkType != 0) {
				if (check.checkType != 1 || (check.mask & (uint32)response) != check.value)
					allowed = false;
			} else if ((uint32)response < check.value) {
				allowed = false;
			}

			candidate.eligible = allowed;
			break;
		}
		case ReferenceCheck::kComponent:
			if (!componentAvailable(check))
				candidate.eligible = false;

			break;
		case ReferenceCheck::kCpuRating:
			if (check.rating <= _settings.cpuRating && (check.flags & (_settings.cpuRatingFlags & 0xFFFFu)) == 0) {
				candidate.cpuRating = check.rating;
				candidate.cpuRatingFlags = (uint16)check.flags;
			} else {
				candidate.eligible = false;
			}

			break;
		}
	}
}

// 4.1.2 and 5.02, when there are several places: the ones for a slower processor, for another
// language or (5.02) for another network are left out
void ReferenceChooser::excludeByMachine() {
	for (uint i = 0; i < _candidates.size(); i++) {
		if (_candidates[i].cpuSpeed != 0 && (int16)_candidates[i].cpuSpeed > _settings.speedRating)
			_candidates[i].eligible = false;
	}

	uint16 language = _settings.preferredLanguage;
	if (language == kNoLanguage)
		language = _settings.systemLanguage;

	bool matched = false;
	bool hasUnspecified = false;
	for (uint i = 0; i < _candidates.size(); i++) {
		if (_candidates[i].language == kNoLanguage)
			continue;

		if (_candidates[i].language == language) {
			matched = true;
			break;
		}

		if (_candidates[i].language == 0)
			hasUnspecified = true;
	}

	if (matched) {
		for (uint i = 0; i < _candidates.size(); i++) {
			if (_candidates[i].language != kNoLanguage && _candidates[i].language != language)
				_candidates[i].eligible = false;
		}
	} else if (hasUnspecified) {
		for (uint i = 0; i < _candidates.size(); i++) {
			if (_candidates[i].language != kNoLanguage && _candidates[i].language != 0)
				_candidates[i].eligible = false;
		}
	}

	if (_version >= kVersion5_02 && _settings.networkKnown) {
		for (uint i = 0; i < _candidates.size(); i++) {
			const ReferenceMovieEntry &entry = *_candidates[i].entry;
			if (!entry.hasNetworkTypes)
				continue;

			for (uint j = 0; j < entry.networkTypes.size(); j++) {
				if (entry.networkTypes[j] == (uint32)_settings.networkType) {
					_candidates[i].networkMatched = true;
					break;
				}
			}
		}

		for (uint i = 0; i < _candidates.size(); i++) {
			if (_candidates[i].entry->hasNetworkTypes && !_candidates[i].networkMatched)
				_candidates[i].eligible = false;
		}
	}
}

// 3.0: among the places that are left, the one whose data rate is the highest that the connection
// carries; when the connection is slower than all of them, the one with the lowest rate; the
// better quality decides between equal rates
ReferenceChooser::Candidate *ReferenceChooser::pickByRate() {
	Candidate *selected = &_candidates[0];
	if (_candidates.size() == 1)
		return selected;

	uint count = 0;
	for (uint i = 0; i < _candidates.size(); i++) {
		if (!_candidates[i].attempted && _candidates[i].eligible) {
			count++;
			selected = &_candidates[i];
		}
	}

	if (count <= 1)
		return selected;

	const uint32 speed = connectionSpeed();
	uint32 bestAtOrBelow = 0;
	uint32 lowestAbove = 0xFFFFFFFFu;
	for (uint i = 0; i < _candidates.size(); i++) {
		Candidate &candidate = _candidates[i];
		if (candidate.attempted || !candidate.eligible)
			continue;

		const uint32 rate = candidate.dataRate;
		if (speed >= rate) {
			if (rate > bestAtOrBelow) {
				bestAtOrBelow = rate;
				selected = &candidate;
			} else if (rate == bestAtOrBelow && candidate.quality > selected->quality) {
				selected = &candidate;
			}
		} else if (bestAtOrBelow == 0) {
			if (rate < lowestAbove) {
				lowestAbove = rate;
				selected = &candidate;
			} else if (rate == lowestAbove && candidate.quality > selected->quality) {
				selected = &candidate;
			}
		}
	}

	return selected;
}

// 4.1.2 and 5.02: the same choice, with the quality taken as a signed number and, between places
// of the same rate and quality, the higher rating of the processor and then the one that asks the
// fewer features of it
ReferenceChooser::Candidate *ReferenceChooser::pickRanked() {
	Candidate *best = &_candidates[0];
	if (_candidates.size() == 1)
		return best;

	uint count = 0;
	for (uint i = 0; i < _candidates.size(); i++) {
		if (!_candidates[i].attempted && _candidates[i].eligible) {
			best = &_candidates[i];
			count++;
		}
	}

	if (count <= 1)
		return best;

	const uint32 speed = connectionSpeed();
	uint32 bestRateBelow = 0;
	uint32 bestRateAbove = 0xFFFFFFFFu;
	for (uint i = 0; i < _candidates.size(); i++) {
		Candidate &candidate = _candidates[i];
		if (candidate.attempted || !candidate.eligible)
			continue;

		const uint32 rate = candidate.dataRate;
		if (rate > speed) {
			if (bestRateBelow == 0) {
				if (rate < bestRateAbove) {
					bestRateAbove = rate;
					best = &candidate;
				} else if (rate == bestRateAbove && (int32)candidate.quality > (int32)best->quality) {
					best = &candidate;
				}
			}
		} else if (rate > bestRateBelow) {
			bestRateBelow = rate;
			best = &candidate;
		} else if (rate == bestRateBelow) {
			const bool higherQuality = (int32)candidate.quality > (int32)best->quality;
			bool decided = false;

			if (candidate.quality == best->quality && candidate.cpuRating != 0 && best->cpuRating != 0) {
				if (candidate.cpuRating > best->cpuRating) {
					best = &candidate;
					decided = true;
				} else if (candidate.cpuRating == best->cpuRating) {
					int bestFeatures = 0;
					int candidateFeatures = 0;
					for (int bit = 0; bit < 16; bit++) {
						if (best->cpuRatingFlags & (1 << bit))
							bestFeatures++;

						if (candidate.cpuRatingFlags & (1 << bit))
							candidateFeatures++;
					}

					if (candidateFeatures > bestFeatures) {
						best = &candidate;
						decided = true;
					}
				}
			}

			if (!decided && higherQuality)
				best = &candidate;
		}
	}

	return best;
}

ReferenceChooser::Choice ReferenceChooser::next(const DataRefEntry *&target) {
	target = nullptr;
	if (_candidates.empty())
		return kNoChoice;

	Candidate *chosen = _version >= kVersion4_12 ? pickRanked() : pickByRate();
	const bool selfReference = !chosen->entry->hasTarget || (chosen->entry->target.flags & kSelfReferenceFlag) != 0;

	// 3.0 looks at the reference before it looks at whether the place may be used
	if (_version < kVersion4_12 && selfReference)
		return kSelfReference;

	if (chosen->attempted || !chosen->eligible)
		return kNoChoice;

	if (selfReference)
		return kSelfReference;

	chosen->attempted = true;
	target = &chosen->entry->target;
	return kTarget;
}

} // End of namespace QuickTimeModern
