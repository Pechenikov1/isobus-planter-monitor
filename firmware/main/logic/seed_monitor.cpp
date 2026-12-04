#include "seed_monitor.hpp"

#include <algorithm>
#include <cmath>

namespace monitor
{
	namespace
	{
		constexpr std::uint8_t CODE_SINGLE = 0;
		constexpr std::uint8_t CODE_DOUBLE = 0xFF;
		constexpr std::uint8_t MAX_MISSING = 50; ///< по-дълга празнина се брои като 50 пропуска (иначе – „няма семе“)

		std::uint16_t pct10(std::uint32_t part, std::uint32_t whole)
		{
			if (0 == whole)
			{
				return NO_DATA;
			}
			return static_cast<std::uint16_t>((part * 1000u + whole / 2u) / whole);
		}

		/// Изминало време; семе с време след „сега“ (дошло след прочитането на часовника) е на възраст 0
		std::uint64_t age(std::uint64_t now, std::uint64_t t)
		{
			return (now > t) ? (now - t) : 0u;
		}

		std::uint16_t clamp_u16(double v)
		{
			if (v < 0.0)
			{
				return 0;
			}
			if (v > 65000.0)
			{
				return 65000;
			}
			return static_cast<std::uint16_t>(v + 0.5);
		}
	} // namespace

	SeedMonitor::SeedMonitor(const Params &params)
	{
		set_params(params);
	}

	void SeedMonitor::set_params(const Params &params)
	{
		const std::uint16_t oldWindow = windowSize;
		const double oldRef = spacingRefMm;
		const double oldDouble = doubleLimit;
		const double oldSkip = skipLimit;
		p = params;
		rowCount = static_cast<std::uint8_t>(std::min<std::int32_t>(p.get(ParamId::RowCount), MAX_ROWS));
		windowSize = static_cast<std::uint16_t>(std::min<std::int32_t>(p.get(ParamId::AlarmWindowSeeds), WINDOW_MAX));
		const double target = static_cast<double>(p.get(ParamId::TargetPerDa));
		const double rowMm = static_cast<double>(p.get(ParamId::RowSpacingMm));
		spacingRefMm = 1.0e9 / (target * rowMm); // x_ref = 1000 / (N * w) m
		doubleLimit = p.get(ParamId::DoubleLimitPct) / 100.0;
		skipLimit = p.get(ParamId::SkipLimitPct) / 100.0;
		st.rowCount = rowCount;
		st.spacingRefMm = clamp_u16(spacingRefMm);
		if ((oldWindow != windowSize) || (std::fabs(oldRef - spacingRefMm) > 0.5) || (oldDouble != doubleLimit) || (oldSkip != skipLimit))
		{
			clear_windows(); // нова норма или прозорец – старата статистика не важи
		}
	}

	void SeedMonitor::clear_windows()
	{
		for (Row &r : rows)
		{
			r.head = 0;
			r.count = 0;
			r.missingSum = 0;
			r.doubles = 0;
			r.skipGaps = 0;
			r.hasPrev = false;
			r.fillSeeds = 0;
			r.fillExpected = 0.0f;
			r.fillPct10 = NO_DATA;
			r.ratioMean = 1.0f;
			r.ratioVar = 0.0f;
			r.ratioN = 0;
		}
	}

	void SeedMonitor::reset_counters()
	{
		for (RowStatus &rs : st.rows)
		{
			rs.totalSeeds = 0;
			rs.totalSkips = 0;
			rs.totalDoubles = 0;
			rs.distanceM = 0.0f;
		}
		st.distanceM = 0.0f;
		st.areaDa = 0.0f;
		st.totalSeeds = 0;
	}

	void SeedMonitor::push_spacing(Row &r, std::uint8_t code)
	{
		if (r.count >= windowSize)
		{
			// най-старото разстояние излиза от прозореца
			const std::uint16_t tail = static_cast<std::uint16_t>((r.head + WINDOW_MAX - r.count) % WINDOW_MAX);
			const std::uint8_t old = r.window[tail];
			if (CODE_DOUBLE == old)
			{
				r.doubles--;
			}
			else if (CODE_SINGLE != old)
			{
				r.skipGaps--;
				r.missingSum = static_cast<std::uint16_t>(r.missingSum - old);
			}
			r.count--;
		}
		r.window[r.head] = code;
		r.head = static_cast<std::uint16_t>((r.head + 1) % WINDOW_MAX);
		r.count++;
		if (CODE_DOUBLE == code)
		{
			r.doubles++;
		}
		else if (CODE_SINGLE != code)
		{
			r.skipGaps++;
			r.missingSum = static_cast<std::uint16_t>(r.missingSum + code);
		}
	}

	void SeedMonitor::on_seed(std::uint8_t row, std::uint64_t tUs)
	{
		if (row >= rowCount)
		{
			return;
		}
		Row &r = rows[row];
		RowStatus &rs = st.rows[row];
		r.lastSeedUs = tUs;
		lastAnySeedUs = tUs;
		if (!r.active)
		{
			r.hasPrev = false;
			return;
		}

		// Одометърът в момента на семето (интерполиран от последното обновяване)
		const double dtUs = static_cast<double>(static_cast<std::int64_t>(tUs - lastUpdateUs));
		const double odoAtSeed = odoMm + static_cast<double>(speedMmPerUs) * dtUs;

		rs.totalSeeds++;
		st.totalSeeds++;
		r.bucketSeeds[static_cast<std::size_t>(currentMeter % BUCKETS)]++;
		r.fillSeeds++;

		if (r.hasPrev)
		{
			const double ratio = (odoAtSeed - r.prevOdoMm) / spacingRefMm;
			std::uint8_t code = CODE_SINGLE;
			if (ratio <= doubleLimit)
			{
				code = CODE_DOUBLE;
				rs.totalDoubles++;
			}
			else if (ratio > skipLimit)
			{
				const long missing = std::lround(ratio) - 1;
				code = static_cast<std::uint8_t>(std::clamp<long>(missing, 1, MAX_MISSING));
				rs.totalSkips += code;
			}
			else
			{
				// единично: плъзгаща средна и дисперсия на x / x_ref (около последните 100 семена)
				const float x = static_cast<float>(ratio);
				const float k = (r.ratioN < 100) ? 1.0f / static_cast<float>(r.ratioN + 1) : 0.01f;
				const float d = x - r.ratioMean;
				r.ratioMean += k * d;
				r.ratioVar = (1.0f - k) * (r.ratioVar + k * d * d);
				r.ratioN++;
			}
			push_spacing(r, code);
		}
		r.prevOdoMm = odoAtSeed;
		r.hasPrev = true;
	}

	void SeedMonitor::advance_buckets(double newOdoMm)
	{
		const std::int64_t meter = static_cast<std::int64_t>(newOdoMm / 1000.0);
		std::int64_t steps = meter - currentMeter;
		if (steps <= 0)
		{
			return;
		}
		if (steps > BUCKETS)
		{
			steps = BUCKETS;
		}
		for (std::int64_t s = 1; s <= steps; s++)
		{
			const std::size_t index = static_cast<std::size_t>((currentMeter + s) % BUCKETS);
			for (Row &r : rows)
			{
				r.bucketSeeds[index] = 0;
				r.bucketDistMm[index] = 0;
			}
		}
		currentMeter = meter;
	}

	void SeedMonitor::update(const Inputs &in)
	{
		if (firstUpdate)
		{
			firstUpdate = false;
			lastUpdateUs = in.nowUs;
			lastShaftPulses = in.shaftPulses;
			lastShaftChangeUs = in.nowUs;
			lastSpeedValidUs = in.nowUs;
		}
		const std::uint64_t dtUs = in.nowUs - lastUpdateUs;
		lastUpdateUs = in.nowUs;

		// --- скорост и одометър
		const bool moving = in.speedValid && !in.reverse;
		speedMmPerUs = moving ? (in.speedKmh / 3.6f) * 1.0e-3f : 0.0f; // km/h -> mm/µs
		const double dMm = static_cast<double>(speedMmPerUs) * static_cast<double>(dtUs);
		odoMm += dMm;
		advance_buckets(odoMm);
		const std::size_t bucket = static_cast<std::size_t>(currentMeter % BUCKETS);
		if (in.speedValid)
		{
			lastSpeedValidUs = in.nowUs;
		}
		st.speedKmh = in.speedKmh;
		st.speedValid = in.speedValid;
		const bool fastEnough = moving && ((in.speedKmh * 10.0f) >= static_cast<float>(p.get(ParamId::MinSpeedKmh10)));

		// --- вал на дисковете
		const std::int32_t ppr10 = p.get(ParamId::ShaftPulsesPerDiscRev10);
		const std::uint32_t shaftDelta = in.shaftPulses - lastShaftPulses;
		lastShaftPulses = in.shaftPulses;
		if (0 != shaftDelta)
		{
			lastShaftChangeUs = in.nowUs;
		}
		const float holes = static_cast<float>(p.get(ParamId::DiscHoles));
		const float expectedPerPulse = (ppr10 > 0) ? (holes * 10.0f / static_cast<float>(ppr10)) : 0.0f;

		// --- редове
		const std::uint64_t blockedUs = static_cast<std::uint64_t>(p.get(ParamId::BlockedMs)) * 1000u;
		const float rowM = static_cast<float>(p.get(ParamId::RowSpacingMm)) / 1000.0f;
		const std::int32_t tol = p.get(ParamId::PopTolPct);
		const double target = static_cast<double>(p.get(ParamId::TargetPerDa));
		const std::int32_t germ = p.get(ParamId::GerminationPct);
		const std::uint16_t skipLimit = static_cast<std::uint16_t>(p.get(ParamId::SkipAlarmCount));

		st.skipAlarmRows = 0;
		st.blockedRows = 0;
		st.popLowRows = 0;
		st.popHighRows = 0;
		st.working = false;
		std::uint32_t activeRows = 0;
		std::uint32_t popSum = 0, popN = 0, skipSum = 0, dblSum = 0, singSum = 0, ratioN = 0;

		for (std::uint8_t i = 0; i < MAX_ROWS; i++)
		{
			Row &r = rows[i];
			RowStatus &rs = st.rows[i];
			const bool section = !in.sectionsKnown || (0 != (in.sectionMask & (1u << i)));
			const bool active = (i < rowCount) && fastEnough && !in.raised && section;
			if (active && !r.active)
			{
				r.activeSinceUs = in.nowUs; // начало на работа (след обръщане) – празнината не е пропуск
				r.hasPrev = false;
			}
			if (!active)
			{
				r.hasPrev = false;
			}
			r.active = active;
			rs.active = active;
			rs.seeding = (i < rowCount) && (0 != r.lastSeedUs) && (age(in.nowUs, r.lastSeedUs) < SEEDING_RECENT_US);

			if (active)
			{
				activeRows++;
				st.working = true;
				r.bucketDistMm[bucket] += static_cast<std::uint32_t>(dMm);
				rs.distanceM += static_cast<float>(dMm / 1000.0);
				if (expectedPerPulse > 0.0f)
				{
					r.fillExpected += expectedPerPulse * static_cast<float>(shaftDelta);
					if (r.fillExpected >= 2.0f * holes) // на всеки 2 оборота на диска
					{
						r.fillPct10 = clamp_u16(1000.0 * r.fillSeeds / r.fillExpected);
						r.fillSeeds = 0;
						r.fillExpected = 0.0f;
					}
				}
			}
			else
			{
				r.fillSeeds = 0;
				r.fillExpected = 0.0f;
			}
			rs.fillPct10 = (expectedPerPulse > 0.0f) ? r.fillPct10 : NO_DATA;
			rs.spacingCvPct10 = (r.ratioN >= 20) ? clamp_u16(1000.0 * std::sqrt(r.ratioVar) / r.ratioMean) : NO_DATA;

			// Пропуски и дублажи в прозореца
			rs.windowCount = r.count;
			rs.skipsInWindow = r.missingSum;
			rs.skipPct10 = pct10(r.skipGaps, r.count);
			rs.doublePct10 = pct10(r.doubles, r.count);
			rs.singulationPct10 = (0 == r.count) ? NO_DATA : static_cast<std::uint16_t>(1000 - rs.skipPct10 - rs.doublePct10);

			// Гъстота в последните ~50 m работа на реда
			std::uint32_t seeds = 0;
			std::uint64_t distMm = 0;
			for (std::size_t b = 0; b < BUCKETS; b++)
			{
				seeds += r.bucketSeeds[b];
				distMm += r.bucketDistMm[b];
			}
			const float distM = static_cast<float>(distMm) / 1000.0f;
			if ((i < rowCount) && (distM >= MIN_POP_DISTANCE_M))
			{
				const double areaM2 = static_cast<double>(distM) * rowM;
				rs.populationPerDa = clamp_u16(seeds * 1000.0 / areaM2);
				rs.plantsPerDa = clamp_u16(rs.populationPerDa * germ / 100.0);
			}
			else
			{
				rs.populationPerDa = NO_DATA;
				rs.plantsPerDa = NO_DATA;
			}

			// Аларми и предупреждения на реда
			const std::uint64_t since = std::max(r.lastSeedUs, r.activeSinceUs);
			rs.blocked = active && (age(in.nowUs, since) > blockedUs);
			if (rs.blocked)
			{
				r.hasPrev = false; // празнината вече е „няма семе“ – не се брои и като пропуски, когато семената тръгнат отново
			}
			// Хистерезис: включва се при >= X пропуска, изключва се едва при <= X/2 (иначе алармата прескача около прага)
			const std::uint16_t skipOff = static_cast<std::uint16_t>(skipLimit / 2);
			rs.skipAlarm = active && ((r.missingSum >= skipLimit) || (rs.skipAlarm && (r.missingSum > skipOff)));
			rs.popLow = false;
			rs.popHigh = false;
			if (active && (tol > 0) && (NO_DATA != rs.populationPerDa) && (distM >= MIN_POP_ALARM_DISTANCE_M))
			{
				const double dev = (rs.populationPerDa - target) * 100.0 / target;
				rs.popLow = dev < -tol;
				rs.popHigh = dev > tol;
			}
			if (!active)
			{
				rs.level = RowLevel::Off;
			}
			else if (rs.blocked || rs.skipAlarm)
			{
				rs.level = RowLevel::Alarm;
			}
			else if (rs.popLow || rs.popHigh)
			{
				rs.level = RowLevel::Warning;
			}
			else
			{
				rs.level = RowLevel::Ok;
			}
			const std::uint32_t bit = 1u << i;
			st.skipAlarmRows |= rs.skipAlarm ? bit : 0u;
			st.blockedRows |= rs.blocked ? bit : 0u;
			st.popLowRows |= rs.popLow ? bit : 0u;
			st.popHighRows |= rs.popHigh ? bit : 0u;

			if (i < rowCount)
			{
				if (NO_DATA != rs.populationPerDa)
				{
					popSum += rs.populationPerDa;
					popN++;
				}
				if (r.count >= 10)
				{
					skipSum += rs.skipPct10;
					dblSum += rs.doublePct10;
					singSum += rs.singulationPct10;
					ratioN++;
				}
			}
		}

		// --- общо
		if (st.working)
		{
			st.distanceM += static_cast<float>(dMm / 1000.0);
			st.areaDa += static_cast<float>(dMm / 1000.0) * rowM * static_cast<float>(activeRows) / 1000.0f;
		}
		st.avgPopulationPerDa = (0 != popN) ? static_cast<std::uint16_t>(popSum / popN) : NO_DATA;
		st.avgPlantsPerDa = (NO_DATA != st.avgPopulationPerDa) ? clamp_u16(st.avgPopulationPerDa * germ / 100.0) : NO_DATA;
		st.avgSkipPct10 = (0 != ratioN) ? static_cast<std::uint16_t>(skipSum / ratioN) : NO_DATA;
		st.avgDoublePct10 = (0 != ratioN) ? static_cast<std::uint16_t>(dblSum / ratioN) : NO_DATA;
		st.avgSingulationPct10 = (0 != ratioN) ? static_cast<std::uint16_t>(singSum / ratioN) : NO_DATA;

		// Падат семена, а няма скорост
		const bool seedsRecently = (0 != lastAnySeedUs) && (age(in.nowUs, lastAnySeedUs) < 2000000u);
		st.noSpeed = seedsRecently && !in.speedValid && (age(in.nowUs, lastSpeedValidUs) > NO_SPEED_ALARM_US);

		// Вакуум (само ако е зададен праг)
		st.vacuumPa = in.vacuumPa;
		st.vacuumValid = in.vacuumValid;
		const std::int32_t vacMin = p.get(ParamId::VacuumMinPa);
		const bool vacuumBad = (vacMin > 0) && st.working && (!in.vacuumValid || (in.vacuumPa < static_cast<float>(vacMin)));
		if (!vacuumBad)
		{
			vacuumBadSinceUs = 0;
		}
		else if (0 == vacuumBadSinceUs)
		{
			vacuumBadSinceUs = in.nowUs;
		}
		st.vacuumLow = vacuumBad && (age(in.nowUs, vacuumBadSinceUs) >= VACUUM_ALARM_US);

		// Вал: очакван интервал между импулсите при тази скорост, аларма след 3 интервала (поне 3 s)
		st.driveStopped = false;
		if ((ppr10 > 0) && st.working && (speedMmPerUs > 0.0f))
		{
			const double mmPerPulse = spacingRefMm * holes * 10.0 / ppr10;
			const double expectedUs = mmPerPulse / speedMmPerUs;
			const double limitUs = std::max(3.0e6, 3.0 * expectedUs);
			st.driveStopped = static_cast<double>(age(in.nowUs, lastShaftChangeUs)) > limitUs;
		}
		if (!st.working)
		{
			lastShaftChangeUs = in.nowUs; // след обръщане броенето започва отначало
		}

		st.anyAlarm = (0 != (st.skipAlarmRows | st.blockedRows)) || st.noSpeed || st.vacuumLow || st.driveStopped;
	}
} // namespace monitor
