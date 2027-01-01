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

// The filter is built with the doubles of the original, and a product that is added to another
// number must not be fused with it.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/modern/sound_filter.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

const double kPi = 3.141592653589793;

// The window of the filter: the modified Bessel function of order zero of a point of a half circle
double besselI0(double x) {
	const double halfX = x * 0.5;
	double term = 1.0;
	double sum = 1.0;
	int32 index = 0;

	do {
		index++;
		term = term * (halfX / (double)index);
		sum = sum + term * term;
	} while (term * term > sum * 0.000001);

	return sum;
}

double kaiserWindow(double position, double beta, double scale) {
	if (position < -1.0 || position > 1.0)
		return 0.0;

	return besselI0(sqrt(1.0 - position * position) * beta) * scale;
}

double sinc(double x) {
	if (x == 0.0)
		return 1.0;

	if (floor(x) == x)
		return 0.0;

	return sin(fmod(x, 2.0) * kPi) / (x * kPi);
}

// The truncated product of a count and a number that is below 1, with the whole of the product that
// the original keeps: it has more than the 53 bits of a double
int32 truncateProduct(int32 count, double scale) {
	bool negative = false;
	if (count == 0 || scale == 0.0)
		return 0;

	if (count < 0) {
		negative = !negative;
		count = -count;
	}

	if (scale < 0.0) {
		negative = !negative;
		scale = -scale;
	}

	int exponent = 0;
	const uint64 mantissa = (uint64)ldexp(frexp(scale, &exponent), 53);
	const int shift = 53 - exponent;

	if (shift < 32 || shift >= 96) {
		const int32 product = (int32)((double)count * scale);
		return negative ? -product : product;
	}

	const uint64 highPart = (uint64)(uint32)count * (mantissa >> 32);
	const uint64 lowPart = (uint64)(uint32)count * (mantissa & 0xFFFFFFFFu);
	uint64 whole = highPart + (lowPart >> 32);
	if (shift - 32 >= 64)
		whole = 0;
	else
		whole >>= (shift - 32);

	return negative ? -(int32)whole : (int32)whole;
}

int32 greatestCommonDivisor(int32 first, int32 second) {
	int32 result = first < 0 ? -first : first;
	int32 remainder = second < 0 ? -second : second;

	while (remainder != 0) {
		const int32 next = result % remainder;
		result = remainder;
		remainder = next;
	}

	return result;
}

// The fraction of the largest numerator and denominator that is nearest to a ratio, by continued
// fractions. Answers whether the ratio had to be approximated.
bool approximateRatio(double ratio, int32 &numerator, int32 &denominator, int32 limit) {
	double previousNumerator = 0.0;
	double currentNumerator = 1.0;
	double previousDenominator = 1.0;
	double currentDenominator = 0.0;
	double absolute = ratio < 0.0 ? -ratio : ratio;
	double value = absolute;
	double twoBackNumerator = 0.0;
	double twoBackDenominator = 0.0;
	bool approximated = false;

	for (;;) {
		const double whole = floor(value);

		twoBackNumerator = previousNumerator;
		previousNumerator = currentNumerator;
		currentNumerator = whole * currentNumerator + twoBackNumerator;
		twoBackDenominator = previousDenominator;
		previousDenominator = currentDenominator;
		currentDenominator = whole * currentDenominator + twoBackDenominator;

		if (currentNumerator > 2147483647.0 || (double)limit < currentDenominator)
			break;

		double error = absolute - currentNumerator / currentDenominator;
		if (error < 0.0)
			error = -error;

		if (error <= 0.0) {
			numerator = (int32)(ratio < 0.0 ? -currentNumerator : currentNumerator);
			denominator = (int32)currentDenominator;
			return false;
		}

		value = 1.0 / (value - whole);
	}

	currentNumerator = previousNumerator;
	currentDenominator = previousDenominator;

	double multiplier = floor((2147483647.0 - twoBackNumerator) / previousNumerator);
	const double denominatorMultiplier = floor(((double)limit - twoBackDenominator) / previousDenominator);
	if (multiplier > denominatorMultiplier)
		multiplier = denominatorMultiplier;

	if (multiplier > 0.0) {
		const double candidateNumerator = multiplier * previousNumerator + twoBackNumerator;
		const double candidateDenominator = multiplier * previousDenominator + twoBackDenominator;
		double candidateError = absolute - candidateNumerator / candidateDenominator;
		double currentError = absolute - previousNumerator / previousDenominator;

		if (candidateError < 0.0)
			candidateError = -candidateError;

		if (currentError < 0.0)
			currentError = -currentError;

		if (candidateError < currentError) {
			currentNumerator = candidateNumerator;
			currentDenominator = candidateDenominator;
		}
	}

	approximated = true;
	numerator = (int32)(ratio < 0.0 ? -currentNumerator : currentNumerator);
	denominator = (int32)currentDenominator;
	return approximated;
}

// The constants of the windows, for the settings of the length of the filter
struct Window {
	double beta;
	double scale;
};

const Window kWindow30 = {2.116624861, 0.40395454221032};
const Window kWindow40 = {3.395321052, 0.1479653534153};
const Window kWindow50 = {4.55126, 0.05467829396648};
const Window kWindow60 = {5.65326, 0.020387997};
const Window kWindow80 = {7.85726, 0.00267262};
const Window kWindowShort = {0.928576521, 0.81468882138602};

} // End of anonymous namespace

FilteredRateConverter::FilteredRateConverter(int filterLength) : _filterLength(filterLength), _lengthKnown(false), _bits(16), _channels(1),
		_hasParameters(false), _retunePending(false), _filtered(false), _haveDesign(false), _designed(false), _plain(true, kSourceBlock), _pendingFirst(0),
		_readyFirst(0), _maxFactor(0), _halfLength(0), _sourceFramesNeeded(0), _interpolationFactor(1.0), _decimationFactor(1.0), _factorQuotient(1.0),
		_phase(0.0), _phaseFraction(0.0), _phaseOffset(0) {
	_rows.resize(kPhaseRows * kRowWords);
	for (int i = 0; i < kPhaseRows; i++) {
		_phaseStart[i] = 0;
		_phaseTapCount[i] = 0;
		_phaseTapLimit[i] = 0;
	}

	for (int c = 0; c < 2; c++)
		_history[c].resize(kHistoryLead + kHistoryFrames + 16);
}

void FilteredRateConverter::setFormat(uint8 bits, uint16 channels) {
	if (bits == _bits && channels == _channels)
		return;

	reset();
	_bits = bits;
	_channels = channels;
	_plain.setFormat(bits, channels);
}

void FilteredRateConverter::reset() {
	_plain.reset();
	_later.clear();
	_pending.clear();
	_pendingFirst = 0;
	_blocks.clear();
	_ready.clear();
	_readyFirst = 0;
	_hasParameters = false;
	_retunePending = false;
	_filtered = false;
	_haveDesign = false;
	_designed = false;
	_lengthKnown = false;
	_phaseOffset = 0;
	_phase = 0.0;
	_phaseFraction = 0.0;
	for (int c = 0; c < 2; c++) {
		for (uint i = 0; i < _history[c].size(); i++)
			_history[c][i] = 0;
	}
}

void FilteredRateConverter::flush() {
	_plain.dropFrames();
	_later.clear();
	_pending.clear();
	_pendingFirst = 0;
	_blocks.clear();
	_ready.clear();
	_readyFirst = 0;
	_hasParameters = false;
	_retunePending = false;
	_filtered = false;
}

uint32 FilteredRateConverter::pendingFrames() const {
	uint32 frames = 0;
	for (uint i = 0; i < _later.size(); i++)
		frames += (uint32)(_later[i].samples.size() / _channels);

	if (!_filtered)
		return frames + _plain.pendingFrames();

	return frames + (uint32)(_pending.size() / _channels - _pendingFirst) + (uint32)(_ready.size() / _channels - _readyFirst);
}

// The design of the filter for a ratio of rates (the output rate over the rate of the sound and the
// factor): the sinc of the cut that the lower rate allows, windowed, cut in the taps of every
// phase. Answers false when no filter comes out. A filter that is made again for a stretch that
// goes on keeps the frames that the history holds.
bool FilteredRateConverter::designFilter(double ratio, bool startOver) {
	// The fraction that the ratio is made of, and the number of phases of the filter
	int32 numerator = 0;
	int32 denominator = 1;
	approximateRatio(ratio, numerator, denominator, 0x7FFFFFFF);
	double interpolation = (double)numerator;
	double decimation = (double)denominator;

	const int32 maxFactor = numerator <= 24 ? numerator : 24;
	if (maxFactor <= 0)
		return false;

	const int32 phaseCount = maxFactor;
	const double inverse = 1.0 / (double)phaseCount;
	const double convolutionFactor = (double)phaseCount;
	const double filterScale = inverse;
	double normalizedCutoff;
	double kaiserBeta;
	double kaiserScale;
	int32 blockCount;

	if (ratio < 1.0) {
		double transition;
		Window window;

		normalizedCutoff = ratio * 0.5 * inverse;

		switch (_lengthKnown ? _filterLength : 0) {
		case 40:
			transition = 2.23189415;
			window = kWindow40;
			break;
		case 50:
			transition = 2.92824216539813;
			window = kWindow50;
			break;
		case 60:
			transition = 3.624651810585;
			window = kWindow60;
			break;
		default:
			transition = 1.53551532;
			window = kWindow30;
			break;
		}

		kaiserBeta = window.beta;
		kaiserScale = window.scale;
		const double exactWidth = (double)phaseCount * transition / (ratio * 0.5 * 0.362465);
		int32 width = (int32)exactWidth;
		if (exactWidth - (double)width > 0.0)
			width++;

		blockCount = truncateProduct(width, inverse * 0.5);
		if (width > 2 * blockCount * phaseCount)
			blockCount++;

		if (blockCount > 100)
			blockCount = 100;
	} else {
		normalizedCutoff = inverse * 0.5;

		Window window;
		switch (_lengthKnown ? _filterLength : 0) {
		case 30:
			window = kWindow30;
			blockCount = 5;
			break;
		case 40:
			window = kWindow40;
			blockCount = 7;
			break;
		case 50:
			window = kWindow50;
			blockCount = 9;
			break;
		case 60:
			window = kWindow60;
			blockCount = 11;
			break;
		case 80:
			window = kWindow80;
			blockCount = 14;
			break;
		default:
			window = kWindowShort;
			blockCount = 3;
			break;
		}

		kaiserBeta = window.beta;
		kaiserScale = window.scale;
	}

	int32 tapCount = 2 * blockCount * phaseCount + 1;
	double filterOffset = (double)(2 * blockCount * phaseCount) * 0.5;

	// The taps: a sinc cut at the normalized cutoff, under the window, with the gain of the number
	// of phases The rows read up to a phase count of taps beyond the last one, which are zero
	Common::Array<float> taps;
	taps.resize((uint)tapCount + kPhaseRows);
	for (uint i = (uint)tapCount; i < taps.size(); i++)
		taps[i] = 0.0f;

	{
		double gain = convolutionFactor * normalizedCutoff;
		const int32 lastTap = tapCount - 1;
		const double halfLength = (double)lastTap * 0.5;
		gain = gain + gain;
		const double inverseHalfLength = 1.0 / halfLength;

		if (lastTap >= 0) {
			int32 index = 0;
			int32 remaining = lastTap;
			bool more;

			do {
				const double position = (double)index - halfLength;
				const double window = kaiserWindow(position * inverseHalfLength, kaiserBeta, kaiserScale);
				index++;
				const double value = sinc(position * normalizedCutoff + position * normalizedCutoff) * window * gain;
				remaining--;
				more = index <= remaining;
				taps[(uint)(index - 1)] = (float)value;
				taps[(uint)(lastTap - (index - 1))] = (float)value;
			} while (more);
		}
	}

	int32 firstTap = 0;
	while (firstTap < tapCount && taps[(uint)firstTap] == 0.0f)
		firstTap++;

	int32 lastTap = tapCount - 1;
	while (lastTap >= firstTap && taps[(uint)lastTap] == 0.0f)
		lastTap--;

	filterOffset = filterOffset - (double)firstTap;
	tapCount = lastTap - firstTap + 1;
	if (tapCount <= 0)
		return false;

	// The rows of the phases: every phase takes the taps that are phaseCount apart, as even a
	// number of them as it needs
	for (uint i = 0; i < _rows.size(); i++)
		_rows[i] = 0;

	int32 greatestCount = 0;
	const float *base = taps.data() + firstTap;
	for (int32 phase = 0; phase < phaseCount; phase++) {
		int32 count = truncateProduct(tapCount - phase + phaseCount - 1, inverse);
		int32 leading = 0;
		int32 firstIndex = phase;
		const float *tap = base + phase;

		while (count > 0) {
			if (*tap != 0.0f)
				break;

			leading++;
			count--;
			firstIndex += phaseCount;
			tap += phaseCount;
		}

		_phaseStart[phase] = leading;

		if (count > 0) {
			tap = base + phaseCount * (count - 1) + firstIndex;
			while (count > 0) {
				if (*tap != 0.0f)
					break;

				count--;
				tap -= phaseCount;
			}
		}

		if (count & 1)
			count++;

		if (count > kRowWords)
			count = kRowWords & ~1;

		_phaseTapCount[phase] = count;
		if (count > greatestCount)
			greatestCount = count;

		tap = base + phase + phaseCount * leading;
		int16 *coefficients = row(phase);
		for (int32 index = 0; index < count; index++) {
			coefficients[index] = (int16)(int32)((double)*tap * 0.5 * 16384.0 + 0.5);
			tap += phaseCount;
		}
	}

	// The row after the last is the first one, a tap earlier
	int16 *lastRow = row(phaseCount);
	const int16 *firstRow = row(0);
	for (int32 index = 0; index < _phaseTapCount[0]; index++)
		lastRow[index] = firstRow[index];

	_phaseTapCount[phaseCount] = _phaseTapCount[0];
	_phaseStart[phaseCount] = _phaseStart[0] - 1;
	_halfLength = greatestCount;
	for (int32 phase = 0; phase < phaseCount; phase++)
		_phaseTapLimit[phase] = MAX(_phaseTapCount[phase], _phaseTapCount[phase + 1]);

	const double filterValue = filterScale * filterOffset;
	_maxFactor = maxFactor;

	// The ratio again as a fraction whose numerator is a multiple of the number of phases, when the
	// numbers allow
	{
		const int32 limit = (int32)(int64)(2147483647.0 / (ratio + 1024.0));
		int32 n = 0;
		int32 d = 1;
		if (approximateRatio(ratio, n, d, limit)) {
			interpolation = ratio;
			decimation = 1.0;
		} else {
			const int32 divisor = greatestCommonDivisor(n, maxFactor);
			const int32 factor = divisor == 0 ? 0 : maxFactor / divisor;
			if (factor != 0 && d <= limit / factor && n <= 0x7FFFFFFF / factor) {
				decimation = (double)(d * factor);
				interpolation = (double)(n * factor);
			}
		}
	}

	_interpolationFactor = interpolation;
	_decimationFactor = decimation;
	_sourceFramesNeeded = (int32)((double)(uint32)(kOutputBlock - 1) * decimation / interpolation + (double)_halfLength + 2.0);
	_factorQuotient = (double)maxFactor / interpolation;

	// Where the conversion starts: the delay of the filter, in frames and in phases
	int32 wholeFrames = (int32)(int64)filterValue;
	const double fraction = filterValue - (double)wholeFrames;
	double initialPhase;
	double initialPhaseFraction;
	if (floor(interpolation) != interpolation) {
		initialPhase = fraction * interpolation;
		initialPhaseFraction = 0.0;
	} else {
		double phase = floor(fraction * interpolation);
		initialPhase = phase;
		const double rest = fraction * interpolation - phase;
		initialPhaseFraction = rest;

		if (rest < 1e-8) {
			initialPhaseFraction = 0.0;
		} else if (rest > 0.99999999) {
			phase = phase + 1.0;
			initialPhaseFraction = 0.0;
			initialPhase = phase;
			if (phase >= interpolation) {
				initialPhase = 0.0;
				wholeFrames = wholeFrames + 1;
			}
		}
	}

	_phaseFraction = initialPhaseFraction;
	_phase = initialPhase;
	if (startOver)
		_phaseOffset = -(wholeFrames - _halfLength + 1);

	return true;
}

// The sound that is at the rate of the output is not touched, and nor is one that plays faster than
// it was made
static bool goesThroughFilter(const RateParameters &parameters) {
	return parameters.step() != 0x10000 && parameters.multiplier <= 0x10000 && parameters.sourceRate16 != 0 && parameters.outputRate16 != 0;
}

static double filterRatio(const RateParameters &parameters) {
	return ((double)parameters.outputRate16 * 0.0000152587890625) / ((double)parameters.sourceRate16 * 0.0000152587890625) /
		((double)(uint32)parameters.multiplier * 0.0000152587890625);
}

// The history of the filter holds the frames as 16 bit numbers; a byte is made one
static inline int16 historySample(int16 value, uint8 bits) {
	if (bits == 8) {
		const uint8 flipped = (uint8)(value ^ 0x80);
		return (int16)(uint16)((flipped << 8) | flipped);
	}

	return value;
}

// The filter is made for rates that are not the ones of the last design, whether the sound goes
// through it or not, and then its phase starts again; the frames that the history holds stay, and a
// stretch that starts over counts them as the lead-in of the filter.
bool FilteredRateConverter::designFor(const RateParameters &parameters, bool startOver) {
	if (parameters.sourceRate16 == 0 || parameters.outputRate16 == 0 || parameters.multiplier <= 0)
		return false;

	// What the filter may take is known from the first sound that goes through it
	if (parameters.multiplier <= 0x10000 && parameters.step() != 0x10000)
		_lengthKnown = true;

	if (_haveDesign && _designFor == parameters)
		return _designed;

	_designFor = parameters;
	_haveDesign = true;
	_designed = designFilter(filterRatio(parameters), startOver);
	return _designed;
}

// A new stretch of sound with its own rates: the filter is made for them, or the stretch is left to
// the interpolation
void FilteredRateConverter::startStretch(const RateParameters &parameters) {
	_parameters = parameters;
	_hasParameters = true;
	_retunePending = false;

	_pending.clear();
	_pendingFirst = 0;
	_blocks.clear();
	_ready.clear();
	_readyFirst = 0;
	_filtered = designFor(parameters, true) && goesThroughFilter(parameters);
}

void FilteredRateConverter::retune(const RateParameters &parameters) {
	if (!_hasParameters)
		return;

	_retuned = parameters;
	_retunePending = true;

	// A stretch that is not filtered has no block of frames that are made already
	if (!_filtered)
		applyRetune();
}

void FilteredRateConverter::applyRetune() {
	const RateParameters parameters = _retuned;
	_retunePending = false;
	_parameters = parameters;
	const bool through = designFor(parameters, false) && goesThroughFilter(parameters);

	if (_filtered && through)
		return;

	Common::Array<int16> rest;
	if (_filtered) {
		// The frames that the filter did not take go on with the interpolation
		const uint first = _pendingFirst * _channels;
		if (first < _pending.size()) {
			rest.resize(_pending.size() - first);
			memcpy(rest.data(), _pending.data() + first, rest.size() * sizeof(int16));
		}

		_pending.clear();
		_pendingFirst = 0;
		_blocks.clear();
		_ready.clear();
		_readyFirst = 0;
		_filtered = false;
		if (!rest.empty())
			_plain.append(rest.data(), (uint32)(rest.size() / _channels), parameters);

		return;
	}

	if (through) {
		// The frames that the interpolation did not use go through the filter
		_plain.takeUnused(rest);
		_filtered = true;
		_pending = rest;
		_pendingFirst = 0;
		_blocks.clear();
		splitBlocks(_blocks, (uint32)(rest.size() / _channels));
		_ready.clear();
		_readyFirst = 0;
		return;
	}

	_plain.retune(parameters);
}

void FilteredRateConverter::append(const int16 *samples, uint32 frames, const RateParameters &parameters) {
	if (frames == 0)
		return;

	if (!_hasParameters) {
		startStretch(parameters);
	} else if (!_later.empty()) {
		// The stretches go on in the order they were appended
		if (!(_later.back().parameters == parameters)) {
			_later.push_back(LaterStretch());
			_later.back().parameters = parameters;
		}

		Common::Array<int16> &queued = _later.back().samples;
		const uint first = queued.size();
		queued.resize(first + frames * _channels);
		memcpy(queued.data() + first, samples, frames * _channels * sizeof(int16));
		splitBlocks(_later.back().blocks, frames);
		return;
	} else if (!(parameters == (_retunePending ? _retuned : _parameters))) {
		// A stretch with other rates plays after what the one before it still has to give; what the
		// filter held of the sound of the one before goes when the new stretch starts a filter of
		// its own
		if (pendingFrames() != 0) {
			_later.push_back(LaterStretch());
			_later.back().parameters = parameters;
			_later.back().samples.resize(frames * _channels);
			memcpy(_later.back().samples.data(), samples, frames * _channels * sizeof(int16));
			splitBlocks(_later.back().blocks, frames);
			return;
		}

		startStretch(parameters);
	}

	feed(samples, frames);
}

// A piece comes to the filter in blocks of 256 frames, the last one with what is left: every sound
// goes through a stage that takes no more
void FilteredRateConverter::splitBlocks(Common::Array<uint32> &blocks, uint32 frames) {
	for (uint32 left = frames; left > 0; left -= MIN<uint32>(left, kSourceBlock))
		blocks.push_back(MIN<uint32>(left, kSourceBlock));
}

void FilteredRateConverter::feed(const int16 *samples, uint32 frames) {
	if (!_filtered) {
		_plain.append(samples, frames, _parameters);
		return;
	}

	if (_pendingFirst) {
		_pending.erase(_pending.begin(), _pending.begin() + (uint)(_pendingFirst * _channels));
		_pendingFirst = 0;
	}

	const uint first = _pending.size();
	_pending.resize(first + frames * _channels);
	memcpy(_pending.data() + first, samples, frames * _channels * sizeof(int16));
	splitBlocks(_blocks, frames);
}

// The stretch in progress has given all it had: the next one takes its place; false when there is
// none
bool FilteredRateConverter::startNextStretch() {
	if (_later.empty())
		return false;

	LaterStretch next = _later[0];
	_later.remove_at(0);
	startStretch(next.parameters);

	// The pieces that came for the stretch keep their blocks
	if (_filtered) {
		feed(next.samples.data(), (uint32)(next.samples.size() / _channels));
		_blocks = next.blocks;
	} else {
		uint32 done = 0;
		for (uint i = 0; i < next.blocks.size(); i++) {
			feed(next.samples.data() + done * _channels, next.blocks[i]);
			done += next.blocks[i];
		}
	}

	return true;
}

// Run the filter over source frames that are taken from the frames that wait: as many output frames
// as it can make (at most a block) go to the frames that are ready
void FilteredRateConverter::runKernel(uint32 sourceFrames) {
	const int32 halfLength = _halfLength;
	const int32 kept = _phaseOffset;
	const int32 total = kept + (int32)sourceFrames;
	int16 *history[2] = {_history[0].data() + halfLength, _history[1].data() + halfLength};

	for (uint32 frame = 0; frame < sourceFrames; frame++) {
		for (uint c = 0; c < _channels; c++)
			history[c][kept + (int32)frame] = historySample(_pending[(_pendingFirst + frame) * _channels + c], _bits);
	}

	double phase = _phase;
	int32 position = halfLength - 1;
	uint32 produced = 0;
	int16 level[2];

	const uint first = _ready.size();
	_ready.resize(first + kOutputBlock * _channels);

	if (position < total) {
		while (produced < (uint32)kOutputBlock) {
			const double scaledPhase = (_phaseFraction + phase) * _factorQuotient;
			const int32 phaseIndex = (int32)scaledPhase;
			const int32 blend = (int32)((scaledPhase - (double)phaseIndex) * 16384.0 + 0.5);
			const int16 *coefficients = row(phaseIndex);
			uint32 sums[2] = {0, 0};

			if ((int16)blend > 1638) {
				if ((int16)blend < 14746) {
					// between two rows: the sums of both, and the part of the difference that the
					// position is along
					const int16 *nextCoefficients = row(phaseIndex + 1);
					const int32 tapLimit = _phaseTapLimit[phaseIndex];
					const int32 firstStart = _phaseStart[phaseIndex];
					const int32 nextStart = _phaseStart[phaseIndex + 1];
					uint32 firstSums[2] = {0, 0};
					uint32 nextSums[2] = {0, 0};

					if (tapLimit > 0) {
						const int32 tapCount = 2 * ((tapLimit + 1) >> 1);
						for (int32 tap = 0; tap < tapCount; tap++) {
							for (uint c = 0; c < _channels; c++) {
								firstSums[c] += (uint32)((int32)coefficients[tap] * (int32)history[c][position - firstStart - tap]);
								nextSums[c] += (uint32)((int32)nextCoefficients[tap] * (int32)history[c][position - nextStart - tap]);
							}
						}
					}

					for (uint c = 0; c < _channels; c++) {
						const int32 delta = (int16)((int32)(nextSums[c] - firstSums[c] + 0x2000u) >> 14);
						sums[c] = (uint32)((int32)(int16)blend * delta) + firstSums[c];
					}
				} else {
					const int16 *nextCoefficients = row(phaseIndex + 1);
					const int32 nextStart = _phaseStart[phaseIndex + 1];
					const int32 nextTapCount = _phaseTapCount[phaseIndex + 1];

					if (nextTapCount > 0) {
						const int32 tapCount = 2 * ((nextTapCount + 1) >> 1);
						for (int32 tap = 0; tap < tapCount; tap++) {
							for (uint c = 0; c < _channels; c++)
								sums[c] += (uint32)((int32)nextCoefficients[tap] * (int32)history[c][position - nextStart - tap]);
						}
					}
				}
			} else {
				const int32 firstStart = _phaseStart[phaseIndex];
				const int32 firstTapCount = _phaseTapCount[phaseIndex];

				if (firstTapCount > 0) {
					const int32 tapCount = 2 * ((firstTapCount + 1) >> 1);
					for (int32 tap = 0; tap < tapCount; tap++) {
						for (uint c = 0; c < _channels; c++)
							sums[c] += (uint32)((int32)coefficients[tap] * (int32)history[c][position - firstStart - tap]);
					}
				}
			}

			for (uint c = 0; c < _channels; c++) {
				const int32 value = (int32)(sums[c] + 4096u) >> 13;
				if (_bits == 8) {
					if (value > 0x7FFF)
						level[c] = 0xFF;
					else if (value < -32768)
						level[c] = 0;
					else
						level[c] = (int16)((value + 0x8000) >> 8);
				} else {
					level[c] = (int16)CLIP<int32>(value, -32768, 32767);
				}

				_ready[first + produced * _channels + c] = level[c];
			}

			phase = phase + _decimationFactor;
			produced++;

			while (phase >= _interpolationFactor) {
				phase = phase - _interpolationFactor;
				position++;
			}

			if (position >= total)
				break;
		}
	}

	_ready.resize(first + produced * _channels);
	_phase = phase;

	// What the position has passed is not needed again: the rest is moved to the start of the
	// history
	const int32 consumed = position - halfLength + 1;
	_phaseOffset = total - consumed;
	if (_phaseOffset > 0) {
		for (int32 frame = 0; frame < _phaseOffset; frame++) {
			for (uint c = 0; c < _channels; c++)
				history[c][frame] = history[c][consumed + frame];
		}
	}

	_pendingFirst += sourceFrames;
}

// Give the filter the next frames that wait; false when there are none
bool FilteredRateConverter::convertMore() {
	int32 waiting = (int32)(_pending.size() / _channels - _pendingFirst);
	if (waiting <= 0)
		return false;

	if (!_blocks.empty() && (int32)_blocks[0] < waiting)
		waiting = (int32)_blocks[0];

	int32 sourceFrames = waiting;
	if (_sourceFramesNeeded - _phaseOffset < sourceFrames)
		sourceFrames = _sourceFramesNeeded - _phaseOffset;

	if (_phaseOffset + sourceFrames > kHistoryFrames)
		sourceFrames = kHistoryFrames - _phaseOffset;

	if (sourceFrames <= 0)
		return false;

	runKernel((uint32)sourceFrames);
	if (!_blocks.empty()) {
		_blocks[0] -= (uint32)sourceFrames;
		if (_blocks[0] == 0)
			_blocks.remove_at(0);
	}

	return true;
}

uint32 FilteredRateConverter::generate(int16 *out, uint32 frames) {
	uint32 made = 0;
	for (;;) {
		made += generateStretch(out + made * _channels, frames - made);
		if (made >= frames || !startNextStretch())
			break;
	}

	return made;
}

uint32 FilteredRateConverter::generateStretch(int16 *out, uint32 frames) {
	if (!_filtered)
		return _plain.generate(out, frames);

	uint32 made = 0;
	while (made < frames) {
		uint32 ready = (uint32)(_ready.size() / _channels - _readyFirst);
		if (ready == 0) {
			_ready.clear();
			_readyFirst = 0;
			if (_retunePending) {
				applyRetune();
				if (!_filtered)
					return made + _plain.generate(out + made * _channels, frames - made);
			}

			if (!convertMore())
				break;

			ready = (uint32)(_ready.size() / _channels);
			if (ready == 0)
				continue;
		}

		const uint32 take = MIN(ready, frames - made);
		memcpy(out + made * _channels, _ready.data() + _readyFirst * _channels, take * _channels * sizeof(int16));
		_readyFirst += take;
		made += take;
	}

	return made;
}

} // End of namespace QuickTimeModern
