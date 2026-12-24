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

namespace Gk3 {

const PlainGameDescriptor gk3Games[] = {
	{ "gk3", "Gabriel Knight 3: Blood of the Sacred, Blood of the Damned" },
	{ 0, 0 }
};

const ADGameDescription gameDescriptions[] = {
	// English (disc and Steam)
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "cd9e8445020268e46376a805d2e4e1d8", 3231795,
				   "Data/core.brn", "355f5c6f7bad05e9281c64139e097fe6", 20371088),
		Common::EN_ANY,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// English (executable of 3,227,699 bytes)
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "b23198e09699e3163e641b17f4865698", 3227699,
				   "Data/core.brn", "355f5c6f7bad05e9281c64139e097fe6", 20371088),
		Common::EN_ANY,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// French
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "4217e9085d87541d8b6717d7c9ccc65c", 3231795,
				   "Data/core.brn", "4381b2ef1d5069086f476fa397ad4849", 10456320),
		Common::FR_FRA,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// German
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "4217e9085d87541d8b6717d7c9ccc65c", 3231795,
				   "Data/core.brn", "3df52e55b11673361a45a2af4408a416", 10531848),
		Common::DE_DEU,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Italian
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "4217e9085d87541d8b6717d7c9ccc65c", 3231795,
				   "Data/core.brn", "33e111bfa5793a231d6248a99a33997d", 10512448),
		Common::IT_ITA,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Spanish
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "4217e9085d87541d8b6717d7c9ccc65c", 3231795,
				   "Data/core.brn", "e6cd4a495a0aad98fe61e9233ef2d30a", 10468712),
		Common::ES_ESP,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Brazilian Portuguese
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "171d14084036d7008e9ada1a7602072f", 3215411,
				   "Data/core.brn", "4b90427d5b3c1fae4378f53bb2cfd0b1", 19616760),
		Common::PT_BRA,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Polish
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3PL.exe", "b23198e09699e3163e641b17f4865698", 3227699,
				   "Data/core.brn", "355f5c6f7bad05e9281c64139e097fe6", 20371088),
		Common::PL_POL,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Simplified Chinese
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "8be581a85a349bc6837c8d2c01c57063", 3194931,
				   "Data/core.brn", "355f5c6f7bad05e9281c64139e097fe6", 20371088),
		Common::ZH_CHN,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// Korean
	{
		"gk3",
		nullptr,
		AD_ENTRY2s("GK3.exe", "7db2caff3078cd724bc759064af23f7a", 3239987,
				   "Data/core.brn", "ca082ef34af4cc94ff7f8fcb4294984e", 19549720),
		Common::KO_KOR,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},

	// English demo
	{
		"gk3",
		"Demo",
		AD_ENTRY2s("Gk3demo.exe", "bea24a8c5133f70e80f6e0d3b79d6e2f", 2719795,
				   "Gk3demo.brn", "4704579ab651d0916bb1525c949f54a5", 58388256),
		Common::EN_ANY,
		Common::kPlatformWindows,
		ADGF_DEMO | ADGF_UNSTABLE,
		GUIO0()
	},

	AD_TABLE_END_MARKER
};

} // End of namespace Gk3
