// Симулатор на семена – за стенд и демонстрация без сензори (параметър SimMode = 1).
// Чист C++. Подава семена към SeedMonitor с теоретичното разстояние, шум и зададени дефекти:
//   ред 3 – 8 % пропуски, ред 4 – 6 % дублажи, ред 5 – без семе 10 s на всеки 2 min,
//   останалите – около 1 % пропуски и 1 % дублажи. На всеки 250 m – обръщане (вдигната) за 20 m.
#pragma once

#include "params.hpp"
#include "seed_monitor.hpp"

#include <array>
#include <cstdint>

namespace monitor
{
	class SeedSim
	{
	public:
		static constexpr float DEFAULT_SPEED_KMH = 8.0f;

		void set_params(const Params &params);

		/// Една стъпка: speedKmh – истинската скорост (ако е валидна) или 0 за собствена (8 km/h).
		/// Подава семената към monitor.on_seed() и попълва симулираните входове.
		void step(std::uint64_t nowUs, bool realSpeedValid, float realSpeedKmh, SeedMonitor &monitor, Inputs &in);

	private:
		std::uint32_t random();
		float uniform(); ///< 0..1

		Params p;
		std::uint32_t seed = 12345u;
		bool started = false;
		std::uint64_t startUs = 0;
		std::uint64_t lastUs = 0;
		double odoMm = 0.0;
		double shaftFrac = 0.0;
		std::uint32_t shaftPulses = 0;
		std::array<double, MAX_ROWS> nextSeedMm{};
	};
} // namespace monitor
