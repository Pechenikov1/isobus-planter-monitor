#include "texts.hpp"

#include <array>

namespace texts
{
	namespace
	{
		struct Pair
		{
			const char *bg;
			const char *en;
		};

		constexpr std::array<Pair, static_cast<std::size_t>(Id::Count)> TABLE = { {
		  { "км/ч", "km/h" },
		  { "--- км/ч", "--- km/h" },
		  { "TC:ДА ", "TC:OK " },
		  { "TC:НЕ ", "TC:-- " },
		  { "РАБОТИ", "WORKING" },
		  { "ВДИГНАТА", "RAISED" },
		  { "СПРЯН", "STOPPED" },
		  { "НЯМА СКОРОСТ", "NO SPEED" },
		  { "СИМУЛАЦИЯ", "SIMULATION" },
		  { "Вак.", "Vac." },
		  { "РЕД", "ROW" },
		  { "ПРОПУСКИ", "SKIPS" },
		  { "НЯМА СЕМЕ", "NO SEED" },
		  { "НЯМА СКОРОСТ", "NO SPEED SIGNAL" },
		  { "НИСЪК ВАКУУМ", "LOW VACUUM" },
		  { "ВАЛЪТ НЕ СЕ ВЪРТИ", "DRIVE SHAFT STOPPED" },
		  { "+ ОЩЕ", "+ MORE" },
		  { "АЛАРМИ", "ALARMS" },
		  { "OK", "OK" },
		  { "ПРОПУСКИ", "SKIPS" },
		  { "БЕЗ СЕМЕ", "NO SEED" },
		  { "РЯДКО", "LOW" },
		  { "ГЪСТО", "HIGH" },
		  { "ИЗКЛ.", "OFF" },
		  { "РЕДОВЕ", "ROWS" },
		  { "Важи след рестарт", "Applies after restart" },
		  { "Броячите са нулирани", "Counters reset" },
		} };

		char32_t next_codepoint(const std::string &s, std::size_t &i)
		{
			const unsigned char b0 = static_cast<unsigned char>(s[i++]);
			if (b0 < 0x80)
			{
				return b0;
			}
			int extra = 0;
			char32_t cp = 0;
			if ((b0 & 0xE0) == 0xC0)
			{
				extra = 1;
				cp = b0 & 0x1F;
			}
			else if ((b0 & 0xF0) == 0xE0)
			{
				extra = 2;
				cp = b0 & 0x0F;
			}
			else if ((b0 & 0xF8) == 0xF0)
			{
				extra = 3;
				cp = b0 & 0x07;
			}
			else
			{
				return 0xFFFD;
			}
			for (int k = 0; k < extra; k++)
			{
				if ((i >= s.size()) || ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80))
				{
					return 0xFFFD;
				}
				cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 0x3F);
			}
			return cp;
		}

		char to_iso8859_5(char32_t cp)
		{
			if (cp < 0xA0)
			{
				return static_cast<char>(cp);
			}
			if (0x2116 == cp)
			{
				return static_cast<char>(0xF0); // №
			}
			// Кирилица U+0401..U+045F -> 0xA1..0xFF (без U+040D, U+0450, U+045D)
			if ((cp >= 0x0401) && (cp <= 0x045F) && (0x040D != cp) && (0x0450 != cp) && (0x045D != cp))
			{
				return static_cast<char>(cp - 0x0360);
			}
			return '?';
		}

		char to_iso8859_1(char32_t cp)
		{
			return (cp <= 0xFF) ? static_cast<char>(cp) : '?';
		}
	} // namespace

	const char *get(Lang lang, Id id)
	{
		const Pair &p = TABLE[static_cast<std::size_t>(id)];
		return (Lang::Bg == lang) ? p.bg : p.en;
	}

	std::string to_vt(Lang lang, const std::string &utf8, std::size_t length)
	{
		std::string out;
		out.reserve(length);
		std::size_t i = 0;
		while ((i < utf8.size()) && (out.size() < length))
		{
			const char32_t cp = next_codepoint(utf8, i);
			out.push_back((Lang::Bg == lang) ? to_iso8859_5(cp) : to_iso8859_1(cp));
		}
		out.append(length - out.size(), ' ');
		return out;
	}
} // namespace texts
