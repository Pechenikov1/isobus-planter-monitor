// ISOBUS монитор за редова сеялка – ESP32-S3 (ESP-IDF 5.x)
// Управляващата задача работи на 20 ms: семена от опашката (или симулатора) -> анализ -> VT / TC / DM1.

#include "app_events.hpp"
#include "io.hpp"
#include "isobus/isobus_app.hpp"
#include "isobus/speed_source.hpp"
#include "logic/seed_monitor.hpp"
#include "logic/seed_sim.hpp"
#include "settings.hpp"
#include "ui/texts.hpp"
#include "ui/vt_screen.hpp"

#include "driver/uart.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
	constexpr const char *TAG = "main";
	constexpr std::uint32_t CONTROL_PERIOD_MS = 20;
	constexpr std::uint32_t VT_REFRESH_MS = 200;
	constexpr std::uint32_t ANALOG_PERIOD_MS = 100;
	constexpr std::uint32_t CAN_CHECK_MS = 1000;
	constexpr std::uint32_t STATUS_LOG_MS = 5000;
	constexpr int MAX_SEEDS_PER_CYCLE = 400;

	monitor::Params params;
	std::uint8_t poolRows = 6;

	std::uint32_t now_ms()
	{
		return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
	}

	// --- Команди по серийния порт (115200): set <ключ> <стойност> | get | reset | help
	char consoleLine[64];
	std::size_t consoleLength = 0;

	/// Чете символи без блокиране; връща true, когато има цял ред в consoleLine
	bool console_poll()
	{
		std::uint8_t c = 0;
		while (uart_read_bytes(UART_NUM_0, &c, 1, 0) > 0)
		{
			if (('\r' == c) || ('\n' == c))
			{
				if (0 != consoleLength)
				{
					consoleLine[consoleLength] = 0;
					consoleLength = 0;
					return true;
				}
			}
			else if (consoleLength < sizeof(consoleLine) - 1)
			{
				consoleLine[consoleLength++] = static_cast<char>(c);
			}
		}
		return false;
	}

	void print_params()
	{
		for (std::size_t i = 0; i < monitor::PARAM_COUNT; i++)
		{
			const monitor::ParamDef &d = monitor::PARAM_DEFS[i];
			std::printf("  %-14s = %ld  (%ld..%ld)\n", d.nvsKey, static_cast<long>(params.get(static_cast<monitor::ParamId>(i))), static_cast<long>(d.minValue), static_cast<long>(d.maxValue));
		}
	}

	void control_task(void *)
	{
		const texts::Lang lang = (0 == params.get(monitor::ParamId::Language)) ? texts::Lang::Bg : texts::Lang::En;
		const std::uint8_t rows = static_cast<std::uint8_t>(params.get(monitor::ParamId::RowCount));
		// Обектите на анализа (~18 kB за 24 реда) са в статичната памет, не в стека на задачата
		static monitor::SeedMonitor seedMonitor(params);
		static monitor::SeedSim sim;
		sim.set_params(params);
		ui::VtScreen screen(lang, rows, poolRows);
		ui::Sink &vt = isobus_app::vt_sink();
		io::Analog analog;
		bool vtWasConnected = false;
		std::uint32_t lastVtMs = 0, lastAnalogMs = 0, lastCanMs = 0, lastLogMs = 0;
		std::uint32_t lastAlarmLog = 0;
		TickType_t wake = xTaskGetTickCount();

		auto apply_param = [&](monitor::ParamId id, std::int32_t value, std::uint32_t now) {
			const std::int32_t stored = params.set(id, value);
			settings::save(id, stored);
			seedMonitor.set_params(params);
			sim.set_params(params);
			if (monitor::ParamId::MinGapUs == id)
			{
				io::set_min_gap_us(static_cast<std::uint32_t>(stored));
			}
			if (monitor::needs_restart(id) || (monitor::ParamId::SensorActiveHigh == id))
			{
				screen.show_message(texts::get(lang, texts::Id::AppliesAfterRestart), now);
			}
			ESP_LOGI(TAG, "Параметър %s = %ld", monitor::PARAM_DEFS[static_cast<std::size_t>(id)].nvsKey, static_cast<long>(stored));
		};

		while (true)
		{
			const std::uint32_t now = now_ms();
			const std::uint64_t nowUs = static_cast<std::uint64_t>(esp_timer_get_time());

			// --- събития от терминала
			app_events::Event event;
			while (app_events::receive(event))
			{
				if (app_events::Type::SoftKey == event.type)
				{
					if (ui::Action::ResetCounters == screen.on_soft_key(event.objectId, vt))
					{
						seedMonitor.reset_counters();
						screen.show_message(texts::get(lang, texts::Id::CountersReset), now);
						ESP_LOGI(TAG, "Броячите са нулирани");
					}
				}
				else if (app_events::Type::NumericChange == event.type)
				{
					const ui::ParamChange change = screen.on_numeric_change(event.objectId, event.value);
					if (change.valid)
					{
						apply_param(change.id, change.value, now);
					}
				}
			}

			// --- команди от серийния порт
			if (console_poll())
			{
				char key[24] = "";
				long value = 0;
				if ((2 == std::sscanf(consoleLine, "set %23s %ld", key, &value)))
				{
					bool found = false;
					for (std::size_t i = 0; i < monitor::PARAM_COUNT; i++)
					{
						if (0 == std::strcmp(key, monitor::PARAM_DEFS[i].nvsKey))
						{
							apply_param(static_cast<monitor::ParamId>(i), static_cast<std::int32_t>(value), now);
							screen.on_connected(); // полетата на терминала се обновяват с новата стойност
							found = true;
						}
					}
					if (!found)
					{
						std::printf("Няма параметър %s (виж get)\n", key);
					}
				}
				else if (0 == std::strcmp(consoleLine, "get"))
				{
					print_params();
				}
				else if (0 == std::strcmp(consoleLine, "reset"))
				{
					seedMonitor.reset_counters();
					std::printf("Броячите са нулирани\n");
				}
				else
				{
					std::printf("Команди: set <ключ> <стойност> | get | reset   (напр. set sim 1)\n");
				}
			}

			// --- входове
			if ((now - lastAnalogMs) >= ANALOG_PERIOD_MS)
			{
				lastAnalogMs = now;
				analog = io::read_analog(params.get(monitor::ParamId::VacuumFullScalePa));
			}
			const speed::Result speedNow = speed_source::read(now, params.get(monitor::ParamId::SpeedSource));
			const tc_link::TcInput tcIn = isobus_app::tc().input();
			const bool simulation = (0 != params.get(monitor::ParamId::SimMode));

			monitor::Inputs in;
			in.nowUs = nowUs;
			in.speedKmh = speedNow.kmh;
			in.speedValid = speedNow.valid;
			in.reverse = speedNow.reverse;
			in.sectionsKnown = tcIn.sectionsKnown;
			in.sectionMask = tcIn.sectionMask;
			in.raised = false; // датчик „вдигната“ – още не е свързан
			in.shaftPulses = io::shaft_pulses();
			in.vacuumPa = analog.vacuumPa;
			in.vacuumValid = analog.vacuumValid;
			monitor::SpeedSource speedSource = speedNow.source;

			io::SeedEvent seed;
			int drained = 0;
			if (simulation)
			{
				while ((drained++ < MAX_SEEDS_PER_CYCLE) && io::pop_seed(seed))
				{
					// истинските импулси се изхвърлят в симулация
				}
				sim.step(nowUs, speedNow.valid, speedNow.kmh, seedMonitor, in);
				if (!speedNow.valid)
				{
					speedSource = monitor::SpeedSource::Simulated;
				}
			}
			else
			{
				while ((drained++ < MAX_SEEDS_PER_CYCLE) && io::pop_seed(seed))
				{
					seedMonitor.on_seed(seed.row, seed.tUs);
				}
			}

			in.nowUs = static_cast<std::uint64_t>(esp_timer_get_time()); // след семената от опашката – никое не е „в бъдещето“
			seedMonitor.update(in);
			const monitor::Status &st = seedMonitor.status();

			// --- TC и диагностика
			std::uint32_t seedingMask = 0;
			for (std::uint8_t i = 0; i < rows; i++)
			{
				seedingMask |= st.rows[i].seeding ? (1u << i) : 0u;
			}
			isobus_app::tc().publish(seedingMask, st.working, st.avgPopulationPerDa);
			isobus_app::diagnostics().set_status(st);

			// --- терминал
			const bool vtConnected = isobus_app::vt_connected();
			if (vtConnected && !vtWasConnected)
			{
				ESP_LOGI(TAG, "VT свързан");
				screen.on_connected();
			}
			vtWasConnected = vtConnected;
			if (vtConnected && ((now - lastVtMs) >= VT_REFRESH_MS))
			{
				lastVtMs = now;
				ui::ScreenInput si;
				si.nowMs = now;
				si.status = &st;
				si.params = &params;
				si.tcConnected = tcIn.connected;
				si.raised = in.raised;
				si.speedSource = speedSource;
				si.simulation = simulation;
				screen.refresh(si, vt);
			}

			if ((now - lastCanMs) >= CAN_CHECK_MS)
			{
				lastCanMs = now;
				isobus_app::check_can_bus();
				speed_source::log_diagnostics(now, speedNow);
			}

			const std::uint32_t alarmBits = st.skipAlarmRows | (st.blockedRows << 8) | (st.noSpeed ? 0x10000u : 0u) | (st.vacuumLow ? 0x20000u : 0u) | (st.driveStopped ? 0x40000u : 0u);
			if (alarmBits != lastAlarmLog)
			{
				ESP_LOGW(TAG,
				         "Аларми: пропуски=%08lX без семе=%08lX скорост=%d вакуум=%d вал=%d",
				         static_cast<unsigned long>(st.skipAlarmRows),
				         static_cast<unsigned long>(st.blockedRows),
				         st.noSpeed ? 1 : 0,
				         st.vacuumLow ? 1 : 0,
				         st.driveStopped ? 1 : 0);
				lastAlarmLog = alarmBits;
			}
			if ((now - lastLogMs) >= STATUS_LOG_MS)
			{
				lastLogMs = now;
				ESP_LOGI(TAG,
				         "VT=%d TC=%d секции=%08lX скорост=%s %.1f km/h работи=%d ср.гъстота=%u пропуски=%u‰ дублажи=%u‰ вакуум=%.0f Pa захранване=%.1f V загубени=%lu",
				         vtConnected ? 1 : 0,
				         tcIn.connected ? 1 : 0,
				         static_cast<unsigned long>(tcIn.sectionMask),
				         monitor::speed_source_name(speedSource),
				         static_cast<double>(st.speedKmh),
				         st.working ? 1 : 0,
				         static_cast<unsigned>(st.avgPopulationPerDa),
				         static_cast<unsigned>(st.avgSkipPct10),
				         static_cast<unsigned>(st.avgDoublePct10),
				         static_cast<double>(analog.vacuumPa),
				         static_cast<double>(analog.supplyVolts),
				         static_cast<unsigned long>(io::dropped_seeds()));
				for (std::uint8_t i = 0; i < rows; i++)
				{
					const monitor::RowStatus &r = st.rows[i];
					ESP_LOGI(TAG,
					         "  ред %u: %s гъстота=%u пропуски=%u/%u (%u‰) дублажи=%u‰ CV=%u‰ вал=%u‰ семена=%lu",
					         i + 1u,
					         r.active ? "акт." : "изкл",
					         static_cast<unsigned>(r.populationPerDa),
					         static_cast<unsigned>(r.skipsInWindow),
					         static_cast<unsigned>(r.windowCount),
					         static_cast<unsigned>(r.skipPct10),
					         static_cast<unsigned>(r.doublePct10),
					         static_cast<unsigned>(r.spacingCvPct10),
					         static_cast<unsigned>(r.fillPct10),
					         static_cast<unsigned long>(r.totalSeeds));
				}
				ESP_LOGI(TAG,
				         "Импулси на входовете 1-8: %lu %lu %lu %lu %lu %lu %lu %lu, вал: %lu",
				         static_cast<unsigned long>(io::pulse_count(0)),
				         static_cast<unsigned long>(io::pulse_count(1)),
				         static_cast<unsigned long>(io::pulse_count(2)),
				         static_cast<unsigned long>(io::pulse_count(3)),
				         static_cast<unsigned long>(io::pulse_count(4)),
				         static_cast<unsigned long>(io::pulse_count(5)),
				         static_cast<unsigned long>(io::pulse_count(6)),
				         static_cast<unsigned long>(io::pulse_count(7)),
				         static_cast<unsigned long>(io::shaft_pulses()));
				isobus_app::log_bus_diagnostics();
			}

			vTaskDelayUntil(&wake, pdMS_TO_TICKS(CONTROL_PERIOD_MS));
		}
	}
} // namespace

extern "C" void app_main()
{
	esp_err_t err = nvs_flash_init();
	if ((ESP_ERR_NVS_NO_FREE_PAGES == err) || (ESP_ERR_NVS_NEW_VERSION_FOUND == err))
	{
		ESP_ERROR_CHECK(nvs_flash_erase());
		err = nvs_flash_init();
	}
	ESP_ERROR_CHECK(err);

	params = settings::load();
	app_events::init();
	uart_driver_install(UART_NUM_0, 256, 0, 0, nullptr, 0); // за командите по серийния порт
	io::init(0 != params.get(monitor::ParamId::SensorActiveHigh), static_cast<std::uint32_t>(params.get(monitor::ParamId::MinGapUs)));

	const char *version = esp_app_get_description()->version;
	ESP_LOGI(TAG, "Монитор за редова сеялка ISOBUS, версия %s, %ld реда", version, static_cast<long>(params.get(monitor::ParamId::RowCount)));

	if (!isobus_app::start(params, version, poolRows))
	{
		ESP_LOGE(TAG, "ISOBUS не стартира – проверете CAN връзката. Мониторът работи без терминал.");
	}

	xTaskCreatePinnedToCore(control_task, "control", 10240, nullptr, 10, nullptr, 1);
}
