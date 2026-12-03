#include "speed_source.hpp"

#include "isobus/isobus/can_network_manager.hpp"

#include "esp_log.h"
#include "esp_timer.h"

#include <atomic>

namespace speed_source
{
	namespace
	{
		constexpr const char *TAG = "speed";
		constexpr std::uint32_t SUMMARY_PERIOD_MS = 30000;

		/// Един източник: стойност (скорост | посока << 16 | адрес << 24) и време на приемане
		struct AtomicSample
		{
			std::atomic<std::uint32_t> packed{ 0 };
			std::atomic<std::uint32_t> lastMs{ 0 };
			std::atomic<std::uint32_t> count{ 0 };
		};
		AtomicSample samples[speed::COUNT];

		// Само за управляващата задача (диагностика)
		std::uint32_t loggedCount[speed::COUNT] = {};
		bool announced[speed::COUNT] = {};
		monitor::SpeedSource lastActive = monitor::SpeedSource::None;
		bool lastValid = false;
		std::uint32_t lastSummaryMs = 0;

		std::uint32_t now_ms()
		{
			return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
		}

		void on_message(const isobus::CANMessage &message, void *parent)
		{
			const auto index = static_cast<speed::Index>(reinterpret_cast<std::uintptr_t>(parent));
			if (index >= speed::COUNT)
			{
				return;
			}
			const auto &data = message.get_data();
			std::uint16_t raw = 0;
			std::uint8_t direction = speed::DIR_NOT_AVAILABLE;
			if (!speed::decode(index, data.data(), data.size(), raw, direction))
			{
				return;
			}
			const std::uint32_t packed = raw | (static_cast<std::uint32_t>(direction) << 16) |
			  (static_cast<std::uint32_t>(message.get_identifier().get_source_address()) << 24);
			AtomicSample &s = samples[index];
			s.packed.store(packed, std::memory_order_relaxed);
			s.count.fetch_add(1, std::memory_order_relaxed);
			s.lastMs.store(now_ms(), std::memory_order_release);
		}

		speed::Sample snapshot(std::uint8_t i)
		{
			speed::Sample out;
			const AtomicSample &s = samples[i];
			out.seen = (0 != s.count.load(std::memory_order_relaxed));
			out.lastMs = s.lastMs.load(std::memory_order_acquire);
			const std::uint32_t packed = s.packed.load(std::memory_order_relaxed);
			out.raw = static_cast<std::uint16_t>(packed & 0xFFFF);
			out.direction = static_cast<std::uint8_t>((packed >> 16) & 0xFF);
			return out;
		}
	} // namespace

	void start()
	{
		for (std::uint8_t i = 0; i < speed::COUNT; i++)
		{
			isobus::CANNetworkManager::CANNetwork.add_global_parameter_group_number_callback(speed::PGNS[i],
			                                                                                on_message,
			                                                                                reinterpret_cast<void *>(static_cast<std::uintptr_t>(i)));
		}
		ESP_LOGI(TAG, "Слушам за скорост: MSS (61474), GBSD (65097), WBSD (65096), 65256");
	}

	speed::Result read(std::uint32_t nowMs, int preferred)
	{
		std::array<speed::Sample, speed::COUNT> current;
		for (std::uint8_t i = 0; i < speed::COUNT; i++)
		{
			current[i] = snapshot(i);
		}
		return speed::select(current, nowMs, preferred);
	}

	void log_diagnostics(std::uint32_t nowMs, const speed::Result &active)
	{
		for (std::uint8_t i = 0; i < speed::COUNT; i++)
		{
			const std::uint32_t count = samples[i].count.load(std::memory_order_relaxed);
			if ((0 != count) && !announced[i])
			{
				announced[i] = true;
				const std::uint32_t packed = samples[i].packed.load(std::memory_order_relaxed);
				ESP_LOGI(TAG,
				         "Открит източник на скорост %s (PGN %lu) от адрес 0x%02X",
				         speed::name(static_cast<speed::Index>(i)),
				         static_cast<unsigned long>(speed::PGNS[i]),
				         static_cast<unsigned>(packed >> 24));
			}
		}

		if ((active.source != lastActive) || (active.valid != lastValid))
		{
			if (active.valid)
			{
				ESP_LOGI(TAG, "Скорост от %s: %.1f km/h%s", monitor::speed_source_name(active.source), static_cast<double>(active.kmh), active.reverse ? " (назад)" : "");
			}
			else
			{
				ESP_LOGW(TAG, "Няма валидна скорост");
			}
			lastActive = active.source;
			lastValid = active.valid;
		}

		if ((nowMs - lastSummaryMs) >= SUMMARY_PERIOD_MS)
		{
			lastSummaryMs = nowMs;
			for (std::uint8_t i = 0; i < speed::COUNT; i++)
			{
				const std::uint32_t count = samples[i].count.load(std::memory_order_relaxed);
				if (count != loggedCount[i])
				{
					const speed::Sample s = snapshot(i);
					ESP_LOGI(TAG,
					         "  %-5s: %lu съобщения за 30 s, последно %.1f km/h, посока %u",
					         speed::name(static_cast<speed::Index>(i)),
					         static_cast<unsigned long>(count - loggedCount[i]),
					         static_cast<double>(speed::to_kmh(static_cast<speed::Index>(i), s.raw)),
					         static_cast<unsigned>(s.direction));
					loggedCount[i] = count;
				}
			}
		}
	}
} // namespace speed_source
