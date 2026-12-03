// Изводи – платка seed_monitor (KiCad) с развойна ESP32-S3-DevKitC-1 N16R8 (44 пина).
#pragma once

#include "driver/gpio.h"
#include "hal/adc_types.h"

#include <array>

namespace board
{
	/// Сензори за семена SEED1..SEED8 (гнездо J1 на развойната платка)
	constexpr std::array<gpio_num_t, 8> SEED_PINS = {
		GPIO_NUM_4, ///< SEED1
		GPIO_NUM_5, ///< SEED2
		GPIO_NUM_6, ///< SEED3
		GPIO_NUM_7, ///< SEED4
		GPIO_NUM_8, ///< SEED5
		GPIO_NUM_9, ///< SEED6
		GPIO_NUM_11, ///< SEED7
		GPIO_NUM_12, ///< SEED8
	};

	/// Датчик на вала на дисковете (импулси)
	constexpr gpio_num_t SHAFT_PIN = GPIO_NUM_13;
	/// Резервен цифров вход (напр. датчик „вдигната“) – още не се ползва
	constexpr gpio_num_t DIN2_PIN = GPIO_NUM_14;

	/// Аналогови входове (ADC1): AIN1 = вакуум (GPIO1), AIN2 = резерв (GPIO2), захранване (GPIO10)
	constexpr adc_channel_t AIN1_CHANNEL = ADC_CHANNEL_0;
	constexpr adc_channel_t AIN2_CHANNEL = ADC_CHANNEL_1;
	constexpr adc_channel_t VIN_CHANNEL = ADC_CHANNEL_9;
	/// Делители на платката: AIN 10k/15k (5 V -> 3 V), VIN 100k/10k
	constexpr float AIN_DIVIDER = 25.0f / 15.0f;
	constexpr float VIN_DIVIDER = 110.0f / 10.0f;

	/// CAN (TWAI) към MCP2562: TXD -> GPIO17, RXD -> GPIO18
	constexpr gpio_num_t CAN_TX_PIN = GPIO_NUM_17;
	constexpr gpio_num_t CAN_RX_PIN = GPIO_NUM_18;
} // namespace board
