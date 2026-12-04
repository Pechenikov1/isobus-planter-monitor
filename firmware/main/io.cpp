#include "io.hpp"

#include "board.hpp"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include <atomic>

namespace io
{
	namespace
	{
		constexpr const char *TAG = "io";
		constexpr std::size_t QUEUE_LENGTH = 512; ///< 8 реда x 30 семена/s -> над 2 s запас
		constexpr std::uint32_t SHAFT_MIN_GAP_US = 1000;

		QueueHandle_t seedQueue = nullptr;
		std::uint64_t lastEdgeUs[board::SEED_PINS.size()] = {};
		std::atomic<std::uint32_t> minGap{ 1000 };
		std::atomic<std::uint32_t> dropped{ 0 };
		std::atomic<std::uint32_t> pulses[board::SEED_PINS.size()];
		std::atomic<std::uint32_t> shaftCount{ 0 };
		std::uint64_t lastShaftUs = 0;

		adc_oneshot_unit_handle_t adc = nullptr;
		adc_cali_handle_t cali = nullptr;
		bool firstAnalog = true;
		Analog filtered;

		void IRAM_ATTR seed_isr(void *arg)
		{
			const std::uint8_t row = static_cast<std::uint8_t>(reinterpret_cast<std::uintptr_t>(arg));
			const std::uint64_t t = static_cast<std::uint64_t>(esp_timer_get_time());
			if ((t - lastEdgeUs[row]) < minGap.load(std::memory_order_relaxed))
			{
				return; // трептене на сензора – същото семе
			}
			lastEdgeUs[row] = t;
			pulses[row].fetch_add(1, std::memory_order_relaxed);
			const SeedEvent event{ row, t };
			BaseType_t woken = pdFALSE;
			if (pdTRUE != xQueueSendFromISR(seedQueue, &event, &woken))
			{
				dropped.fetch_add(1, std::memory_order_relaxed);
			}
			if (pdTRUE == woken)
			{
				portYIELD_FROM_ISR();
			}
		}

		void IRAM_ATTR shaft_isr(void *)
		{
			const std::uint64_t t = static_cast<std::uint64_t>(esp_timer_get_time());
			if ((t - lastShaftUs) >= SHAFT_MIN_GAP_US)
			{
				lastShaftUs = t;
				shaftCount.fetch_add(1, std::memory_order_relaxed);
			}
		}

		float read_mv(adc_channel_t channel)
		{
			int raw = 0;
			if (ESP_OK != adc_oneshot_read(adc, channel, &raw))
			{
				return 0.0f;
			}
			int mv = 0;
			if ((nullptr != cali) && (ESP_OK == adc_cali_raw_to_voltage(cali, raw, &mv)))
			{
				return static_cast<float>(mv);
			}
			return static_cast<float>(raw) * 3100.0f / 4095.0f; // без калибровка – приблизително
		}
	} // namespace

	void init(bool activeHigh, std::uint32_t minGapUs)
	{
		minGap.store(minGapUs);
		seedQueue = xQueueCreate(QUEUE_LENGTH, sizeof(SeedEvent));
		gpio_install_isr_service(ESP_INTR_FLAG_IRAM);

		for (std::size_t i = 0; i < board::SEED_PINS.size(); i++)
		{
			gpio_config_t cfg = {};
			cfg.pin_bit_mask = 1ULL << board::SEED_PINS[i];
			cfg.mode = GPIO_MODE_INPUT;
			cfg.pull_up_en = GPIO_PULLUP_ENABLE;
			cfg.intr_type = activeHigh ? GPIO_INTR_POSEDGE : GPIO_INTR_NEGEDGE;
			gpio_config(&cfg);
			gpio_isr_handler_add(board::SEED_PINS[i], seed_isr, reinterpret_cast<void *>(static_cast<std::uintptr_t>(i)));
		}

		gpio_config_t shaft = {};
		shaft.pin_bit_mask = (1ULL << board::SHAFT_PIN);
		shaft.mode = GPIO_MODE_INPUT;
		shaft.pull_up_en = GPIO_PULLUP_ENABLE;
		shaft.intr_type = GPIO_INTR_NEGEDGE;
		gpio_config(&shaft);
		gpio_isr_handler_add(board::SHAFT_PIN, shaft_isr, nullptr);

		gpio_config_t din2 = {};
		din2.pin_bit_mask = (1ULL << board::DIN2_PIN);
		din2.mode = GPIO_MODE_INPUT;
		din2.pull_up_en = GPIO_PULLUP_ENABLE;
		gpio_config(&din2);

		adc_oneshot_unit_init_cfg_t unit = {};
		unit.unit_id = ADC_UNIT_1;
		ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
		adc_oneshot_chan_cfg_t chan = {};
		chan.atten = ADC_ATTEN_DB_12;
		chan.bitwidth = ADC_BITWIDTH_12;
		for (adc_channel_t c : { board::AIN1_CHANNEL, board::AIN2_CHANNEL, board::VIN_CHANNEL })
		{
			ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, c, &chan));
		}
		adc_cali_curve_fitting_config_t caliCfg = {};
		caliCfg.unit_id = ADC_UNIT_1;
		caliCfg.atten = ADC_ATTEN_DB_12;
		caliCfg.bitwidth = ADC_BITWIDTH_12;
		if (ESP_OK != adc_cali_create_scheme_curve_fitting(&caliCfg, &cali))
		{
			cali = nullptr;
			ESP_LOGW(TAG, "Няма калибровка на АЦП – напреженията са приблизителни");
		}
		ESP_LOGI(TAG, "Входове: %u реда, семето дава %s, филтър %lu µs", static_cast<unsigned>(board::SEED_PINS.size()), activeHigh ? "скок" : "спад", static_cast<unsigned long>(minGapUs));
	}

	void set_min_gap_us(std::uint32_t minGapUs)
	{
		minGap.store(minGapUs);
	}

	bool pop_seed(SeedEvent &event)
	{
		return (nullptr != seedQueue) && (pdTRUE == xQueueReceive(seedQueue, &event, 0));
	}

	std::uint32_t dropped_seeds()
	{
		return dropped.load();
	}

	std::uint32_t pulse_count(std::uint8_t row)
	{
		return (row < board::SEED_PINS.size()) ? pulses[row].load(std::memory_order_relaxed) : 0u;
	}

	std::uint32_t shaft_pulses()
	{
		return shaftCount.load(std::memory_order_relaxed);
	}

	Analog read_analog(std::int32_t vacuumFullScalePa)
	{
		if (nullptr == adc)
		{
			return filtered;
		}
		const float ain1 = read_mv(board::AIN1_CHANNEL) * board::AIN_DIVIDER / 1000.0f;
		const float ain2 = read_mv(board::AIN2_CHANNEL) * board::AIN_DIVIDER / 1000.0f;
		const float vin = read_mv(board::VIN_CHANNEL) * board::VIN_DIVIDER / 1000.0f;
		// Ратиометричен сензор 0.5..4.5 V -> 0..пълна скала
		const float pa = (ain1 - 0.5f) / 4.0f * static_cast<float>(vacuumFullScalePa);
		const float k = firstAnalog ? 1.0f : 0.2f;
		firstAnalog = false;
		filtered.vacuumPa += k * (((pa > 0.0f) ? pa : 0.0f) - filtered.vacuumPa);
		filtered.ain2Volts += k * (ain2 - filtered.ain2Volts);
		filtered.supplyVolts += k * (vin - filtered.supplyVolts);
		filtered.vacuumValid = (ain1 > 0.2f) && (ain1 < 4.8f);
		return filtered;
	}
} // namespace io
