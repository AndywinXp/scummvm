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

namespace ZeroComico {

const PlainGameDescriptor zeroComicoGames[] = {
	{ "zerocomico", "Zero Comico" },
	{ 0, 0 }
};

const ADGameDescription gameDescriptions[] = {
	{
		"zerocomico",
		nullptr,
		AD_ENTRY2s("Zero Comico.exe", "298d0c2111428606dddd61bf7c93cf99", 1658880,
		           "Interface.isc",   "0898f3b4779cc1f1d4c40949f00b20d1", 2655),
		Common::IT_ITA,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO1(GUIO_NOMIDI)
	},

	AD_TABLE_END_MARKER
};

} // End of namespace ZeroComico
