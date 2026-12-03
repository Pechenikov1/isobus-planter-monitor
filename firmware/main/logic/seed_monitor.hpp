// Мониторинг на редовата сеялка: пропуски, дублажи, гъстота и аларми за всеки ред.
// Чист C++ (без ESP-IDF) – тества се на компютър.
//
// Принцип: за всяко семе се пресмята изминатият път от предишното семе в същия ред
// (одометър от скоростта, интерполиран до момента на импулса). Спрямо теоретичното разстояние
//   x_ref = 1000 / (N * w)   [m]   (N – семена/дка, w – междуредие в m)
// разстоянието x се класифицира (Kachman & Smith, 1995):
//   x <= 0.5 x_ref -> дублаж,   x > 1.5 x_ref -> пропуск (round(x / x_ref) - 1 пропуснати семена),   иначе – единично.
// Гъстотата е броят семена в последните ~50 m работа на реда, разделен на площта на реда.
#pragma once

#include "params.hpp"
#include "types.hpp"

#include <array>
#include <cstdint>

namespace monitor
{
	enum class RowLevel : std::uint8_t
	{
		Off = 0, ///< редът не се следи (вдигната, секцията е изключена, спрян трактор)
		Ok,
		Warning, ///< гъстотата е извън допуска
		Alarm ///< няма семе или пропуски >= X
	};

	constexpr std::uint16_t NO_DATA = 0xFFFF;

	struct RowStatus
	{
		bool active = false; ///< редът се следи
		bool seeding = false; ///< има семе през последната секунда (за TC – реално засятото)
		bool blocked = false; ///< няма семе (запушен ред, празен бункер, скъсана верига)
		bool skipAlarm = false; ///< пропуснатите семена в прозореца >= X
		bool popLow = false;
		bool popHigh = false;
		RowLevel level = RowLevel::Off;
		std::uint16_t populationPerDa = NO_DATA; ///< семена/дка в последните ~50 m
		std::uint16_t plantsPerDa = NO_DATA; ///< гъстота x кълняемост
		std::uint16_t skipPct10 = NO_DATA; ///< пропуски, % x10 (дял на разстоянията > 1.5 x_ref)
		std::uint16_t doublePct10 = NO_DATA; ///< дублажи, % x10 (дял на разстоянията <= 0.5 x_ref)
		std::uint16_t singulationPct10 = NO_DATA; ///< единични, % x10
		std::uint16_t skipsInWindow = 0; ///< пропуснати семена в прозореца
		std::uint16_t windowCount = 0; ///< разстояния в прозореца
		std::uint16_t fillPct10 = NO_DATA; ///< семена / отвори на диска (по вала), % x10
		std::uint16_t spacingCvPct10 = NO_DATA; ///< разсейване на единичните разстояния (CV), % x10 – за донастройка на праговете
		std::uint32_t totalSeeds = 0; ///< от последното нулиране
		std::uint32_t totalSkips = 0;
		std::uint32_t totalDoubles = 0;
		float distanceM = 0.0f; ///< изминат път с работещ ред от нулирането
	};

	struct Inputs
	{
		std::uint64_t nowUs = 0;
		float speedKmh = 0.0f;
		bool speedValid = false;
		bool reverse = false;
		bool sectionsKnown = false; ///< има връзка с TC – sectionMask е валидна
		std::uint32_t sectionMask = 0xFFFFFFFF; ///< бит i = TC е включил ред i
		bool raised = false; ///< датчик „вдигната“ (ако има)
		std::uint32_t shaftPulses = 0; ///< брояч на импулсите от вала (нараства)
		float vacuumPa = 0.0f;
		bool vacuumValid = false;
	};

	struct Status
	{
		std::uint8_t rowCount = 0;
		std::array<RowStatus, MAX_ROWS> rows{};
		std::uint32_t skipAlarmRows = 0; ///< бит i = ред i
		std::uint32_t blockedRows = 0;
		std::uint32_t popLowRows = 0;
		std::uint32_t popHighRows = 0;
		bool noSpeed = false; ///< падат семена, а няма скорост
		bool vacuumLow = false; ///< нисък вакуум или липсващ сензор
		bool driveStopped = false; ///< валът на дисковете не се върти при движение
		bool anyAlarm = false;
		bool working = false; ///< поне един ред се следи
		std::uint16_t avgPopulationPerDa = NO_DATA;
		std::uint16_t avgPlantsPerDa = NO_DATA;
		std::uint16_t avgSkipPct10 = NO_DATA;
		std::uint16_t avgDoublePct10 = NO_DATA;
		std::uint16_t avgSingulationPct10 = NO_DATA;
		std::uint16_t spacingRefMm = 0; ///< теоретично разстояние между семената
		float speedKmh = 0.0f;
		bool speedValid = false;
		float distanceM = 0.0f; ///< изминат път с работещи редове от нулирането
		float areaDa = 0.0f; ///< засята площ от нулирането, дка
		std::uint32_t totalSeeds = 0;
		float vacuumPa = 0.0f;
		bool vacuumValid = false;
	};

	class SeedMonitor
	{
	public:
		static constexpr std::uint16_t WINDOW_MAX = 400; ///< най-голям прозорец (параметър AlarmWindowSeeds)
		static constexpr std::uint8_t BUCKETS = 50; ///< по 1 m – гъстотата е за последните ~50 m
		static constexpr float MIN_POP_DISTANCE_M = 10.0f; ///< под това гъстотата не се показва
		static constexpr float MIN_POP_ALARM_DISTANCE_M = 20.0f; ///< под това няма предупреждение за гъстотата
		static constexpr std::uint32_t NO_SPEED_ALARM_US = 3000000;
		static constexpr std::uint32_t VACUUM_ALARM_US = 2000000;
		static constexpr std::uint32_t SEEDING_RECENT_US = 1000000;

		explicit SeedMonitor(const Params &params);

		void set_params(const Params &params);

		/// Семе в ред row в момента tUs (от прекъсването на входа или от симулатора).
		void on_seed(std::uint8_t row, std::uint64_t tUs);

		/// Вика се периодично (напр. на 20 ms) след подаването на семената от опашката.
		void update(const Inputs &in);

		/// Нулира броячите (общо семена, път, площ) – бутон „НУЛИРАЙ“.
		void reset_counters();

		const Status &status() const
		{
			return st;
		}

	private:
		struct Row
		{
			bool active = false;
			bool hasPrev = false;
			double prevOdoMm = 0.0;
			std::uint64_t lastSeedUs = 0;
			std::uint64_t activeSinceUs = 0;
			std::array<std::uint8_t, WINDOW_MAX> window{}; ///< 0 = единично, 0xFF = дублаж, k = k пропуснати
			std::uint16_t head = 0;
			std::uint16_t count = 0;
			std::uint16_t missingSum = 0;
			std::uint16_t doubles = 0;
			std::uint16_t skipGaps = 0;
			std::array<std::uint16_t, BUCKETS> bucketSeeds{};
			std::array<std::uint32_t, BUCKETS> bucketDistMm{};
			std::uint32_t fillSeeds = 0;
			float fillExpected = 0.0f;
			std::uint16_t fillPct10 = NO_DATA;
			float ratioMean = 1.0f; ///< плъзгаща средна на x / x_ref за единичните
			float ratioVar = 0.0f;
			std::uint32_t ratioN = 0;
		};

		void clear_windows();
		void push_spacing(Row &r, std::uint8_t code);
		void advance_buckets(double newOdoMm);

		Params p;
		Status st;
		std::array<Row, MAX_ROWS> rows{};
		std::uint8_t rowCount = 0;
		std::uint16_t windowSize = 100;
		double spacingRefMm = 204.0;
		double doubleLimit = 0.5;
		double skipLimit = 1.5;
		double odoMm = 0.0;
		std::int64_t currentMeter = 0;
		float speedMmPerUs = 0.0f;
		std::uint64_t lastUpdateUs = 0;
		bool firstUpdate = true;
		std::uint64_t lastSpeedValidUs = 0;
		std::uint64_t lastAnySeedUs = 0;
		std::uint64_t vacuumBadSinceUs = 0;
		std::uint32_t lastShaftPulses = 0;
		std::uint64_t lastShaftChangeUs = 0;
	};
} // namespace monitor
