// Текстове за VT екрана (български и английски) и прекодиране за терминала. Чист C++.
#pragma once

#include <cstdint>
#include <string>

namespace texts
{
	enum class Lang : std::uint8_t
	{
		Bg = 0,
		En = 1
	};

	enum class Id : std::uint8_t
	{
		KmH,
		SpeedNone,
		TcYes,
		TcNo,
		Working,
		Raised,
		Stopped,
		NoSpeed,
		Simulation,
		Vacuum, ///< „Вак.“
		RowWord, ///< „РЕД“
		AlarmSkips, ///< „ПРОПУСКИ“
		AlarmNoSeed, ///< „НЯМА СЕМЕ“
		AlarmNoSpeed,
		AlarmVacuum,
		AlarmDrive,
		AlarmMore, ///< „+ ОЩЕ“
		AlarmsWord, ///< „АЛАРМИ“
		StatusOk,
		StatusSkips,
		StatusNoSeed,
		StatusLow,
		StatusHigh,
		StatusOff,
		TableRows, ///< „РЕДОВЕ“
		AppliesAfterRestart,
		CountersReset,
		Count
	};

	/// Текст в UTF-8
	const char *get(Lang lang, Id id);

	/// UTF-8 -> кодовата таблица на пула (ISO 8859-5 за български, ISO 8859-1 за английски),
	/// отрязано или допълнено с интервали до точно `length` знака.
	std::string to_vt(Lang lang, const std::string &utf8, std::size_t length);
} // namespace texts
