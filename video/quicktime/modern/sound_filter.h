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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_FILTER_H
#define VIDEO_QUICKTIME_MODERN_SOUND_FILTER_H

#include "common/array.h"

#include "video/quicktime/modern/sound_rate.h"

namespace QuickTimeModern {

/**
 * The polyphase filter that brings a sound to the rate of the output in 4.1.2
 * and 5.02: a windowed sinc low pass that is cut at half the lower of the two
 * rates, built for the ratio of the rates as a set of rows of coefficients, one
 * for every phase of the ratio (at most 24; a ratio that is not a fraction of
 * small numbers is approximated). Every output frame is the sum of the frames
 * around the position, weighted by the row of its phase, and between two rows
 * where the phase falls between them.
 *
 * The design is the one of the original, down to the doubles it computes with.
 * The filter has 60 taps, the length that the original uses for a processor it
 * does not know. It has a delay of about half its length: the first frames
 * come out as the filter fills, and the last ones stay in it until more sound
 * is appended. A stretch with the rates of the output as they are, or one whose
 * factor is above 1.0, is not filtered: it is copied or interpolated like the
 * sound of 3.0. A stretch with rates of its own waits until the one before it
 * has been converted. The history of the filter is never cleared, and the frames
 * that the stretch before it left there stand in front of its first frames, so
 * that a filter that starts over reads them (zeros before the first sound). The
 * filter is designed for every change of rates, filtered or not, and the frames
 * of lead-in that it asks for are counted from that design.
 *
 * The sound comes to the filter in blocks of 256 frames, the last one of a piece
 * with what is left, as the effect stage of the original hands it over. A call of
 * the filter ends at the end of a block, where the frame after its last one has
 * not come yet: the last pair of phases of a filter with many phases reads that
 * frame, and gets what the history held.
 */
class FilteredRateConverter : public RateConverter {
public:
	/**
	 * @param filterLength  The length setting of the filter: 30, 40, 50, 60 or 80 taps.
	 */
	explicit FilteredRateConverter(int filterLength = 60);

	void setFormat(uint8 bits, uint16 channels) override;
	void reset() override;

	/**
	 * Drop the frames that are held and the stretch in progress. The history, the phase, the design
	 * and the interpolation state stay as they are: the sound that comes next starts from them.
	 */
	void flush() override;
	void append(const int16 *samples, uint32 frames, const RateParameters &parameters) override;
	uint32 generate(int16 *out, uint32 frames) override;
	uint32 pendingFrames() const override;

	/**
	 * The stretch in progress goes on with other rates from the next block of the filter: the
	 * filter is made for the new ratio and starts its phase again, the frames that it holds stay. A
	 * stretch that stops being filtered (or starts to be) hands the frames that were not used up to
	 * the other conversion.
	 */
	void retune(const RateParameters &parameters) override;

	/** The number of phases that the filter of the stretch in progress has. */
	int phaseCount() const { return _maxFactor; }

	/**
	 * The frames of filter support before a frame, for the stretch in progress.
	 */
	int filterHalfLength() const { return _halfLength; }

private:
	enum {
		kRowWords = 208,
		kPhaseRows = 25,
		kHistoryFrames = 10632,
		kHistoryLead = 208,
		kOutputBlock = 1024,
		kSourceBlock = 256
	};

	/**
	 * A stretch with rates of its own that was appended while an earlier one
	 * was still being converted.
	 */
	struct LaterStretch {
		RateParameters parameters;
		Common::Array<int16> samples;  // The frames, interleaved.
		Common::Array<uint32> blocks;  // The frames in each block that the samples came in.
	};

	int _filterLength;
	bool _lengthKnown;                 // The filter was reserved once: designs before that are made with the shortest settings.
	uint8 _bits;
	uint16 _channels;
	RateParameters _parameters;
	bool _hasParameters;
	bool _retunePending;               // Other rates for the stretch in progress wait for the next block.
	RateParameters _retuned;
	bool _filtered;                    // The stretch in progress goes through the filter.
	RateParameters _designFor;
	bool _haveDesign;
	bool _designed;                    // That design gave a filter.
	LinearRateConverter _plain;        // For a stretch that is not filtered.
	Common::Array<LaterStretch> _later;  // The stretches behind the one in progress, which start when it has run out.

	Common::Array<int16> _pending;     // Source frames that were appended, interleaved; the first ones may be taken already.
	uint32 _pendingFirst;              // The first frame of `_pending` that the filter did not take.
	Common::Array<uint32> _blocks;     // The frames of `_pending` that wait in each block, the first block from `_pendingFirst` on.
	Common::Array<int16> _ready;       // Frames that the filter made, interleaved; the first ones may be handed out already.
	uint32 _readyFirst;

	// the filter
	int32 _maxFactor;
	int32 _halfLength;
	int32 _sourceFramesNeeded;
	int32 _phaseStart[kPhaseRows];
	int32 _phaseTapCount[kPhaseRows];
	int32 _phaseTapLimit[kPhaseRows];
	Common::Array<int16> _rows;        // kPhaseRows rows of kRowWords coefficients.
	double _interpolationFactor;
	double _decimationFactor;
	double _factorQuotient;

	// where the conversion is
	double _phase;
	double _phaseFraction;
	int32 _phaseOffset;                // The frames that the history keeps between two calls.
	Common::Array<int16> _history[2];

	void startStretch(const RateParameters &parameters);
	void applyRetune();
	void feed(const int16 *samples, uint32 frames);
	static void splitBlocks(Common::Array<uint32> &blocks, uint32 frames);
	bool startNextStretch();
	uint32 generateStretch(int16 *out, uint32 frames);
	bool designFor(const RateParameters &parameters, bool startOver);
	bool designFilter(double ratio, bool startOver);
	void runKernel(uint32 sourceFrames);
	bool convertMore();
	int16 *row(int32 phase) { return _rows.data() + phase * kRowWords; }
};

} // End of namespace QuickTimeModern

#endif
