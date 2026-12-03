// Скорост на трактора от ISOBUS: декодиране на съобщенията и избор на източник.
// Чист C++ (без ESP-IDF и AgIsoStack) – тества се на компютър.
#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace speed
{
	/// Източници по приоритет при автоматичен избор (индексът + 1 = стойността на настройката SpeedSource)
	enum Index : std::uint8_t
	{
		MSS = 0, ///< Machine Selected Speed, PGN 61474 (0xF022) – „официалната“ скорост от трактора
		GBSD, ///< Ground Based Speed, PGN 65097 (0xFE49) – радар/GPS
		WBSD, ///< Wheel Based Speed, PGN 65096 (0xFE48) – колела (буксуване!)
		VEHICLE, ///< Vehicle Direction/Speed, PGN 65256 (0xFEE8) – навигационна скорост, без посока
		COUNT
	};

	constexpr std::array<std::uint32_t, COUNT> PGNS = { { 0xF022, 0xFE49, 0xFE48, 0xFEE8 } };

	constexpr std::uint32_t TIMEOUT_MS = 500; ///< съобщенията идват на 100 ms
	constexpr std::uint16_t RAW_MAX_VALID = 0xFAFF; ///< над това = „няма данни“ / грешка (SAE)

	enum Direction : std::uint8_t
	{
		DIR_REVERSE = 0,
		DIR_FORWARD = 1,
		DIR_ERROR = 2,
		DIR_NOT_AVAILABLE = 3
	};

	/// Последното прието съобщение от един източник
	struct Sample
	{
		bool seen = false;
		std::uint32_t lastMs = 0;
		std::uint16_t raw = 0xFFFF; ///< mm/s (MSS/GBSD/WBSD) или 1/256 km/h (65256)
		std::uint8_t direction = DIR_NOT_AVAILABLE;
	};

	struct Result
	{
		float kmh = 0.0f;
		bool valid = false;
		bool reverse = false;
		monitor::SpeedSource source = monitor::SpeedSource::None;
	};

	/// Декодира данните на съобщението (8 байта). Връща false при грешна дължина.
	bool decode(Index index, const std::uint8_t *data, std::size_t length, std::uint16_t &raw, std::uint8_t &direction);

	/// Скорост в km/h от суровата стойност
	float to_kmh(Index index, std::uint16_t raw);

	/// Избира източник: preferred = 0 – автоматично по приоритет (MSS -> GBSD -> WBSD -> 65256),
	/// 1..4 – само избрания. Стари (> TIMEOUT_MS) или невалидни стойности се пропускат.
	Result select(const std::array<Sample, COUNT> &samples, std::uint32_t nowMs, int preferred);

	monitor::SpeedSource to_source(Index index);
	const char *name(Index index);
} // namespace speed
