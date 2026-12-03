#include "seed_sim.hpp"

#include <cmath>

namespace monitor
{
	namespace
	{
		constexpr double HEADLAND_PERIOD_MM = 250000.0; ///< обръщане на всеки 250 m
		constexpr double HEADLAND_LENGTH_MM = 20000.0; ///< вдигната за 20 m
		constexpr std::uint64_t DOUBLE_GAP_US = 2000; ///< второто семе на дублажа идва 2 ms след първото

		struct RowProfile
		{
			float skip; ///< вероятност за пропуск
			float dbl; ///< вероятност за дублаж
		};

		RowProfile profile(std::uint8_t row)
		{
			switch (row)
			{
				case 2:
					return { 0.08f, 0.01f }; // ред 3 – пропуски
				case 3:
					return { 0.01f, 0.06f }; // ред 4 – дублажи
				default:
					return { 0.01f, 0.01f };
			}
		}
	} // namespace

	void SeedSim::set_params(const Params &params)
	{
		p = params;
	}

	std::uint32_t SeedSim::random()
	{
		seed = seed * 1664525u + 1013904223u;
		return seed >> 8;
	}

	float SeedSim::uniform()
	{
		return static_cast<float>(random() & 0xFFFF) / 65535.0f;
	}

	void SeedSim::step(std::uint64_t nowUs, bool realSpeedValid, float realSpeedKmh, SeedMonitor &monitor, Inputs &in)
	{
		const std::uint8_t rows = static_cast<std::uint8_t>(p.get(ParamId::RowCount));
		const double refMm = 1.0e9 / (static_cast<double>(p.get(ParamId::TargetPerDa)) * p.get(ParamId::RowSpacingMm));
		if (!started)
		{
			started = true;
			startUs = nowUs;
			lastUs = nowUs;
			for (std::uint8_t r = 0; r < MAX_ROWS; r++)
			{
				nextSeedMm[r] = refMm * (0.2 + 0.1 * r);
			}
		}

		// Скорост: истинската, ако я има, иначе 8 km/h с леко колебание
		float kmh = realSpeedKmh;
		if (!realSpeedValid)
		{
			const double t = static_cast<double>(nowUs - startUs) / 1.0e6;
			kmh = DEFAULT_SPEED_KMH + 0.5f * static_cast<float>(std::sin(t / 7.0));
			in.speedKmh = kmh;
			in.speedValid = true;
			in.reverse = false;
		}
		const double mmPerUs = kmh / 3.6 * 1.0e-3;
		const std::uint64_t dtUs = nowUs - lastUs;
		const double odoStart = odoMm;
		odoMm += mmPerUs * static_cast<double>(dtUs);

		// Вакуум: около 4.5 kPa
		const double tSec = static_cast<double>(nowUs - startUs) / 1.0e6;
		in.vacuumPa = 4500.0f + 150.0f * static_cast<float>(std::sin(tSec / 3.0));
		in.vacuumValid = true;

		// Обръщане: вдигната за 20 m на всеки 250 m
		const bool raised = std::fmod(odoMm, HEADLAND_PERIOD_MM) > (HEADLAND_PERIOD_MM - HEADLAND_LENGTH_MM);
		in.raised = in.raised || raised;

		// Ред 5 – без семе 10 s на всеки 2 min
		const std::uint64_t cycleUs = (nowUs - startUs) % 120000000u;
		const bool row5Blocked = (cycleUs >= 60000000u) && (cycleUs < 70000000u);

		if (mmPerUs > 0.0)
		{
			for (std::uint8_t r = 0; r < rows; r++)
			{
				while (nextSeedMm[r] <= odoMm)
				{
					const double offsetMm = nextSeedMm[r] - odoStart;
					const std::uint64_t t = lastUs + static_cast<std::uint64_t>((offsetMm > 0.0 ? offsetMm : 0.0) / mmPerUs);
					const RowProfile prof = profile(r);
					const bool blocked = raised || ((4 == r) && row5Blocked);
					if (!blocked && (uniform() >= prof.skip))
					{
						monitor.on_seed(r, t);
						if (uniform() < prof.dbl)
						{
							monitor.on_seed(r, t + DOUBLE_GAP_US);
						}
					}
					nextSeedMm[r] += refMm * (0.85 + 0.30 * uniform()); // ±15 % разсейване
				}
			}

			// Вал: импулси пропорционално на семената (H отвора на оборот на диска)
			const std::int32_t ppr10 = p.get(ParamId::ShaftPulsesPerDiscRev10);
			if ((ppr10 > 0) && !raised)
			{
				const double discRevs = (odoMm - odoStart) / (refMm * p.get(ParamId::DiscHoles));
				shaftFrac += discRevs * ppr10 / 10.0;
				const double whole = std::floor(shaftFrac);
				shaftPulses += static_cast<std::uint32_t>(whole);
				shaftFrac -= whole;
			}
		}
		in.shaftPulses = shaftPulses;
		lastUs = nowUs;
	}
} // namespace monitor
