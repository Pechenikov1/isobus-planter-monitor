#include "vt_screen.hpp"

#include "../vt_ids.hpp"

#include <algorithm>
#include <cstdio>

namespace ui
{
	namespace
	{
		enum AlarmKind : std::uint8_t
		{
			KIND_BLOCKED = 1,
			KIND_SKIPS = 2,
			KIND_NO_SPEED = 3,
			KIND_VACUUM = 4,
			KIND_DRIVE = 5,
		};

		std::uint16_t alarm_key(std::uint8_t kind, std::uint8_t row)
		{
			return static_cast<std::uint16_t>((kind << 8) | row);
		}

		std::uint32_t num(std::uint16_t v)
		{
			return (monitor::NO_DATA == v) ? 0u : v;
		}

		std::uint8_t level_colour(monitor::RowLevel level)
		{
			switch (level)
			{
				case monitor::RowLevel::Ok:
					return vt_ids::COLOUR_OK;
				case monitor::RowLevel::Warning:
					return vt_ids::COLOUR_WARN;
				case monitor::RowLevel::Alarm:
					return vt_ids::COLOUR_ALARM;
				default:
					return vt_ids::COLOUR_OFF;
			}
		}

		std::uint32_t bar_max(std::int32_t target)
		{
			return static_cast<std::uint32_t>(std::min<std::int32_t>(65000, (target * 3 + 1) / 2));
		}
	} // namespace

	VtScreen::VtScreen(texts::Lang language, std::uint8_t rowCount, std::uint8_t poolRowCount) :
	  lang(language),
	  rows(rowCount),
	  poolRows(poolRowCount),
	  activeMask(vt_ids::MASK_MAIN),
	  maskBeforeAlarm(vt_ids::MASK_MAIN)
	{
	}

	void VtScreen::on_connected()
	{
		needFull = true;
		sentNumbers.clear();
		sentAttributes.clear();
		sentStrings.clear();
		activeMask = vt_ids::MASK_MAIN;
		maskBeforeAlarm = vt_ids::MASK_MAIN;
		tablePage = 0;
	}

	void VtScreen::send_number(Sink &sink, std::uint16_t id, std::uint32_t value)
	{
		auto it = sentNumbers.find(id);
		if ((it != sentNumbers.end()) && (it->second == value))
		{
			return;
		}
		if (sink.change_number(id, value))
		{
			sentNumbers[id] = value;
		}
	}

	void VtScreen::send_string(Sink &sink, std::uint16_t id, const std::string &utf8, std::size_t length)
	{
		const std::string encoded = texts::to_vt(lang, utf8, length);
		auto it = sentStrings.find(id);
		if ((it != sentStrings.end()) && (it->second == encoded))
		{
			return;
		}
		if (sink.change_string(id, encoded))
		{
			sentStrings[id] = encoded;
		}
	}

	void VtScreen::send_attribute(Sink &sink, std::uint16_t id, std::uint8_t attr, std::uint32_t value)
	{
		const std::uint32_t key = (static_cast<std::uint32_t>(id) << 8) | attr;
		auto it = sentAttributes.find(key);
		if ((it != sentAttributes.end()) && (it->second == value))
		{
			return;
		}
		if (sink.change_attribute(id, attr, value))
		{
			sentAttributes[key] = value;
		}
	}

	void VtScreen::goto_mask(Sink &sink, std::uint16_t mask)
	{
		if (sink.change_active_mask(mask))
		{
			activeMask = mask;
		}
	}

	Action VtScreen::on_soft_key(std::uint16_t objectId, Sink &sink)
	{
		switch (objectId)
		{
			case vt_ids::KEY_TABLE:
				tablePage = 0;
				goto_mask(sink, vt_ids::MASK_TABLE);
				break;
			case vt_ids::KEY_TABLE_PAGE:
				tablePage = (0 == tablePage) ? 1 : 0;
				goto_mask(sink, (0 == tablePage) ? vt_ids::MASK_TABLE : vt_ids::MASK_TABLE2);
				break;
			case vt_ids::KEY_SETTINGS:
				goto_mask(sink, vt_ids::MASK_SETTINGS);
				break;
			case vt_ids::KEY_PAGE2:
				goto_mask(sink, vt_ids::MASK_SETTINGS2);
				break;
			case vt_ids::KEY_PAGE1:
				goto_mask(sink, vt_ids::MASK_SETTINGS);
				break;
			case vt_ids::KEY_BACK:
				goto_mask(sink, vt_ids::MASK_MAIN);
				break;
			case vt_ids::KEY_ACK:
				ackPending = true;
				break;
			case vt_ids::KEY_RESET:
				return Action::ResetCounters;
			default:
				break;
		}
		return Action::None;
	}

	ParamChange VtScreen::on_numeric_change(std::uint16_t objectId, std::uint32_t value) const
	{
		ParamChange change;
		for (std::size_t i = 0; i < monitor::PARAM_COUNT; i++)
		{
			const vt_ids::ParamField &f = vt_ids::PARAM_FIELDS[i];
			if ((0 != f.objectId) && (f.objectId == objectId))
			{
				change.valid = true;
				change.id = static_cast<monitor::ParamId>(i);
				change.value = static_cast<std::int32_t>(value) + f.offset;
				break;
			}
		}
		return change;
	}

	void VtScreen::show_message(const char *utf8, std::uint32_t nowMs, std::uint32_t durationMs)
	{
		message = utf8;
		messageArmed = true;
		messageDurationMs = durationMs;
		messageUntilMs = nowMs + durationMs;
	}

	void VtScreen::first_refresh(const ScreenInput &in, Sink &sink)
	{
		// Колони и редове от таблицата, които не съществуват (пулът е за повече редове)
		for (std::uint8_t i = rows; i < poolRows; i++)
		{
			sink.set_visible(vt_ids::row_col(i), false);
			sink.set_visible(vt_ids::row_trow(i), false);
		}
		// Настройките – текущите стойности (пулът носи стойностите по подразбиране)
		for (std::size_t i = 0; i < monitor::PARAM_COUNT; i++)
		{
			const vt_ids::ParamField &f = vt_ids::PARAM_FIELDS[i];
			if (0 != f.objectId)
			{
				send_number(sink, f.objectId, static_cast<std::uint32_t>(in.params->get(static_cast<monitor::ParamId>(i)) - f.offset));
			}
		}
		char title[40];
		std::snprintf(title, sizeof(title), "%s 1-%u", texts::get(lang, texts::Id::TableRows), static_cast<unsigned>(std::min<std::uint8_t>(rows, 12)));
		send_string(sink, vt_ids::STR_TABLE_TITLE, title, vt_ids::LEN_TABLE_TITLE);
	}

	void VtScreen::update_alarms(const ScreenInput &in, Sink &sink)
	{
		const monitor::Status &st = *in.status;
		std::vector<std::uint16_t> active;
		for (std::uint8_t i = 0; i < rows; i++) // първо „няма семе“ – по-сериозно
		{
			if (0 != (st.blockedRows & (1u << i)))
			{
				active.push_back(alarm_key(KIND_BLOCKED, i));
			}
		}
		for (std::uint8_t i = 0; i < rows; i++)
		{
			if ((0 == (st.blockedRows & (1u << i))) && (0 != (st.skipAlarmRows & (1u << i))))
			{
				active.push_back(alarm_key(KIND_SKIPS, i));
			}
		}
		if (st.noSpeed)
		{
			active.push_back(alarm_key(KIND_NO_SPEED, 0));
		}
		if (st.vacuumLow)
		{
			active.push_back(alarm_key(KIND_VACUUM, 0));
		}
		if (st.driveStopped)
		{
			active.push_back(alarm_key(KIND_DRIVE, 0));
		}

		// Изчезналите аларми се махат от потвърдените
		acknowledged.erase(std::remove_if(acknowledged.begin(),
		                                  acknowledged.end(),
		                                  [&active](std::uint16_t k) { return std::find(active.begin(), active.end(), k) == active.end(); }),
		                   acknowledged.end());

		if (ackPending)
		{
			ackPending = false;
			acknowledged = active;
			ackMs = in.nowMs;
			if (vt_ids::MASK_ALARM == activeMask)
			{
				goto_mask(sink, maskBeforeAlarm);
			}
		}

		bool unacknowledged = false;
		for (std::uint16_t k : active)
		{
			if (std::find(acknowledged.begin(), acknowledged.end(), k) == acknowledged.end())
			{
				unacknowledged = true;
			}
		}
		const bool realert = !active.empty() && !acknowledged.empty() && ((in.nowMs - ackMs) >= REALERT_MS);
		if (realert)
		{
			acknowledged.clear();
			unacknowledged = true;
		}

		// Текстът: до 3 реда, сериозните първи (няма семе, после пропуски, после общите)
		std::string lines[3];
		std::size_t shown = 0;
		for (std::uint16_t k : active)
		{
			if (shown >= 3)
			{
				break;
			}
			const std::uint8_t kind = static_cast<std::uint8_t>(k >> 8);
			const std::uint8_t row = static_cast<std::uint8_t>(k & 0xFF);
			char text[64];
			switch (kind)
			{
				case KIND_BLOCKED:
					std::snprintf(text, sizeof(text), "%s %u: %s", texts::get(lang, texts::Id::RowWord), row + 1u, texts::get(lang, texts::Id::AlarmNoSeed));
					break;
				case KIND_SKIPS:
					std::snprintf(text,
					              sizeof(text),
					              "%s %u: %s %u/%u",
					              texts::get(lang, texts::Id::RowWord),
					              row + 1u,
					              texts::get(lang, texts::Id::AlarmSkips),
					              static_cast<unsigned>(st.rows[row].skipsInWindow),
					              static_cast<unsigned>(st.rows[row].windowCount));
					break;
				case KIND_NO_SPEED:
					std::snprintf(text, sizeof(text), "%s", texts::get(lang, texts::Id::AlarmNoSpeed));
					break;
				case KIND_VACUUM:
					std::snprintf(text, sizeof(text), "%s", texts::get(lang, texts::Id::AlarmVacuum));
					break;
				default:
					std::snprintf(text, sizeof(text), "%s", texts::get(lang, texts::Id::AlarmDrive));
					break;
			}
			lines[shown++] = text;
		}
		if (active.size() > 3)
		{
			char text[48];
			std::snprintf(text, sizeof(text), "%s %u %s", texts::get(lang, texts::Id::AlarmMore), static_cast<unsigned>(active.size() - 2), texts::get(lang, texts::Id::AlarmsWord));
			lines[2] = text;
		}
		send_string(sink, vt_ids::STR_ALARM1, lines[0], vt_ids::LEN_ALARM1);
		send_string(sink, vt_ids::STR_ALARM2, lines[1], vt_ids::LEN_ALARM2);
		send_string(sink, vt_ids::STR_ALARM3, lines[2], vt_ids::LEN_ALARM3);

		if (unacknowledged && (vt_ids::MASK_ALARM != activeMask))
		{
			maskBeforeAlarm = activeMask;
			goto_mask(sink, vt_ids::MASK_ALARM);
		}
		else if (active.empty() && (vt_ids::MASK_ALARM == activeMask))
		{
			goto_mask(sink, maskBeforeAlarm); // всичко е наред – обратно
		}
	}

	void VtScreen::refresh(const ScreenInput &in, Sink &sink)
	{
		if ((nullptr == in.status) || (nullptr == in.params))
		{
			return;
		}
		if (needFull)
		{
			needFull = false;
			first_refresh(in, sink);
		}
		const monitor::Status &st = *in.status;
		const monitor::Params &p = *in.params;
		const std::int32_t target = p.get(monitor::ParamId::TargetPerDa);

		// --- горен ред: скорост, състояние, вакуум
		char text[64];
		if (st.speedValid)
		{
			std::snprintf(text, sizeof(text), "%.1f %s %s", static_cast<double>(st.speedKmh), texts::get(lang, texts::Id::KmH), monitor::speed_source_name(in.speedSource));
		}
		else
		{
			std::snprintf(text, sizeof(text), "%s", texts::get(lang, texts::Id::SpeedNone));
		}
		send_string(sink, vt_ids::STR_SPEED, text, vt_ids::LEN_SPEED);

		texts::Id state = texts::Id::Working;
		if (!st.speedValid)
		{
			state = texts::Id::NoSpeed;
		}
		else if (in.raised)
		{
			state = texts::Id::Raised;
		}
		else if (!st.working)
		{
			state = texts::Id::Stopped;
		}
		std::snprintf(text,
		              sizeof(text),
		              "%s%s%s",
		              texts::get(lang, in.tcConnected ? texts::Id::TcYes : texts::Id::TcNo),
		              in.simulation ? "SIM " : "",
		              texts::get(lang, state));
		send_string(sink, vt_ids::STR_STATUS, text, vt_ids::LEN_STATUS);

		if (st.vacuumValid)
		{
			std::snprintf(text, sizeof(text), "%s %.1f kPa", texts::get(lang, texts::Id::Vacuum), static_cast<double>(st.vacuumPa / 1000.0f));
		}
		else if (p.get(monitor::ParamId::VacuumMinPa) > 0)
		{
			std::snprintf(text, sizeof(text), "%s --- kPa", texts::get(lang, texts::Id::Vacuum));
		}
		else
		{
			text[0] = 0;
		}
		send_string(sink, vt_ids::STR_VACUUM, text, vt_ids::LEN_VACUUM);

		// --- редове
		for (std::uint8_t i = 0; i < rows; i++)
		{
			const monitor::RowStatus &r = st.rows[i];
			const std::uint32_t pop = num(r.populationPerDa);
			const std::uint8_t colour = level_colour(r.level);
			send_attribute(sink, vt_ids::row_bar(i), ATTR_BAR_MAX, bar_max(target));
			send_attribute(sink, vt_ids::row_bar(i), ATTR_BAR_TARGET, static_cast<std::uint32_t>(target));
			send_attribute(sink, vt_ids::row_bar(i), ATTR_BAR_COLOUR, colour);
			send_number(sink, vt_ids::row_bar(i), std::min<std::uint32_t>(pop, bar_max(target)));
			send_number(sink, vt_ids::row_pop(i), pop);
			send_number(sink, vt_ids::row_skip(i), num(r.skipPct10));
			send_number(sink, vt_ids::row_dbl(i), num(r.doublePct10));

			if ((vt_ids::MASK_TABLE == activeMask) || (vt_ids::MASK_TABLE2 == activeMask))
			{
				send_number(sink, vt_ids::row_tpop(i), pop);
				send_number(sink, vt_ids::row_tplants(i), num(r.plantsPerDa));
				send_number(sink, vt_ids::row_tskip(i), num(r.skipPct10));
				send_number(sink, vt_ids::row_tdbl(i), num(r.doublePct10));
				send_number(sink, vt_ids::row_tsing(i), num(r.singulationPct10));
				send_number(sink, vt_ids::row_tfill(i), num(r.fillPct10));
				texts::Id s = texts::Id::StatusOk;
				if (!r.active)
				{
					s = texts::Id::StatusOff;
				}
				else if (r.blocked)
				{
					s = texts::Id::StatusNoSeed;
				}
				else if (r.skipAlarm)
				{
					s = texts::Id::StatusSkips;
				}
				else if (r.popLow)
				{
					s = texts::Id::StatusLow;
				}
				else if (r.popHigh)
				{
					s = texts::Id::StatusHigh;
				}
				send_string(sink, vt_ids::row_tstat(i), texts::get(lang, s), vt_ids::ROW_STATUS_LEN);
			}
		}
		if ((vt_ids::MASK_TABLE == activeMask) || (vt_ids::MASK_TABLE2 == activeMask))
		{
			send_number(sink, vt_ids::NUM_SEEDS, st.totalSeeds);
		}

		// --- обобщение
		send_number(sink, vt_ids::NUM_AVG_POP, num(st.avgPopulationPerDa));
		send_number(sink, vt_ids::NUM_AVG_PLANTS, num(st.avgPlantsPerDa));
		send_number(sink, vt_ids::NUM_AVG_SKIP, num(st.avgSkipPct10));
		send_number(sink, vt_ids::NUM_AVG_DOUBLE, num(st.avgDoublePct10));
		send_number(sink, vt_ids::NUM_AVG_SING, num(st.avgSingulationPct10));
		send_number(sink, vt_ids::NUM_TARGET, static_cast<std::uint32_t>(target));
		send_number(sink, vt_ids::NUM_SPACING, st.spacingRefMm); // mm -> показва се в cm (мащаб 0.1)
		send_number(sink, vt_ids::NUM_AREA, static_cast<std::uint32_t>(st.areaDa * 10.0f + 0.5f));

		// --- съобщение
		if (messageArmed)
		{
			messageArmed = false;
			messageUntilMs = in.nowMs + messageDurationMs;
		}
		const bool showMessage = !message.empty() && (static_cast<std::int32_t>(messageUntilMs - in.nowMs) > 0);
		send_string(sink, vt_ids::STR_MESSAGE, showMessage ? message : std::string(), vt_ids::LEN_MESSAGE);
		if (!showMessage)
		{
			message.clear();
		}

		update_alarms(in, sink);
	}
} // namespace ui
