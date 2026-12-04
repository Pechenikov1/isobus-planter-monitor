// Тестове на компютър (без ESP-IDF): анализ на семената, симулатор, екран, текстове, скорост.
// cmake -S test/host -B build-host && cmake --build build-host && ctest --test-dir build-host --output-on-failure
#include "logic/seed_monitor.hpp"
#include "logic/seed_sim.hpp"
#include "logic/speed_select.hpp"
#include "ui/texts.hpp"
#include "ui/vt_screen.hpp"
#include "vt_ids.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

using namespace monitor;

static int failures = 0;

#define CHECK(cond)                                                                    \
	do                                                                                 \
	{                                                                                  \
		if (!(cond))                                                                   \
		{                                                                              \
			std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
			failures++;                                                                \
		}                                                                              \
	} while (0)

#define CHECK_NEAR(a, b, tol)                                                                                    \
	do                                                                                                           \
	{                                                                                                            \
		const double va = static_cast<double>(a), vb = static_cast<double>(b);                                   \
		if (std::fabs(va - vb) > (tol))                                                                          \
		{                                                                                                        \
			std::printf("  FAIL %s:%d: %s = %.2f, очаквано %.2f +- %.2f\n", __FILE__, __LINE__, #a, va, vb, (double)(tol)); \
			failures++;                                                                                          \
		}                                                                                                        \
	} while (0)

namespace
{
	constexpr float KMH = 8.0f;
	constexpr std::uint64_t STEP_US = 20000;

	/// Прост стенд: движение с постоянна скорост, семена на всеки x_ref в зададените редове.
	struct Bench
	{
		Params p;
		SeedMonitor m;
		std::uint64_t t = 1000000;
		double odo = 0.0;
		std::array<double, MAX_ROWS> next{};
		std::array<std::uint32_t, MAX_ROWS> index{};
		Inputs in;

		explicit Bench(const Params &params) :
		  p(params), m(params)
		{
			in.speedKmh = KMH;
			in.speedValid = true;
			const double ref = ref_mm();
			for (std::size_t i = 0; i < MAX_ROWS; i++)
			{
				next[i] = ref * 0.5;
			}
		}

		double ref_mm() const
		{
			return 1.0e9 / (p.get(ParamId::TargetPerDa) * static_cast<double>(p.get(ParamId::RowSpacingMm)));
		}

		/// keep(row, n) – дали n-тото семе на реда пада; dbl(row, n) – дали след него идва второ (дублаж)
		template<typename Keep, typename Dbl>
		void run(double seconds, Keep keep, Dbl dbl, bool seedsOn = true)
		{
			const double mmPerUs = in.speedValid ? in.speedKmh / 3.6 * 1e-3 : 0.0;
			const auto steps = static_cast<int>(seconds * 1e6 / STEP_US);
			for (int s = 0; s < steps; s++)
			{
				const double start = odo;
				odo += mmPerUs * STEP_US;
				for (std::uint8_t r = 0; r < p.get(ParamId::RowCount); r++)
				{
					while (seedsOn && (mmPerUs > 0.0) && (next[r] <= odo))
					{
						const std::uint64_t ts = t + static_cast<std::uint64_t>((next[r] - start) / mmPerUs);
						const std::uint32_t n = index[r]++;
						if (keep(r, n))
						{
							m.on_seed(r, ts);
							if (dbl(r, n))
							{
								m.on_seed(r, ts + 2000);
							}
						}
						next[r] += ref_mm();
					}
				}
				t += STEP_US;
				in.nowUs = t;
				m.update(in);
			}
		}
	};

	auto ALL = [](std::uint8_t, std::uint32_t) { return true; };
	auto NONE = [](std::uint8_t, std::uint32_t) { return false; };

	void test_ideal()
	{
		std::puts("идеално сеене: гъстота = норма, 0 пропуска, 0 дублажа");
		Params p;
		Bench b(p);
		b.run(60.0, ALL, NONE);
		const Status &st = b.m.status();
		CHECK(st.working);
		CHECK_NEAR(st.spacingRefMm, 204, 1);
		for (int r = 0; r < 6; r++)
		{
			CHECK_NEAR(st.rows[r].populationPerDa, 7000, 140);
			CHECK(st.rows[r].skipPct10 == 0);
			CHECK(st.rows[r].doublePct10 == 0);
			CHECK(st.rows[r].level == RowLevel::Ok);
		}
		CHECK(!st.anyAlarm);
		CHECK_NEAR(st.avgPopulationPerDa, 7000, 140);
		// 60 s при 8 km/h = 133 m, 6 реда x 0.7 m = 4.2 m -> 0.56 дка
		CHECK_NEAR(st.distanceM, 133.3, 2.0);
		CHECK_NEAR(st.areaDa, 0.56, 0.02);
	}

	void test_skip_hysteresis()
	{
		std::puts("аларма за пропуски: вкл. при >= X, изкл. след като пропуските излязат от прозореца");
		Params p;
		p.set(ParamId::AlarmWindowSeeds, 20);
		Bench b(p);
		auto gaps = [](std::uint8_t r, std::uint32_t n) { return !((0 == r) && (n > 40) && (n < 72) && (0 == n % 3)); };
		b.run(7.0, gaps, NONE); // ~76 семена: в последните 20 разстояния има ~8 пропуска
		CHECK(b.m.status().rows[0].skipAlarm);
		CHECK(b.m.status().rows[0].skipsInWindow >= 5);
		b.run(5.0, gaps, NONE); // още ~55 семена без пропуски
		CHECK(!b.m.status().rows[0].skipAlarm);
		CHECK(b.m.status().rows[0].skipsInWindow == 0);
	}

	void test_skips()
	{
		std::puts("всяко 10-о семе липсва в ред 3: 1 от 9 разстояния е пропуск, аларма");
		Params p;
		Bench b(p);
		b.run(60.0, [](std::uint8_t r, std::uint32_t n) { return !((2 == r) && (9 == n % 10)); }, NONE);
		const RowStatus &r3 = b.m.status().rows[2];
		CHECK_NEAR(r3.skipPct10, 111, 5);
		CHECK_NEAR(r3.skipsInWindow, 11, 1);
		CHECK(r3.skipAlarm);
		CHECK(r3.level == RowLevel::Alarm);
		CHECK_NEAR(r3.populationPerDa, 6300, 150);
		CHECK(0 != (b.m.status().skipAlarmRows & (1u << 2)));
		CHECK(!b.m.status().rows[1].skipAlarm);
	}

	void test_doubles()
	{
		std::puts("на всяко 20-о семе дублаж в ред 4");
		Params p;
		Bench b(p);
		b.run(60.0, ALL, [](std::uint8_t r, std::uint32_t n) { return (3 == r) && (0 == n % 20); });
		const RowStatus &r4 = b.m.status().rows[3];
		CHECK_NEAR(r4.doublePct10, 48, 5);
		CHECK(r4.skipPct10 == 0);
		CHECK(!r4.skipAlarm);
	}

	void test_blocked_and_sections()
	{
		std::puts("ред 2 без семе -> „няма семе“; секция изключена от TC -> не се следи");
		Params p;
		Bench b(p);
		b.run(20.0, ALL, NONE);
		b.run(4.0, [](std::uint8_t r, std::uint32_t) { return 1 != r; }, NONE);
		CHECK(b.m.status().rows[1].blocked);
		CHECK(b.m.status().anyAlarm);
		b.run(2.0, ALL, NONE);
		CHECK(!b.m.status().rows[1].blocked);
		CHECK(b.m.status().rows[1].skipsInWindow == 0); // празнината на „няма семе“ не е пропуск
		CHECK(!b.m.status().rows[1].skipAlarm);

		// TC изключва ред 6: семената спират, но аларма няма
		b.in.sectionsKnown = true;
		b.in.sectionMask = 0x1F;
		b.run(6.0, [](std::uint8_t r, std::uint32_t) { return 5 != r; }, NONE);
		CHECK(!b.m.status().rows[5].active);
		CHECK(b.m.status().rows[5].level == RowLevel::Off);
		CHECK(!b.m.status().rows[5].blocked);
		// включва го отново – празнината не е пропуск
		const std::uint16_t skipsBefore = b.m.status().rows[5].skipsInWindow;
		b.in.sectionMask = 0x3F;
		b.run(5.0, ALL, NONE);
		CHECK(b.m.status().rows[5].skipsInWindow == skipsBefore);
		CHECK(!b.m.status().rows[5].skipAlarm);
	}

	void test_no_speed()
	{
		std::puts("падат семена без скорост -> аларма след 3 s");
		Params p;
		SeedMonitor m(p);
		Inputs in;
		std::uint64_t t = 1000000;
		for (int i = 0; i < 250; i++) // 5 s
		{
			t += STEP_US;
			if (0 == i % 5)
			{
				m.on_seed(0, t);
			}
			in.nowUs = t;
			m.update(in);
		}
		CHECK(m.status().noSpeed);
		CHECK(!m.status().working);
	}

	void test_sim()
	{
		std::puts("симулатор 3 min: ред 3 пропуски, ред 4 дублажи, ред 5 без семе в 60..70 s");
		Params p;
		p.set(ParamId::SimMode, 1);
		SeedMonitor m(p);
		SeedSim sim;
		sim.set_params(p);
		std::uint64_t t = 1000000;
		bool row5Blocked = false;
		for (int i = 0; i < 9000; i++)
		{
			t += STEP_US;
			Inputs in;
			in.nowUs = t;
			sim.step(t, false, 0.0f, m, in);
			m.update(in);
			const double sec = (i * STEP_US) / 1e6;
			if ((sec > 65.0) && (sec < 69.0) && m.status().rows[4].blocked)
			{
				row5Blocked = true;
			}
		}
		const Status &st = m.status();
		CHECK(row5Blocked);
		CHECK(st.rows[2].skipPct10 > 40);
		CHECK(st.rows[3].doublePct10 > 25);
		CHECK(st.rows[0].skipPct10 < 40);
		CHECK_NEAR(st.speedKmh, 8.0, 0.6);
		CHECK(st.vacuumValid);
	}

	void test_texts_speed()
	{
		std::puts("кирилица ISO 8859-5 и скорост");
		const std::string s = texts::to_vt(texts::Lang::Bg, "АЯ", 4);
		CHECK(s.size() == 4);
		CHECK(static_cast<unsigned char>(s[0]) == 0xB0);
		CHECK(static_cast<unsigned char>(s[1]) == 0xCF);
		CHECK(s[3] == ' ');
		const std::uint8_t gbsd[8] = { 0x2C, 0x09, 0, 0, 0, 0, 0, 0x01 }; // 2348 mm/s напред
		std::uint16_t raw = 0;
		std::uint8_t dir = 0;
		CHECK(speed::decode(speed::GBSD, gbsd, 8, raw, dir));
		CHECK_NEAR(speed::to_kmh(speed::GBSD, raw), 8.45, 0.01);
		CHECK(dir == speed::DIR_FORWARD);
	}

	struct FakeSink : ui::Sink
	{
		std::map<std::uint16_t, std::uint32_t> numbers;
		std::map<std::uint32_t, std::uint32_t> attributes;
		std::map<std::uint16_t, std::string> strings;
		std::uint16_t mask = vt_ids::MASK_MAIN;
		int sent = 0;
		bool change_string(std::uint16_t id, const std::string &v) override
		{
			strings[id] = v;
			sent++;
			return true;
		}
		bool change_number(std::uint16_t id, std::uint32_t v) override
		{
			numbers[id] = v;
			sent++;
			return true;
		}
		bool change_attribute(std::uint16_t id, std::uint8_t a, std::uint32_t v) override
		{
			attributes[(static_cast<std::uint32_t>(id) << 8) | a] = v;
			sent++;
			return true;
		}
		bool change_active_mask(std::uint16_t m) override
		{
			mask = m;
			return true;
		}
		bool set_visible(std::uint16_t, bool) override
		{
			return true;
		}
	};

	void test_screen()
	{
		std::puts("екран: стълбчета, цветове, аларма -> ПОТВЪРДИ -> обратно, само промени");
		Params p;
		Bench b(p);
		b.run(20.0, ALL, NONE);
		b.run(4.0, [](std::uint8_t r, std::uint32_t) { return 1 != r; }, NONE);
		ui::VtScreen screen(texts::Lang::Bg, 6, 6);
		FakeSink sink;
		screen.on_connected();
		ui::ScreenInput si;
		si.nowMs = 1000;
		si.status = &b.m.status();
		si.params = &p;
		screen.refresh(si, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		CHECK(sink.attributes[(vt_ids::row_bar(1) << 8) | 3] == vt_ids::COLOUR_ALARM);
		CHECK(sink.attributes[(vt_ids::row_bar(0) << 8) | 3] == vt_ids::COLOUR_OK);
		CHECK(sink.attributes[(vt_ids::row_bar(0) << 8) | 11] == 7000);
		CHECK_NEAR(sink.numbers[vt_ids::row_pop(0)], 7000, 150);
		CHECK(sink.strings[vt_ids::STR_ALARM1] == texts::to_vt(texts::Lang::Bg, "РЕД 2: НЯМА СЕМЕ", vt_ids::LEN_ALARM1));

		screen.on_soft_key(vt_ids::KEY_ACK, sink);
		si.nowMs = 1200;
		screen.refresh(si, sink);
		CHECK(sink.mask == vt_ids::MASK_MAIN);

		const int before = sink.sent;
		si.nowMs = 1400;
		screen.refresh(si, sink); // нищо не се е променило
		CHECK(sink.sent == before);

		si.nowMs = 1400 + ui::VtScreen::REALERT_MS + 10; // още активна след 2 min -> отново
		screen.refresh(si, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);

		const ui::ParamChange ch = screen.on_numeric_change(vt_ids::PARAM_FIELDS[static_cast<std::size_t>(ParamId::OffsetXMm)].objectId, 18500);
		CHECK(ch.valid && (ch.id == ParamId::OffsetXMm) && (ch.value == -1500));
	}
} // namespace

int main()
{
	test_ideal();
	test_skips();
	test_skip_hysteresis();
	test_doubles();
	test_blocked_and_sections();
	test_no_speed();
	test_sim();
	test_texts_speed();
	test_screen();
	if (0 == failures)
	{
		std::puts("ВСИЧКИ ТЕСТОВЕ МИНАХА");
		return EXIT_SUCCESS;
	}
	std::printf("%d проверки не минаха\n", failures);
	return EXIT_FAILURE;
}
