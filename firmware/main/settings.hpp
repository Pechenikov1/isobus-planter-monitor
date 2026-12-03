// Съхранение на параметрите в NVS (енергонезависима памет).
#pragma once

#include "logic/params.hpp"

namespace settings
{
	/// Чете всички параметри. Липсващите остават със стойностите по подразбиране.
	monitor::Params load();

	/// Записва един параметър (само ако е различен от записания).
	bool save(monitor::ParamId id, std::int32_t value);
} // namespace settings
