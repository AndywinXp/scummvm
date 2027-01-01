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


#ifndef TEST_VIDEO_QUICKTIME_MODERN_SOUND_SCRIPT_PLAYER_H
#define TEST_VIDEO_QUICKTIME_MODERN_SOUND_SCRIPT_PLAYER_H

// What a movie plays when a host makes a script of calls on it, against what the original played for the
// same calls, in the stretches that the movie played one after the other.
//
// A script is a list of calls separated by ';': a:<0|1> active, r:<hex> rate, t:<ticks> time, P:<hex> prepare
// at the time of the movie, w:<ms> tasks every 5 ms for that long. A row of a table scripts.tsv is: the
// movie, the release (300, 412 or 502), a label, the script, the ticks that the library is run later than
// the times of the script (the original starts a play a tick or two after the time that a script sets), and
// one field for every stretch of sound that the original played: the first 32 frames of the part that is
// compared in hexadecimal, the MD5 of that part and its frames, or `differs` for a stretch that the library
// plays another way. A stretch ends where the sound is silent for 8000 frames or more, and the silences of
// 64 frames or more inside it are taken out, because the original's sound hardware runs dry now and then.
// The movie is a name in the folder of the table (its movies folder), or @MOVIES/<path> in the corpus
// of QUICKTIME_TEST_MOVIES, or @REAL/<name> in the folder of QUICKTIME_REAL_MOVIES.

#include "audio/mixer.h"
#include "audio/mixer_intern.h"
#include "common/array.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_sound_rows.h"
#include "test/video/quicktime/modern_sound_support.h"

namespace QuickTimeModernSoundScripts {

typedef Common::Array<byte> Bytes;

struct Row {
	Common::String movie;
	uint release;
	Common::String label;
	Common::String script;
	int shift;
	Common::Array<Common::String> stretches;

	Row() : release(0), shift(0) {}
};

inline int number(const Common::String &text, int base = 10) {
	int sign = 1;
	uint i = 0;
	if (i < text.size() && text[i] == '-') {
		sign = -1;
		i++;
	}

	int64 value = 0;
	for (; i < text.size(); i++) {
		const char c = text[i];
		int digit = -1;
		if (c >= '0' && c <= '9')
			digit = c - '0';
		else if (c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F')
			digit = c - 'A' + 10;

		if (digit < 0 || digit >= base)
			break;

		value = value * base + digit;
	}

	return (int)(sign * value);
}

// The script with the number of every set time moved by some ticks
inline Common::String shifted(const Common::String &script, int shift) {
	Common::Array<Common::String> ops;
	QuickTimeModernSoundRows::split(script, ';', ops);
	Common::String out;
	for (uint i = 0; i < ops.size(); i++) {
		if (i)
			out += ';';

		if (ops[i].size() > 2 && ops[i][0] == 't')
			out += Common::String::format("t:%d", number(Common::String(ops[i].c_str() + 2)) + shift);
		else
			out += ops[i];
	}

	return out;
}

// The calls of a script on a movie, with the sound taken from a mixer as a device does, in blocks of
// 1024 frames; what the device took is kept for both sides
class Player {
public:
	Player(QuickTime::Version version, uint32 rate) : rig(version), movie(nullptr), _rate(rate), _mixer(rate, true, 1024), _nextBlockAt(0),
			_deviceFrames(0), _carry(0) {
		_mixer.setReady(true);
	}

	~Player() {
		_mixer.stopHandle(_handle);
	}

	bool open(const Bytes &file) {
		movie = rig.openFile(file);
		Audio::AudioStream *stream = movie ? movie->audioStream() : nullptr;
		if (!stream)
			return false;

		for (uint i = 0; i < movie->trackCount(); i++) {
			if (movie->track(i)->mediaType() == MKTAG('v', 'i', 'd', 'e'))
				movie->track(i)->setEnabled(false);
		}

		_mixer.playStream(Audio::Mixer::kPlainSoundType, &_handle, stream, -1, Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, false, false);
		return true;
	}

	void play(const Common::String &script) {
		Common::Array<Common::String> ops;
		QuickTimeModernSoundRows::split(script, ';', ops);
		for (uint i = 0; i < ops.size(); i++)
			call(ops[i]);
	}

	QuickTimeModernMovieTest::Rig rig;
	QuickTimeModern::ModernMovie *movie;
	Common::Array<int16> heard; // frames of both sides, one after the other

private:
	void call(const Common::String &op) {
		if (op.size() < 2)
			return;

		const Common::String arg(op.c_str() + 2);
		switch (op[0]) {
		case 'a':
			movie->setActive(number(arg) != 0);
			break;
		case 'r':
			movie->setRate((QuickTime::Fixed)number(arg, 16));
			break;
		case 't':
			movie->setCurrentTime(number(arg));
			break;
		case 'P':
			movie->preroll(movie->getCurrentTime(), (QuickTime::Fixed)number(arg, 16));
			break;
		case 'w':
			run((uint)number(arg));
			break;
		default:
			break;
		}
	}

	void run(uint ms) {
		const uint block = 1024;
		for (uint done = 0; done < ms; done += 5) {
			rig.runtime().taskMovie(movie);

			_carry += _rate * 5.0 / 1000.0;
			const uint frames = (uint)_carry;
			_carry -= frames;
			_deviceFrames += frames;
			while (_nextBlockAt <= _deviceFrames) {
				Common::Array<int16> pcm;
				pcm.resize(block * 2);
				_mixer.mixCallback((byte *)pcm.data(), block * 4);
				for (uint i = 0; i < pcm.size(); i++)
					heard.push_back(pcm[i]);

				_nextBlockAt += block;
			}

			rig.clock.advance(5);
		}
	}

	uint32 _rate;
	Audio::MixerImpl _mixer;
	Audio::SoundHandle _handle;
	uint64 _nextBlockAt;
	uint64 _deviceFrames;
	double _carry;
};

// The stretches of sound of a run: where the sound is silent for 8000 frames or more it ends, and the
// silences inside a stretch are taken out
inline void stretchesOf(const Common::Array<int16> &heard, Common::Array<Common::Array<int16> > &stretches) {
	const uint frames = heard.size() / 2;
	uint i = 0;
	while (i < frames) {
		if (heard[2 * i] == 0 && heard[2 * i + 1] == 0) {
			i++;
			continue;
		}

		uint end = i;
		uint last = i;
		while (end < frames && end - last < 8000) {
			if (heard[2 * end] != 0 || heard[2 * end + 1] != 0)
				last = end;

			end++;
		}

		Common::Array<int16> stretch;
		for (uint k = i; k <= last; k++) {
			stretch.push_back(heard[2 * k]);
			stretch.push_back(heard[2 * k + 1]);
		}

		stretches.push_back(QuickTimeModernSoundRows::squeeze(stretch));
		i = last + 1;
	}
}

// Whether a stretch is the one of a field of a row: the part that the field names is in it and has the MD5
inline bool isTheStretch(const Common::Array<int16> &stretch, const Common::String &field) {
	Common::Array<Common::String> f;
	QuickTimeModernSoundRows::split(field, ':', f);
	if (f.size() != 3)
		return false;

	const uint frames = (uint)atoi(f[2].c_str());
	const int origin = QuickTimeModernSoundRows::findWindow(stretch, QuickTimeModernSoundRows::anchorOf(f[0]));
	if (origin < 0 || stretch.size() < 2 * ((uint)origin + frames))
		return false;

	return QuickTimeModernSoundRows::md5Of(Common::Array<int16>(stretch.data() + 2 * origin, 2 * frames)) == f[1];
}

inline Common::String movieFile(const Common::String &folder, const Common::String &spec, Bytes &bytes) {
	Common::String path;
	if (spec.hasPrefix("@MOVIES/"))
		path = QuickTimeAtomsFiles::corpusFolder() + "/" + Common::String(spec.c_str() + 8);
	else if (spec.hasPrefix("@REAL/"))
		path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REAL_MOVIES") + "/" + Common::String(spec.c_str() + 6);
	else
		path = folder + "/movies/" + spec;

	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		bytes.clear();

	return path;
}

// Play every row of the table of a folder and compare the stretches with it; what differs is added to the
// failures
//
// @return how many rows were played
inline uint compareScripts(const Common::String &folder, Common::Array<Common::String> &failures) {
	Bytes table;
	if (folder.empty() || !QuickTimeAtomsFiles::readWholeFile(folder + "/scripts.tsv", table))
		return 0;

	Common::Array<Common::String> lines;
	QuickTimeModernSoundRows::split(Common::String((const char *)table.data(), table.size()), '\n', lines);
	uint played = 0;
	for (uint l = 0; l < lines.size(); l++) {
		if (lines[l].empty() || lines[l][0] == '#')
			continue;

		Common::Array<Common::String> f;
		QuickTimeModernSoundRows::split(lines[l], '\t', f);
		if (f.size() < 5)
			continue;

		Row row;
		row.movie = f[0];
		row.release = (uint)atoi(f[1].c_str());
		row.label = f[2];
		row.script = f[3];
		row.shift = atoi(f[4].c_str());
		for (uint k = 5; k < f.size(); k++)
			row.stretches.push_back(f[k]);

		Bytes file;
		movieFile(folder, row.movie, file);
		if (file.empty())
			continue;

		played++;
		const QuickTime::Version version = QuickTimeModernSoundRows::versionOf(row.release);
		Player player(version, row.release == 300 ? 22050 : 44100);
		const Common::String name = Common::String::format("%u: %s %s", row.release, row.movie.c_str(), row.label.c_str());
		if (!player.open(file)) {
			failures.push_back(name + " does not open");
			continue;
		}

		player.play(shifted(row.script, row.shift));
		Common::Array<Common::Array<int16> > stretches;
		stretchesOf(player.heard, stretches);
		if (stretches.size() != row.stretches.size()) {
			failures.push_back(name + Common::String::format(" plays %u stretches, the original %u", stretches.size(), row.stretches.size()));
			continue;
		}

		for (uint s = 0; s < stretches.size(); s++) {
			const bool differs = row.stretches[s] == "differs";
			const bool same = !differs && isTheStretch(stretches[s], row.stretches[s]);
			if (!differs && !same)
				failures.push_back(name + Common::String::format(": stretch %u is not the one of the original", s));
		}
	}

	return played;
}

} // End of namespace QuickTimeModernSoundScripts

#endif
