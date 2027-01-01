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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_DEVICE_SOURCE_H
#define VIDEO_QUICKTIME_MODERN_DLS_DEVICE_SOURCE_H

#include "video/quicktime/modern/audio_unit.h"
#include "video/quicktime/modern/dls_device.h"

namespace QuickTimeModern {

/**
 * A music device as a source of the audio graph. Output 0 is the send to the reverb and output 1
 * the dry sound; the device makes its voices once for a block and gives each output its samples.
 */
class DLSDeviceSource : public AudioSource {
public:
	/**
	 * @param device  A device without effects of its own; it must outlive the
	 * source.
	 */
	explicit DLSDeviceSource(DLSMusicDevice *device) : _device(device) {}

	int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) override;
	void setSampleRate(double rate) override;

private:
	DLSMusicDevice *_device;
};

} // End of namespace QuickTimeModern

#endif
