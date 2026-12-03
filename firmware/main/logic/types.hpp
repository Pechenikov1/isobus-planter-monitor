// Общи типове на логиката. Чист C++ (без ESP-IDF) – тества се и на компютър.
#pragma once

#include <cstdint>

namespace monitor
{
	/// Най-много редове, които логиката и VT пулът поддържат (входовете на платката са 8, останалите – с разширение)
	constexpr std::uint8_t MAX_ROWS = 24;

	/// Източник на скоростта (ISOBUS съобщение)
	enum class SpeedSource : std::uint8_t
	{
		None = 0,
		Mss, ///< Machine Selected Speed, PGN 61474
		Gbsd, ///< Ground Based Speed, PGN 65097 (радар/GPS, AgOpenGPS TC)
		Wbsd, ///< Wheel Based Speed, PGN 65096
		Vehicle65256, ///< Vehicle Direction/Speed, PGN 65256
		Simulated ///< симулация (стенд, без трактор)
	};

	inline const char *speed_source_name(SpeedSource s)
	{
		switch (s)
		{
			case SpeedSource::Mss:
				return "MSS";
			case SpeedSource::Gbsd:
				return "GBSD";
			case SpeedSource::Wbsd:
				return "WBSD";
			case SpeedSource::Vehicle65256:
				return "65256";
			case SpeedSource::Simulated:
				return "SIM";
			default:
				return "---";
		}
	}
} // namespace monitor
