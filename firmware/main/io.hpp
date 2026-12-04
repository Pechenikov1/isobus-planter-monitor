// Входове: сензори за семена (прекъсване + време в µs), вал на дисковете, аналогови входове.
#pragma once

#include <cstdint>

namespace io
{
	struct SeedEvent
	{
		std::uint8_t row;
		std::uint64_t tUs;
	};

	struct Analog
	{
		float vacuumPa = 0.0f;
		bool vacuumValid = false; ///< сензорът дава 0.2..4.8 V
		float ain2Volts = 0.0f;
		float supplyVolts = 0.0f;
	};

	/// activeHigh – семето дава скок на сигнала (иначе спад); minGapUs – филтър против трептене
	void init(bool activeHigh, std::uint32_t minGapUs);

	void set_min_gap_us(std::uint32_t minGapUs);

	/// Взима следващото семе от опашката (не блокира)
	bool pop_seed(SeedEvent &event);

	/// Брой загубени семена (препълнена опашка) – за диагностика
	std::uint32_t dropped_seeds();

	/// Брой приети импулси на вход row от старта (за проба на сензорите)
	std::uint32_t pulse_count(std::uint8_t row);

	/// Брояч на импулсите от вала (нараства)
	std::uint32_t shaft_pulses();

	/// Чете аналоговите входове (вика се на ~100 ms; стойностите се филтрират)
	Analog read_analog(std::int32_t vacuumFullScalePa);
} // namespace io
