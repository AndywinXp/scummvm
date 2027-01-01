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

#include "video/quicktime/modern/dls_device_source.h"

#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

int32 DLSDeviceSource::render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) {
	if (!data || !_device->isInitialized())
		return kAudioUnitParamErr;

	if (data->frames > (uint32)DLSVoiceManager::kMaxRenderFrames)
		return kAudioUnitTooManyFrames;

	const float *block = _device->render(dlsTruncate(stamp.sampleTime), (int32)data->frames, (uint16)bus);

	if (!block)
		return kAudioUnitInvalidElement;

	// A caller without a block of its own is given the one of the device
	if (data->data) {
		for (uint32 i = 0; i < 2 * data->frames; i++)
			data->data[i] = block[i];
	} else {
		data->data = const_cast<float *>(block);
	}

	return kAudioUnitOk;
}

void DLSDeviceSource::setSampleRate(double rate) {
	_device->setSampleRate((float)rate);
}

} // End of namespace QuickTimeModern
