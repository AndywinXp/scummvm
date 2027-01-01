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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_MIXER_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_MIXER_H

#include "video/quicktime/modern/audio_unit.h"

namespace QuickTimeModern {

/**
 * Adds the stereo blocks of its inputs. It has 64 inputs and no gain: the per-input
 * parameters it keeps are never read when it mixes.
 */
class AudioMixer : public AudioEffectUnit {
public:
	enum {
		kInputs = 64
	};

	AudioMixer();

	int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) override;

protected:
	// The mixer pulls its inputs itself, so it has nothing to convert
	int32 convertInput(const float *input, float *output, uint32 frames, uint32 channels) override;

private:
	void setInputParameters(int32 count);

	/** Pull one input and add its block to the mix. */
	void accumulateInput(uint32 input, float *mix, const AudioTimeStamp &stamp, uint32 frames);

	int32 _inputCount;
};

} // End of namespace QuickTimeModern

#endif
