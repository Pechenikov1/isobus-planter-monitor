#include "speed_select.hpp"

namespace speed
{
	bool decode(Index index, const std::uint8_t *data, std::size_t length, std::uint16_t &raw, std::uint8_t &direction)
	{
		if ((nullptr == data) || (length < 8))
		{
			return false;
		}
		if (VEHICLE == index)
		{
			// PGN 65256: байтове 1-2 курс, 3-4 скорост (1/256 km/h), 5-6 наклон, 7-8 надморска височина
			raw = static_cast<std::uint16_t>(data[2] | (data[3] << 8));
			direction = DIR_NOT_AVAILABLE;
		}
		else
		{
			// MSS / GBSD / WBSD: байтове 1-2 скорост (0.001 m/s), байт 8 битове 1-2 посока
			raw = static_cast<std::uint16_t>(data[0] | (data[1] << 8));
			direction = static_cast<std::uint8_t>(data[7] & 0x03);
		}
		return true;
	}

	float to_kmh(Index index, std::uint16_t raw)
	{
		if (VEHICLE == index)
		{
			return static_cast<float>(raw) / 256.0f;
		}
		return static_cast<float>(raw) * 0.0036f; // mm/s -> km/h
	}

	monitor::SpeedSource to_source(Index index)
	{
		switch (index)
		{
			case MSS:
				return monitor::SpeedSource::Mss;
			case GBSD:
				return monitor::SpeedSource::Gbsd;
			case WBSD:
				return monitor::SpeedSource::Wbsd;
			case VEHICLE:
				return monitor::SpeedSource::Vehicle65256;
			default:
				return monitor::SpeedSource::None;
		}
	}

	const char *name(Index index)
	{
		return monitor::speed_source_name(to_source(index));
	}

	Result select(const std::array<Sample, COUNT> &samples, std::uint32_t nowMs, int preferred)
	{
		Result result;
		for (std::uint8_t i = 0; i < COUNT; i++)
		{
			if ((preferred > 0) && (preferred != (i + 1)))
			{
				continue;
			}
			const Sample &s = samples[i];
			if (!s.seen)
			{
				continue;
			}
			std::int32_t age = static_cast<std::int32_t>(nowMs - s.lastMs);
			if (age < 0)
			{
				age = 0; // съобщението е дошло след като сме прочели часовника
			}
			if ((static_cast<std::uint32_t>(age) > TIMEOUT_MS) || (s.raw > RAW_MAX_VALID) || (DIR_ERROR == s.direction))
			{
				continue;
			}
			const auto index = static_cast<Index>(i);
			result.kmh = to_kmh(index, s.raw);
			result.valid = true;
			result.reverse = (DIR_REVERSE == s.direction);
			result.source = to_source(index);
			break;
		}
		return result;
	}
} // namespace speed
