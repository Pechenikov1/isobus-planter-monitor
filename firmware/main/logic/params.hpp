// Параметри на монитора – една таблица за NVS, VT менюто (tools/gen_pool.py я чете) и тестовете.
// Чист C++ (без ESP-IDF).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace monitor
{
	enum class ParamId : std::uint8_t
	{
		RowCount = 0, ///< брой редове (след рестарт – VT пулът и DDOP)
		RowSpacingMm, ///< междуредие
		TargetPerDa, ///< сеитбена норма, семена на декар
		DiscHoles, ///< отвори на диска (за контрол по оборотите на вала)
		ShaftPulsesPerDiscRev10, ///< импулси от вала на 1 оборот на диска x10 (0 = няма датчик на вала)
		SkipAlarmCount, ///< X: аларма при толкова пропуснати семена в прозореца
		AlarmWindowSeeds, ///< прозорец за пропуски/дублажи (брой разстояния между семена)
		PopTolPct, ///< допустимо отклонение на гъстотата, % (0 = без предупреждение)
		BlockedMs, ///< „няма семе“ след толкова време без семе в работещ ред
		MinSpeedKmh10, ///< под тази скорост (x0.1 km/h) редовете не се следят
		MinGapUs, ///< импулси по-близо от това (µs) се броят за едно семе (трептене на сензора)
		SensorActiveHigh, ///< 0 = семето дава спад на сигнала (NPN), 1 = скок (PNP)
		GerminationPct, ///< очаквана полска кълняемост, % (растения = семена x %)
		VacuumMinPa, ///< аларма при вакуум под това, Pa (0 = без контрол)
		VacuumFullScalePa, ///< вакуумът при 4.5 V на сензора (0.5 V = 0 Pa), Pa
		SpeedSource, ///< 0 = авто, 1 = MSS, 2 = GBSD, 3 = WBSD, 4 = PGN 65256
		OffsetXMm, ///< семепроводите спрямо прикачването (назад < 0), за TC
		Language, ///< 0 = български, 1 = English (след рестарт)
		SimMode, ///< 1 = симулирани семена (стенд/демо без сензори)
		DoubleLimitPct, ///< разстояние под толкова % от теоретичното = дублаж (Kachman: 50)
		SkipLimitPct, ///< разстояние над толкова % от теоретичното = пропуск (Kachman: 150)
		Count
	};

	constexpr std::size_t PARAM_COUNT = static_cast<std::size_t>(ParamId::Count);

	struct ParamDef
	{
		const char *nvsKey; ///< ключ в NVS (до 15 знака)
		std::int32_t defaultValue;
		std::int32_t minValue;
		std::int32_t maxValue;
	};

	// Редът трябва да съвпада с ParamId.
	constexpr std::array<ParamDef, PARAM_COUNT> PARAM_DEFS = { {
	  { "rows", 6, 1, 24 },
	  { "row_mm", 700, 300, 1500 },
	  { "target_da", 7000, 500, 20000 },
	  { "disc_holes", 32, 1, 120 },
	  { "shaft_ppr10", 0, 0, 10000 },
	  { "skip_alarm", 5, 1, 50 },
	  { "window", 100, 20, 400 },
	  { "pop_tol", 15, 0, 50 },
	  { "blocked_ms", 3000, 500, 20000 },
	  { "min_kmh10", 20, 5, 100 },
	  { "min_gap_us", 1000, 0, 20000 },
	  { "sens_high", 0, 0, 1 },
	  { "germ_pct", 95, 50, 100 },
	  { "vac_min_pa", 0, 0, 20000 },
	  { "vac_fs_pa", 10000, 1000, 100000 },
	  { "speed_src", 0, 0, 4 },
	  { "offset_x", -1500, -20000, 20000 },
	  { "lang", 0, 0, 1 },
	  { "sim", 0, 0, 1 },
	  { "dbl_lim_pct", 50, 10, 90 },
	  { "skip_lim_pct", 150, 110, 300 },
	} };

	class Params
	{
	public:
		Params()
		{
			for (std::size_t i = 0; i < PARAM_COUNT; i++)
			{
				values[i] = PARAM_DEFS[i].defaultValue;
			}
		}

		std::int32_t get(ParamId id) const
		{
			return values[static_cast<std::size_t>(id)];
		}

		/// Записва стойност, ограничена в обхвата. Връща записаната стойност.
		std::int32_t set(ParamId id, std::int32_t value)
		{
			const ParamDef &d = PARAM_DEFS[static_cast<std::size_t>(id)];
			if (value < d.minValue)
			{
				value = d.minValue;
			}
			if (value > d.maxValue)
			{
				value = d.maxValue;
			}
			values[static_cast<std::size_t>(id)] = value;
			return value;
		}

	private:
		std::array<std::int32_t, PARAM_COUNT> values{};
	};

	/// Промени, които важат след рестарт (VT пулът и описанието към TC се зареждат при старт)
	constexpr bool needs_restart(ParamId id)
	{
		return (ParamId::RowCount == id) || (ParamId::RowSpacingMm == id) || (ParamId::OffsetXMm == id) || (ParamId::Language == id);
	}
} // namespace monitor
