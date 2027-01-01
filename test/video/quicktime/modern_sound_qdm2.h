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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/endian.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_rows.h"
#include "test/video/quicktime/modern_sound_support.h"
#include "video/quicktime/modern/sound_qdm2.h"

// The decoder of QDesign Music 2. The streams of the reference folder were made by the encoder of the
// original QuickTime and decoded by its decoder (or are the packets of movies); what is compared is the
// MD5 of the 16 bit samples, little endian, that every packet gives, one block after the other.
//
// QUICKTIME_QDM2_REFS names the folder with movies.tsv and its movies (see modern_sound_rows.h), and with index.tsv
// (stream, MD5, bytes) and the streams in its folder streams: 10 little endian words (the seven numbers of the
// stream, 0, the number of packets, 0) and the packets.

namespace QuickTimeModernSoundQdm2Test {

typedef Common::Array<byte> Bytes;

// The samples that a stream of the folder gives, and the number of packets
inline bool decodeStream(const Bytes &file, Common::Array<int16> &samples) {
	using namespace QuickTimeModern;
	if (file.size() < 40)
		return false;

	Qdm2Parameters parameters;
	parameters.version = (int)READ_LE_UINT32(file.data());
	parameters.channels = (int)READ_LE_UINT32(file.data() + 4);
	parameters.sampleRate = (int)READ_LE_UINT32(file.data() + 8);
	parameters.bitRate = (int)READ_LE_UINT32(file.data() + 12);
	parameters.samplesPerFrame = (int)READ_LE_UINT32(file.data() + 16);
	parameters.samplesPerBlock = (int)READ_LE_UINT32(file.data() + 20);
	parameters.packetSize = (int)READ_LE_UINT32(file.data() + 24);
	const uint count = READ_LE_UINT32(file.data() + 32);

	Qdm2Codec codec;
	if (!codec.configure(parameters))
		return false;

	// The zeros that a damaged packet reads past the end of the last one
	Bytes padded(file);
	padded.resize(file.size() + Qdm2Codec::kPadding);

	for (uint packet = 0; packet < count; packet++) {
		const uint at = 40 + packet * codec.packetBytes();
		if (at + codec.packetBytes() > file.size())
			break;

		const uint first = samples.size();
		samples.resize(first + codec.framesPerPacket() * (uint)parameters.channels);
		codec.decodePacket(padded.data() + at, samples.data() + first);
	}

	return true;
}

} // End of namespace QuickTimeModernSoundQdm2Test

class QuickTimeModernSoundQdm2TestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_packet_of_a_stream_has_the_frames_and_bytes_of_its_rate_and_bit_rate() {
		QuickTimeModern::Qdm2Parameters parameters;
		parameters.channels = 2;
		parameters.sampleRate = 44100;
		parameters.bitRate = 96000;
		uint32 frames = 0;
		uint32 bytes = 0;
		TS_ASSERT(QuickTimeModern::qdm2PacketSize(parameters, frames, bytes));
		TS_ASSERT_EQUALS(frames, 4096u);
		TS_ASSERT_EQUALS(bytes, 1114u);

		parameters.sampleRate = 22050;
		parameters.bitRate = 24000;
		TS_ASSERT(QuickTimeModern::qdm2PacketSize(parameters, frames, bytes));
		TS_ASSERT_EQUALS(frames, 2048u);

		parameters.sampleRate = 11025;
		TS_ASSERT(QuickTimeModern::qdm2PacketSize(parameters, frames, bytes));
		TS_ASSERT_EQUALS(frames, 1024u);

		parameters.channels = 3;
		TS_ASSERT(!QuickTimeModern::qdm2PacketSize(parameters, frames, bytes));
	}

	void test_the_extension_of_a_description_gives_the_numbers_of_the_stream() {
		const byte extension[] = {
			0, 0, 0, 12, 'f', 'r', 'm', 'a', 'Q', 'D', 'M', '2',
			0, 0, 0, 36, 'Q', 'D', 'C', 'A', 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0xAC, 0x44, 0, 1, 0x77, 0, 0, 0, 0x10, 0, 0, 0, 1, 0, 0, 0, 4, 0x5A,
			0, 0, 0, 8, 0, 0, 0, 0};
		QuickTimeModern::Qdm2Parameters parameters;
		TS_ASSERT(QuickTimeModern::qdm2ParametersFromExtension(extension, sizeof(extension), parameters));
		TS_ASSERT_EQUALS(parameters.channels, 2);
		TS_ASSERT_EQUALS(parameters.sampleRate, 44100);
		TS_ASSERT_EQUALS(parameters.bitRate, 96000);
		TS_ASSERT_EQUALS(parameters.packetSize, 1114);

		// Another format in the first atom is not a stream of this decoder
		byte other[sizeof(extension)];
		memcpy(other, extension, sizeof(extension));
		other[11] = '3';
		TS_ASSERT(!QuickTimeModern::qdm2ParametersFromExtension(other, sizeof(other), parameters));
	}

	void test_the_sound_of_the_movies_with_qdesign_music_2_is_the_one_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_QDM2_REFS");
		if (folder.empty())
			return;

		Common::Array<Common::String> failures;
		const uint compared = QuickTimeModernSoundRows::compareMovies(folder, failures);
		for (uint i = 0; i < failures.size(); i++)
			TS_FAIL(failures[i].c_str());

		TS_WARN(Common::String::format("%u movies compared", compared).c_str());
	}

	void test_the_streams_of_the_reference_folder_decode_like_the_original() {
		using namespace QuickTimeModernSoundQdm2Test;
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_QDM2_REFS");
		if (folder.empty())
			return;

		Bytes index;
		if (!QuickTimeAtomsFiles::readWholeFile(folder + "/index.tsv", index))
			return;

		const Common::String text((const char *)index.data(), index.size());
		Common::String line;
		uint compared = 0;
		for (uint i = 0; i <= text.size(); i++) {
			if (i < text.size() && text[i] != '\n') {
				line += text[i];
				continue;
			}

			if (line.empty() || line[0] == '#') {
				line.clear();
				continue;
			}

			const uint firstTab = line.find('\t');
			const uint secondTab = line.find('\t', firstTab + 1);
			const Common::String name(line.c_str(), firstTab);
			const Common::String md5(line.c_str() + firstTab + 1, secondTab - firstTab - 1);
			line.clear();

			Bytes stream;
			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/streams/" + name + ".bin", stream))
				continue;

			compared++;
			Common::Array<int16> samples;
			if (!decodeStream(stream, samples))
				TS_FAIL((name + " cannot be decoded").c_str());
			else if (QuickTimeModernSoundTest::md5OfSamples(samples.data(), samples.size()) != md5)
				TS_FAIL((name + " does not decode like the original").c_str());
		}

		TS_WARN(Common::String::format("%u streams compared", compared).c_str());
	}
};
